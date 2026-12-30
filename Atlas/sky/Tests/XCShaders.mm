#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import "Shader.h"
int main(int argc,char** argv){@autoreleasepool{
    auto device=MTLCreateSystemDefaultDevice();if(!device){fprintf(stderr,"No Metal device\n");return 2;}
    NSError* error=nil;
    auto shader=downsShader([NSString stringWithUTF8String:argv[1]],&error);
    if(!shader){NSLog(@"%@",error);return 3;}
    auto lib=[device newLibraryWithSource:shader options:nil error:&error];
    if(!lib){NSLog(@"%@",error);return 4;}
    NSLog(@"%@ compiled %lu render functions",device.name,lib.functionNames.count);
    return 0;
}}
