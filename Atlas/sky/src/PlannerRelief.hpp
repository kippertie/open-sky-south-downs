#pragma once
#import <Cocoa/Cocoa.h>
#include "Core.hpp"
namespace planning {
// North-up shaded relief, built from the same elevation and cover data. Estimate
// slopes from neighbouring cells of a 240 m overview of the flight terrain.
inline NSBitmapImageRep* terrainBitmap(const Land& land){
    constexpr int W=(gb::east-gb::west)/240,H=(gb::north-gb::south)/240;
    auto bmp=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:W pixelsHigh:H
        bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
        bytesPerRow:W*4 bitsPerPixel:32];
    if(!bmp)return nil;
    std::vector<float> z(W*H);
    // Keep reads inside one small neighbourhood of mapped terrain
    // before moving east. Full-width sweeps can thrash an external drive.
    for(int y=0;y<H;y+=200)for(int x=0;x<W;x+=200)
    for(int j=y;j<std::min(H,y+200);++j)for(int i=x;i<std::min(W,x+200);++i)
        z[j*W+i]=land.height(gb::west+(i+.5)*double(gb::east-gb::west)/W,gb::north-(j+.5)*double(gb::north-gb::south)/H);
    auto data=bmp.bitmapData;
    for(int j=0;j<H;++j)for(int i=0;i<W;++i){
        int k=j*W+i;double h=z[k];
        double de=z[k+(i<W-1)]-z[k-(i>0)],ds=z[k+W*(j<H-1)]-z[k-W*(j>0)];
        double sun=std::clamp(.93+.00525*(de+ds),.48,1.55);
        double t=std::clamp(h/245.,0.,1.),p=std::clamp((h-85.)/160.,0.,1.);
        auto byte=[](double val){return (uint8_t)std::clamp(val,0.,255.);};
        auto q=data+4*k;
        if(!RangeGrid::inside(gb::west+(i+.5)*double(gb::east-gb::west)/W,gb::north-(j+.5)*double(gb::north-gb::south)/H)){
            memset(q,0,4);continue;
        }
        double x=gb::west+(i+.5)*240.,y=gb::north-(j+.5)*240.;
        int cover=land.region&&land.region->country?land.region->country->nationalCover(x,y):-1;
        if(cover==0||cover==6||(cover<0&&h<.45)){q[0]=21;q[1]=57;q[2]=80;}
        else{
            double contour=std::max(0.,1.-std::abs(std::remainder(h,50.))/1.8);
            sun*=1.-.14*contour;
            q[0]=byte(sun*(46+51*t+73*p));q[1]=byte(sun*(88+48*t+20*p));q[2]=byte(sun*(88+4*t+16*p));
            double snow=std::clamp((h-350.)/800.,0.,1.);
            q[0]=byte(q[0]+32*sun*snow);q[1]=byte(q[1]+40*sun*snow);q[2]=byte(q[2]+84*sun*snow);
            if(cover==2){q[0]*=.82;q[1]*=.94;q[2]*=.84;}
        }
        q[3]=255;
    }
    return bmp;
}
// Only the background is baked. Airspace, tasks, turnpoints, wind
// arrows, glider position and terrain profiles are always live overlays.
inline NSBitmapImageRep* reliefBitmap(NSString* places){
    if(!places.length)return nil;
    NSString* path=[places.stringByDeletingLastPathComponent stringByAppendingPathComponent:@"PlannerRelief.png"];
    NSData *bytes=[NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:nil];
    if(!bytes||bytes.length>64000000)return nil;
    auto bmp=[[NSBitmapImageRep alloc]initWithData:bytes];
    if(bmp.pixelsWide!=(gb::east-gb::west)/240||bmp.pixelsHigh!=(gb::north-gb::south)/240||
       bmp.bitsPerSample!=8||bmp.samplesPerPixel!=4)return nil;
    return bmp;
}
inline NSImage* relief(const Land& land,NSString* places){
    auto bmp=reliefBitmap(places);
    if(!bmp)bmp=terrainBitmap(land);
    if(!bmp)return nil;
    NSImage *image=[[NSImage alloc]initWithSize:NSMakeSize(bmp.pixelsWide,bmp.pixelsHigh)];
    [image addRepresentation:bmp];return image;
}
} // namespace planning
