// Included by ridge::Roof::draw on the close pass only.
// Use frontage coordinates for both end-on garages and rows of lockups.
#include "AtlasWings.hpp"
if(h.use==5&&h.fit){
    Vec3 trim=grain(key+181)<.48f?Vec3{169,164,149}:Vec3{77,72,62};
    if(!rise){
        // Fascia and shallow flashing keep a felt roof from reading as
        // the solid top of an untextured block on the near approach.
        for(int i=0;i<4;i++){
            bool end=i%2;
            float a=(end?y:x)+.059f,b=(end?x:y)+.059f;
            float side=i<2?1.f:-1.f;
            auto edge=[&](float u,float d,float z){
                return end?pt(side*d,side*u,z):pt(side*u,-side*d,z);
            };
            quad(m,edge(-a,b,eave-.145f),edge(a,b,eave-.145f),edge(a,b,eave+.07f),edge(-a,b,eave+.07f),trim);
            quad(m,edge(-a,b,eave+.07f),edge(a,b,eave+.07f),edge(a-.145f,b-.145f,eave+.07f),
                   edge(-a+.145f,b-.145f,eave+.07f),scaled(trim,.9f));
        }
    }
    bool link=h.garageLink();
    if(((h.fit&4)&&!link)||height<1.84f)return;
    bool garage=h.fabric==12||(h.fabric<2&&h.l>4.75f&&h.w>=2.8f&&h.w<=8.05f);
    bool end=!link&&garage&&h.l>4.3f&&h.l<11.5f&&h.w<5.06f;
    float halfSpan=end?y:x;
    int bays=link?(h.l>=5.13f?2:1):garage?std::clamp(int(2.f*halfSpan/2.97f+.19f),1,8):1;
    float wide=halfSpan/bays;
    auto entry=[&](float u,float d,float hgt){return end?pt(-x-d,-u,hgt):pt(u,-y-d,hgt);};
    for(int b=0;b<bays;++b){
        float centre=-halfSpan+wide*(2*b+1);
        float span=std::min(wide*.83f,garage?(link&&bays==1&&h.l>4.46f?2.15f:1.36f):.52f);
        auto feet=entry(centre,0,0);
        float l=sample(XY{feet.x,feet.y})-.185f;
        float top=std::min(eave-.185f,l+(garage?2.35f:2.13f));
        if(top-l<1.54f)continue;
        float i=centre-span,j=centre+span;
        float state=grain(key+578+b*91);
        Vec3 colour=garage?(state<.23f?Vec3{79,100,111}:state<.42f?Vec3{91,102,87}:
                state<.53f?Vec3{127,83,75}:Vec3{183,185,174}):scaled(wall,.67f);
        quad(m,entry(i,.051f,l),entry(j,.051f,l),entry(j,.051f,top),entry(i,.051f,top),colour,.82f);
        opening(m,garage?Shutter:Door);
        quad(m,entry(i-.075f,.074f,top),entry(j+.075f,.074f,top),entry(j+.075f,.074f,top+.12f),
               entry(i-.075f,.074f,top+.12f),trim);
        if(garage)for(float u:{i-.064f,j}){
            quad(m,entry(u,.074f,l),entry(u+.064f,.074f,l),entry(u+.064f,.074f,top),entry(u,.074f,top),trim);
        }
    }
    if(link){
        // A short utility window and an occasional service door on the
        // garden side. The remaining sides abut the higher houses.
        const float depth=y+.062f;
        float dz=sample(xy(0,y));
        float high=std::min(eave-.24f,dz+1.97f);
        float low=std::max(dz+.80f,high-.88f);
        if(high-low>.47f){
            float at=x>1.81f?.62f:0.f;
            float span=std::min(.40f+.38f*grain(key+9271),x*.43f);
            quad(m,pt(at+span,depth,low),pt(at-span,depth,low),
                 pt(at-span,depth,high),pt(at+span,depth,high),{108,118,120});
            opening(m,Casement);
            if(at>0&&grain(key+922)<.65f){
                float a=-.86f;
                quad(m,pt(a+.435f,depth,dz-.23f),pt(a-.435f,depth,dz-.23f),
                     pt(a-.435f,depth,high),pt(a+.435f,depth,high),{96,104,96});
                opening(m,Door);
            }
        }
        return;
    }
    if(h.w>3.3f&&grain(key+357)<.71f){
        float a=.1f*y,b=std::min(y-.37f,a+1.12f);
        float i=x+.067f;
        quad(m,pt(i,a,eave-1.49f),pt(i,b,eave-1.49f),pt(i,b,eave-.53f),pt(i,a,eave-.53f),{101,113,114});
        opening(m,Casement);
    }
    return;
}
