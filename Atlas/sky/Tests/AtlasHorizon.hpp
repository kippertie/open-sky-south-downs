#pragma once
// Render from both sides of the near (200 m) and far (800 m) light-map
// handovers. Use adjacent representable camera coordinates after subtracting
// the grid origin. Converting those points to full eastings first would lose
// the millimetre-scale difference that caused a flash over the bridleway.
static bool checkHorizon(FlightMetal* view,Scene& s,XCProbe& p,estuary::Shot a,Image& image){
    if(!p.day||p.session||image.w%2||image.h%2)return false;
    image.pixels.resize(size_t(image.w)*image.h);
    bool tested=false;
    for(int axis=0;axis<2;axis++){
        float& pos=axis?a.y:a.x;
        const float centre=pos;
        const bool near=fabsf(remainderf(pos,200.f))==100.f;
        const bool far=fabsf(remainderf(pos,800.f))==400.f;
        if(!near&&!far)continue;
        tested=true;
        double maxJump=0.,maxQuarter=0.;
        std::array<double,4> previous{};
        bool have=false;
        for(int offset:{-3,-2,-1,0,1,2,3,2,1,0,-1,-2,-3,0})@autoreleasepool{
            pos=centre;
            for(int i=0;i<std::abs(offset);i++)pos=std::nextafter(pos,offset>0?INFINITY:-INFINITY);
            [view readAhead:s];
            p.step(s,a);
            [view capture:s size:CGSizeMake(image.w,image.h)];
            if(s.district.faults)return false;
            [xcResult getBytes:image.pixels.data() bytesPerRow:image.w*4
                  fromRegion:MTLRegionMake2D(0,0,image.w,image.h) mipmapLevel:0];
            std::array<double,4> current{};
            for(int y=0;y<image.h;y++)for(int x=0;x<image.w;x++){
                uint32_t c=image.pixels[size_t(y)*image.w+x];
                int q=(y>=image.h/2)*2+(x>=image.w/2);
                current[q]+=(c&255)+2*((c>>8)&255)+((c>>16)&255);
            }
            double delta=0.;
            for(int q=0;q<4;q++){
                current[q]/=image.pixels.size();
                if(current[q]<3.||current[q]>252.)return false;
                if(!have)continue;
                double d=current[q]-previous[q];
                delta+=d*.25;
                maxQuarter=std::max(maxQuarter,std::abs(d));
            }
            maxJump=std::max(maxJump,std::abs(delta));
            previous=current;
            have=true;
        }
        fprintf(stderr,"%s %s light %c %.3f, peak change %.4f whole frame, %.4f quadrant\n",
                p.name.c_str(),near?"near":"far",axis?'y':'x',centre,maxJump,maxQuarter);
        if(maxJump>1.5||maxQuarter>4.)return false;
    }
    return tested;
}
