#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Exhibit.hpp"
#include <webp/encode.h>
#include <chrono>
#include <iostream>
#include <filesystem>

using namespace exhibit;
namespace fs=std::filesystem;
static auto seconds(){
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
int main(int argc,char**argv){@autoreleasepool{
    if(argc!=7){std::cerr<<"Exhibit SHADER INPUT OUTPUT WIDTH SAMPLES QUALITY\n";return 2;}
    auto device=MTLCreateSystemDefaultDevice();
    if(!device){std::cerr<<"Metal device unavailable.\n";return 3;}
    std::ifstream data(argv[2]);
    if(!data)return 4;
    NSError* error=nil;
    NSString* source=[NSString stringWithContentsOfFile:[NSString stringWithUTF8String:argv[1]]
        encoding:NSUTF8StringEncoding error:&error];
    auto headers=fs::path(argv[1]).parent_path().parent_path()/"Data"/"Elements.h";
    NSString* elements=[NSString stringWithContentsOfFile:[NSString stringWithUTF8String:headers.c_str()]
        encoding:NSUTF8StringEncoding error:&error];
    if(!elements){NSLog(@"%@",error);return 5;}
    if(source)source=[elements stringByAppendingFormat:@"\n%@",source];
    auto library=source?[device newLibraryWithSource:source options:nil error:&error]:nil;
    if(!library){NSLog(@"%@",error);return 5;}
    auto function=[library newFunctionWithName:@"portrait"];
    auto pipeline=[device newComputePipelineStateWithFunction:function error:&error];
    if(!pipeline){NSLog(@"%@",error);return 6;}
    auto queue=[device newCommandQueue];
    int w=std::atoi(argv[4]),h=(w*2+1)/3,n=std::atoi(argv[5]),quality=std::atoi(argv[6]);
    if(w<120||w>6072||n<1||n>256||quality<15||quality>100)return 7;
    fs::path folder(argv[3]);fs::create_directories(folder);
    auto pixels=[device newBufferWithLength:w*h*4 options:MTLResourceStorageModeShared];
    std::string line;
    int total=0;
    double start=seconds();
    while(std::getline(data,line)){@autoreleasepool{
        if(line.empty()||line[0]=='#')continue;
        double a=seconds();
        Specimen item;Study scene;
        if(!item.parse(line)||!scene.setup(item,w,h,n)){
            std::cerr<<"Cannot build "<<line<<"\n";return 8;
        }
        auto upload=[&](const auto& array){
            return [device newBufferWithBytes:array.data() length:array.size()*sizeof(array[0]) options:MTLResourceStorageModeShared];
        };
        auto nodes=upload(scene.tree),mesh=upload(scene.triangles),paint=upload(scene.colours);
        auto command=[queue commandBuffer];
        auto enc=[command computeCommandEncoder];
        [enc setComputePipelineState:pipeline];
        [enc setBuffer:pixels offset:0 atIndex:0];
        [enc setBuffer:nodes offset:0 atIndex:1];
        [enc setBuffer:mesh offset:0 atIndex:2];
        [enc setBuffer:paint offset:0 atIndex:3];
        [enc setBytes:&scene.camera length:sizeof(Camera) atIndex:4];
        [enc dispatchThreads:MTLSizeMake(w,h,1) threadsPerThreadgroup:MTLSizeMake(16,8,1)];
        [enc endEncoding];
        double b=seconds();
        [command commit];
        [command waitUntilCompleted];
        double c=seconds();
        if(command.status!=MTLCommandBufferStatusCompleted){
            NSLog(@"GPU error %@",command.error);return 9;
        }
        uint8_t* bytes=nullptr;
        size_t length=WebPEncodeRGBA((const uint8_t*)[pixels contents],w,h,w*4,quality,&bytes);
        if(!length||!bytes)return 10;
        auto dst=folder/(item.id+".webp"),tmp=folder/(item.id+".part");
        std::ofstream output(tmp,std::ios::binary);
        output.write((const char*)bytes,length);output.close();WebPFree(bytes);
        if(!output)return 11;
        fs::rename(tmp,dst);
        double end=seconds();
        printf("%s\t%d\t%zu\t%.4f\t%.4f\t%.4f\t%zu\t%.4f\t%.4f\t%.4f\n",
            item.id.c_str(),scene.sourcePoints,scene.triangles.size(),scene.metres.x,scene.metres.y,scene.metres.z,
            length,b-a,c-b,end-c);
        fflush(stdout);
        ++total;
    }}
    fprintf(stderr,"Rendered %d in %.2fs at %d by %d, %d samples.\n",total,seconds()-start,w,h,n);
    return total?0:12;
}}
