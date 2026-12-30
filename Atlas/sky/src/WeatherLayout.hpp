#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Panel positions use fractions of the free space. Dragging to an edge
// pins that edge through a fullscreen change. Keep preferred dimensions
// even when a smaller window temporarily clamps them.
namespace weatherlab {
enum Pane {SetupPane, DayPane, ProfilePane, SectionPane, paneCount};
enum PanelAction {
    panelsMenu=240, resetPanels, minimisePanels, restorePanels, toggleHaze,
    panelMove=260, panelFold=270, panelRestore=280,
    panelCorner=300, panelEnd=panelCorner+4*paneCount
};
struct PanelRect {
    double x=0,y=0,w=0,h=0;
    double right()const{return x+w;}
    double top()const{return y+h;}
    bool covers(double X,double Y,double width,double height)const{
        return x<X+width&&right()>X&&y<Y+height&&top()>Y;
    }
};
struct PanelPreference {
    double u=0,v=0,width=0,height=0;
    bool placed=false,folded=false;
};
struct PanelSettings {
    std::array<PanelPreference,paneCount> prefs{};
    // Setup contains native controls and always draws on top.
    std::array<int,paneCount> order{DayPane,SectionPane,ProfilePane,SetupPane};
    void raise(int id){
        if(id==SetupPane)return;
        auto last=order.end()-1;
        auto at=std::find(order.begin(),last,id);
        if(at!=last)std::rotate(at,at+1,last);
    }
};
struct WeatherLayout {
    static constexpr double margin=16.,bottom=42.,bar=78.;
    double width,height;
    PanelRect rect[paneCount]{};
    bool visible[paneCount]{};
    static constexpr double setupW=374,setupH=620,profileW=216,profileH=340;
    static double bounded(double d,double max){return std::clamp(d,0.,std::max(0.,max));}
    static double fit(double d,double min,double max){return std::clamp(d,std::min(min,max),max);}
    static void size(int id,double& w,double& h,double maxW,double maxH,bool compact){
        if(id==SetupPane||id==ProfilePane){
            double W=id==SetupPane?setupW:profileW,H=id==SetupPane?setupH:profileH;
            double factor=fit(w/W,.74,std::min({maxW/W,maxH/H,1.85}));
            w=W*factor;h=H*factor;
        }else if(id==DayPane){
            w=fit(w,640,maxW);h=compact?60.:fit(h,248,maxH);
        }else{
            w=fit(w,424,maxW);h=fit(h,160,maxH);
        }
    }
    WeatherLayout(double W,double H,const PanelSettings& panels,bool setup,bool compact,bool profile,bool cut)
        :width(W),height(H){
        double top=H-bar,maxW=W-margin*2,maxH=top-bottom;
        auto place=[&](int id,double x,double y,double w,double h,bool on){
            const auto& p=panels.prefs[id];
            if(p.placed){w=p.width;h=p.height;}
            size(id,w,h,maxW,maxH,compact);
            double dx=maxW-w,dy=maxH-h;
            if(p.placed){x=margin+dx*p.u;y=bottom+dy*p.v;}
            rect[id]={margin+bounded(x-margin,dx),bottom+bounded(y-bottom,dy),w,h};
            visible[id]=on&&!p.folded;
        };
        place(SetupPane,margin,top-setupH,setupW,setupH,setup);
        // Keep the automatically arranged instruments opposite the
        // native Setup view. A manually positioned panel always wins.
        const auto& side=rect[SetupPane];
        bool onRight=visible[SetupPane]&&side.x+side.w*.5>W*.5;
        double left=visible[SetupPane]&&!onRight?side.right()+14:margin;
        double right=onRight?side.x-14:W-margin;
        place(DayPane,left,bottom,right-left,270,true);
        const auto& chart=rect[DayPane];
        double low=visible[DayPane]&&chart.y<bottom+10?chart.top()+12:bottom;
        double pScale=fit((top-low)/profileH,.80,1.);
        double px=onRight?margin:W-margin-profileW*pScale;
        place(ProfilePane,px,top-profileH*pScale,profileW*pScale,profileH*pScale,profile);
        if(visible[ProfilePane]){
            const auto& probe=rect[ProfilePane];
            if(probe.x+probe.w*.5>W*.5)right=std::min(right,probe.x-12);
            else left=std::max(left,probe.right()+12);
        }
        place(SectionPane,left,low,std::min(620.,right-left),210,cut);
    }
    PanelRect nativeSetup()const{
        auto r=rect[SetupPane];
        double s=r.w/setupW;
        return {r.x+16*s,r.y+14*s,342*s,570*s};
    }
    // Find room for the altitude control along the top of the free sky.
    // Fall back to the next clear row when a panel has been moved there.
    PanelRect instruments(double w)const{
        for(int row=0;height-bar-40-48*row>=bottom;row++){
            double y=height-bar-40-48*row,x=margin;
            for(int j=0;j<=paneCount;j++){
                double old=x;
                for(int i=0;i<paneCount;i++)
                    if(visible[i]&&rect[i].covers(x-6,y-5,w+12,50))x=rect[i].right()+14;
                if(x==old)break;
            }
            if(x+w<=width-margin)return {x,y,w,40};
        }
        // The 1180-wide minimum leaves room for all four restore tabs,
        // both instruments and a two-line map credit. Never cover a grip.
        return {width-238-w,1.,w,40};
    }
};
struct PanelDrag {
    int id=-1,corner=-1;
    PanelRect start{};
    double x=0,y=0;
    bool active()const{return id>=0;}
    void end(){id=-1;}
    bool begin(int command,double X,double Y,const WeatherLayout& layout,PanelSettings& panels){
        if(command>=panelMove&&command<panelMove+paneCount){id=command-panelMove;corner=-1;}
        else if(command>=panelCorner&&command<panelEnd){id=(command-panelCorner)/4;corner=(command-panelCorner)%4;}
        else return false;
        start=layout.rect[id];x=X;y=Y;panels.raise(id);return true;
    }
    void update(double X,double Y,double W,double H,PanelSettings& panels,bool compact){
        if(!active())return;
        using L=WeatherLayout;
        const double maxW=W-2*L::margin,maxH=H-L::bar-L::bottom;
        auto r=start;
        if(corner<0){r.x+=X-x;r.y+=Y-y;}
        else{
            // Bits select left and top. The opposite corner stays put.
            bool left=corner&1,top=corner&2;
            double dx=(X-x)*(left?-1.:1.),dy=(Y-y)*(top?1.:-1.);
            if(id==SetupPane||id==ProfilePane)
                dx=start.w*(dx*start.w+dy*start.h)/(start.w*start.w+start.h*start.h);
            r.w+=dx;r.h+=dy;
            auto freeW=left?start.right()-L::margin:W-L::margin-start.x;
            auto freeH=top?H-L::bar-start.y:start.top()-L::bottom;
            L::size(id,r.w,r.h,std::min(maxW,freeW),std::min(maxH,freeH),compact);
            if(left)r.x=start.right()-r.w;
            if(!top)r.y=start.top()-r.h;
        }
        auto& p=panels.prefs[id];
        auto unit=[](double t,double range){return range>.01?std::clamp(t/range,0.,1.):0.;};
        p.u=unit(r.x-L::margin,maxW-r.w);p.v=unit(r.y-L::bottom,maxH-r.h);
        p.width=r.w;
        if(!compact||id!=DayPane)p.height=r.h;
        else if(!p.placed)p.height=270;
        p.placed=true;
    }
};
}
