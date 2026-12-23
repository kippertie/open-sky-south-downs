#pragma once
// Far landscape and the distance offshore in the previously unused
// fourth byte of the regional texture. No new binding or extra texture
// allocation. The RGB channels of every in-bounds pixel stay unchanged.
// The fourth byte is not opacity and is inserted *after* image decoding.
namespace skyline {
constexpr int across=4608,deep=3072,channel=1152,band=3136,top=56,left=32;
// 144 x 96 km. x is always east and y north. The rotated image has
// 32-texel padding around each plane for independent mip filtering.
inline constexpr float pitch=31.25f;
inline float margin(float x,float y){
    return std::max({-42000.f-x,x-66000.f,-16000.f-y,y-44400.f,
                     std::min(x+13200.f,y-24000.f)});
}
// The remaining 2040 x 720 colour pixels (separate from the horizon
// in A) hold the spring fields on either side of the centre of Lasham.
// Transpose two strips with 20-pixel gutters from the same source;
// mips across the centre must see the other half, not the far border.
inline bool fields(Image& region,const std::string& root){
    Image image;
    if(!image.load(root+"/LashamSpring.jpg")||image.w!=1360||image.h!=980)return false;
    static_assert(3*2920+2*1020==10800);
    for(int k=0;k<2;k++)for(int j=-20;j<700;++j){
        auto col=std::clamp(k*680+j,0,1359);
        auto dst=region.pixels.data()+(4020+j)*10800+8780+k*1020;
        for(int i=-20;i<1000;i++)
            dst[i]=image.pixels[std::clamp(i,0,979)*1360+col];
    }
    return true;
}
inline bool install(Image& region,const std::string& root){
    if(region.w!=10800||region.h!=4720)return false;
    static_assert(3*band+channel+2*left<=10800&&across+2*top==4720);
    if(!fields(region,root))return false;
    auto pack=[&](const Image& view,int count,int offset){
        // Transpose in small blocks so column writes are contiguous.
        constexpr int n=32;
        alignas(64) uint32_t scratch[n][n];
        for(int r=-top;r<across+top;r+=n){
            int rows=std::min(n,across+top-r);
            for(int c=-left;c<view.h+left;c+=n){
                for(int j=0;j<n;j++){
                    auto p=view.pixels.data()+std::clamp(c+j,0,view.h-1)*across;
                    for(int i=0;i<rows;i++)scratch[i][j]=p[std::clamp(r+i,0,across-1)];
                }
                for(int i=0;i<rows;i++){
                    auto dest=region.pixels.data()+(top+r+i)*region.w+left+c+offset;
                    for(int k=0;k<count;k++){
                        for(int j=0;j<n;j++)
                            dest[j]=(dest[j]&0x00ffffffu)|((scratch[i][j]>>(8*k))<<24);
                        if(k+1<count)dest+=band;
                    }
                }
            }
        }
    };
    {
        Image far;
        if(!far.load(root+"/Skyline.jpg")||far.w!=across||far.h!=deep)return false;
        pack(far,3,0);
    }
    Image salt;
    if(!salt.load(root+"/Channel.png")||salt.w!=across||salt.h!=channel)return false;
    pack(salt,1,3*band);
    return true;
}
}
