#include "Lab.hpp"
#include "Session.hpp"
#include "FlowColour.hpp"
#include "Airframe.hpp"
#include "JMMould.hpp"

namespace {
struct Plot {
    Mesh& mesh;
    static Vec3 vec(Axis a){return {float(a.x),float(a.y),float(a.z)};}
    void tri(Axis a,Axis b,Axis c,Vec3 col){
        for(auto p:{a,b,c})mesh.push_back({vec(p),{0,0,1},col,2});
    }
    // A tapered shaft with a circular point, in camera-relative metres.
    void line(Axis a,Axis b,double radius,Vec3 col,bool arrow=false){
        Axis d=b-a;
        if(d.length()<.006)return;
        Axis n=d.unit();
        Axis u=n.cross(std::abs(n.z)<.9?Axis{0,0,1}:Axis{1,0,0}).unit()*radius;
        Axis v=n.cross(u);
        Axis end=arrow?b-n*std::min(.40*d.length(),radius*8):b;
        const Axis ring[]={u,v,u*(-1.),v*(-1.),u};
        for(int i=0;i<4;i++){
            Axis j=ring[i],k=ring[i+1];
            tri(a+j,end+j,end+k,col);tri(a+j,end+k,a+k,col);
            if(arrow){
                tri(end+j*3.4,end+k*3.4,b,col);
                tri(end,end+j*3.4,end+k*3.4,col);
            }
        }
    }
};
}
void drawLoads(Mesh&m,const Flight&f,Axis eye,int mode,const Session*h){
    Plot plot{m};
    Axis cg=f.forward*(-eye.x)-f.right*eye.y+f.up*eye.z;
    auto at=[&](double x,double y,double z){return cg+f.forward*(x+f.cgShift)+f.right*y+f.up*z;};
    // The history is the actual ground track. Draw a recent 20-second
    // window only, independent of the rate at which frames are displayed.
    if(h){
        Axis last=cg;
        for(size_t i=12;i<std::min(h->trailCount(),size_t(2401));i+=12){
            auto& a=h->trailAgo(i);
            Axis p=cg+Axis{a.x-f.x,a.y-f.y,a.z-f.z};
            float fade=1.f-float(i)/2890;
            plot.line(last,p,std::clamp(p.length()*.00098,.026,.45),{.31f+.64f*fade,.42f+.4f*fade,.45f-.2f*fade});
            last=p;
        }
    }
    if(f.time==0)return;
    constexpr Vec3 cyan{.23f,1.f,.95f},amber{1.f,.5f,.083f},pink{1.f,.28f,.58f};
    for(int i=0;i<FlowHistory::stations;i+=2) for(int side=0;side<2;side++){
        int j=2*i+side;
        double y=ship::halfSpan*(i+.5)/FlowHistory::stations*(side?1.:-1.);
        auto& a=f.strips[j];
        double flex=(side?f.flexRight:f.flexLeft)*ship::flexShape(y);
        Axis p=at(lak17::quarter(y)+lak17::dx,y,lak17::height(y)+lak17::dz+flex);
        if(mode==1||mode==2||mode==5){
            // Lift is normal to the local section flow direction.
            double alpha=a.alpha-ship::incidence(y);
            Axis lift=f.up*cos(alpha)+f.forward*sin(alpha);
            Axis drag=f.up*sin(alpha)-f.forward*cos(alpha);
            if(mode!=5)plot.line(p,p+lift*std::clamp(a.lift*.008,-3.,3.),.019,cyan,true);
            if(mode==2||mode==5)plot.line(p,p+drag*std::clamp(a.drag*(mode==5?.135:.08),-3.,3.),mode==5?.025:.014,amber,true);
        }else if(mode==3){
            double alpha=a.alpha-ship::incidence(y);
            Axis from=f.forward*cos(alpha)-f.up*sin(alpha);
            plot.line(p+from*1.5,p+from*.26,.016,amber,true);
        }else if(mode==4){
            plot.line(p,p+Axis{0,0,std::clamp(a.wind*.65,-3.,3.)},.018,a.wind>=0?cyan:pink,true);
        }
    }
    if(mode<=2){
        auto p=at(-3.816+lak17::dx,0,lak17::tailZ+lak17::dz);
        plot.line(p,p+f.up*std::clamp(f.tailLift*.009,-2.5,2.5),.021,pink,true);
        auto q=at(-3.709+lak17::dx,0,.84+lak17::dz);
        plot.line(q,q+f.right*std::clamp(f.finForce*.009,-2.5,2.5),.021,pink,true);
    }
}
