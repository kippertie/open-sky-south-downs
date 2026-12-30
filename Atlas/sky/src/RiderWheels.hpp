// A motorcycle's tyres are much narrower than a car's. A rounded
// section, a visibly open wheel and separate forks do most of the work.
inline void Pair::wheels(int sign){
    const bool front=sign>0;
    const V p=wheel(sign);
    const double r=p.z;
    const double half=cycle?(type==Mountain?.029:drop?.016:.021):
        scoot?(front?.055:.065):type==Adventure?(front?.045:.075):type==Commuter||type==Classic?.054:front?.06:.091;
    const double bead=cycle?r-(type==Mountain?.051:.037):
        scoot?(front?.178:.165):type==Adventure?(front?.267:.229):type==Classic?.241:.216;
    const int n=quality(12,14,16,24);
    auto point=[&](double j,double radius,double y){
        double t=M_PI*2.*j;
        return p+V{std::sin(t)*radius,y,-std::cos(t)*radius};
    };
    auto ring=[&](double a,double b,double y,double z,P c,float material){
        for(int i=0;i<n;i++){
            double u=double(i)/n,v=double(i+1)/n;
            polygon(point(u,a,y),point(v,a,y),point(v,b,z),point(u,b,z),c,material);
        }
    };
    if(lod==0){
        ring(r,cycle?r-.054:bead*.907,0.,0.,rubber,blacktop);
        if(!cycle){
            V a{0,half,0.};
            ring(r,r,-.554*half,.554*half,tyre,blacktop);
            rod(p-a,p+a,.085,rail,steel,3,true);
        }
        return;
    }
    if(lod==1){
        if(cycle)ring(r,bead-.018,0.,0.,rubber,blacktop);
        else{
            ring(r,r,-.428*half,.428*half,tyre,blacktop);
            for(double s:{-1.,1.})ring(r,bead*.956,s*half*.428,s*half*.843,rubber,blacktop);
        }
    }else if(lod==2){
        double shoulder=r-(cycle?half:.53*(r-bead));
        for(double s:{-1.,1.}){
            ring(r,shoulder,0.,s*half,tyre,blacktop);
            ring(shoulder,bead-.012,s*half,s*half*.771,rubber,blacktop);
        }
        ring(bead-.012,bead-.012,-.771*half,.771*half,rail,steel);
    }else{
        auto cover=[&](double t,double v){
            double q=(v-.5)*M_PI;
            V radial=V{std::sin(2*M_PI*t),0.,-std::cos(2*M_PI*t)};
            double shoulder=cycle?half:.59*(r-bead);
            V z=radial*(r-shoulder*(1.-std::cos(q)))+V{0.,half*std::sin(q),0.};
            return Point{p+z,(radial*std::cos(q)+V{0.,std::sin(q),0.}).unit()};
        };
        surface(cover,n,lod==3?4:2,tyre,blacktop);
        for(double s:{-1.,1.}){
            if(!cycle)ring(r-.59*(r-bead),bead,s*half,s*half*.817,rubber,blacktop);
            else ring(r-half,bead,s*half,s*.012,rubber,blacktop);
            ring(bead,bead-(cycle?.021:.018),s*(cycle?.012:.817*half),s*(cycle?.013:.785*half),
                type==Classic||drop?tin:rim,steel);
        }
        ring(bead-(cycle?.021:.018),bead-(cycle?.021:.018),cycle?-.013:-.785*half,
            cycle?.013:.785*half,hub,steel);
    }
    double tube=cycle?.044:half+.017;
    if(lod>=2)rod(p-V{0,tube,0},p+V{0,tube,0},cycle?.024:.049,hub,steel,quality(3,4,6,8),true);
    if(lod==1){
        for(int i=0;i<(cycle?2:3);i++){
            const double u=cycle?.09+i*.25:.048+i/6.;
            link(point(u,bead,0.),point(u+.5,bead,0.),cycle?.004:.016,cycle?hub:rim,steel,3);
        }
        return;
    }
    bool wire=cycle||type==Classic||type==Adventure;
    int spokes=wire?(lod==3?(cycle?24:28):8):type==Tourer?7:5;
    for(int k=0;k<spokes;k++){
        double j=double(k)/spokes;
        if(wire){
            V a=point(j+(k%2?.053:-.053),cycle?.012:.034,(k%2?-1.:1.)*tube*.67);
            V b=point(j,bead-.012,0.);
            link(a,b,cycle?(lod==3?.00148:.0025):.0033,type==RoadCycle?hub:rail,steel,3);
        }else{
            double d=scoot||type==Commuter?.018:.013;
            V q=point(j,.024,0),v=point(j+.061,bead-.016,0);
            taper(q,v,d*1.8,d,hub,steel,lod==3?5:3,false,1.62);
            if(lod==3&&type!=Classic)link((q+v)*.5,point(j-.005,bead-.016,0),.011,rim,steel,4);
        }
    }
    if(lod>=3&&!cycle){
        double disc=front?.138:.111;
        for(double s:{-1.,1.}){
            if(s>0&&(!front||scoot||type==Classic||type==Commuter))continue;
            double y=s*(half*.806+.015);
            ring(disc,disc*.588,y,y,rail,steel);
            for(int i=0;i<5;i++)link(point(i*.2,.034,y),point(i*.2+.051,disc*.64,y),.012,hub,steel,3);
            for(int i=0;i<9;i++){
                double t=i/9.;
                tri(point(t,disc*.727,y+s*.002),point(t+.031,disc*.83,y+s*.002),
                    point(t+.063,disc*.757,y+s*.002),coal,blacktop);
            }
            box(p+V{front?-.095:.086,y,.061},{.033,.018,.059},type==Sports?cherry:bump,steel);
        }
    }
}

