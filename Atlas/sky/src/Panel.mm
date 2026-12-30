#import "Panel.h"
#include "CockpitAtlas.hpp"
#include "PilotTexture.hpp"
#include "Airframe.hpp"
#include "Session.hpp"
#include "FCUScreen.hpp"
#include "NavSensors.hpp"
#include "XCAirspace.hpp"
#include "TraceImage.hpp"
#include <optional>
#include "FrameMetrics.hpp"

namespace {
using namespace cockpit;
using Path=NSBezierPath;
using Pt=NSPoint;
NSColor *tint(unsigned rgb, double a=1) {
    return [NSColor colorWithSRGBRed:((rgb>>16)&255)/255. green:((rgb>>8)&255)/255. blue:(rgb&255)/255. alpha:a];
}
void stroke(Path *p,unsigned c,double w,double a=1){ [tint(c,a) setStroke]; p.lineWidth=w; [p stroke]; }
void fill(Path *p,unsigned c,double a=1){ [tint(c,a) setFill]; [p fill]; }
void grad(Path *p,unsigned a,unsigned b,double angle=-84) {
    [[[NSGradient alloc] initWithStartingColor:tint(a) endingColor:tint(b)] drawInBezierPath:p angle:angle];
}
Path *circle(double x,double y,double r){
    return [Path bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)];
}
Path *rect(double x,double y,double w,double h,double r=0){
    return [Path bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r];
}
Pt point(double x,double y,double r,double deg){
    double a=deg*M_PI/180;
    return {x+r*sin(a),y+r*cos(a)};
}
Path *line(Pt a,Pt b){
    auto p=[Path bezierPath];[p moveToPoint:a];[p lineToPoint:b];return p;
}
void text(double x,double y,NSString *s,double size,unsigned color,bool numeric=false){
    // A bounded direct-mapped cache keeps recurring N1 labels and scale
    // marks cheap. Keep mutable label state local to each drawing thread.
    struct Label {
        NSString* title;
        NSDictionary* attrs;
        double size;
        unsigned colour;
        bool numeric;
        NSSize dim;
    };
    static thread_local Label labels[256];
    auto& l=labels[(s.hash^(color*31u)^unsigned(size*113)^unsigned(numeric))&255];
    if(l.size!=size||l.colour!=color||l.numeric!=numeric||![l.title isEqualToString:s]){
        NSFont *f=numeric?[NSFont monospacedDigitSystemFontOfSize:size weight:NSFontWeightSemibold]:
                         [NSFont systemFontOfSize:size weight:NSFontWeightSemibold];
        l.attrs=@{NSFontAttributeName:f,NSForegroundColorAttributeName:tint(color)};
        l.title=[s copy];l.size=size;l.colour=color;l.numeric=numeric;
        l.dim=[s sizeWithAttributes:l.attrs];
    }
    [s drawAtPoint:NSMakePoint(x-l.dim.width*.5,y-l.dim.height*.5) withAttributes:l.attrs];
}
constexpr unsigned ivory=0xf0efe6,ice=0xbadedd;
void arc(int id,double start,double end,double r,unsigned color,double width){
    auto p=[Path bezierPath];double x=dialX(id),y=dialY(id);
    [p moveToPoint:point(x,y,r,scaleDegrees(id,start))];
    for(double i=start+.25;i<=end;i+=.25)[p lineToPoint:point(x,y,r,scaleDegrees(id,i))];
    stroke(p,color,width);
}
void dial(int id){
    double x=dialX(id),y=dialY(id),r=dialRadius(id);
    grad(circle(x,y,r+4),0x070a0e,0x33383d);
    grad(circle(x,y,r-3),id==1?0x0b1220:0x13191e,id==1?0x141827:0x292e33);
    if(id==0){
        // Clockwise Winter-style scale. Colour bands remain tied to the
        // simulator envelope until the physical model is reconciled.
        constexpr double end=Structure::manoeuvre*3600./1852;
        arc(0,102./1.852,end,116,ivory,3);
        arc(0,108./1.852,end,111,0x65db97,5);
        arc(0,end,Structure::clean*3600./1852,111,0xffdb55,6);
        stroke(line(point(x,y,91,scaleDegrees(0,50)),point(x,y,117,scaleDegrees(0,50))),0xf7b43a,5);
        stroke(line(point(x,y,91,scaleDegrees(0,Structure::clean*3600./1852)),point(x,y,116,scaleDegrees(0,Structure::clean*3600./1852))),0xf1332a,8);
    }
    if(id==1){
        arc(1,-10,10,86,0x3c486e,58);
        arc(1,-10,10,54,0x263754,2);
        fill(rect(x+66,y-57,36,115),0x0e1118);
        text(x+34,y+62,@"TE kt",14,0xbbcae5);
        text(x+35,y-6,@"IAS kt",12,0x9baacd);
        stroke(line({x-28,y+6},{x+58,y+6}),0x768790,1);
        stroke(line({x-28,y-48},{x+58,y-48}),0x768790,1);
    }
    if(id!=3){
        int count=id==0?80:id==1?40:49;
        for(int i=0;i<=count;++i){
            double v=id==0?i*2.:id==1?i*.5-10:i*20.;
            bool major=i%(id==1?4:5)==0;
            if(id==0){
                if(i<15&&i%5)continue;
                if(i>50&&!major&&i%2)continue;
            }
            double a=scaleDegrees(id,v);
            unsigned c=id==1?0xf3f5ff:ivory;
            stroke(line(point(x,y,r-(major?33:22),a),point(x,y,r-15,a)),c,major?3.8:1.8);
            if(!major||(id==0&&(i%10||v<20||v>140)))continue;
            Pt t=point(x,y,id==1?76:id==2?73:69,a);
            text(t.x,t.y,[NSString stringWithFormat:@"%d",id==2?i/5:id==1?int(std::abs(v)):int(v)],id==2?23:id==1?16.5:21,c);
        }
    }
    if(id==0){
        text(x,y+34,@"Winter",14,ivory);
        text(x,y-28,@"knots",14,ivory);
    }
    if(id==2){
        text(x,y+29,@"ALT",16,ivory);
        text(x,y-32,@"FEET",14,ivory);
        fill(rect(x-46,y-10,36,20),0x0b1014);
        text(x-28,y,@"1013",12.5,ivory);
        text(x-28,y-16,@"hPa",10.5,ivory);
    }
    if(id==3){
        grad(rect(x-74,y-59,148,118,8),0x11161c,0x44474b);
        grad(rect(x-68,y-54,136,108,5),0x01020b,0x0a121c);
        text(x-27,y+72,@"ALARM",11,ivory);
        text(x+42,y+71,@"ON",11,ivory);
        text(x,y-74,@"FES   CONTROL",10,0xd1d1cb);
    }
    // A slight broad reflection across the instrument glass. The viewing
    // angle changes the visible glass thanks to the raised crimp geometry.
    [NSGraphicsContext saveGraphicsState];[circle(x,y,r-2) addClip];
    fill([Path bezierPathWithOvalInRect:NSMakeRect(x-210,y+8,405,247)],0xadc4e0,.06);
    stroke(circle(x+(id-1)*57,y+182,179),0xf1f9fd,8,.032);
    stroke(circle(x+3,y-4,r+2),0x03070b,8,.4);
    stroke(circle(x-15,y-5,r+6),0xe1f1f6,2,.1);
    // Edge scatter under curved glass. Individual dust flecks collect
    // at the crimp instead of covering the dial numerals.
    for(int i=0;i<88;i++){
        double a=2.39996*i+.68*id,dist=r-6-(i*17%13)*.57;
        fill(circle(x+cos(a)*dist,y+sin(a)*dist,.38+.12*(i%5)),0xe2d9c6,.18);
    }
    stroke(circle(x-36+id*13,y+188,161),0xceeeff,3,.055);
    stroke(circle(x-46+id*13,y+186,188),0xceeeff,17,.027);
    [NSGraphicsContext restoreGraphicsState];
}
void radio(cockpit::Rect r,bool xp){
    double x=r.x+122,y=r.y;
    fill(rect(r.x-1,r.y-1,r.w+2,r.h+2),0x272a30);
    text(x,y+114,@"trig",14,0x757d84);
    grad(rect(x-69,y+44,138,60,6),0x03080a,0x4f585a);
    grad(rect(x-65,y+48,130,52,2),0x465554,0x779092);
    if(xp)text(x,y+73,@" 7000",32,0x172329,true);
    else {
        text(x,y+85,@"130.400",21,0x172329,true);
        text(x,y+62,@"129.900",16,0x233332,true);
    }
    for(double s:{-1.,1.}){
        double u=x+s*98;
        fill(circle(u,y+81,18),0x0c1215);
        grad(circle(u,y+81,15.5),ivory,0xaebbc2);
        text(u,y+81,xp?(s<0?@"IDT":@"VFR"):(s<0?@"MON":@"MEM"),10.7,0x2c373c);
    }
    text(x,y+41,xp?@"XPDR":@"COM",11,ivory);
    grad(rect(x-26,y+4,52,28,11),ivory,0xaebbc2);
    text(x,y+18,xp?@"ENT":@"↕",14,0x273239);
}
// The case, display layout and compass illumination are static. Bake
// them once along with the dials. Only the middle window scrolls.
constexpr double pageBottom=96,pageTop=396;
void instrumentFrames(){
    fill(rect(nav.x-1,nav.y-1,nav.w+2,nav.h+2),0x152630);
    fill(rect(nav.x,nav.y+pageTop,nav.w,nav.h-pageTop),0x101e28);
    text(nav.x+143,nav.y+nav.h-17,@"JM",18,ice);
    text(nav.x+143,nav.y+nav.h-40,@"NORTH UP",13,ice);
    fill(rect(nav.x,nav.y,nav.w,pageBottom),0x0d1922);
    double slipX=nav.x+264;
    fill(rect(slipX-31,nav.y+70,62,14,7),0x53727a);
    stroke(line({nav.x,nav.y+61},{nav.x+nav.w,nav.y+61}),0x587179,1.2);
    for(int i=0;i<3;i++)text(nav.x+51+102*i,nav.y+48,(@[@"IAS kt",@"AGL ft",@"ALT ft"])[i],16,ice);
    grad(rect(560,438,210,108),0x102435,0x14191e);
}
void legends(){
    instrumentFrames();
    radio(vhf,false);radio(xpdr,true);
    fill(rect(770,130,188,60,2),0x5b5e62);
    stroke(rect(775,135,178,50,4),0xa6adb1,2);
    text(864,160,@"G-LAKB",40,ivory);
    auto printed=[](cockpit::Rect a,NSString *s,NSString *b=nil){
        double x=a.x+a.w*.5,y=a.y+a.h*.5;
        fill(rect(a.x-1,a.y-1,a.w+2,a.h+2,5),0xdedee0);
        stroke(rect(a.x+4,a.y+4,a.w-8,a.h-8,4),0x949ca7,1.4);
        text(x,y+(b?.18*a.h:0),s,b?a.h*.335:a.h*.61,0x1b2632);
        if(b)text(x,y-a.h*.18,b,a.h*.337,0x1b2632);
    };
    printed(fireSign,@"Fire warn. LED");printed(testSign,@"Fire warn.",@"check butt.");
    printed(mainSign,@"Main",@"switch");printed(powerSign,@"Power",@"switch");printed(onSign,@"On");
    for(int i=2;i<4;i++){
        cockpit::Rect a=i==2?trimTag:gearTag;
        fill(rect(a.x-1,a.y-1,a.w+2,a.h+2),0x191d22);
        fill(rect(a.x+6,a.y+5,6,a.h-10),i==0?0x4994d2:i==2?0x7ac593:ivory);
        text(a.x+a.w*.53,a.y+a.h*.5,(@[@"AIRBRAKE",@"FLAPS",@"TRIM",@"GEAR"])[i],26,0xdedfd8);
    }
    // Port cloth logo and the pair of small profile placards. Reuse
    // the old text strip so the 1024px atlas and live regions are stable.
    fill(rect(1,387,218,42),0x263f60);
    NSDictionary* textile=@{NSFontAttributeName:[NSFont fontWithName:@"Georgia-Italic" size:29]?:[NSFont systemFontOfSize:28],NSForegroundColorAttributeName:tint(0x8da9c7)};
    [@"LAK17  fes" drawAtPoint:Pt{34,389} withAttributes:textile];
    for(int i=0;i<24;i++)stroke(line({6.+i*8.7,388},{8.+i*8.7,426}),0x1d3853,.73,.42);
    fill(rect(223,387,146,42),0x534736);
    stroke(rect(227,390,138,35,5),ivory,2);
    Path *foil=[Path bezierPath];[foil moveToPoint:Pt{346,403}];
    [foil curveToPoint:Pt{246,406} controlPoint1:Pt{269,442} controlPoint2:Pt{229,407}];
    [foil curveToPoint:Pt{346,403} controlPoint1:Pt{262,396} controlPoint2:Pt{307,408}];
    stroke(foil,ivory,2.5);
    for(int k=0;k<2;k++){
        double y=k*64;
        if(!k){
            fill(rect(770,y,188,64),0x20262a);
            for(int i=0;i<5;i++){
                double x=787+38.5*i;
                stroke(line({x,y+6},{x,y+(i==2?25:19)}),ivory,2);
                text(x,y+40,(@[@"+",@"",@"0",@"",@"−"])[i],20,0xaadbb7);
            }
            continue;
        }
        // Brushed plate and engraved legends in the measured gate frame.
        for(int j=0;j<64;j++){
            int c=std::clamp(int(142+17*sin(j*.068)+7*sin(19*j)+5*sin(7*j)),0,250);
            fill(rect(770,y+j,188,1.1),c*0x010101+0x000307);
        }
        for(int i=0;i<6;i++){
            const double centres[]={-.077,-.060,-.0365,-.017,.005,.0247};
            double x=864+(centres[i]+.023)*184/.127;
            NSString* mark=(@[@"L",@"+3",@"+2",@"+1",@"0",@"−1"])[i];
            text(x+.8,90.6,mark,17,0xdde1e2);text(x,92,mark,17,0x3d4346);
        }
    }
    fill(rect(777,438,242,47),0x172025);
    text(898,461,@"DN       ———       UP",22,ivory);
    fill(rect(777,488,242,48),0x292c31);
    fill(rect(699,840,151,46),0x31373a);
    for(int i=0;i<4;i++){
        fill(rect(780+i*60,496,54,29,4),0xdfe2e3);
        text(807+i*60,511,(@[@"FCU",@"Comp.",@"Transp.",@"Radio"])[i],13,0x24272c);
        text(719.5+i*37,863,(@[@"2",@"3",@"3",@"5"])[i],28,ivory);
    }
    fill(rect(777,539,242,51),0x1b2327);
    text(897,564,@"LAK-17B   ·   FES   18 m",20,ivory);
    fill(rect(777,593,242,44),0x9e2017);
    text(897,615,@"CANOPY RELEASE",20,ivory);
    fill(rect(556,899,222,119),0xedece7);
    fill(rect(562,906,210,104,8),0x20252a);
    fill(rect(682,916,81,84,4),0xb32119);
    for(double u:{589.,709.}){
        stroke(line({u-11,937},{u+35,937}),ivory,5);
        auto p=[Path bezierPath];[p moveToPoint:Pt{u-9,939}];
        [p curveToPoint:Pt{u+34,939} controlPoint1:Pt{u+1,961} controlPoint2:Pt{u+23,957}];
        stroke(p,ivory,5);
        auto q=[Path bezierPath];[q moveToPoint:Pt{u-13,968}];[q lineToPoint:Pt{u+27,968}];
        [q lineToPoint:Pt{u+19,977}];[q moveToPoint:Pt{u+27,968}];[q lineToPoint:Pt{u+19,960}];
        stroke(q,ivory,5);
    }
    fill(rect(780,899,242,68),0x11191b);
    text(800,926,@"−",28,ivory);text(1000,926,@"+",28,ivory);
    text(901,916,@"TRIM",21,0x9be2b0);
    for(int i=-4;i<=4;i++)stroke(line({901.+23*i,952},{901.+23*i,i%2?944.:936.}),i==0?0x9aefaf:ivory,i?3:6);
    fill(rect(780,969,242,53),0x12191f);
    // Reproduce the small pressure-printed symbols on the grip and release.
    fill(rect(321,651,154,198),0x33363c);
    text(398,834,@"Fn",18,ivory);text(375,669,@"PTT",15,ivory);text(418,669,@"X",15,ivory);
    text(361,815,@"◖))",13,ivory);text(434,815,@"//",14,ivory);
    fill(rect(707,649,126,126),0xf3ce0e);
    // Loop and cord pictogram from IMG_4768. Black perimeter ring is
    // on the sloping cap itself, outside this atlas cutout.
    [NSGraphicsContext saveGraphicsState];
    auto shrink=[NSAffineTransform transform];
    [shrink translateXBy:770 yBy:712];[shrink scaleBy:.74];
    [shrink translateXBy:-770 yBy:-712];[shrink concat];
    auto q=[Path bezierPath];[q moveToPoint:Pt{711,709}];
    for(Pt v: {Pt{723,721},Pt{725,705},Pt{736,719},Pt{739,705},Pt{751,715}})
        [q lineToPoint:v];
    stroke(q,0x181912,4);
    stroke(circle(757,712,7),0x181912,4);
    q=[Path bezierPath];[q moveToPoint:Pt{765,712}];
    [q lineToPoint:Pt{821,693}];[q lineToPoint:Pt{821,730}];[q closePath];
    stroke(q,0x181912,4);stroke(line({766,712},{820,710}),0x181912,3);
    [NSGraphicsContext restoreGraphicsState];
    fill(rect(549,649,142,142),0xaeb6bf);
    stroke(circle(620,720,65),0x161b21,5);
    stroke(circle(620,720,51),0x161b21,3);
    for(int i=0;i<8;++i){
        auto p=[Path bezierPath];[p moveToPoint:point(620,720,10,i*45-12)];
        [p curveToPoint:point(620,720,10,i*45+12) controlPoint1:point(620,720,56,i*45-23) controlPoint2:point(620,720,56,i*45+23)];
        stroke(p,0x252733,4);
    }
    stroke(circle(620,720,10),0x11131b,4);
    grad(rect(508,3,247,119),0xea4146,0xbd2631);
    auto icon=[Path bezierPath];
    [icon moveToPoint:Pt{580,53}];
    [icon curveToPoint:Pt{648,56} controlPoint1:Pt{588,18} controlPoint2:Pt{632,20}];
    [icon lineToPoint:Pt{689,33}];[icon lineToPoint:Pt{685,18}];[icon lineToPoint:Pt{602,19}];
    [icon curveToPoint:Pt{580,53} controlPoint1:Pt{590,18} controlPoint2:Pt{579,29}];
    [icon curveToPoint:Pt{645,102} controlPoint1:Pt{598,81} controlPoint2:Pt{627,101}];
    [icon curveToPoint:Pt{580,53} controlPoint1:Pt{639,60} controlPoint2:Pt{603,32}];
    stroke(icon,0x24181d,4);
    fill(rect(325,853,227,42),0x191e24);
    text(438,883,@"LAK-17B FES   •   G-LAKB   •   JM",10,0xc6c4be);
    for(int j=0;j<3;j++)for(int k=0;k<4;k++)stroke(line({336.+k*52,858.+j*6},{378.+k*52-j*4,858.+j*6}),0xaeac9e,1.6,.63);
    fill(rect(508,648,34,190),0x26292e);
    [NSGraphicsContext saveGraphicsState];
    NSAffineTransform* t=[NSAffineTransform transform];[t translateXBy:525 yBy:743];[t rotateByDegrees:-90];[t concat];
    text(0,0,@"LX 9070",24,ivory);[NSGraphicsContext restoreGraphicsState];
}
void surface(unsigned char* bytes){
    cockpit::pilot::pigment(bytes);
    auto ambient=[](double distance,double falloff){return exp(-std::max(0.,distance)/falloff);};
    // Stable small changes in the resin and the twill. Coordinates are in mm
    // on the painted face, independent of camera position and dial refresh.
    auto mottling=[](double x,double z,double size){
        auto hash=[](int a,int b){
            uint32_t i=uint32_t(a)*0x9e3779b9u+uint32_t(b)*0x68bc21ebu;
            i=(i^(i>>16))*0x7feb352du;
            i=(i^(i>>15))*0x846ca68bu;
            return double(i^(i>>16))*(2./4294967295.)-1.;
        };
        x/=size;z/=size;
        int i=int(floor(x)),j=int(floor(z));
        double u=x-i,v=z-j;
        u=u*u*(3-2*u);v=v*v*(3-2*v);
        return (1-v)*((1-u)*hash(i,j)+u*hash(i+1,j))
                 +v*((1-u)*hash(i,j+1)+u*hash(i+1,j+1));
    };
    uint32_t grainSeed=1329;
    for(int row=897;row<1024;row++)for(int col=0;col<555;col++){
        auto px=bytes+((atlasHeight-1-row)*atlasWidth+col)*4;
        grainSeed=grainSeed*1664525u+1013904223u;
        // Slub and broken twill laid along the leg, with irregular
        // diagonal highlights and rub through the middle of the knee.
        double warp=sin(.129*col+.3*sin(row*.14))+sin(.05*col-.33*row);
        double pick=sin(.82*row+.052*col+.44*warp);
        int weave=((row*2+col)%5<2)?12:-12;
        int v=std::clamp(173+int(grainSeed>>26)+weave+int(6*warp+8*pick),0,255);
        px[0]=px[1]=px[2]=v;px[3]=255;
    }
    for(int row=386;row<432;row++)for(int col=521;col<960;col++){
        auto px=bytes+((atlasHeight-1-row)*atlasWidth+col)*4;
        double t=(row-388)/40.;
        grainSeed=grainSeed*1664525u+1013904223u;
        int v=int((201+(grainSeed>>27)+9*((row+col)%2))*
                  (.75+.23*sin(M_PI*t))*(.89+.09*sin(.064*col)+.02*sin(.53*col)));
        px[0]=px[1]=px[2]=v;px[3]=255;
    }
    for(int row=192;row<384;row++)for(int col=768;col<1016;col++){
        double x=294*((col+.5-twill.x)/twill.w-.5),z=380*(row+.5-twill.y)/twill.h-280;
        double ao=1.-.62*ambient(91-z,21);
        for(auto g:gauges){
            double dx=x-g.x*1000,dz=z-(g.z-lxCentre)*1000/faceCos;
            ao*=1.-.40*ambient(std::hypot(dx,dz)-29.8,3.5);
            ao*=1.-.35*ambient(std::hypot(dx+3,dz+4)-29.8,4);
            ao*=1.-.42*ambient(std::hypot(fabs(dx)-23.7,fabs(dz)-23.7)-3,2.3);
        }
        ao*=1.-.64*ambient(std::max(fabs(x+1)-57,fabs(z+1.5)-91),3.5);
        for(double y:{-120.6,-172.1})ao*=1.-.50*ambient(std::max(fabs(x-8)-29.5,fabs(z-y+1)-22),2.8);
        for(double w:{-35.9,-13.3,9.3,31.8})ao*=1.-.51*ambient(std::hypot(x-w+2,z+216)-8,3);
        ao*=1.-.34*ambient(std::hypot(x-71,z+64)-7,3.5);
        grainSeed=grainSeed*1664525u+1013904223u;
        double grain=int(grainSeed>>27)-15.5;
        double mottle=mottling(x,z,67)+.6*mottling(x,z,25)+.32*mottling(x,z,7);
        // Finger polish around the lower controls, a dust meniscus at
        // circular bezels and a few short witness marks next to fasteners.
        double worn=ambient(fabs(fabs(x)-47)+.45*fabs(z+83),9);
        double wear=0;
        for(auto g:gauges){
            double dx=x-g.x*1000,dz=z-(g.z-lxCentre)*1000/faceCos;
            double lip=std::hypot(dx,dz)-30.6;
            wear+=10*ambient(fabs(lip),1.2)*(1.-dz/42.);
            double t=fabs(dx)-23.7,k=fabs(dz)-23.7;
            if(t>2&&t<8&&fabs(k+.45*t-.8)<.51)wear+=34-3*t;
        }
        double rim=wear;wear=worn;
        int v=std::clamp(int((228+grain+7*mottle+21*worn)*ao+rim),0,255);
        auto px=bytes+((atlasHeight-1-row)*atlasWidth+col)*4;
        px[0]=std::clamp(int(v+2*wear),0,255);px[1]=std::clamp(int(v),0,255);
        px[2]=std::clamp(int(v-3*wear),0,255);px[3]=255;
    }
}
// The LCD always uses a north-up, ground-referenced projection. Use the
// recorded turn history for magnification, so scrubbing and returning to
// an instant in a turn gives the same map, irrespective of display rate.
struct MapView {
    const flighttrace::Path* trail;
    const double x=nav.x+nav.w*.5;
    const double y=nav.y+(trail?(pageBottom+pageTop)*.5:nav.h*.5);
    const double mpp=trail?6.25+(2.4-6.25)*trail->zoom:25.;
    double xStretch=1.;
    const std::vector<instrument::Site>* sites=nullptr;
    Pt at(double east,double north)const{return {x+east/mpp,y+north/mpp};}
};
// North-up terrain relief generated from the simulator's ground grid.
void relief(unsigned char* bytes,const Flight& f,const Land* land,const MapView& map){
    if(!land||land->nx<3||land->ny<3||land->cell<=0||land->z.size()<size_t(land->nx)*land->ny)return;
    const int nx=land->nx,ny=land->ny;
    const double scale=1./land->cell;
    struct Tap{int index;float fraction;};
    auto tap=[&](double q){
        const double a=q*scale;
        return Tap{int(a),float(a-int(a))};
    };
    Tap samples[int(nav.w)/2];
    const double offset=map.trail?1.:0.;
    for(int i=0;i<nav.w;i+=2)
        samples[i/2]=tap(f.x+map.mpp*(nav.x+i+offset-map.x)/map.xStretch);
    // Each sample owns exactly two complete bitmap rows. Parallelise the
    // terrain lookups only, never Cocoa drawing or the surrounding atlas.
    constexpr int bands=4,rows=(pageTop-pageBottom)/2;
    auto paint=[&](int band){
        int first=pageBottom+2*(band*rows/bands);
        int last=pageBottom+2*((band+1)*rows/bands);
        for(int j=first;j<last;j+=2){
            auto [y,v]=tap(f.y+map.mpp*(nav.y+j+offset-map.y));
            if((y<1||y>=ny-1)&&!land->region)continue;
            unsigned char* row=bytes+((atlasHeight-1-int(nav.y)-j)*atlasWidth+int(nav.x))*4;
            for(int i=0;i<nav.w;i+=2){
                auto [x,u]=samples[i/2];
                bool local=x>=1&&x<nx-1&&y>=1&&y<ny-1;
                if(!local&&!land->region)continue;
                auto z=local?land->z.data()+nx*y+x:nullptr;
                float h=0,dx=0,dy=0,contour=0;
                if(!local){
                    const double ex=(x+u)*land->cell,ny0=(y+v)*land->cell;
                    if(!land->within(ex,ny0))continue;
                    if(!land->region->relief(ex,ny0,h,dx,dy)){
                        h=land->height(ex,ny0);
                        dx=.5*(land->height(ex+20,ny0)-land->height(ex-20,ny0));
                        dy=.5*(land->height(ex,ny0+20)-land->height(ex,ny0-20));
                    }
                    float width=std::max(.02f,float(map.mpp*scale)*std::hypot(dx,dy));
                    if(h>25)contour=std::max(0.f,1.f-std::abs(h-50*std::round(h*.02f))/width);
                }else if(map.trail&&x<nx-2&&y<ny-2){
                    // Interpolate the height and central differences in world
                    // coordinates to avoid 10 m contour jumps at thermalling zoom.
                    auto bilinear=[z,nx,u=u,v=v](int k){
                        return (z[k]*(1-u)+z[k+1]*u)*(1-v)+(z[k+nx]*(1-u)+z[k+nx+1]*u)*v;
                    };
                    h=bilinear(0);dx=bilinear(1)-bilinear(-1);dy=bilinear(nx)-bilinear(-nx);
                    float width=std::max(.02f,float(map.mpp*scale)*std::hypot(dx,dy));
                    if(h>25)contour=std::max(0.f,1.f-std::abs(h-50*std::round(h*.02f))/width);
                }else{
                    h=*z;dx=z[1]-z[-1];dy=z[nx]-z[-nx];
                    int c=int(h*.02f);
                    if(c!=int(z[1]*.02f)||c!=int(z[nx]*.02f))contour=1;
                }
                float shade=std::clamp(.97f+.041f*(dx-dy),.65f,1.23f)*(1-.19f*contour);
                float t=std::clamp(h*.0045f,0.f,1.f);
                // A muted sky reflection on the upper left part of the LCD.
                float glint=std::clamp((float(j-196)-.27f*i)*.021f,0.f,1.f);
                unsigned char pixel[4]={(unsigned char)(shade*(32+52*t)+7*glint),
                    (unsigned char)(shade*(63+16*t)+8*glint),(unsigned char)(shade*(60-9*t)+10*glint),255};
                for(int offset:{i,i+1,i-atlasWidth,i+1-atlasWidth})memcpy(row+offset*4,pixel,4);
            }
        }
    };
    dispatch_apply_f(bands,DISPATCH_APPLY_AUTO,&paint,[](void* context,size_t i){
        (*static_cast<decltype(paint)*>(context))(int(i));
    });
}
void flightPath(const MapView& map,bool circling=false){
    if(!map.trail||map.trail->points.size()<2)return;
    const auto& points=map.trail->points;
    CGContextRef c=NSGraphicsContext.currentContext.CGContext;
    constexpr int w=int(nav.w),h=int(pageTop-pageBottom);
    static thread_local flighttrace::Raster tile;
    // Keep the projection's horizontal correction in the current CTM.
    const double left=nav.x,bottom=nav.y+pageBottom;
    Pt b=map.at(points.back().east,points.back().north);
    bool any=false;
    for(size_t i=points.size()-1;i>0;--i){
        Pt a=map.at(points[i-1].east,points[i-1].north);
        if(std::min(a.x,b.x)<left+w+5 && std::max(a.x,b.x)>left-5 &&
           std::min(a.y,b.y)<bottom+h+5 && std::max(a.y,b.y)>bottom-5){
            if(!any){tile.reset(w,h);any=true;}
            double te=.5*(points[i-1].vario+points[i].vario);
            float recent=circling?float(std::clamp((80.-points[i].age)/46.,0.,1.)):1.f;
            float strength=float(std::clamp((te+.12)*.68,0.,1.));
            float pen=map.mpp>15?1.4f:circling?1.7f+recent*(1.15f+2.42f*strength):2.875f;
            tile.line(a.x-left,a.y-bottom,b.x-left,b.y-bottom,pen,
                      pen+(map.mpp>15?1.1f:1.625f),flighttrace::rgb(te),.39f+.61f*recent);
        }
        b=a;
    }
    if(!any)return;
    flighttrace::composite(tile,c,left,bottom);
}
#include "NavLCD.hpp"
void originalPage(const Flight& f,const Land* land,const MapView& map,double hdg){
    const double x=map.x,y=map.y;
    int heading=(int(std::lround(hdg))%360+360)%360;
    [NSGraphicsContext saveGraphicsState];
    [rect(nav.x,nav.y+pageBottom,nav.w,pageTop-pageBottom) addClip];
    // Use the scale bar as the ring interval throughout the transition.
    const double step=(map.trail?200.:1000.)/map.mpp;
    for(double r=step;r<=(map.trail?215.:120.);r+=step)
        stroke(circle(x,y,r),0x9cc5d4,1.25,map.trail?.37:.45);
    auto mark=map.at(11924-f.x,4060-f.y);
    if(mark.x>=nav.x&&mark.x<=nav.x+nav.w&&mark.y>=nav.y+pageBottom&&mark.y<=nav.y+pageTop){
        stroke(circle(mark.x,mark.y,6),0xbfc6bb,1.5);
        double side=mark.y>y?-21:21;
        text(map.trail?std::clamp(mark.x,nav.x+63,nav.x+nav.w-63):mark.x,
             mark.y+(map.trail?side:-side),@"Chanctonbury",16,0xc9d7ca);
    }
    Pt a=point(x,y,15,hdg),b=point(x,y,274,hdg);
    stroke(line(a,b),0x0d1820,4,.75);
    stroke(line(a,b),0xfafffc,1.8);
    flightPath(map);
    for(bool shadow:{true,false}){
        unsigned c=shadow?0x08111b:ivory;
        double w=shadow?7:3.6;
        stroke(line(point(x,y,-15,hdg),point(x,y,15,hdg)),c,w);
        stroke(line(point(x,y,20,hdg-82),point(x,y,20,hdg+82)),c,w);
        stroke(line(point(x,y,16,hdg-155),point(x,y,16,hdg+155)),c,w*.84);
    }
    double end=nav.x+nav.w-10,barY=nav.y+nav.h-97,centre=end-step*.5;
    if(map.trail){
        centre=std::min(centre,end-24.);
        fill(rect(centre-std::max(24.,step*.5)-5,barY-27,std::max(48.,step)+10,60,5),0x0a1d25,.68);
    }
    unsigned legend=map.trail?ice:0xbfccce;
    text(centre,barY+19,@"N",20,legend);
    stroke(line({centre-step*.5,barY},{centre+step*.5,barY}),legend,2.1);
    if(map.trail)for(double edge:{centre-step*.5,centre+step*.5})
        stroke(line({edge,barY-1},{edge,barY+5}),ice,2);
    text(centre,barY-14,map.trail?@"200 m":@"1 km",map.trail?15:13,legend);
    [NSGraphicsContext restoreGraphicsState];
    text(nav.x+51,nav.y+nav.h-28,[NSString stringWithFormat:@"%03d°",heading],34,ivory,true);
    int flap=int(std::lround(f.surfaces.flap/ship::flapAngle(1)));
    text(nav.x+246,nav.y+nav.h-27,[NSString stringWithFormat:@"F %d",flap],28,0xc3e2e0,true);
    auto cue=[](double fraction,unsigned nominal){
        return fraction>=1 ? 0xff5c4au : fraction>=.95 ? 0xffca4au : nominal;
    };
    double limit=f.g<0?std::min(-.01,f.structure.gMin):f.structure.gMax;
    bool unlocked=f.pilot.task==PilotMotion::Gear && f.pilot.turn>0;
    bool down=!unlocked&&f.surfaces.gear>.99;
    bool closed=!unlocked&&f.surfaces.gear<.01;
    unsigned c=down?0x8be6a8:closed?0xb4ced2:0xffbd5d;
    text(nav.x+44,nav.y+78,down?@"GEAR DN":closed?@"GEAR UP":@"GEAR  …",16,c);
    double travel=std::clamp(f.surfaces.brake,0.,1.);
    for(int i=0;i<5;i++)fill(rect(nav.x+90+10*i,nav.y+72,7,12,1),travel>(i+.1)/5.?0x52b7ec:0x324751);
    text(nav.x+186,nav.y+77,[NSString stringWithFormat:@"%+.1f G",f.g],19,
        cue(f.g/limit,ivory),true);
    double slipX=nav.x+264;
    double d=std::clamp(-f.specific.y/std::max(4.,-f.specific.z)*108.,-22.,22.);
    fill(circle(slipX+d,nav.y+77,6.3),0xe5f3fa);
    for(double s:{-1.,1.})stroke(line({slipX+8*s,nav.y+69},{slipX+8*s,nav.y+86}),0x0a161c,1.3);
    bool valid=land&&land->cell>0&&land->nx>1&&land->ny>1&&land->z.size()>=size_t(land->nx)*land->ny;
    double ground=0;
    if(valid){
        int e=int(std::floor(f.x/land->cell)),n=int(std::floor(f.y/land->cell));
        valid=e>=0&&n>=0&&e<land->nx-1&&n<land->ny-1;
        if(valid)ground=land->height(f.x,f.y);
    }
    for(int i=0;i<3;i++){
        double xx=nav.x+51+102*i;
        double val=i==0?f.ias*1.943844:i==1?(f.z-ground)*3.28084:f.z*3.28084;
        NSString *s=(i==1&&!valid)?@"—":[NSString stringWithFormat:@"%.0f",val];
        text(xx,nav.y+21,s,val<10000?34:29,i==0?cue(f.ias/f.structure.vmax,ivory):ivory,true);
    }
}
void movingMap(const Flight& f,const Land* land,const MapView& map,const instrument::Display* device){
    const double hdg=f.hdg*180/M_PI;
    if(device)navPage(map,*device);
    else originalPage(f,land,map,hdg);
    // Direct-reading compass card and lubber line.
    [NSGraphicsContext saveGraphicsState];[rect(compass.x,compass.y,compass.w,compass.h) addClip];
    double x0=compass.x+compass.w/2;
    int first=int(std::floor(hdg/5))-7;
    [tint(ivory) setFill];
    for(int i=first;i<=first+14;i++){
        double xx=x0+(i*5.-hdg)*3.45;
        int val=(i%72+72)%72;
        if(xx<compass.x-32||xx>compass.x+compass.w+32)continue;
        NSRectFill(NSMakeRect(xx-1,val%2?524.:515.,2,val%2?11.:20.));
        if(val%6==0){
            NSString *s=val%18?[NSString stringWithFormat:@"%d",val/2]:(@[@"N",@"E",@"S",@"W"])[val/18];
            text(xx,485,s,38,ivory);
        }
    }
    stroke(line({x0,441},{x0,541}),0xffb876,3);
    [NSGraphicsContext restoreGraphicsState];
}
void live(const Flight& f,const Land* land,const MapView& map,const instrument::Display* device){
    double k=f.needle*1.943844;
    // The pointer and digits share the same reading and luminous plane.
    double a=scaleDegrees(1,k),x=dialX(1),y=dialY(1);
    stroke(line(point(x,y,66,a),point(x,y,112,a)),0x091320,12);
    stroke(line(point(x,y,66,a),point(x,y,112,a)),0x8effed,7);
    fill(circle(point(x,y,66,a).x,point(x,y,66,a).y,5),0xc2fff4);
    [NSGraphicsContext saveGraphicsState];[rect(320,164,160,166) addClip];
    text(dialX(1)+23,dialY(1)+33,[NSString stringWithFormat:@"%+.1f",fabs(k)<.05?0.:k],fabs(k)<9.95?30:24,ivory,true);
    text(dialX(1)+23,dialY(1)-29,[NSString stringWithFormat:@"%.0f",f.ias*1.943844],27,ivory,true);
    text(dialX(1)+40,dialY(1)-67,[NSString stringWithFormat:@"%.0f′",f.z*3.28084],14,0xbfcbe0,true);


    [NSGraphicsContext restoreGraphicsState];
    movingMap(f,land,map,device);
    if(f.isGrob()){
        // Small fixed-scale secondary screen below the portable navigator.
        // The track and the chosen course share the same north-up grid.
        [NSGraphicsContext saveGraphicsState];
        [rect(localChart.x,localChart.y,localChart.w,localChart.h) addClip];
        double cx=localChart.x+120.,cy=localChart.y+77.;
        constexpr double mpp=95.;
        fill(rect(localChart.x,localChart.y,240,170),0xd9e5d2);
        auto project=[&](double ex,double no){return Pt{cx+(ex-f.x)/mpp,cy+(no-f.y)/mpp};};
        if(land&&land->nx>2){
            // Sample on a world-anchored lattice. This also holds the
            // chart still at tick boundaries when stopped on the runway.
            constexpr double grid=8.*mpp;
            for(int j=-11;j<=12;++j)for(int i=-16;i<=16;++i){
                double x=(std::floor(f.x/grid)+i)*grid,y=(std::floor(f.y/grid)+j)*grid;
                if(!land->within(x,y))continue;
                auto mark=project(x,y);
                double v=land->height(x,y);
                unsigned col=v<1?0x91cada:v<90?0xd6e6cd:v<175?0xc6dfbe:v<240?0xb2cea7:v<350?0xddd49c:v<590?0xd0bf88:0xc8ab8f;
                fill(rect(mark.x,mark.y,8.3,8.3),col);
            }
        }
        for(int i=-2;i<=2;i++){
            auto p=project((std::round(f.x/5000.)+i)*5000.,(std::round(f.y/5000.)+i)*5000.);
            stroke(line({p.x,cy-110},{p.x,cy+110}),0x557470,.65,.7);
            stroke(line({cx-125,p.y},{cx+125,p.y}),0x557470,.65,.7);
        }
        if(device){
            const auto& route=device->prefs.task.points;
            for(size_t i=0;i<route.size();++i){
                auto p=project(route[i].x,route[i].y);
                if(i)stroke(line(project(route[i-1].x,route[i-1].y),p),0x9e3370,2.);
                stroke(circle(p.x,p.y,4.6),0x642f7a,1.7);
            }
            const auto& waypoint=device->prefs.site();
            stroke(line({cx,cy},project(waypoint.x,waypoint.y)),0x923f88,1.6);
        }
        if(map.trail){
            auto path=[Path bezierPath];
            for(const auto& sample:map.trail->points){
                Pt q={cx+sample.east/mpp,cy+sample.north/mpp};
                if([path isEmpty])[path moveToPoint:q];else [path lineToPoint:q];
            }
            stroke(path,0x26809f,2.);
        }
        stroke(circle(cx,cy,5000./mpp),0x3c6e6f,.8);
        double hdg=f.hdg/ship::rad;
        stroke(line(point(cx,cy,10,hdg-90),point(cx,cy,10,hdg+90)),0x142739,2.7);
        stroke(line(point(cx,cy,7,hdg),point(cx,cy,10,hdg+180)),0x142739,2.3);
        fill(rect(localChart.x,localChart.y+145,240,25),0x253942);
        text(cx-67,cy+80,[NSString stringWithFormat:@"%.0f KT",f.ias*1.943844],15,ivory,true);
        text(cx+48,cy+80,[NSString stringWithFormat:@"%.0f FT",f.z*3.28084],15,ivory,true);
        [NSGraphicsContext restoreGraphicsState];
    }
}
}
namespace {
struct PanelInput {
    Flight f;
    const Land* land;
    bool history;
    std::optional<instrument::Display> device;
    std::vector<instrument::Site> sites;
    flighttrace::Path trail;
    PanelInput(const Flight& pose,const Land* grid,const Session* s,const instrument::Controls* c,const instrument::Contacts* nearby)
        :f(pose),land(grid),history(s!=nullptr){
        if(s&&c&&c->enabled){
            device.emplace(*s,grid,*c);
            if(nearby)device->nearby=*nearby;
            sites.assign(&instrument::sites[0],&instrument::sites[0]+instrument::siteCount);
        }else if(s)trail=flighttrace::make(*s,false);
    }
};
struct PanelCanvas {
    NSBitmapImageRep *rep=nil;
    NSGraphicsContext *graphics=nil;
    std::vector<uint32_t> base;
};
void drawPanel(PanelCanvas& canvas,Image& a,const PanelInput& input){
    const auto& f=input.f;
    const auto* land=input.land;
    const auto& device=input.device;
    // Static print, trim and switches survive the whole session. The four
    // dirty regions include the live LCDs and heading card with guard pixels.
    // In particular the physical needles have no texture upload cost.
    auto& rep=canvas.rep;
    auto& graphics=canvas.graphics;
    auto& base=canvas.base;
    bool fresh=!a.revision||a.w!=atlasWidth||a.h!=atlasHeight||a.pixels.size()!=atlasWidth*atlasHeight;
    a.w=atlasWidth;a.h=atlasHeight;a.pixels.resize(a.w*a.h);
    if(!rep){
        rep=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:nil pixelsWide:a.w pixelsHigh:a.h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:a.w*4 bitsPerPixel:32];
        graphics=[NSGraphicsContext graphicsContextWithBitmapImageRep:rep];
    }
    auto partial=[](void* dst,const void* src){
        for(auto rect:liveRects){
            int start=((atlasHeight-int(rect.y+rect.h))*atlasWidth+int(rect.x))*4;
            for(int j=0;j<int(rect.h);j++,start+=atlasWidth*4)
                memcpy(static_cast<unsigned char*>(dst)+start,static_cast<const unsigned char*>(src)+start,size_t(rect.w)*4);
        }
    };
    [NSGraphicsContext saveGraphicsState];
    [NSGraphicsContext setCurrentContext:graphics];
    CGContextRef ctx=graphics.CGContext;
    auto bytes=rep.bitmapData;
    if(base.empty()){
        base.resize(a.pixels.size());
        fill(rect(0,0,a.w,a.h),0x121519);
        for(int i=0;i<4;i++)dial(i);
        legends();CGContextFlush(ctx);surface(bytes);
        memcpy(base.data(),bytes,base.size()*4);
    }else partial(bytes,base.data());
    const MapView original{input.history?&input.trail:nullptr};
    const MapView map=device?MapView{&device->path,original.x,original.y,device->mpp,(nav.w/90.)/(nav.h/149.),&input.sites}:original;
    relief(bytes,f,land,map);
    live(f,land,map,device?&device.value():nullptr);
    if(f.motor.display){
        double x=dialX(3),y=dialY(3);
        fcuscreen::draw(f.motor,f.time,NSMakeRect(x-66,y-52,132,104));
        auto& st=f.motor;
        bool fault=fes::danger(st.status());
        bool check=!st.lit();
        for(int i:{-1,1}){
            int ink=check?(st.boot<.63?0xfa3232:0xbee844):i<0?(st.ready?0xaff555:0x515e3c):(fault?0xf52a13:0x5b2829);
            fill(circle(x+34*i,y-73,8.),ink,.23);
            fill(circle(x+34*i,y-73,4.7),ink);
        }
    }
    CGContextFlush(ctx);
    [NSGraphicsContext restoreGraphicsState];
    if(fresh)memcpy(a.pixels.data(),bytes,base.size()*4);
    else partial(a.pixels.data(),bytes);
    ++a.revision;
}

}
void updateDials(Image& a,const Flight& f,const Land* land,const Session* history,const instrument::Controls* computer,const instrument::Contacts* nearby){
    static PanelCanvas canvas;
    drawPanel(canvas,a,PanelInput(f,land,history,computer,nearby));
}

