#pragma once
#include "CockpitAtlas.hpp"

// Sample coordinates in the unused strip between compass and gear
// placard. A static patch follows the skin through all poses. The outline
// of the wrist and the backs of the fingers come from the mesh.
namespace cockpit::pilot {
inline void pigment(unsigned char *bytes){
    uint32_t seed=0x53078391u;
    auto noise=[&](){seed=seed*1664525u+1013904223u;return (seed>>8)*(1./16777216);};
    auto bell=[](double a){return exp(-a*a);};
    for(int row=-1;row<=int(skinMap.h);++row)for(int col=-1;col<=int(skinMap.w);++col){
        auto px=bytes+((atlasHeight-1-int(skinMap.y)-row)*atlasWidth+int(skinMap.x)+col)*4;
        double y=(row+.5)/skinMap.h,x=(col+.5)/skinMap.w;
        double scatter=(noise()+noise()+noise()-1.5)*8.7;
        double hue=sin(col*.31+row*.52)+.7*sin(x*127.-y*23.)+.53*cos(95*x-10*y);
        double spots=std::max(0.,(noise()-.964)*530.);
        double gain=233.+scatter+1.36*hue-spots;
        // Sparse irregular venules broken up by paler stretches of skin.
        double n=y-.47-.14*sin(x*9.)-.015*sin(x*63.)-.009*sin(156*x);
        double main=bell(n*31.)*(.58+.25*cos(x*24.)+.13*hue);
        double side=bell((n-.38+.78*x+.033*sin(x*29.))*46.)*bell((x-.32)*6.);
        // A branch diverges across the back of the hand, fading out
        // before the fingers. Keep the seam underneath the arm subdued.
        double knuckles=bell((col-10.)/7.);
        double radial=bell((y-.59+.077*sin(.24*col)+.00181*col)*43.)*bell((col-25.)/20.);
        double vein=((main+side)*bell((col-66.)/42.)+.57*radial)*bell((y-.5)*2.25);
        double tendons=sin(31.*(y+.015*sin(col*.4))+.13*col)*knuckles;
        double flex=col-16.+5.*(y-.5)*(y-.5)+.44*cos(y*12.);
        double creases=(bell((flex+.5)*1.63)+.57*bell((flex-1.56)*2.12))*
                      (1.-bell((y-.5)*6.));
        gain+=5.*tendons-21.*creases;
        auto pack=[](double t){return (unsigned char)std::clamp(t,0.,255.);};
        // The last 76 columns unwrap a fingertip from the palm side.
        // Embed the translucent nail, fold and short free edge in the
        // skin surface. No separate plate, rim triangles or depth gap.
        if(col>=130){
            double d=(204.-col)/44.,v=std::abs(y-.5);
            double a=(d-.358)/.278,b=v/.139;
            double rim=a*a*a*a+b*b*b*b+.29*(a*a+b*b);
            double bed=std::clamp((1.19-rim)*3.,0.,1.);
            double pale=bell((d-.133)*26.)+.44*bell((d-.541-1.75*v*v)*24.);
            double crease=bell((rim-1.31)*2.6);
            // Distinct creases at the interphalangeal joint and soft
            // lateral compression along the length of each finger.
            double top=d+.91*v*v+.009*sin(y*19.);
            double ridge=bell((top-.714)*98.)+.67*bell((top-.871)*79.);
            double crush=bell((d-1.41+.35*v)*15.)+.63*bell((d-2.88+.74*v)*12.);
            gain-=16.*ridge*bell(v*5.)+47.*crush*(.22+.78*bell((v-.43)*5.));
            double folds=bell((d-.792+1.16*v*v)*78.)+.54*bell((d-.845+.95*v*v)*88.);
            gain-=22.*crease+27.*folds*bell(v*5.4);
            double shine=bell((y-.45)*22.)*bed;
            gain+=bed*(.89*hue-.42*scatter);
            px[0]=pack(gain+bed*(4.+12.*pale)+6.*shine);
            px[1]=pack(gain+bed*(-5.+24.*pale)+12.*shine);
            px[2]=pack(gain+bed*(14.+25.*pale)+16.*shine);
            px[3]=255;continue;
        }
        px[0]=pack(gain-21.*vein+.8*hue+4.*knuckles);
        px[1]=pack(gain-6.*vein-.8*hue-6.*knuckles);
        px[2]=pack(gain+3.*vein-.7*hue-5.*knuckles);px[3]=255;
    }
}
} // namespace cockpit::pilot
