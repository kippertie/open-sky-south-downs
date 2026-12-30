#pragma once
#include "PlanningChart.hpp"
namespace skychart {
// Parametric positions on a leg inside a projected volume. Collect crossings
// on a half-open ray so a leg through a vertex cannot duplicate an edge.
// Include cuts outside [0,1] to account for a leg starting inside a polygon.
template<class Emit>
void crossings(const Volume& v,NSPoint a,NSPoint b,Emit emit){
    if(std::max(a.x,b.x)<NSMinX(v.rect)||std::min(a.x,b.x)>NSMaxX(v.rect)||
       std::max(a.y,b.y)<NSMinY(v.rect)||std::min(a.y,b.y)>NSMaxY(v.rect))return;
    const double dx=b.x-a.x,dy=b.y-a.y,norm=dx*dx+dy*dy;
    if(norm<.001)return;
    auto side=[&](NSPoint p){return (p.x-a.x)*dy-(p.y-a.y)*dx;};
    std::vector<double> cuts;
    for(auto& loop:v.fill){
        auto u=loop.back();
        double left=side(u);
        for(auto w:loop){
            double right=side(w);
            if((left>0)!=(right>0)){
                double f=left/(left-right);
                cuts.push_back(((u.x-a.x+f*(w.x-u.x))*dx+(u.y-a.y+f*(w.y-u.y))*dy)/norm);
            }
            u=w;left=right;
        }
    }
    std::sort(cuts.begin(),cuts.end());
    for(size_t j=1;j<cuts.size();j+=2){
        double l=std::max(0.,cuts[j-1]),r=std::min(1.,cuts[j]);
        if(r>l)emit(l,r);
    }
}
}
@interface SDXCSection:NSView {
@public
    __weak SDPlanningChart *map;
    const Land *terrain;
    std::vector<NSPoint> nodes;
    double cursor;
    double maxHeight;
}
@end
@implementation SDXCSection
-(double)length{
    double distance=0;
    for(size_t j=1;j<nodes.size();j++)distance+=std::hypot(nodes[j].x-nodes[j-1].x,nodes[j].y-nodes[j-1].y);
    return distance;
}
-(void)mouseDown:(NSEvent*)event{
    auto c=map;if(!c)return;
    double f=std::clamp(([self convertPoint:event.locationInWindow fromView:nil].x-46.)/(NSWidth(self.bounds)-58.),0.,1.);
    double d=f*self.length;
    for(size_t j=1;j<nodes.size();j++){
        auto a=nodes[j-1],b=nodes[j];double len=std::hypot(b.x-a.x,b.y-a.y);
        if(len>0&&(d<=len||j+1==nodes.size())){
            NSPoint p={a.x+(b.x-a.x)*d/len,a.y+(b.y-a.y)*d/len};
            [c reveal:p];if(c.inspect)c.inspect(p);
            cursor=f;self.needsDisplay=YES;return;
        }
        d-=len;
    }
}
-(void)mouseDragged:(NSEvent*)event{[self mouseDown:event];}
-(void)drawRect:(NSRect)dirty{
    using namespace planning;
    auto c=map;if(!c||!c->atlas)return;
    auto base=[NSBezierPath bezierPathWithRoundedRect:self.bounds xRadius:8 yRadius:8];
    [rgb(0x122b3a) setFill];[base fill];
    if(!c->atlas->current(time(nullptr))){
        maxHeight=0;
        label(@"No current airspace profile",{NSMidX(self.bounds),NSMidY(self.bounds)-6},12.,NSColor.whiteColor,true);
        return;
    }
    double span=self.length,left=46.,w=NSWidth(self.bounds)-58.,b=19.,h=NSHeight(self.bounds)-30.;
    if(span<=.1)return;
    // All heights expands to the tallest volume on this section. The
    // low view keeps headroom legible, with small marks at clipped tops.
    double ceiling=c->altitude>=8000?20000.:8000.;
    if(c->altitude==-1){
        for(size_t j=1;j<nodes.size();j++)for(auto& v:c->atlas->zones)
            if(v.maximum()>ceiling&&(c->groups&(1<<v.group)))
                skychart::crossings(v,nodes[j-1],nodes[j],[&](double,double){
                    // Never flatten the lower layers to accommodate UNL or a very high shelf.
                    double cap=24000.;
                    ceiling=std::min(cap,std::ceil(v.maximum()/2000.)*2000.);
                });
    }
    maxHeight=ceiling;
    auto y=[&](double ft){return b+h*std::clamp(ft/ceiling,0.,1.);};
    auto thin=rgb(0xbad9e1,.25),grey=rgb(0xbad9e1);
    for(int i=0;i<=4;i+=2){
        double alt=ceiling*i*.25;
        label([NSString stringWithFormat:@"%.0f",alt],{22,y(alt)-6},10,grey,true);
        stroke({left,y(alt)},{left+w,y(alt)},thin,.8);
    }
    for(int i=0;i<=4;i++){
        double x=left+i*w*.25;
        label([NSString stringWithFormat:@"%.0f",span*.001*i/4.],{x,3},10,grey,true);
        stroke({x,b},{x,b+h},thin,.65);
    }
    double done=0.;
    for(size_t j=1;j<nodes.size();j++){
        auto a=nodes[j-1],z=nodes[j];
        double length=std::hypot(z.x-a.x,z.y-a.y);
        if(length<.01)continue;
        auto X=[&](double t){return left+w*(done+t*length)/span;};
        for(auto& v:c->atlas->zones){
            if(v.lo>=ceiling||!(c->groups&(1<<v.group)))continue;
            bool visible=skychart::visible(v,c->altitude,c->groups);
            skychart::crossings(v,a,z,[&](double l,double r){
                if(v.baseAGL||v.topAGL){
                    auto outline=[NSBezierPath bezierPath];
                    int steps=std::max(1,int(std::ceil(X(r)-X(l))));
                    std::vector<NSPoint> tops;tops.reserve(steps+1);
                    for(int i=0;i<=steps;++i){
                        double f=l+(r-l)*i/steps,x=a.x+f*(z.x-a.x),north=a.y+f*(z.y-a.y);
                        double g=terrain->within(x,north)?std::max(0.,double(british::feet(terrain->height(x,north)))):0.;
                        double hi=v.topAt(g),lo=std::min(hi,v.floorAt(g));
                        if(!i)[outline moveToPoint:{X(f),y(lo)}];else [outline lineToPoint:{X(f),y(lo)}];
                        tops.push_back({X(f),y(hi)});
                    }
                    for(auto p=tops.rbegin();p!=tops.rend();++p)[outline lineToPoint:*p];
                    [outline closePath];[rgb(v.colour(),visible?.31:.065)setFill];[outline fill];
                    [rgb(v.colour(),visible?.93:.25)setStroke];[outline stroke];
                    if(visible&&X(r)-X(l)>8&&v.maximum()>ceiling&&tops[steps/2].y>=y(ceiling)){
                        for(int q:{-1,1})stroke({X((l+r)*.5)+3.5*q,y(ceiling)-.5},{X((l+r)*.5),y(ceiling)+3.},rgb(v.colour()),1.1);
                    }
                    return;
                }
                auto bar=NSMakeRect(X(l),y(v.lo),std::max(.65,X(r)-X(l)),y(v.hi)-y(v.lo));
                [rgb(v.colour(),visible?.31:.065)setFill];NSRectFillUsingOperation(bar,NSCompositingOperationSourceOver);
                [rgb(v.colour(),visible?.93:.25)setStroke];[NSBezierPath strokeRect:NSInsetRect(bar,.15,.15)];
                if(visible&&v.hi>ceiling&&bar.size.width>8){
                    double x=NSMidX(bar),y0=NSMaxY(bar);
                    for(int q:{-1,1})stroke({x+3.5*q,y0-.5},{x,y0+3.},rgb(v.colour()),1.1);
                }
            });
        }
        if(j>1)stroke({X(0),b},{X(0),b+h},deck::amber(),1.);
        int n=std::max(1,int(std::ceil(X(1)-X(0))));
        for(int k=0;k<n;k++){
            double t=(k+.5)/n,x=a.x+t*(z.x-a.x),north=a.y+t*(z.y-a.y);
            if(!terrain->within(x,north))continue;
            double level=y(british::feet(terrain->height(x,north)));
            stroke({X(t),b},{X(t),level},rgb(0x9fb591),1.3);
        }
        done+=length;
    }
    if(c->altitude>=0)stroke({left,y(c->altitude)},{left+w,y(c->altitude)},NSColor.whiteColor,1.15);
    if(cursor>=0.)stroke({left+w*cursor,b},{left+w*cursor,b+h},deck::mint(),2.);
}
@end
