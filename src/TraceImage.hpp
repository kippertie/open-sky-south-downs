#pragma once
#include "TraceRaster.hpp"
#include <CoreGraphics/CoreGraphics.h>

namespace flighttrace {
inline void composite(Raster& tile,CGContextRef ctx,double x,double y){
    tile.finish();
    auto w=tile.width,h=tile.height;
    // The overlay context may retain its image beyond the next tile reset.
    auto data=CFDataCreate(nullptr,reinterpret_cast<const UInt8*>(tile.rgba.data()),w*h*4);
    auto source=CGDataProviderCreateWithCFData(data);
    auto space=CGColorSpaceCreateDeviceRGB();
    auto image=CGImageCreate(w,h,8,32,w*4,space,kCGImageAlphaPremultipliedLast,source,nullptr,true,kCGRenderingIntentDefault);
    CGContextDrawImage(ctx,CGRectMake(x,y,w,h),image);
    CGImageRelease(image);CGColorSpaceRelease(space);CGDataProviderRelease(source);CFRelease(data);
}
}
