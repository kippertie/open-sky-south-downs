#include "Scene.hpp"
#import <ImageIO/ImageIO.h>
#import <CoreGraphics/CoreGraphics.h>
bool Image::load(std::string path){
    CFURLRef u=CFURLCreateFromFileSystemRepresentation(nullptr,(const UInt8*)path.c_str(),path.size(),false);
    auto src=CGImageSourceCreateWithURL(u,nullptr);CFRelease(u);if(!src)return false;
    auto im=CGImageSourceCreateImageAtIndex(src,0,nullptr);CFRelease(src);if(!im)return false;
    w=CGImageGetWidth(im);h=CGImageGetHeight(im);
    pixels.resize(size_t(w)*h);
    auto cs=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    CGContextRef c=CGBitmapContextCreate(pixels.data(),w,h,8,w*4,cs,kCGImageAlphaPremultipliedLast|kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs); if(!c){CGImageRelease(im);return false;}
    CGContextDrawImage(c,CGRectMake(0,0,w,h),im);CGImageRelease(im);CGContextRelease(c);return true;
}
