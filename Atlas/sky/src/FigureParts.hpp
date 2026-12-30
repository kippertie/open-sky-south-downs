#pragma once
#include "PlacesGeometry.hpp"
namespace activity::places {
// A small section editor for cloth, exposed joints and shoes. Construct
// sections before applying the scene transform. Adjacent rings reuse the
// same normals, even at a change of material.
inline void softPanel(Shape& m,V a,V b,V c,V d,V na,V nb,V nc,V nd,Colour paint){
    auto put=[&](V p,V normal){m.v(p,m.basis.rotate(normal).unit(),paint);};
    put(a,na);put(b,nb);put(d,nd);
    put(d,nd);put(b,nb);put(c,nc);
}
struct ProfileBand {
    double t,width,height;
    double shift=0.;
};
inline void figurePart(Shape& m,V a,V b,V widthAxis,Colour paint,int sides,
                       std::initializer_list<ProfileBand> rings){
    V delta=b-a;
    const double length=delta.length();
    if(length<1.e-6)return;
    V forward=delta*(1./length),high=forward.cross(widthAxis);
    if(high.dot(high)<1.e-5)high=forward.cross(std::abs(forward.y)<.7?V{0,1,0}:vertical);
    high=high.unit();
    V width=high.cross(forward);
    struct Sample {V position,normal;};
    Sample pairs[2][16];
    auto* row=rings.begin();
    const int count=int(rings.size());
    sides=std::clamp(sides,4,16);
    const double cs=std::cos(pi*2/sides),sn=std::sin(pi*2/sides);
    auto put=[&](const Sample& x){m.v(x.position,x.normal,paint);};
    for(int j=0;j<count;++j){
        auto& r=row[j];auto& l=row[j?j-1:0];auto& h=row[j+1<count?j+1:j];
        auto* ring=pairs[j&1];auto* last=pairs[1-(j&1)];
        V p=a+delta*r.t+high*r.shift;
        double x=1.,z=0.;
        for(int k=0;k<sides;k++){
            V tangent=high*(r.height*x)-width*(r.width*z);
            V span=delta*(h.t-l.t)+width*((h.width-l.width)*x)+high*((h.height-l.height)*z+h.shift-l.shift);
            V norm=m.basis.rotate(tangent.cross(span)).unit();
            ring[k]={p+width*(r.width*x)+high*(r.height*z),norm};
            const double q=x*cs-z*sn;
            z=x*sn+z*cs;x=q;
        }
        if(j)for(int k=0;k<sides;++k){
            int l=k+1==sides?0:k+1;
            put(last[k]);put(last[l]);put(ring[k]);
            put(last[l]);put(ring[l]);put(ring[k]);
        }
    }
}
// One continuous strip for a jointed limb. Both segments meet at a
// bisector ring on the elbow or knee. In the simpler figures this is
// cheaper than plugs over cut-off tubes and closes the joint in profile.
struct LimbSkin {
    Shape& shape;
    struct Edge {V point,normal;};
    Edge strip[2][8];
    int sides,index=0;
    V across;
    LimbSkin(Shape& a,int n,V direction):shape(a),sides(n),across(direction){}
    void close(V centre,V normal,Colour dye){
        if(!index)return;
        const auto* last=strip[(index-1)&1];
        for(int i=0;i<sides;i++)shape.tri(last[i].point,last[(i+1)%sides].point,centre,dye,normal);
    }
    void ring(V c,V axis,double r,double deep,Colour dye){
        V high=axis.cross(across);
        if(high.dot(high)<1.e-6)high=axis.cross(std::abs(axis.y)>.7?V{0,0,1}:V{0,1,0});
        high=high.unit();
        across=high.cross(axis).unit();
        Edge* row=strip[index&1];
        Edge* prev=strip[(index+1)&1];
        double x=1.,y=0.,cs=std::cos(2.*pi/sides),sn=std::sin(2.*pi/sides);
        for(int i=0;i<sides;i++){
            V p=across*x,q=high*y;
            row[i]={c+p*r+q*deep,shape.basis.rotate(p+q).unit()};
            const double t=x*cs-y*sn;y=x*sn+y*cs;x=t;
        }
        if(index++)for(int i=0;i<sides;i++){
            int j=i+1==sides?0:i+1;
            auto put=[&](const Edge& e){shape.v(e.point,e.normal,dye);};
            put(prev[i]);put(prev[j]);put(row[i]);
            put(prev[j]);put(row[j]);put(row[i]);
        }
    }
};

inline void fabricOval(Shape& m,V centre,V axis,V across,double length,double width,
                       double depth,Colour colour,int sides){
    const V d=axis.unit()*length;
    figurePart(m,centre-d,centre+d,across,colour,sides,
        {{0.,width*.033,depth*.033},{.108,width*.616,depth*.616},{.327,width*.952,depth*.952},
         {.584,width,depth},{.866,width*.704,depth*.704},{1.,width*.033,depth*.033}});
}
inline void figureHand(Shape& a,V hand,V direction,double size,double side,Colour skin,Colour edge,
                       bool glove,bool grip,bool extended,int lod){
    const double k=size*(glove?1.235:1.);
    const V finger=direction.unit();
    V inward{-side,0.,0.};
    if(std::abs(finger.x)>.91)inward=V{.0,-.68,-.74};
    const V spread=finger.cross(inward).unit()*side;
    V palm=spread.cross(finger).unit()*side;
    const Colour c=glove?white:skin;
    if(lod<2){
        a.beam(hand-finger*(.054*k),hand+finger*(.061*k),.032*k,.035*k,c,6,true);
        return;
    }
    // The centre of the hand is also the contact point of the prop.
    // When closed, curl the fingertips around this point.
    V origin=hand-palm*((grip?.024:.003)*k);
    V heel=hand-finger*(.066*k);
    figurePart(a,heel,origin+finger*(.024*k),spread,c,8,
        {{-.17,.019*k,.013*k},{.16,.031*k,.023*k},{.53,.039*k,.026*k},
         {.902,.043*k,.019*k},{1.077,.041*k,.015*k},{1.153,.004*k,.004*k}});
    if(glove){
        a.beam(heel,heel+finger*(.029*k),.039*k,.042*k,edge,8,true);
        fabricOval(a,origin-palm*(.024*k),finger,spread,.045*k,.038*k,.013*k,white,8);
    }
    constexpr double lengths[]={.058,.071,.077,.070};
    for(int i=0;i<4;i++){
        double offset=(i-1.5)*.0191*k;
        V base=origin+spread*offset+finger*(.018*k);
        V dist=finger*(grip?.48:extended?.985:.91)+palm*(grip?.874:extended?.058:.361)+
               spread*((i-1.5)*(extended?.104:.012));
        V tip=finger*(grip?-.72:extended?.978:.647)+palm*(grip?.62:extended?.176:.767);
        const double h=lengths[i]*k;
        double r=(glove?.0119:.0103)*k*(i?.963:.859);
        V mid=base+dist*(h*.523),end=mid+tip*(h*.475);
        a.beam(base-finger*(.006*k),mid+dist*(.004*k),r,r*.886,c,5);
        a.beam(mid-tip*(.004*k),end,r*.905,r*.666,glove?tone(c,.934):c,5,true);
    }
    const V knuckle=origin+spread*(.033*k)-finger*(.029*k);
    const V pivot=knuckle+(spread*.023+palm*.024+finger*.015)*k;
    const V tip=pivot+(palm*(grip?.022:.016)+finger*.032-spread*(grip?.021:.004))*k;
    a.beam(knuckle,pivot,.018*k,.013*k,c,6);
    a.beam(pivot-finger*(.007*k),tip,.014*k,.01*k,c,6,true);
}
inline void figureShoe(Shape& a,V foot,double size,double wide,double side,Colour shoe,Colour sole,
                       Colour trim,bool field,bool athletic){
    // In this local frame +Y is forward. Negative X makes the instep
    // rise above the sole. The sole touches the ground 69 mm below ankle.
    V forward=V{side*.119,.994,0}.unit(),across=V{-forward.y,forward.x,0};
    V b=foot-forward*(.072*size),tip=foot+forward*(.193*size);
    const V down=vertical*(.052*size);
    figurePart(a,b,tip,across,shoe,10,{
        {-.033,.013*wide,.019*size,-.015*size},{.021,.043*wide,.053*size,-.008*size},
        {.195,.049*wide,.066*size,.005*size},{.314,.045*wide,.064*size,.001*size},
        {.484,.047*wide,.051*size,-.009*size},{.682,.057*wide,.037*size,-.021*size},
        {.833,.054*wide,.031*size,-.025*size},{.962,.037*wide,.024*size,-.024*size},
        {1.,.001*wide,.001*size,-.028*size}});
    figurePart(a,b-down,tip-down,across,sole,8,{
        {-.032,.029*wide,.013*size},{.037,.047*wide,.017*size},{.271,.051*wide,.016*size},
        {.47,.048*wide,.013*size,.003*size},{.694,.058*wide,.016*size},
        {.861,.055*wide,.016*size,.001*size},{.984,.036*wide,.012*size,.009*size},
        {1.012,.001*wide,.001*size,.013*size}});
    for(int i=0;i<4;++i){
        const V p=foot+(forward*(.025+.019*i)+vertical*(.055-.013*i))*size;
        a.beam(p-across*(.027*wide),p+across*(.027*wide)-forward*(.007*size),
            .0037*size,.0042*size,tone(shoe,athletic?.66:1.32),4);
    }
    if(field||athletic)for(double s:{-1.,1.}){
        const V p=foot+across*(s*.045*wide);
        a.beam(p-forward*.014*size,p+forward*(.058*size)-vertical*(.022*size),
            .006*size,.003*size,trim,5);
    }
}
// Each triangle of an icosahedron contributes a light hexagon and
// three portions of a dark pentagon. Shared cuts avoid detached decals.
inline void stitchedBall(Shape& a,V centre,double radius,Colour light){
    struct Piece{V p,q,r;bool patch;};
    static const auto panels=[]{
        constexpr double g=1.618033988749895;
        V points[12]{};
        int n=0;
        for(int i:{1,-1})for(int j:{1,-1}){
            points[n++]=V{double(i),j*g,0.}.unit();
            points[n++]=V{j*g,0.,double(i)}.unit();
            points[n++]=V{0.,double(i),j*g}.unit();
        }
        std::array<Piece,180> result{};
        int at=0;
        for(int i=0;i<12;i++)for(int j=i+1;j<12;j++)for(int k=j+1;k<12;k++){
            V p=points[i],q=points[j],r=points[k];
            if(p.dot(q)<.4||p.dot(r)<.4||q.dot(r)<.4)continue;
            if(p.cross(q).dot(r)<0.)std::swap(q,r);
            V centre=(p+q+r).unit();
            for(int step=0;step<3;++step){
                auto u=(p*2.+q).unit(),v=(p*2.+r).unit(),w=(q*2.+p).unit();
                result[at++]={p,u,v,true};
                result[at++]={v,u,centre,false};
                result[at++]={centre,u,w,false};
                auto t=p;p=q;q=r;r=t;
            }
        }
        return result;
    }();
    for(const auto& panel:panels){
        const auto shade=panel.patch?Colour{57,68,73}:light;
        for(auto p:{panel.p,panel.q,panel.r})a.v(centre+p*radius,a.basis.rotate(p).unit(),shade);
    }
}
} // namespace activity::places
