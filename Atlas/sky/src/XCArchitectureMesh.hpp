#pragma once
#include "XCArchitectureShape.hpp"
#include "AirModels.hpp"
#include "Ridge.hpp"

// Distinctive silhouettes at flying distance. Repeated tracery, cornices,
// buttresses and secondary braces are confined to the near page layer.
namespace xc::architecture {
struct Mason {
    using V=Axis;
    using Paint=Vec3;
    static constexpr double pi=airside::pi;
    static constexpr V up{0,0,1};
    static constexpr Paint masonry[]={{156,152,141},{183,168,141},{143,101,83},{186,180,166},{156,100,86}};
    static constexpr Paint lead{93,98,101},glass{49,56,62};
    const Site& s;
    airside::Shape a;
    double l,w,h,top,foot;
    bool major;
    Paint stone,trim,roof;
    Mason(Mesh& dst,const Land& land,const Site& site):
        s(site),a{dst,airside::Frame({s.x,s.y,land.height(s.x,s.y)},-s.angle)},
        l(.5*s.length),w(.5*s.width),h(s.eave),top(s.high),foot(foundation(land,s,a.basis.o.z)),
        major(s.flags&Major),stone(airside::tone(masonry[s.palette],.96+.011*((s.seed>>2)%8))),
        trim(airside::tone(stone,1.13)),roof(s.palette==4?Paint{91,122,113}:airside::tone(lead,.83+.022*((s.seed>>8)%10))){}
    static V polar(int i,int n,double r,double z){
        double t=2*pi*(i+.5)/n;
        return {r*std::cos(t),r*std::sin(t),z};
    }
    // Preserve physical texture scale at different eave heights. As on
    // stock roofs the UV coordinates belong to the static masonry atlas.
    void finish(size_t start,V origin,V horizontal,V vertical,int material,double scale){
        V p=a.at(origin),u=a.basis.rotate(horizontal.unit()),v=a.basis.rotate(vertical.unit());
        for(size_t j=start;j<a.m.size();++j){
            auto& q=a.m[j];V d=airside::xyz(q.p)-p;
            q.n={float(.15+d.dot(u)/scale),float(.03-d.dot(v)/scale),float(material)};
            q.kind=1.5f;
        }
    }
    void panel(V p,V q,V r,V t,Paint paint,V normal,int tile=ridge::Flint,double scale=5.9,float shade=.77f){
        auto offset=a.m.size();a.face(p,q,r,t,paint,normal,shade);
        finish(offset,p,q-p,t-p,tile,scale);
    }
    void gable(V p,V q,V r,Paint paint,V normal,int tile=ridge::Flint,double scale=5.9){
        auto offset=a.m.size();a.tri(p,q,r,paint,normal);
        finish(offset,p,q-p,r-(p+q)*.5,tile,scale);
    }
    void side(V n,double r,double width,double bottom,double high,Paint colour){
        V p=n*r+up*bottom,v=up.cross(n)*width,d=up*(high-bottom);
        bool brick=s.palette==4||(s.kind==Keep&&(s.flags&Stone));
        panel(p-v,p+v,p+v+d,p-v+d,colour,n,brick?ridge::Brick:ridge::Flint);
    }
    template<class Use> void faces(Use use){
        for(double sign:{-1.,1.}){
            use(V{sign,0,0},l,w);
            use(V{0,sign,0},w,l);
        }
    }
    // A pair of pointed lights with a stone mullion. Keep depth at the
    // scale of real reveals, including on distant, tall belfries.
    void lancet(V n,double depth,double at,double bottom,double half,double height,bool fine,bool frameOnly=false){
        half=std::min(half,.46*height);
        V along=up.cross(n);
        auto opening=[&](double out,double low,double r,double high,Paint col){
            V m=n*out+along*at+up*low,t=up*(high-1.22*r),e=along*r;
            if(s.palette==4){
                e=e*.63;
                a.face(m-e,m+e,m+e+up*high,m-e+up*high,col,n);
                return;
            }
            a.face(m-e,m+e,m+e+t,m-e+t,col,n);
            a.tri(m-e+t,m+e+t,m+up*high,col,n);
        };
        if(fine)opening(depth+.055,bottom-.13,half*1.18,height+.36,trim);
        if(!frameOnly)opening(depth+.14,bottom,half,height,glass);
        if(fine){
            V m=n*(depth+.19)+along*at+up*bottom,e=along*(half*.059),t=up*(height-.54*half);
            a.face(m-e,m+e,m+e+t,m-e+t,trim,n);
            if(height>4.&&s.palette!=4)for(int i=1;i<=2;++i){
                V p=m+up*((height-half)*i/3.),u=along*half,v=up*.083;
                a.face(p-u,p+u,p+u+v,p-u+v,stone,n);
            }
        }
    }
    void rose(V n,double depth,double centre,double r,bool detail){
        V along=up.cross(n);
        auto around=[&](int j,double rad,double y){
            double angle=2.*pi*j/24.;
            return n*(depth+y)+up*centre+(along*std::cos(angle)+up*std::sin(angle))*rad;
        };
        for(int i=0;i<24;++i){
            if(!detail)a.tri(around(i,0.,.1),around(i,r,.1),around(i+1,r,.1),glass,n);
            else{
                a.face(around(i,r,.16),around(i,r+.39,.16),around(i+1,r+.39,.16),around(i+1,r,.16),trim,n);
                a.face(around(i,.33*r,.16),around(i,.38*r,.16),around(i+1,.38*r,.16),around(i+1,.33*r,.16),stone,n);
                if(i%2==0)a.beam(around(i,.25,.2),around(i,r,.2),.073,.105,trim,4);
            }
        }
    }
    void buttress(double x,double sign){
        // Rising arches from the aisle to the upper wall. They sit in
        // front of the dividing piers, leaving the lights unobstructed.
        double y=w*1.95;
        V lower{x,sign*y,h*.62},upper{x,sign*w,h*.87};
        double p=.38;
        a.box({x-p,sign*y-p,foot},{x+p,sign*y+p,lower.z+.79},stone,false);
        a.box({x-.54,sign*y-.54,foot},{x+.54,sign*y+.54,.43*h},trim,false);
        a.beam(lower+up*.79,lower+up*2.35,.53,0.,trim,4);
        for(int j=0;j<3;++j){
            auto profile=[&](int i){
                double f=i/3.;
                return lower+(upper-lower)*f-up*(.65*(1.-f)*(1.-f));
            };
            a.beam(profile(j),profile(j+1),.48,.48,trim,4);
        }
    }
    void strip(V n,double r,double half,double y,double z,double depth,Paint paint){
        V t=n*r+up*y,q=up.cross(n)*half,v=n*depth,d=up*z;
        a.face(t-q+v,t+q+v,t+q+v+d,t-q+v+d,paint,n);
        a.face(t-q+d,t-q+v+d,t+q+v+d,t+q+d,trim,up);
        a.face(t-q,t+q,t+q+v,t-q+v,paint,up*(-1.));
    }
    void nave(bool detail){
        bool arcade=s.kind==Cloister;
        bool chapel=s.flags&Stone;
        int count=std::clamp(int(std::round(l*2/(arcade?3.6:chapel?7.8:major?6.7:5.1))),2,26);
        double span=2.*l/count,light=chapel?.55*h:std::min((arcade?.68:.39)*h,major?7.2:3.7);
        for(double sign:{-1.,1.}){
            if(major)for(int i=0;i<count;++i){
                double x=-l+(i+.5)*span;
                lancet({0,sign,0},w,x,h-light-.92,std::min((arcade?.32:chapel?.31:.21)*span,.31*light),light,detail,detail);
            }
            if(s.flags&Rose)rose({sign,0,0},l,h-.36*w,.64*w,detail);
        }
        if(detail){
            for(double sign:{-1.,1.}){
                V n{0,sign,0};
                strip(n,w,l,h-.67,.29,.27,trim);
                for(int i=0;i<count;++i){
                    double x=-l+(i+.5)*span;
                    if(!major)lancet(n,w,x,h-light-.92,std::min(.21*span,.31*light),light,true);
                    if(i){
                        double b=x-.5*span,y=sign*w,p=arcade?.21:major?.46:.29;
                        a.box({b-p,y-p,foot},{b+p,y+p,h-.83},stone,false);
                        a.box({b-p-.065,y-1.7*p,foot},{b+p+.065,y+1.7*p,.61*h},trim,false);
                        if(s.flags&Aisled)buttress(b,sign);
                        if(chapel)a.beam({b,y,h-.91},{b,y,top},p*1.29,0.,trim,4);
                    }
                }
                V end{sign,0,0};
                double rise=top-h;
                double window=std::min(.74*h,1.6*w);
                if(!(s.flags&Rose))lancet(end,l,0.,h+.35*rise-window,.43*w,window,true);
                if(major){
                    if(!(s.flags&Rose)){
                        for(double v:{-.67,.67})lancet(end,l,w*v,h-.55*window-1.,.115*w,.55*window,true);
                    }
                    if(h>17.&&!(s.flags&Aisled)&&s.palette!=4){
                        for(double y:{-.86*w,.86*w}){
                            a.box({sign*l-.61,y-.45,foot},{sign*l+.61,y+.45,h+.48},trim,false);
                            a.beam({sign*l,y,h+.47},{sign*l,y,h+3.},.71,0.,stone,4);
                            a.box({sign*l-.87,y-.63,foot},{sign*l+.87,y+.63,.46*h},stone,false);
                        }
                        for(int i=-1;i<=1;++i)lancet(end,l,1.94*i,2.,.7,i?4.65:5.8,true);
                        strip(end,l,w,h*.42,.25,.32,trim);
                    }
                    if(!(s.flags&Rose))strip(end,l,w,h-.9,.25,.27,stone);
                }
            }
            a.beam({-l,0,top-.09},{l,0,top-.09},.15,.15,trim,6);
            return;
        }
        for(double sign:{-1.,1.}){
            side({0,sign,0},w,l,foot,h,stone);
            side({sign,0,0},l,w,foot,h,stone);
            gable({sign*l,-w,h},{sign*l,w,h},{sign*l,0,top},stone,{sign,0,0},s.palette==4?ridge::Brick:ridge::Flint);
            panel({-l,sign*w,h},{l,sign*w,h},{l,0,top},{-l,0,top},
                  roof,{0,sign,1},ridge::Slate,5.4,.94f);
        }
    }
    void brickTower(bool detail){
        // The restrained brick crossing at Guildford has a flat parapet
        // and a gilded weather vane, instead of the usual stone pinnacles.
        faces([&](V n,double r,double W){
            if(!detail)side(n,r,W,foot,h,stone);
            for(int i=-1;i<=1;++i)lancet(n,r,.42*W*i,.67*h,.14*W,.23*h,detail,detail);
            if(detail){
                strip(n,r,W+.23,h-.46,.27,.24,trim);
                strip(n,r,W+.15,h*.61,.25,.19,stone);
                for(double sign:{-1.,1.}){
                    V p=n*r+up.cross(n)*(sign*(W-.39)),e{.48,.48,0.};
                    a.box(p-e+up*foot,p+e+up*(h-.29),stone,false);
                }
            }
        });
        if(detail)return;
        panel({-l,-w,h},{l,-w,h},{l,w,h},{-l,w,h},roof,up,ridge::Zinc,6.,1.f);
        Paint gilt{241,188,72};
        a.beam(up*h,up*(top-.16),.19,.085,gilt,6);
        V base=up*(h+.54),tip=up*(top-.52);
        a.beam(base,tip,.63,.24,gilt,6,true);
        for(double sign:{-1.,1.}){
            V wing{1.45*sign,.54,top-.66};
            a.tri(base,tip,wing,gilt);a.tri(base,wing,tip,gilt);
        }
        a.beam(tip,up*top,.27,.19,gilt,6,true);
    }
    void dome(bool detail){
        bool drum=s.width>20.;
        int sides=drum?32:8;
        auto arch=[&](V n,double r,double sill,double half,double high){
            V t=up.cross(n);
            auto opening=[&](double out,double radius,Paint colour){
                V p=n*out+up*sill,v=up*(high-half),e=t*radius;
                a.face(p-e,p+e,p+e+v,p-e+v,colour,n);
                auto round=[&](int j){
                    double q=j*pi/8.;
                    return p+v+(t*std::cos(q)+up*std::sin(q))*radius;
                };
                for(int j=0;j<8;++j)a.tri(p+v,round(j),round(j+1),colour,n);
            };
            opening(r+.05,half+.18,trim);
            opening(r+.11,half,glass);
            V p=n*(r+.17)+up*sill,e=t*.058,v=up*high;
            a.face(p-e,p+e,p+e+v,p-e+v,stone,n);
            p=p+v*.53;e=t*half;v=up*.105;
            a.face(p-e,p+e,p+e+v,p-e+v,stone,n);
        };
        if(!drum)faces([&](V n,double r,double W){
            if(!detail)side(n,r,W,foot,h,stone);
            else{
                strip(n,r,W+.11,h-.6,.36,.26,trim);
                lancet(n,r,0.,1.,.52*W,.44*h,true);
            }
        });
        for(int i=0;i<sides;++i){
            V u=polar(i,sides,1.,0),v=polar(i+1,sides,1.,0),n=(u+v).unit();
            if(detail){
                double r=w*std::cos(pi/sides);
                if(drum){
                    if(i%2==0){
                        for(double d:{-.47,.47}){
                            V p=u*w+up.cross(u)*d;
                            a.beam(p+up*(.42*h),p+up*h,.32,.37,trim,7,true);
                            a.beam(p+up*(h-.92),p+up*h,.43,.46,trim,6,true);
                        }
                    }
                    for(double z:{.42*h,h-.62}){
                        V q=up*z,t=up*(z+.44);
                        a.face(u*(w+.49)+q,v*(w+.49)+q,v*(w+.49)+t,u*(w+.49)+t,trim,n);
                        a.face(u*w+t,u*(w+.49)+t,v*(w+.49)+t,v*w+t,stone,up);
                    }
                    arch(n,r,.49*h,.69,.32*h);
                    arch(n,r,.11*h,.64,.2*h);
                }else{
                    lancet(n,.945*r,0.,h+.105*(top-h),.94,.27*(top-h),true);
                    a.beam(u*w+up*h,u*w+up*(h+.45*(top-h)),.23,.27,trim,5);
                }
                continue;
            }
            if(drum)panel(u*w+up*foot,v*w+up*foot,v*w+up*h,u*w+up*h,stone,n);
            cupola(s,[&](int j,double p,double q,double low,double high){
                bool wall=j<=(drum?2:3)||j==7;
                panel(u*p+up*low,v*p+up*low,v*q+up*high,u*q+up*high,
                      wall?stone:roof,n,wall?ridge::Flint:ridge::Zinc,5.3,.94f);
                if(j==int(std::size(library))-2)
                    a.tri(u*q+up*high,v*q+up*high,up*high,lead,up);
                else if(!wall&&(!drum||i%2==0))a.beam(u*p+up*low,u*q+up*high,.082,.082,lead,4);
            });
        }
        if(!detail&&!drum)panel({-l,-w,h},{l,-w,h},{l,w,h},{-l,w,h},stone,up);
    }
    void parapet(){
        // Continuous cornices and the two columned palace fronts use
        // the same solid contact envelope as the crenellated wings.
        bool portico=s.kind==Hall&&(s.flags&Aisled);
        bool urns=s.kind==Hall&&(s.flags&Rose);
        if(portico){
            for(double sign:{-1.,1.}){
                double y=sign*w;
                V outward{0.,sign,0.};
                gable({-l,y,h},{l,y,h},{0.,y,top},trim,outward);
                panel({sign*l,-w,h},{sign*l,w,h},{0.,w,top},{0.,-w,top},roof,{sign,0,1},ridge::Zinc);
                strip(outward,w,l+.28,h-.85,.9,.75,trim);
                for(int i=0;i<6;++i){
                    V p{(i-2.5)*.36*l,sign*(w+.44),0.};
                    a.beam(p+up*foot,p+up*h,.62,.49,trim,8,true);
                }
            }
            return;
        }
        double rim=urns?h+.66:top;
        faces([&](V n,double r,double W){
            strip(n,r,W+.12,h-.35,.36,.32,trim);
            V p=n*(r-.18),v=up.cross(n)*(W+.02);
            a.face(p-v+up*h,p+v+up*h,p+v+up*rim,p-v+up*rim,stone,n);
            V q=p-n*.52;
            a.face(p-v+up*rim,p+v+up*rim,q+v+up*rim,q-v+up*rim,trim,up);
        });
        if(urns)for(double x:{-l+.71,l-.71})for(double y:{-w+.71,w-.71}){
            V p{x,y,h};
            a.beam(p,p+up*1.15,.55,.4,stone,6,true);
            a.beam(p+up*1.15,{x,y,top},.65,.19,trim,7,true);
        }
    }
    void tower(bool detail){
        bool spire=s.kind==Spire,keep=s.kind==Keep||s.kind==Hall,screen=s.kind==Screen;
        bool triple=screen&&(s.flags&Rose);
        if(!keep)faces([&](V n,double r,double W){
            if(triple&&n.x<-.5){
                // The three very tall arches of Peterborough's west front.
                for(int j=-1;j<=1;++j)lancet(n,r,j*.638*W,.32,.245*W,(j?.81:.85)*h,detail,detail);
                return;
            }
            int count=screen?std::max(1,int(W*.51)):W>5.7?3:2;
            double cell=1.54*W/count,pane=std::min(h*.27,major?10.2:5.6);
            for(int j=0;j<count;++j){
                double v=(j-.5*(count-1))*cell;
                lancet(n,r,v,h-pane-1.35,std::min(.29*cell,.26*pane),pane,detail,detail);
                if(major&&h>=25.)lancet(n,r,v,h*.66-pane*.87-1.,.235*cell,pane*.87,detail,detail);
            }
        });
        if(detail){
            faces([&](V n,double r,double W){
                strip(n,r,W+.16,h-.79,.34,.23,trim);
                if(!triple)strip(n,r,W+.09,h*.62-.18,.17,.15,stone);
                if(keep){
                    if(s.kind==Hall||h>17.){
                        int k=std::max(1,int(W/2.27));
                        for(int j=0;j<k;++j)for(int i=0;i<(h>=13.?2:1);++i){
                            double x=(2.*j+1.-k)*W/k,z=h*(i?.19:.57),height=std::min(3.32,.24*h);
                            V tangent=up.cross(n);
                            auto pane=[&](double r0,double low,double half,double rise,Paint colour){
                                V p=n*r0+up*low+tangent*x,e=tangent*half,v=up*rise;
                                a.face(p-e,p+e,p+e+v,p-e+v,colour,n);
                            };
                            pane(r+.07,z-.13,.79,height+.26,trim);
                            pane(r+.12,z,.65,height,glass);
                            pane(r+.16,z,.065,height,stone);
                            pane(r+.16,z+.62*height,.65,.13,stone);
                        }
                        return;
                    }
                    int k=std::max(1,int(W/1.27));
                    for(int j=0;j<k;++j)lancet(n,r,(2.*j+1.-k)*W/k,h*.66,.18,std::min(2.1,h*.19),false);
                    return;
                }
                if(screen&&!triple&&W>4.)for(int i=-1;i<=1;++i)lancet(n,r,.46*W*i,.15,i?1.35:1.87,std::min(.37*h,i?6.8:9.4),true);
                if(major&&h>40.){
                    strip(n,r,W+.23,h*.69,.35,.32,trim);
                    strip(n,r,W+.18,h*.82,.21,.19,stone);
                    for(int i=-3;i<=3;++i){
                        auto p=n*(r+.13)+up.cross(n)*(i*.235*W);
                        a.beam(p+up*(h*.68),p+up*(h*.82),.17,.17,trim,4);
                    }
                }
            });
            double rib=std::clamp(.097*std::min(l,w),.23,.7);
            if(!keep)for(double x:{-l,l})for(double y:{-w,w}){
                a.box({x-rib,y-rib,foot},{x+rib,y+rib,h-.59},stone,false);
                a.box({x-rib*1.5,y-rib*1.5,foot},{x+rib*1.5,y+rib*1.5,.61*h},trim,false);
            }
            if(spire){
                Paint edges=(s.flags&Stone)?trim:airside::tone(lead,1.35);
                for(int i=0;i<8;++i)a.beam(polar(i,8,w*1.01,h),{0,0,top-.13},.113,.036,edges,4);
                if(major)for(double f:{.14,.42,.72})for(int i=0;i<8;++i){
                    double r=w*(1.-f),z=h+(top-h)*f;
                    a.beam(polar(i,8,r,z),polar(i+1,8,r,z),.134,.134,edges,4);
                }
            }
            return;
        }
        faces([&](V n,double r,double W){side(n,r,W,foot,h,stone);});
        panel({-l,-w,h},{l,-w,h},{l,w,h},{-l,w,h},roof,up,ridge::Slate,6.,1.f);
        if(keep){
            if(s.flags&Stone){parapet();return;}
            faces([&](V n,double r,double W){
                int k=std::max(2,int(W));
                double q=.51*W/k,b=.39;
                for(int i=0;i<k;++i){
                    V p=n*(r-b*.87)+up.cross(n)*((2.*i+1.-k)*W/k);
                    V e{n.x?b:q,n.y?b:q,0};
                    a.box(p-e+up*(h-.05),p+e+up*top,trim,false);
                }
            });
            return;
        }
        pinnacles(s,[&](double x,double y,double r,double peak){
            V p{x,y,h-.16},mid{x,y,h+.47*(peak-h)},q{x,y,peak};
            a.beam(p,mid,r,.86*r,trim,4);
            a.beam(mid,q,r,0.,stone,4);
        });
        if(spire){
            Paint cap=(s.flags&Stone)?airside::tone(stone,.81):roof;
            for(int i=0;i<8;++i){
                V u=polar(i,8,w,h),v=polar(i+1,8,w,h);
                gable(u,v,{0,0,top},airside::tone(cap,i%2?.976:1.),u+v-up*(2*h),
                      (s.flags&Stone)?ridge::Flint:ridge::Slate,5.6);
            }
        }
    }
    void lantern(bool detail){
        // Ely: low, broad octagon carrying an inset lantern and lead cap.
        for(int i=0;i<8;++i){
            V u=polar(i,8,1,0),v=polar(i+1,8,1,0),n=(u+v).unit();
            if(s.kind==Chapter){
                if(detail){
                    lancet(n,w*std::cos(pi/8),0.,.39*h,2.32,.47*h,true);
                    a.beam(u*w+up*foot,u*w+up*h,.57,.37,trim,6,true);
                }else{
                    panel(u*w+up*foot,v*w+up*foot,v*w+up*h,u*w+up*h,stone,n);
                    gable(u*w+up*h,v*w+up*h,up*top,lead,n,ridge::Slate);
                }
                continue;
            }
            double base=h+.28*(top-h),cornice=h+.83*(top-h);
            auto band=[&](double p,double q,double a0,double b0,Paint c,int tile){
                panel(u*p+up*a0,v*p+up*a0,v*q+up*b0,u*q+up*b0,c,n,tile);
            };
            if(detail){
                lancet(n,.5*w*std::cos(pi/8),0,base+.52,1.34,cornice-base-1.,true);
                for(double b:{-.17,.17})lancet(n,w*std::cos(pi/8),b*w,h-7.5,1.32,6.7,true);
                a.beam(u*w+up*(h-9.),u*w+up*(base+2.),.89,.63,trim,6,true);
                a.beam(u*(.51*w)+up*base,u*(.51*w)+up*(cornice+2.),.54,.32,trim,6,true);
            }else{
                band(w,w,foot,h,stone,ridge::Flint);
                band(w,.5*w,h,base,lead,ridge::Slate);
                band(.5*w,.5*w,base,cornice,trim,ridge::Flint);
                gable(u*(.5*w)+up*cornice,v*(.5*w)+up*cornice,up*top,lead,n,ridge::Slate);
            }
        }
    }
    void roundKeep(bool detail){
        int sides=w>10.?28:16;
        for(int i=0;i<sides;++i){
            V u=polar(i,sides,1.,0),v=polar(i+1,sides,1.,0),n=(u+v).unit();
            V a0=u*.28+v*.72,b0=v*.28+u*.72;
            double inner=w-std::min(.7,w*.31);
            if(detail){
                // Close the inside of the merlons for overhead views.
                V lo=up*h,hi=up*top,along=up.cross(n);
                a.face(a0*inner+lo,b0*inner+lo,b0*inner+hi,a0*inner+hi,stone,n*(-1.));
                a.face(a0*w+lo,a0*inner+lo,a0*inner+hi,a0*w+hi,stone,along);
                a.face(b0*inner+lo,b0*w+lo,b0*w+hi,b0*inner+hi,stone,along*(-1.));
                if(s.flags&Stone){
                    bool turret=w<2.;
                    for(double level:{.08,.36,.64}){
                        if(i%(turret?4:2)==0)lancet(n,w*std::cos(pi/sides),0.,level*h,
                                                       turret?.155:.34,h*(turret?.112:.156),true);
                        double q=level*h-.59;
                        a.face(u*(w+.095)+up*q,v*(w+.095)+up*q,v*(w+.095)+up*(q+.17),
                               u*(w+.095)+up*(q+.17),trim,n);
                    }
                }else if(i%2==0)lancet(n,w*std::cos(pi/sides),0.,.49*h,.22,std::min(2.1,h*.22),false);
                if(w>10.){
                    double r=w*std::cos(pi/sides);
                    if(i%2)lancet(n,r,0.,.69*h,.59,.14*h,true);
                    a.face(u*(w+.39)+up*(h-1.09),v*(w+.39)+up*(h-1.09),
                           v*(w+.39)+up*(h-.53),u*(w+.39)+up*(h-.53),trim,n);
                }
                continue;
            }
            panel(u*w+up*foot,v*w+up*foot,v*w+up*h,u*w+up*h,stone,n);
            gable(u*w+up*h,v*w+up*h,up*h,roof,up,ridge::Slate);
            panel(b0*w+up*h,a0*w+up*h,a0*w+up*top,b0*w+up*top,trim,n);
            a.face(b0*w+up*top,a0*w+up*top,a0*inner+up*top,b0*inner+up*top,trim,up);
        }
    }
    void cooler(bool detail){
        constexpr int sides=28;
        Paint cement=airside::tone({174,166,155},.92+.016*((s.seed>>4)%8));
        double first=shellHeight(s,0),r=shellRadius(s,0),end=shellRadius(s,sections);
        for(int i=0;i<sides;++i){
            V u=polar(i,sides,1.,0),v=polar(i+1,sides,1.,0),n=(u+v).unit();
            // Half of the crossed supports stay in the silhouette, so
            // the shell remains grounded between the two draw ranges.
            int k=2*i+int(detail);
            V p=polar(k,2*sides,1,0);
            for(int d:{-1,1})a.beam(p*(r+.13)+up*1.4,
                polar(k+d,2*sides,r-.67,first+.16),.49,.46,cement,4);
            if(detail)continue;
            // A shaded open throat with a turned-over rim. No false steam
            // plume over decommissioned stations.
            a.face(u*w+up*foot,v*w+up*foot,v*w+up*1.8,u*w+up*1.8,cement,n,.74);
            a.tri(u*w+up*1.8,v*w+up*1.8,up*1.8,{53,57,58},up);
            a.face(u*r+up*(first-1.),v*r+up*(first-1.),v*r+up*first,u*r+up*first,cement,n,.53);
            for(int j=0;j<sections;++j){
                double p=shellRadius(s,j),q=shellRadius(s,j+1);
                double low=shellHeight(s,j),high=shellHeight(s,j+1);
                auto col=airside::tone(cement,.91+.011*j+.012*((i+s.seed)%3));
                a.face(u*p+up*low,v*p+up*low,v*q+up*high,u*q+up*high,col,n,.985);
                auto inside=airside::tone(cement,.366+.052*j);
                a.face(u*(p-.56)+up*low,v*(p-.56)+up*low,v*(q-.56)+up*high,u*(q-.56)+up*high,
                       inside,n*(-1.),.94);
            }
            a.face(u*(end+.51)+up*(top-1.2),v*(end+.51)+up*(top-1.2),
                   v*(end+.51)+up*top,u*(end+.51)+up*top,cement,n,.72);
            a.face(u*(end+.51)+up*top,v*(end+.51)+up*top,v*(end-.56)+up*top,u*(end-.56)+up*top,
                   airside::tone(cement,1.12),up);
        }
    }
    void draw(bool detail){
        switch(s.kind){
            case Cooler:cooler(detail);break;
            case Cupola:dome(detail);break;
            case Nave:case Cloister:nave(detail);break;
            case Lantern:case Chapter:lantern(detail);break;
            case Round:roundKeep(detail);break;
            default:if(s.palette==4)brickTower(detail);else tower(detail);break;
        }
    }
};
inline void page(Mesh& dst,const Land& land,double x,double y,bool detail){
    auto all=registry(land);
    if(!all||xc::structures::legacy(x,y))return;
    all->visit(x,y,[&](const Site& s){
        if(detail||!(s.flags&Static))Mason(dst,land,s).draw(detail);
    });
}
template<class Builder> inline void install(Builder& builder){
    auto& scene=builder.s;
    auto all=registry(scene.land);
    if(!all)return;
    for(const auto& s:all->sites)if(s.flags&Static){
        auto start=scene.world.size();
        Mason(scene.world,scene.land,s).draw(false);
        float range=s.kind==Cooler?12100.f:(s.flags&Major)?9400.f:5500.f;
        builder.finish(start,range,true);
    }
}
} // namespace xc::architecture
