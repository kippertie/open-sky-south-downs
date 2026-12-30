#pragma once
// Domestic doors use four low bits for the masonry tile. Seven more
// encode a household's finish and the leaf. Bit 11 distinguishes the
// new door from a plain stock opening. Nothing changes in a roof file.
inline int doorTag(uint32_t key,int unit,bool rear,bool pairs){
    uint32_t seed=key+uint32_t(unit)*39119u;
    float q=grain(seed+17181u),v=grain(seed+17182u);
    int colour=q<.209f?0:q<.376f?1:q<.494f?2:q<.639f?3:q<.733f?4:q<.832f?5:q<.937f?6:7;
    int style=rear?(pairs?7:6):v<.191f?0:v<.339f?1:v<.56f?2:v<.741f?3:v<.873f?4:5;
    if(rear){
        // The two light finishes have different glass and muntin layouts.
        // Keep pairs coordinated and give a single leaf its own paint.
        float r=grain(seed+17185u);
        colour=r<.241f?4:r<.392f?6:r<.52f?3:r<.656f?5:r<.747f?1:r<.86f?0:r<.933f?7:2;
    }
    return Door|2048|(colour<<4)|(style<<7)|(grain(seed+17183u)<.5f?1024:0);
}
inline void fitDoor(Mesh& m,int tag,Vec3 base){
    // Recover the surface lighting applied in triangle() when the stock
    // door was placed. The finish is applied in the material pass.
    auto first=m.end()-6;
    for(int k=0;k<6;++k){
        Vec3 c=first[k].c;
        first[k].c={c.x*(169.f/base.x),c.y*(169.f/base.y),c.z*(169.f/base.z)};
    }
    opening(m,tag);
}
