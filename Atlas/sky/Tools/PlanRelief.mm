// Regenerate when the GB elevation grid, ground cover or palette changes.
// The input is the full base scenery directory, with no need for a chart.
#include "PlannerRelief.hpp"
#include <chrono>
int main(int argc,char**argv){@autoreleasepool{
    if(argc!=3){fprintf(stderr,"PlanRelief RESOURCES OUTPUT-FOLDER\n");return 2;}
    std::string root=argv[1];
    auto land=std::make_unique<Land>();
    if(!land->load(root+"/Downs.bin")||!land->region||!land->region->country)return 3;
    NSString* out=[NSString stringWithUTF8String:argv[2]];
    auto render=std::chrono::steady_clock::now();
    auto full=planning::terrainBitmap(*land);
    if(!full)return 4;
    auto data=[full representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    if(![data writeToFile:[out stringByAppendingPathComponent:@"PlannerRelief.png"] atomically:YES])return 5;
    auto before=std::chrono::steady_clock::now();
    auto check=planning::reliefBitmap([out stringByAppendingPathComponent:@"Places.tsv"]);
    if(!check)return 6;
    for(int y=0;y<full.pixelsHigh;++y){
        auto a=full.bitmapData+y*full.bytesPerRow,b=check.bitmapData+y*check.bytesPerRow;
        if(std::memcmp(a,b,full.pixelsWide*4))return 7;
    }
    auto after=std::chrono::steady_clock::now();
    using Seconds=std::chrono::duration<double>;
    printf("Verified %ld x %ld planner background, %zu bytes. Generated in %.2fs, reopened and compared in %.3fs\n",
           long(check.pixelsWide),long(check.pixelsHigh),size_t(data.length),Seconds(before-render).count(),Seconds(after-before).count());
    return 0;
}}
