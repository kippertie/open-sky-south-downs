#pragma once
#include "VehicleKit.hpp"
#include "RailDimensions.hpp"

namespace groundfleet::trains {
using namespace county::flow;
constexpr P frame{40,43,46},boot{67,69,70},falun{132,49,37},ivory{229,220,192},sunflower{241,182,46};
constexpr P darkRoof{92,96,98},cool{157,164,168},interior{64,85,93},reed{56,82,61};
constexpr P wash{84,107,114},rubberEdge{27,33,39},sill{92,90,84},visor{29,43,49},weathered{111,108,98};

// British loading gauge. Start on the centreline below the solebar, go
// out to the straight window pillar, then round the shoulder to the crown.
// Opposite sides share the same points at the sole and the crown.
struct RailBuilder:Form{
    using Form::Form;
    struct Section{double x,w,base,roof;};
    static V at(Section r,int i,double sign){
        constexpr double y[]={0.,.79,.93,.989,1.,1.,.994,.969,.911,.824,.697,.522,.28,0.};
        constexpr double z[]={0.,0.,.025,.078,.148,.779,.825,.871,.917,.951,.975,.989,.997,1.};
        return {r.x,r.w*y[i]*sign,r.base+(r.roof-r.base)*z[i]};
    }
    static P vector(V p){return {float(p.x),float(p.y),float(p.z)};}
    template<class Colour>
    void surface(Section a,Section b,Colour colour,bool smooth=true){
        int previous=0;
        for(int k=1;k<=13;k++){
            if(lod==0&&k!=1&&k!=4&&k!=5&&k!=9&&k!=13)continue;
            if(lod==1&&(k==2||k==3||k==6||k==8||k==10||k==12))continue;
            if(lod==2&&(k==3||k==6||k==12))continue;
            auto [tone,material]=colour(previous,k);
            for(double s:{1.,-1.}){
                V p=at(a,previous,s),q=at(b,previous,s),r=at(b,k,s),t=at(a,k,s);
                if(s>0.)polygon(q,p,t,r,tone,material);
                else polygon(p,q,r,t,tone,material);
                if(smooth&&lod>=2&&k>=2){
                    auto normal=[&](int j){
                        V cross=at(a,std::min(j+1,13),s)-at(a,std::max(j-1,0),s);
                        if(j==13)cross.z=0.;
                        if(j==5||j==4)cross={0.,0.,1.};
                        return vector((cross.cross(at(b,j,s)-at(a,j,s))*s).unit());
                    };
                    auto n1=normal(previous),n2=normal(k);
                    for(unsigned j=0;j<6;j++)parts[parts.size()-6+j].n=(j==0||j==1||j==3)?n1:n2;
                }
            }
            previous=k;
        }
    }
    void envelope(Section a,Section b,P shade,P cap=darkRoof){
        surface(a,b,[&](int,int k){return k>=9?std::pair{cap,steel}:std::pair{shade,paint};});
    }
    void closeEnd(Section q,int sign,P colour){
        int prev=1;
        for(int i=2;i<=13;i++){
            if(lod==0&&i!=4&&i!=5&&i!=9&&i!=13)continue;
            if(lod==1&&(i==2||i==3||i==6||i==8||i==10||i==12))continue;
            if(lod==2&&(i==3||i==6||i==12))continue;
            if(i==13)tri(at(q,prev,-sign),at(q,prev,sign),at(q,i,sign),colour);
            else polygon(at(q,prev,-sign),at(q,prev,sign),at(q,i,sign),at(q,i,-sign),colour);
            prev=i;
        }
    }
    void cheek(double y,double x0,double x1,double z0,double z1,P shade,float mat=paint){
        if(y<0)std::swap(x0,x1);
        side(y,x0,x1,z0,z1,shade,mat);
    }
    // Clipped corners stay visible even in a narrow head-on view.
    void insert(double y,double a,double b,double z,double h,double radius,P c,float m=paint){
        if(lod<2||radius<=0.){cheek(y,a,b,z,h,c,m);return;}
        double d=std::min({radius,(b-a)*.4,(h-z)*.4});
        cheek(y,a,b,z+d,h-d,c,m);
        if(y<0){std::swap(a,b);d=-d;}
        double r=std::abs(d);
        polygon({b-d,y,z},{a+d,y,z},{a,y,z+r},{b,y,z+r},c,m);
        polygon({b,y,h-r},{a,y,h-r},{a+d,y,h},{b-d,y,h},c,m);
    }
    void endPlate(double x,double a,double b,double z,double h,double radius,P c,float m=paint){
        if(x<0.)std::swap(a,b);
        double d=lod<2?0.:std::min({radius,std::abs(b-a)*.4,(h-z)*.4});
        end(x,a,b,z+d,h-d,c,m);
        if(d==0.)return;
        double r=x<0.?-d:d;
        polygon({x,a+r,z},{x,b-r,z},{x,b,z+d},{x,a,z+d},c,m);
        polygon({x,a,h-d},{x,b,h-d},{x,b-r,h},{x,a+r,h},c,m);
    }
    void fluted(double a,double b,double w,double z,double top,double depth=.061){
        int n=lod>=3?9:lod==2?6:3;
        box({.5*(a+b),0.,.5*(z+top)},{(b-a)*.5,w-depth,(top-z)*.5},rubberEdge,blacktop);
        if(lod<2)return;
        for(int k=0;k<n;k++){
            double u=a+(k+.5)*(b-a)/n,r=(b-a)*.21/n;
            for(double sign:{-1.,1.})
                box({u,sign*(w-depth*.55),.5*(z+top)},{r,.53*depth,(top-z)*.5},frame,blacktop);
            upper(u-r,u+r,-w,w,top+.018,boot,blacktop);
        }
    }
    void buffer(double x,double spacing=.875,double z=1.021){
        double s=x<0.?-1.:1.;
        for(double y:{-spacing,spacing}){
            if(lod==1){
                box({x+.15*s,y,z},{.147,.152,.143},frame,blacktop);
                continue;
            }
            V a{x,y,z};
            rod(a,a+V{s*.245,0,0},.108,boot,steel,6);
            rod(a+V{s*.245,0,0},a+V{s*.291,0,0},.196,frame,steel,lod==3?12:6,true);
            if(lod==3)rod(a+V{s*.291,0,0},a+V{s*.299,0,0},.128,sill,steel,10,true);
        }
        box({x+.158*s,0,z-.079},{.156,.124,.118},coal,blacktop);
        if(lod==3)for(double y:{.277,-.277}){
            rod({x,y,z},{x+.099*s,y,.627},.032,coal,blacktop);
            rod({x+.099*s,y,.627},{x+.222*s,y,.672},.043,red,steel);
        }
    }
    void bogie(double x,double y=.687,bool triple=false,double radius=.428,double reach=1.264){
        if(triple)reach=2.041;
        if(lod<2){
            box({x,0.,lod?.479:.452},{reach+.302,1.087,lod?.423:.452},frame,blacktop);
            if(lod)for(double k:{-reach,reach})box({x+k,0.,.328},{.346,.785,.328},rubberEdge,blacktop);
            return;
        }
        box({x,0.,.772},{reach+.064,.894,.139},frame,blacktop);
        if(lod==2){
            // At a few hundred metres a readable sideframe and dark tread
            // suffice. The inner spring pack is occluded by the solebar.
            for(double s:{-1.,1.}){
                box({x,s*.954,.603},{reach+.222,.123,.171},boot,blacktop);
                for(double k:{-1.,1.,0.}){
                    if(k==0&&!triple)continue;
                    double axle=x+k*reach;
                    rod({axle,y*s,radius},{axle,(y+.19)*s,radius},radius,coal,blacktop,8,true);
                    box({axle,s*1.032,radius+.052},{.188,.104,.135},frame,blacktop);
                    cheek(1.141*s,axle-.064,axle+.064,radius-.019,radius+.095,sill,steel);
                }
            }
            return;
        }
        int edges=12;
        for(double s:{-1.,1.}){
            const double f=triple?.962:.998;
            box({x,s*f,.679},{reach+.212,.068,.113},boot,blacktop);
            if(radius>.364){
                // A central traction motor, brake beam and angled links
                // between the wheel boxes prevent a toy, bare-axle look.
                box({x,s*.734,.437},{.532,.277,.194},boot,blacktop);
                box({x,s*1.02,.506},{reach-.142,.083,.102},frame,blacktop);
                for(double k:{1.,-1.}){
                    rod({x+.216*k,1.09*s,.389},{x+k*(reach-.06),1.087*s,.688},.059,sill,steel);
                    rod({x+.273*k,s*1.016,.419},{x+.279*k,s*1.138,.419},.126,boot,blacktop,8,true);
                }
            }
            for(double u:{-1.,1.})
                rod({x+.367*u,s*f,.735},{x+.367*u,s*f,.931},.139,frame,blacktop,8,true);
            for(double k:{-1.,1.,0.}){
                if(k==0&&!triple)continue;
                const double axle=x+k*reach;
                rod({axle,y*s,radius},{axle,(y+.133)*s,radius},radius,coal,blacktop,edges,true);
                box({axle,s*f,radius+.049},{.19,.139,.147},frame,blacktop);
                rod({axle,s*(f+.128),radius},{axle,s*(f+.191),radius},.117,sill,steel,8,true);
                {
                    rod({axle,(y+.109)*s,radius},{axle,(y+.138)*s,radius},radius*.91,boot,steel,edges,true);
                    rod({axle,s*(f+.191),radius},{axle,s*(f+.21),radius},.079,boot,blacktop,6,true);
                    for(double h:{-.239,.239}){
                        V p{axle+h,s*f,radius+.062};
                        rod(p,p+V{0,0,.24},.089,coal,blacktop,6);
                        rod(p+V{0,0,.083},p+V{0,0,.156},.101,boot,steel,5);
                    }
                }
            }
        }
    }
    void bottom(double a,double pivot,bool train=true){
        box({0.,0.,.981},{a-.07,1.178,.137},frame,blacktop);
        bogie(-pivot);bogie(pivot);
        if(!train)return;
        double span=pivot-1.869;
        if(lod<2){box({0.,0.,.663},{span,1.032,.347},boot,blacktop);return;}
        for(int k=0;k<5;k++){
            double wide=.2*span,x=(k-2)*wide*2.;
            box({x,0.,.623},{wide-.078,1.043+(k%2)*.059,.249+(k==2?.071:0.)},k%2?boot:darkRoof,steel);
            for(double sign:{-1.,1.}){
                double y=sign*(1.052+(k%2)*.059);
                if(k%2==0){
                    cheek(y,x-wide*.74,x+wide*.74,.513,.718,frame,blacktop);
                    if(lod>=3)for(int j=1;j<4;j++)
                        cheek(y+sign*.014,x-wide*.671,x+wide*.671,.507+.049*j,.526+.049*j,boot,steel);
                }else cheek(y,x-.183,x+.084,.549,.624,weathered,steel);
            }
        }
    }
    void roofAC(double x,double z,double half=1.424){
        if(!lod)return;
        // Fitted fairing with sloping ends and two recessed fan rings.
        Rib base{x-half,x+half,.751,z-.067,.108},rim{x-half+.162,x+half-.162,.671,z+.128,.089};
        skin(base,rim,tint(darkRoof,1.15),steel,true);
        if(lod<2)return;
        double r=std::min(.33,.277*half);
        for(double sign:{-1.,1.}){
            double t=x+sign*.514*half;
            rod({t,0,z+.129},{t,0,z+.152},r,sill,steel,lod>=3?14:8,true);
            rod({t,0,z+.151},{t,0,z+.165},r*.844,frame,blacktop,lod>=3?14:8,true);
            if(lod==3){
                rod({t,0,z+.153},{t,0,z+.177},r*.212,boot,steel,7,true);
                for(int i=-3;i<=3;i++){
                    double h=(i/4.)*.871*r,span=std::sqrt(.784*r*r-h*h);
                    upper(t+h-.010,t+h+.010,-span,span,z+.18,darkRoof,steel);
                }
            }
            for(int i=-2;i<=2;i++)upper(x+i*.102-.023,x+i*.102+.023,std::min(sign*.43,sign*.578),
                    std::max(sign*.43,sign*.578),z+.141,boot,steel);
        }
    }
    void pantograph(double x,double z,double rise=1.546){
        if(!lod)return;
        box({x,0.,z+.038},{1.308,.61,.107},boot,steel);
        for(double s:{-1.,1.}){
            V a{x-.838,s*.411,z+.228},b{x+.792,s*.318,z+rise*.564},c{x-.629,s*.218,z+rise};
            rod(a,b,.057,rubberEdge,steel);rod(b,c,.042,frame,steel);
            for(int i:{-1,1}){
                double u=c.x+.12*i;
                rod({u,0.,c.z},{u,s*.782,c.z},.027,steelColour(),steel);
                rod({u,s*.782,c.z},{u,s*.994,c.z-.126},.022,tin,steel);
            }
            if(lod>=2)for(int j=0;j<3;j++){
                V p{x+.614-j*.268,s*.38,z+.149};
                rod(p,p+V{0,0,.238},.061,ivory,steel,6,true);
            }
        }
        rod({x-.629,-.424,z+rise-.049},{x-.629,.424,z+rise-.049},.065,boot,steel);
        for(double y:{-.21,.21})rod({x-.749,y,z+rise},{x-.509,y,z+rise},.04,frame,steel);
    }
    static P steelColour(){return {129,122,111};}
};
} // namespace groundfleet::trains
