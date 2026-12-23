#pragma once
// The bulkhead hook sits behind a pair of flexible rubber lips. Only
// the cable's eye emerges through the slot while the tow is connected.
namespace coupling {
inline A rim(double x,int s){
    return ring(x).at(pi-(pi-doorEdge)/doorRows,s);
}
inline void surround(Builder& b){
    for(int s:{-1,1}){
        A a=rim(hookRear,s),c=rim(hookFront,s),lift{0,0,.026};
        b.panel(a,c,c+lift,a+lift,{0,-double(s),0},soot);
        b.tube(a,c,.0013,white,9);
        b.panel(a+lift,c+lift,c+lift-A{0,c.y,0},a+lift-A{0,a.y,0},{0,0,-1},soot*.42);
        for(int end:{-1,1}){
            double x=end<0?hookRear:hookFront;
            A edge=rim(x,s),flat{x,0,ring(x).keel};
            b.panel(flat,edge,edge+lift,flat+lift,{-double(end),0,0},soot);
            b.tube(flat,edge,.0014,white,9);
        }
    }
}
inline void covers(Builder& b){
    const auto& tow=b.f.tow;
    double flex=tow.engaged()?1.:tow.detached<0.?0.:std::clamp(1.-(b.f.time-tow.detached)/.076,0.,1.);
    flex*=flex*(3.-2.*flex);
    constexpr A rubber{.123,.127,.131};
    // Anchor the outer edges to the mould. The inner edges bow out
    // around the cable eye and close once it has left the fuselage.
    constexpr double row[]={-.051,-.038,-.025,-.016,-.009,0.,.009,.016,.025,.038,.044};
    constexpr double across[]={0.,.16,.52,.84,.954,1.};
    constexpr int rows=sizeof(row)/sizeof(double),cols=sizeof(across)/sizeof(double);
    for(int s:{-1,1}){
        A p[rows][cols];
        for(int i=0;i<rows;i++){
            double x=lak17::hookX+row[i];
            A edge=rim(x,s);
            double keel=ring(x).keel;
            double load=flex*sq(std::max(0.,1.-sq(row[i]/.028)));
            double seam=s*(.00077+.0056*load);
            for(int j=0;j<cols;j++){
                double q=across[j],k=1.-q;
                double z=keel+k*k*(edge.z-keel)-.0011-.0022*q*(2.-q)-.0087*load*q*q;
                if(j==cols-1)z+=.0012; // turned edge
                p[i][j]={x,edge.y*k+seam*q,z};
            }
        }
        Vertex last[cols];
        for(int i=0;i<rows;i++){
            Vertex old{},prev{};
            for(int j=0;j<cols;j++){
                A along=p[std::min(rows-1,i+1)][j]-p[std::max(0,i-1)][j];
                A cross=p[i][std::min(cols-1,j+1)]-p[i][std::max(0,j-1)];
                A n=along.cross(cross).unit()*s;
                auto v=b.point(p[i][j],n,rubber*(j==cols-1?.46:j==cols-2?1.21:j==0?.75:1.));
                if(i&&j)b.quad(old,last[j],v,prev);
                if(i)old=last[j];
                last[j]=prev=v;
            }
            if(i){
                A a=p[i-1][cols-1],c=p[i][cols-1],up{0,0,.003};
                b.panel(a,c,c+up,a+up,{0,-double(s),0},soot);
            }
            if(i==0||i==rows-1)for(int j=1;j<cols;j++){
                A a=p[i][j-1],c=p[i][j],up{0,0,.0037};
                b.panel(a,c,c+up,a+up,{i?1.:-1.,0,0},rubber*.73);
            }
        }
    }
    if(tow.engaged()){
        // Lower end matches towing::hook, including the drawing offset
        // applied in drawAircraft. There is no exposed hook after release.
        A eye{lak17::hookX,0,-.277};
        b.tube(eye,eye+A{0,0,.025},.0055,steel*.56,10);
    }
}
} // namespace coupling

inline void boomProbe(Builder& b){
    // The straight shank is vertical in the drawing frame. Only the
    // slotted head ahead of the ferrule tilts towards the cockpit.
    A base{lak17::teX,0,ring(lak17::teX).top};
    A tip=A{.475,0,1}.unit();
    auto at=[&](double d){return base+A{0,0,d};};
    b.oval(base,{.024,.017,.008},gel,16);
    b.tube(base,at(.013),.0108,midnight,16);
    b.tube(at(.012),at(.032),.0083,steel,14);
    b.tube(at(.026),at(.038),.0065,midnight,14);
    b.tube(at(.038),at(.229),.0040,{.135,.175,.204},12);
    b.tube(at(.225),at(.231),.0045,steel,12);
    A top=at(.229);
    b.oval(top,{.0039,.0039,.0041},steel,12);
    b.tube(top,top+tip*.068,.0037,steel,12);
    b.oval(top+tip*.068,{.0037,.0037,.0015},steel,12);
    for(double d:{.049,.058})b.tube(top+tip*d,top+tip*(d+.00135),.00381,soot,10);
}
