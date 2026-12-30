#pragma once
// Reflow the live AppKit controls only. The scene underneath is always a
// complete, directly exposed 9:16 image, including sky above and ground below
// the landscape frame. All coordinates here are in the app's 1280-point
// workspace and in a 1080-point portrait plate respectively.
namespace filmPage {
struct Sheet {
    const unsigned char* src;
    unsigned char* dst;
    const int sw,sh,w,h;
    // Copy one face or subpanel using premultiplied alpha. A negative source
    // coordinate is a margin in the original sheet, never a mirror or fill.
    void place(double l,double t,double r,double b,double x,double y,double size,double height=0)const{
        if(height<=0)height=size*(b-t)/(r-l);
        const double s=w/1080., incX=2*(r-l)/(size*s),incY=2*(b-t)/(height*s);
        const int i0=std::max(0,int(round(x*s))),i1=std::min(w,int(round((x+size)*s)));
        const int j0=std::max(0,int(round(y*s))),j1=std::min(h,int(round((y+height)*s)));
        for(int j=j0;j<j1;++j){
            double v=t*2+(j+.5-y*s)*incY-.5;
            int a=int(floor(v));
            if(a<0||a+1>=sh)continue;
            int q=std::clamp(int((v-a)*256.+.5),0,256);
            for(int i=i0;i<i1;++i){
                double u=l*2+(i+.5-x*s)*incX-.5;
                int d=int(floor(u));
                if(d<0||d+1>=sw)continue;
                auto p=src+(a*sw+d)*4;
                if(!(p[3]|p[7]|p[sw*4+3]|p[sw*4+7]))continue;
                auto o=dst+4*(j*w+i);
                int k=std::clamp(int((u-d)*256.+.5),0,256);
                auto channel=[&](int c){
                    int top=p[c]*(256-k)+p[4+c]*k,bt=p[4*sw+c]*(256-k)+p[4*sw+4+c]*k;
                    return (top*(256-q)+bt*q+32768)>>16;
                };
                int alpha=255-channel(3);
                for(int c=0;c<3;c++)o[c]=std::min(255,channel(2-c)+(o[c]*alpha+127)/255);
            }
        }
    }
    void shade(double y0,double y1,int radius=0,double left=0,double right=1080)const{
        const double scale=w/1080.;
        for(int y=std::max(0,int(y0*scale));y<std::min(h,int(y1*scale));y++){
            double b=std::max(0.,std::max(y0+radius-y/scale,y/scale-y1+radius));
            for(int x=std::max(0,int(left*scale));x<std::min(w,int(right*scale));x++){
                double a=std::max(0.,std::max(left+radius-x/scale,x/scale-right+radius));
                if(a*a+b*b>radius*radius)continue;
                auto c=dst+(y*w+x)*4;
                c[0]=34;c[1]=25;c[2]=12;c[3]=255;
            }
        }
    }
    void task()const{
        // Source coordinates local to the actual planning sheet. The upper
        // area shows the complete course. Once closed its height, cumulative
        // distance and waypoint order remain available underneath the map.
        const double marginX=(2560.-sw)/4.,marginY=(1440.-sh)/4.;
        auto part=[&](double x,double y,double u,double v,double a,double b,double span,double tall=0){
            place(x/.9-marginX,y/.9-marginY,u/.9-marginX,v/.9-marginY,a,b,span,tall);
        };
        shade(0,1920);
        part(145,57,280,87,56,65,443);
        part(900,128,1006,158,653,63,364);
        part(729,161,937,181,64,159,627);
        part(269,168,669,418,0,250,1080,675);
        part(376,428,705,456,65,953,950);
        part(727,185,1007,399,117,1060,857);
        part(725,435,872,463,115,1739,441);
        part(879,555,1011,584,575,1738,411);
        part(147,519,550,538,87,1855,906);
    }
    void forecast(const FilmStage& stage,double u)const{
        bool plan=stage.story.name=="Briefing";
        bool alt=stage.story.name=="Haze";
        bool start=plan&&u<.406;
        bool lift=plan&&u>=.495&&u<.78;
        bool section=plan&&u>=.78;
        shade(64,191,26,36,1044);
        place(118,22,275,60,66,87,340);
        if(alt||!plan){
            place(335,19,402,63,458,76,154);
            place(706,18,792,65,744,75,191);
        }else place(341,20,538,62,518,76,477);
        if(!plan){
            // The visibility demonstration leaves almost the entire gate
            // unobscured. Keep the app's view indicator and clock live.
            place(610,331,670,389,514,935,52);
            if(!alt){
                shade(1397,1783,24,55,1025);
                place(22,78,371,207,66,1407,948);
            }
            else {
                shade(1460,1810,24,32,1048);
                place(24,407,226,451,58,1480,367);
                place(280,409,614,452,480,1480,530);
                place(24,451,1255,576,56,1582,968,195);
            }
            return;
        }
        if(start){
            shade(231,675,24,69,1011);
            place(17,78,375,245,75,238,930);
        }else if(lift){
            place(1060,73,1266,392,545,222,430);
            place(15,74,291,119,57,230,468);
        }else if(section)place(10,184,630,393,41,252,998);
        // Lift labels in the unobstructed part of the preview stay locked
        // to their actual perspective directions, at 1080/1280 scale.
        const int l=start?385:0,r=lift?1057:1280;
        const int t=section?398:lift?123:75;
        if(t<397)place(l,t,r,398,l*1080./1280.,960+(t-360)*1080./1280.,(r-l)*1080./1280.);
        if(section)place(639,137,1265,398,639*1080./1280.,960+(137-360)*1080./1280.,626*1080./1280.);
        shade(1076,1840,30,34,1046);
        double left=start?373:0;
        place(left+39,411,left+159,450,61,1104,256);
        place(start?663:289,413,start?955:581,453,376,1104,627);
        // The detail view follows the live graph cursor across the day.
        auto lo=start?548:191;
        auto hi=1251;
        // Restrict the graph to daylight hours, 04:37–19:26 UTC.
        double x=lo+(hi-lo)*.192;
        place(left+23,455,left+186,675,60,1211,275,471);
        place(x,455,lo+(hi-lo)*.810,675,335,1211,681,471);
        place(925,686,1266,713,207,1735,666);
    }
};
}

