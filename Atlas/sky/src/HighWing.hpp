#pragma once
// Included by AirModels.hpp after Shape and the cockpit instruments.
// Both airborne and visiting aircraft use the same contact heights.
namespace airside::highwing {
struct Body {double y,width,bottom,sill,top,rake;};
constexpr Body loft[]={
    {-5.783,.037,.014,.114,.196,0},
    {-5.242,.079,-.045,.117,.231,0},
    {-4.097,.148,-.093,.115,.287,0},
    {-2.153,.336,-.248,.096,.317,0},
    {-1.627,.424,-.347,.108,.36,.071},
    {-1.291,.492,-.416,.109,.435,.206},
    {-.887,.541,-.474,.106,.645,.171},
    {-.604,.559,-.495,.099,.684,.038},
    {-.157,.577,-.491,.099,.692,-.002},
    {.281,.566,-.48,.102,.681,-.018},
    {.726,.547,-.46,.109,.666,-.147},
    {1.179,.511,-.429,.119,.387,-.152},
    {1.373,.49,-.404,.104,.309,-.032},
    {1.932,.431,-.37,.074,.251,0},
    {2.191,.398,-.326,.037,.224,0},
    {2.289,.343,-.303,.026,.145,0}
};
constexpr int last=int(std::size(loft))-1;
inline V point(int i,double s,int k){
    auto b=loft[i];
    constexpr double x[]={0.,.457,.741,.933,.987,1.,.986,.931,.837,.636,.372,0.};
    constexpr double z[]={0.,.027,.074,.221,.533,1.,.447,.838,.938,.984,.998,1.};
    bool top=k>5;
    double v=z[k],h=top?b.sill+(b.top-b.sill)*v:b.bottom+(b.sill-b.bottom)*v;
    double t=top?v:0.;
    double w=x[k];
    if(i<=4||i>=13){
        double round=std::sqrt(std::max(.0,1.-(top?v*v:(1.-v)*(1.-v))));
        w=w*.46+.54*round;
    }
    return {s*w*b.width,b.y+t*b.rake,h};
}
inline void frame(Shape a,int level,Paint accent){
    constexpr Paint line{49,56,61},roof{229,231,223},beige{205,207,200};
    for(double s:{-1.,1.}){
        int l=0;
        for(int j=1;j<=last;++j){
            if(level==0&&(j==1||j==3||j==5||j==7||j==9||j==12||j==14))continue;
            int k=0;
            for(int q=1;q<=11;q++){
                if(level==0&&(q!=2&&q!=4&&q!=5&&q!=7&&q!=11))continue;
                if(level==1&&(q==1||q==6||q==9))continue;
                bool window=q>5&&((j>=6&&j<=10&&q<=7)||(j==11&&q<=11));
                bool bright=q==5;
                Paint body=window?a.acrylic(tone(glass,.641+.049*q)):bright?accent:q<=2?beige:roof;
                V p=point(l,s,k),b=point(j,s,k),c=point(j,s,q),d=point(l,s,q);
                auto normal=[&](int i,int h){
                    V vertical=point(i,s,std::min(h+1,11))-point(i,s,std::max(0,h-1));
                    if(h==0||h==11)vertical.z=0.;
                    V fore=point(std::min(last,i+1),s,h)-point(std::max(0,i-1),s,h);
                    return fore.cross(vertical).unit()*s;
                };
                if(level==0){a.face(p,b,c,d,body,{s,.117,q>5?.57:-.57});}
                else{
                    V n0=normal(l,k),n1=normal(j,k),n2=normal(j,q),n3=normal(l,q);
                    auto put=[&](V p,V n){
                        if(window&&a.glazing)a.lightVertex(p,n,{.127f,.223f,.262f},5.5f);
                        else a.v(p,a.basis.rotate(n).unit(),body);
                    };
                    bool facing=(a.at(p)-a.viewer).dot(a.basis.rotate(n0+n1+n2+n3))<0.;
                    if(!(window&&a.glazing)||facing){
                        put(p,n0);put(b,n1);put(c,n2);
                        put(p,n0);put(c,n2);put(d,n3);
                    }
                }
                k=q;
            }
            if(level){
                // The cowl and tail have a finer secondary cheat line.
                auto belt=[&](int i,double lower){
                    V p=point(i,s,4)*lower+point(i,s,5)*(1.-lower);
                    return p+V{.011*s,0,0};
                };
                if(j<14)a.face(belt(l,.752),belt(j,.752),belt(j,.618),belt(l,.618),snow,{s,0,0});
                if(j==5||j==7||j==10||j==11){
                    int through=j==11?11:8;
                    for(int t=5;t<through;t++){
                        V p=point(j,s,t),q=point(j,s,t+1);
                        a.beam(p,q,j==10?.028:.018,j==10?.029:.019,j==7?line:snow,5);
                    }
                }
                if(level==2&&j>5&&j<12){
                    V p=point(l,s,5),q=point(j,s,5);
                    a.beam(p,q,.011,.011,line,4);
                }
            }
            l=j;
        }
        for(int i:{0,last}){
            V centre{0,loft[i].y,loft[i].sill};
            for(int k=0;k<11;k++){
                V p=point(i,s,k),q=point(i,s,k+1);
                a.tri(p,q,centre,i?roof:beige,{0,i?1.:-1.,0.});
            }
        }
        if(!level)continue;
        for(int i:{7,10}){
            int k=2;
            for(int j=3;j<=5;j++){
                V p=point(i,s,k)+V{s*.004,0,0},q=point(i,s,j)+V{s*.004,0,0};
                a.beam(p,q,.008,.008,trim,4);
                k=j;
            }
        }
        V grip{.571*s,-.558,.035};
        a.beam(grip,grip+V{0,.146,0},.015,.014,steel,5,true);
        if(level==2){
            a.beam({.431*s,-.571,-.447},{.474*s,.604,-.401},.015,.015,trim,5);
            a.beam({.568*s,.661,-.198},{.568*s,.661,.103},.011,.014,light,5);
            a.beam({.454*s,1.631,-.019},{.42*s,1.982,-.02},.01,.01,steel,4);
        }
    }
}
inline void wing(Shape a,double s,int level,Paint accent){
    auto at=[&](double x,double v,double u){
        double k=std::clamp((x-2.785)/2.68,0.,1.),tip=std::clamp((x-5.28)/.22,0.,1.);
        double chord=1.623-.511*k-tip*.114;
        return V{x*s,.643-.118*k-.102*tip-chord*v,
                 .599+x*.031+u*chord+.032*(.32-v)+.026*tip};
    };
    const double rib[]={0.,2.785,3.324,5.303,5.5};
    const double top[][2]={{0.,0.},{.022,.033},{.091,.063},{.297,.079},{.574,.066},
        {.736,.038},{.758,.035},{1.,.004},{.471,-.024},{.177,-.034},{.024,-.022},{0.,0.}};
    int p=0;
    for(int j=1;j<5;j++){
        if(j==2&&!level)continue;
        if(j==3&&!level)continue;
        auto v=[&](int i,int k){return at(rib[i],top[k][0],top[k][1]);};
        int l=0;
        for(int k=1;k<=11;k++){
            if(level<2&&k!=3&&k!=7&&k!=9&&k!=11)continue;
            auto c=j==4&&level?accent:k==6&&level==2?trim:k>=8?cream:snow;
            a.face(v(p,l),v(j,l),v(j,k),v(p,k),c,{0.,0.,k<8?1.:-1.});
            if(j==4)a.tri(v(j,l),v(j,k),at(rib[j],.329,.011),c,{s,0.,0.});
            l=k;
        }
        p=j;
    }
    V base{.461*s,.222,-.354},end=at(3.314,.303,-.019);
    // Single lift strut with a narrow, flattened chord.
    auto mount=base+V{0.,-.127,0.},cap=end+V{0.,-.107,0.};
    a.face(base,end,cap,mount,cream,{s,0.,-1.});
    if(level){
        a.beam(base,end,.024,.017,cream,6);
        a.beam(mount,cap,.017,.011,light,5);
        a.beam(at(2.791,.74,.041),at(2.78,1.,.006),.008,.007,trim,4);
        a.beam(at(.3,.743,.043),at(5.303,.743,.041),.006,.006,trim,4);
        a.beam(at(5.488,.274,.033),at(5.513,.274,.031),.041,.032,s<0?red:Paint{58,119,83},6,true);
        if(level==2){
            V p=at(.956,.244,.082);
            a.beam(p,p+V{0,0,.023},.076,.076,red,8,true);
            if(s<0.){
                p=at(2.532,.137,-.026);
                a.beam(p,p-V{0,.03,.19},.019,.012,steel,5);
                a.beam(p-V{0,.031,.19},p+V{0,.174,-.194},.016,.009,steel,5);
            }
            for(double u:{1.,2.527,3.41,5.024}){
                V q=at(u,.758,-.022);
                a.beam(q,q-V{0.,.132,.018},.025,.018,steel,5);
            }
        }
    }
}
inline void tailplane(Shape a,double s,int level,Paint accent){
    // Stabiliser and divided elevator, slightly cambered with a square
    // tip and a leading-edge fillet into the tapered tail cone.
    auto h=[&](int k,double u,double z){return V{s*(k?1.769:0.),(k?-4.603:-4.227)-u*(k?.864:1.178),.108+k*.019+z};};
    a.face(h(0,0,0),h(1,0,0),h(1,.33,.04),h(0,.33,.069),snow,{0,0,1});
    a.face(h(0,.33,.069),h(1,.33,.04),h(1,1,0),h(0,1,0),snow,{0,0,1});
    a.face(h(0,0,0),h(1,0,0),h(1,1,0),h(0,1,0),cream,{0,0,-1});
    a.tri(h(1,0,0),h(1,.33,.04),h(1,1,0),snow,{s,0,0});
    struct Section {double z,le,te,w;};
    Section sections[]={{.073,-3.61,-5.773,.071},{.365,-4.247,-5.755,.065},
                        {1.312,-4.914,-5.721,.044},{1.502,-5.028,-5.69,.031}};
    auto fin=[&](int k,double u){
        auto b=sections[k];
        return V{s*b.w*std::min(3.*u,1.5-1.5*u),b.le+(b.te-b.le)*u,b.z};
    };
    for(int k=0;k<3;k++){
        for(double t:{0.,.334,.667}){
            double u=t>.5?1.:t>.1?.667:.334;
            a.face(fin(k,t),fin(k,u),fin(k+1,u),fin(k+1,t),k==2?accent:snow,{s,0,0});
        }
    }
    if(level){
        a.beam(h(0,.649,.038),h(1,.652,.027),.008,.007,trim,4);
        for(int i=0;i<3;i++)a.beam(fin(i,.667),fin(i+1,.667),.008,.006,trim,4);
        V off{s*.009,0.,0.};
        for(double t:{.08,.334}){
            double u=t>.2?.949:.334;
            auto at=[&](double q,double step){
                double v=.566+.252*q+step;
                return fin(1,q)*(1.-v)+fin(2,q)*v+off;
            };
            a.face(at(t,0.),at(u,0.),at(u,.108),at(t,.108),accent,{s,0.,0.});
        }
        if(level==2&&s>0){
            a.beam({0.,-5.296,1.468},{0.,-5.296,1.529},.046,.052,light,7);
            a.beam({0.,-5.296,1.528},{0.,-5.296,1.58},.052,.035,red,7,true);
        }
    }
}
inline void gear(Shape a,double s,int level){
    V hub{1.198*s,-.462,-1.012};
    a.wheel(hub,.186,.069,level==2?12:level?8:5);
    V p{.324*s,-.316,-.358},q=hub-V{.088*s,0.,0.};
    a.beam(p,q,.062,.032,steel,level==2?8:4);
    if(level){
        a.beam(q,hub,.088,.054,steel,6,true);
        a.beam({.446*s,.216,-.417},{.663*s,.197,-.568},.026,.019,steel,6);
        V b{.663*s,.197,-.568};
        a.beam(b-V{0.,.13,0.},b+V{0.,.138,0.},.028,.028,ink,4);
        a.beam(hub+V{.071*s,0.,0.},hub+V{.083*s,0.,0.},.075,.062,light,level==2?9:6,true);
    }
}
inline void engine(Shape a,int level,Paint accent,double angle){
    V nose{0.,1.677,-1.042};
    a.beam({0.,1.62,-.257},nose,.059,.032,steel,6);
    a.wheel(nose,.156,.049,level==2?12:level?8:5);
    if(level)for(double s:{-1.,1.}){
        V c{.063*s,1.676,-1.041};
        a.beam(c,{.054*s,1.651,-.877},.017,.027,light,5);
        a.beam({.067*s,2.301,.051},{.279*s,2.301,.047},.057,.044,ink,7,true);
        a.beam({.295*s,1.97,-.28},{.311*s,1.904,-.448},.029,.023,steel,7,true);
    }
    V hub{0.,2.333,-.086};
    int sides=level==2?16:level?10:6;
    a.beam(hub-V{0.,.057,0.},hub+V{0.,.077,0.},.146,.149,accent,sides);
    a.beam(hub+V{0.,.077,0.},hub+V{0.,.166,0.},.149,.103,accent,sides);
    a.beam(hub+V{0.,.166,0.},hub+V{0.,.195,0.},.103,0.,accent,sides);
    if(a.glazing){rotation(a,hub,.934,2,angle,2260.);return;}
    if(!level)return;
    for(double s:{-1.,1.}){
        V tip{std::sin(angle)*s,0.,std::cos(angle)*s};
        a.beam(hub+tip*.129,hub+tip*.371,.033,.061,ink,6);
        a.beam(hub+tip*.371,hub+tip*.838,.061,.031,ink,6);
        a.beam(hub+tip*.837,hub+tip*.934,.031,.024,light,6,true);
    }
}
}
namespace airside {
inline void tourer(Shape a,int detail,Paint accent,double angle){
    if(a.glazing)powerCabin(a,true);
    highwing::frame(a,detail,accent);
    for(double s:{-1.,1.}){
        highwing::wing(a,s,detail,accent);
        highwing::tailplane(a,s,detail,accent);
        highwing::gear(a,s,detail);
    }
    highwing::engine(a,detail,accent,angle);
}
}
