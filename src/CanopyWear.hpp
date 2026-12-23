#pragma once
// Generate once in material space. The direction of a scratch is unsigned,
// so a doubled-angle vector survives filtering even when a wipe reverses.
namespace acrylic {
template<class T>
id<MTLTexture> upload(id<MTLDevice> d,id<MTLCommandQueue> queue,MTLPixelFormat fmt,
                      int w,int h,const std::vector<T>& pixels){
    auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:fmt width:w height:h mipmapped:YES];
    desc.storageMode=MTLStorageModeShared;desc.usage=MTLTextureUsageShaderRead;
    auto tex=[d newTextureWithDescriptor:desc];
    if(!tex)return nil;
    [tex replaceRegion:MTLRegionMake2D(0,0,w,h) mipmapLevel:0 withBytes:pixels.data() bytesPerRow:w*sizeof(T)];
    auto cmd=[queue commandBuffer];auto b=[cmd blitCommandEncoder];
    [b generateMipmapsForTexture:tex];[b endEncoding];[cmd commit];
    return tex;
}
inline id<MTLTexture> scratches(id<MTLDevice> d,id<MTLCommandQueue> queue){
    constexpr int w=2048,h=3072;
    struct Ink {uint8_t x,y;};
    std::vector<Ink> pixels(w*h,Ink{128,128});
    uint32_t state=6817931;
    auto roll=[&](){state=state*1664525u+1013904223u;return float(state>>8)*(1.f/16777216.f);};
    auto plot=[&](int x,int y,float e,float dx,float dy){
        if(unsigned(x)>=w||unsigned(y)>=h)return;
        Ink& p=pixels[y*w+x];
        p.x=uint8_t(std::clamp(int(p.x+e*dx+.5f),1,255));
        p.y=uint8_t(std::clamp(int(p.y+e*dy+.5f),1,255));
    };
    // Straight cloth drags interspersed with incomplete, offset arcs.
    // Only some grains leave a second hairline on the same stroke.
    for(int j=0;j<14200;j++){
        float x0=roll()*w,y0=roll()*h,angle=roll()*6.283185f;
        float bend=j%5<2?0.f:(roll()<.5f?-1.f:1.f)/(27.f+roll()*153.f);
        float extent=roll(),strength=roll();
        int count=roll()<.17f?2+int(roll()*3):1;
        for(int k=0;k<count;k++){
            float a=angle+(k?(roll()-.5f)*.075f:0.f),c=cosf(a),s=sinf(a);
            float across=k?(roll()-.5f)*27.f:0.f,along=k?(roll()-.5f)*41.f:0.f;
            float x=x0+c*along-s*across,y=y0+s*along+c*across;
            float b=bend*(.86f+.28f*roll()),cb=cosf(b),sb=sinf(b);
            int steps=int(9.f+extent*extent*(34.f+roll()*38.f));
            float peak=(17.f+94.f*strength*strength*strength)*(k?.62f:1.f);
            int skip=int(roll()*steps*2),pause=2+int(roll()*8);
            for(int i=0;i<steps;i++){
                float end=std::min({1.f,i*.13f,(steps-i)*.11f});
                float ink=peak*end*(.69f+.31f*roll())*(i>=skip&&i<skip+pause?.06f:1.f);
                int ix=int(floorf(x)),iy=int(floorf(y));
                float u=x-ix,v=y-iy;
                for(int l=0;l<2;l++)for(int m=0;m<2;m++)
                    plot(ix+l,iy+m,ink*(l?u:1-u)*(m?v:1-v),c*c-s*s,2*c*s);
                x+=c;y+=s;
                float next=c*cb-s*sb;s=s*cb+c*sb;c=next;
            }
        }
    }
    return upload(d,queue,MTLPixelFormatRG8Unorm,w,h,pixels);
}
inline id<MTLTexture> contacts(id<MTLDevice> d,id<MTLCommandQueue> queue){
    // Local millimetres relative to each fitting. Rows hold the two
    // latch areas, then the sliding window and the glass over the seat.
    constexpr int n=512;
    std::vector<uint8_t> pixels(4*n*n);
    auto touch=[&](int cell,float x,float y,float rx,float ry,float tilt,float gain,float drag){
        float pitch=(cell<2?300.f:cell==2?200.f:220.f)/n;
        float c=cosf(tilt),s=sinf(tilt);
        for(int j=0;j<n;j++)for(int i=0;i<n;i++){
            float X=(i+.5f-n*.5f)*pitch-x,Y=(j+.5f-n*.5f)*pitch-y;
            float u=(X*c+Y*s)/rx,v=(Y*c-X*s)/ry;
            float r=u*u+v*v;
            if(r>=1.f)continue;
            float edge=std::min(1.f,2.4f*(1.f-r));
            float broken=.62f+.21f*sinf(7.f*u+4.f*v+x)+.17f*sinf(19.f*v-8.f*u+y);
            float loop=hypotf(u+.18f*sinf(3.f*v),.68f*v+.23f);
            float phase=6.283185f*rx*(loop*(1.f-drag)+drag*u)/1.16f+.36f*sinf(v*14.f);
            float ridge=.65f+(.34f-.22f*drag)*sinf(phase);
            auto& p=pixels[((cell/2)*n+j)*2*n+(cell%2)*n+i];
            p=uint8_t(std::min(255.f,p+255.f*gain*edge*broken*ridge));
        }
    };
    touch(0,54,17,9,14,-.43f,.92f,.03f); touch(0,72,24,8,11,-.64f,.73f,.07f);
    touch(0,59,19,13,30,-.92f,.33f,.96f); touch(0,-84,-4,10,16,.28f,.69f,.28f);
    touch(1,68,13,10,17,.36f,.87f,.11f); touch(1,51,10,7,12,.21f,.66f,.05f);
    touch(1,-95,3,11,24,.54f,.41f,.94f); touch(1,-88,-6,8,10,.45f,.59f,.06f);
    touch(2,-48,13,9,12,.55f,1.f,.05f); touch(2,-44,-12,10,15,.64f,.94f,.22f);
    touch(2,-34,8,10,29,1.36f,.42f,.97f); touch(2,24,-15,8,12,-.18f,.79f,.03f);
    touch(2,30,15,9,13,-.45f,.75f,.18f);
    touch(3,24,5,11,21,-.65f,.46f,.86f); touch(3,12,10,8,12,-.81f,.47f,.08f);
    touch(3,-8,1,9,14,-.53f,.53f,.1f); touch(3,-29,-10,10,18,-.56f,.28f,.87f);
    return upload(d,queue,MTLPixelFormatR8Unorm,2*n,2*n,pixels);
}
}