struct PanelWorker::State {
    dispatch_group_t done=dispatch_group_create();
    PanelCanvas canvas;
    Image spare;
    double submitted=0,work=0,lastTime=-1;
    bool active=false,discard=false,review=false;
};
PanelWorker::PanelWorker()=default;
PanelWorker::~PanelWorker(){
    if(state&&state->active)dispatch_group_wait(state->done,DISPATCH_TIME_FOREVER);
}
void PanelWorker::invalidate(){
    if(state)state->discard=true;
}
void PanelWorker::step(Image& a,const Session& s,const Land& land,const instrument::Controls& c,bool refresh,const instrument::Contacts* nearby){
    if(!state)state=std::make_unique<State>();
    State* p=state.get();
    if(p->review!=s.review||s.f.time<p->lastTime||s.f.time>p->lastTime+.5)invalidate();
    p->lastTime=s.f.time;p->review=s.review;
    if(p->active){
        // Poll without delaying this frame. A slow paint never queues more.
        if(dispatch_group_wait(p->done,DISPATCH_TIME_NOW)!=0)return;
        p->active=false;
        if(!p->discard){
            auto next=a.revision+1;
            std::swap(p->spare,a);a.revision=next;
#ifdef DOWNS_FRAME_METRICS
            if(auto* m=flighttest::current.sample){
                m->panelWorker=p->work;
                m->panelAge=flighttest::msSince(p->submitted);
            }
#endif
        }
    }
    if(!refresh)return;
    p->active=true;p->discard=false;
#ifdef DOWNS_FRAME_METRICS
    p->submitted=flighttest::now();
#endif
    auto snapshot=std::make_shared<const PanelInput>(s.f,&land,&s,&c,nearby);
    dispatch_group_async(p->done,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        @autoreleasepool {
#ifdef DOWNS_FRAME_METRICS
            double begin=flighttest::now();
#endif
            drawPanel(p->canvas,p->spare,*snapshot);
#ifdef DOWNS_FRAME_METRICS
            p->work=flighttest::msSince(begin);
#endif
        }
    });
}
