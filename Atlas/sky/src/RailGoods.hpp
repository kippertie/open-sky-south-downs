#pragma once
#include "RailPassenger.hpp"
namespace groundfleet::trains {

struct Goods:Passenger{
    using Passenger::Passenger;
    void freightEngine(){
        // Co-Co diesel-electric. The low buffer beam, exposed side frames
        // and pair of broad inlets are the cues that survive at height.
        constexpr double axle=consist::suspension(Freight,0),a=.5*consist::goodsEngine-.336,w=1.324;
        box({0.,0.,1.35},{a-.061,1.306,.136},boot,blacktop);
        bogie(axle,.682,true,.535);bogie(-axle,.682,true,.535);
        box({.04,0.,.803},{3.471,1.087,.422},frame,blacktop);
        for(double q:{-axle,axle}){
            box({q,0.,1.041},{2.252,1.031,.231},frame,blacktop);
            if(lod>=2)for(double s:{-1.,1.}){
                for(double u:{-1.,1.}){
                    double x=q+u;
                    rod({x,s*1.034,.802},{x,s*1.043,1.192},.158,boot,steel,7,true);
                    if(lod==3)for(int j=0;j<4;j++)
                        rod({x,s*1.036,.896+j*.068},{x,s*1.036,.931+j*.068},.171,sill,steel,6);
                    rod({q+.83*u,s*1.099,.685},{q+1.622*u,s*1.109,1.146},.054,sill,steel);
                }
                box({q,s*1.044,.738},{2.18,.065,.091},frame,blacktop);
            }
        }
        Rib wall{-a,a,w,1.454,.11},shoulder{-a+.035,a-.035,w,3.069,.101};
        Rib upperRib{-a+.164,a-.164,1.181,3.475,.121};
        Rib top{-a+.285,a-.285,.793,3.781,.114};
        skin(wall,shoulder,body);skin(shoulder,upperRib,body);
        skin(upperRib,top,body,paint,true);
        box({0.,0.,3.758},{a-2.05,.787,.049},weathered,steel);
        for(double s:{-1.,1.}){
            double y=s*(w+.023),face=s*(a+.01);
            // Bases of the two air boxes differ. Only the radiator end
            // has twin upward-facing cooling fans.
            cheek(y,-6.909,-4.252,1.632,2.903,rubberEdge,blacktop);
            cheek(y,4.249,6.897,1.841,3.03,rubberEdge,blacktop);
            cheek(y,-a+.125,a-.125,1.448,1.613,sill,steel);
            if(lod>=1){
                for(double d:{-1.,1.}){
                    double xe=(a-1.207)*d,door=(a-2.893)*d;
                    insert(y,xe-.692,xe+.692,2.23,3.011,.047,rubberEdge,blacktop);
                    insert(y+s*.014,xe-.632,xe+.631,2.294,2.96,.047,screen,glass);
                    cheek(y+s*.029,xe-.022,xe+.031,2.261,2.969,boot,steel);
                    cheek(y,door-.356,door+.358,1.581,3.007,tint(body,.68));
                    cheek(y+s*.011,door-.337,door+.324,1.615,2.976,body);
                    if(lod>=2){
                        cheek(y+s*.017,door-.289,door-.208,2.337,2.44,sill,steel);
                        for(double h:{-.379,.379}){
                            rod({door+h,y+s*.05,1.303},{door+h,y+s*.05,2.571},.022,tin,steel);
                            rod({door+h,y,1.304},{door+h,y,.493},.038,frame,steel);
                        }
                        for(int k=0;k<4;k++)box({door,y,.469+k*.26},{.344,.098,.024},rail,steel);
                        box({-.21+d*2.577,s*1.142,.831},{.26,.054,.239},coal,blacktop);
                        cheek(s*1.208,-.41+d*2.577,-.302+d*2.577,.886,.964,red);
                        cheek(s*1.208,-.19+d*2.577,-.091+d*2.577,.886,.964,sunflower);
                    }
                }
                if(lod>=2){
                    cheek(s*1.096,-2.336,1.989,.625,.831,boot,steel);
                    rod({-2.251,s*1.13,.846},{1.91,s*1.13,.846},.035,sill,steel);
                    // A ribbed metal engine compartment between two
                    // recessed air grilles with vertical fins.
                    int n=lod==3?14:7;
                    for(int j=0;j<n;j++){
                        double z=1.661+j*1.307/n;
                        cheek(y,-4.232,4.231,z,z+.034,tint(body,.812),paint);
                    }
                    for(int i:{-1,1}){
                        double u=i*5.579;
                        if(lod==3)for(int k=-13;k<=13;k++){
                            double t=u+.092*k;
                            cheek(y+s*.017,t-.012,t+.01,i<0?1.661:1.87,i<0?2.874:2.996,frame,blacktop);
                        }
                        cheek(y+s*.022,u-.028,u+.031,i<0?1.632:1.841,i<0?2.903:3.03,boot,blacktop);
                        cheek(s*1.326,i*3.113-.068,i*3.113+.071,.73,1.308,boot,steel);
                    }
                    for(double t:{-4.18,-1.671,1.384,4.201})cheek(y+s*.011,t-.013,t+.016,1.673,3.043,tint(body,.669));
                    for(int j=0;j<3;j++)cheek(y+s*.014,a-3.901+j*.117,a-3.804+j*.117,1.749,1.816,tin);
                }
            }
            endPlate(face,-1.178,1.178,1.189,2.357,.051,sunflower);
            for(double side:{1.,-1.}){
                double centre=.588*side;
                endPlate(face+s*.022,centre-.542,centre+.546,2.397,3.213,.096,rubberEdge,blacktop);
                endPlate(face+s*.033,centre-.481,centre+.481,2.456,3.154,.069,screen,glass);
                if(!lod)continue;
                endPlate(face+s*.049,centre-.446,centre+.443,3.006,3.144,.023,visor);
                double q=.897*side;
                box({face+s*.058,q,1.61},{.076,.218,.117},frame,blacktop);
                for(double off:{-.093,.089}){
                    V p{face+s*.13,q+off*side,1.609};
                    rod(p,p+V{.033*s,0,0},.072,off>0?(s>0?lumen:cherry):boot,lens,8,true);
                }
                if(lod>=2){
                    rod({face+s*.057,centre-.353*side,2.451},{face+s*.066,centre+.168*side,2.961},.021,frame,blacktop);
                    rod({face+s*.072,centre-.172*side,2.767},{face+s*.081,centre+.287*side,3.041},.018,frame,blacktop);
                    rod({face+s*.04,side*1.139,1.773},{face+s*.04,side*1.126,2.318},.023,tin,steel);
                    endPlate(face+s*.037,.689*side-.084,.689*side+.176,1.866,1.958,.006,boot,blacktop);
                    for(int q=0;q<3;q++){
                        double y=.719*side+q*.046;
                        endPlate(face+s*.047,y,y+.024,1.877,1.947,.001,sunflower);
                    }
                }
            }
            if(lod){
                buffer(s*a,.874,1.052);
                if(lod>=2){
                    box({s*(a-.053),0.,.989},{.094,1.223,.211},coal,blacktop);
                    for(double y:{-.469,.469}){
                        rod({face,y,1.319},{face+s*.232,y,.668},.029,frame,blacktop);
                        rod({face+s*.232,y,.668},{face-s*.041,y,.548},.032,red,blacktop);
                    }
                    rod({face+s*.026,-.849,1.274},{face+s*.026,.853,1.274},.018,rail,steel);
                }
                box({s*(a-.203),0.,3.516},{.165,.349,.106},body);
                rod({face-.105*s,0.,3.327},{face+.039*s,0.,3.327},.103,s>0?lumen:boot,lens,10,true);
                rod({s*(a-.215),-.315,3.441},{s*(a-.215),.314,3.441},.051,frame,steel,7,true);
            }
        }
        if(!lod)return;
        for(int j=0;j<4;++j){
            double u=-4.321+j*2.83;
            upper(u-.044,u+.007,-.769,.77,3.813,boot,blacktop);
        }
        box({-4.624,0.,3.797},{.628,.442,.086},boot,steel);
        upper(-5.06,-4.147,-.259,.259,3.892,coal,blacktop);
        for(double x:{4.798,6.792}){
            rod({x,0.,3.593},{x,0.,3.841},.852,boot,steel,lod==3?18:9,true);
            rod({x,0.,3.839},{x,0.,3.864},.786,rubberEdge,blacktop,lod==3?18:9,true);
            if(lod>=2){
                rod({x,0.,3.861},{x,0.,3.882},.16,sill,steel,9,true);
                for(int k=-5;k<=5;k++){
                    double q=k*.134,l=std::sqrt(.633-q*q);
                    upper(x+q-.019,x+q+.019,-l,l,3.897,sill,steel);
                }
            }
        }
    }

    void container(double a,double b,P c){
        const double w=1.213,h=3.759;
        box({(a+b)*.5,0.,2.463},{(b-a)*.5,w,1.296},c);
        if(!lod)return;
        for(double s:{1.,-1.}){
            double y=s*(w+.019);
            cheek(y,a,b,1.167,1.244,tint(c,.721));
            cheek(y,a,b,h-.076,h,tint(c,.811));
            if(lod>=2){
                for(double i=a+.264;i<b-.173;i+=lod>=3?.281:.439){
                    cheek(y,i-.058,i+.073,1.25,h-.093,tint(c,.793));
                    if(s>0)upper(i-.037,i+.047,-w+.107,w-.107,h+.018,tint(c,.821));
                }
                for(double x:{a+.065,b-.065}){
                    cheek(s*(w+.022),x-.059,x+.059,1.217,h-.049,tint(c,1.096));
                    for(double z:{1.205,h-.052})box({x,y,z},{.07,.027,.044},weathered,steel);
                }
                cheek(y+s*.009,a+.23,a+.344,2.762,3.433,tint(pale,.84));
                for(int j=0;j<4;j++)cheek(y+s*.017,a+.231,a+.313,2.836+j*.152,2.872+j*.152,tint(c,.688));
                cheek(y+s*.017,b-.431,b-.279,3.364,3.592,tint(sunflower,.81));
            }
        }
        // Lock bars on one end only, with hinges on the outer posts.
        end(b+.007,-.019,.019,1.21,h-.051,tint(c,.439),steel);
        if(lod>=2){
            for(double s:{-1.,1.}){
                for(double k:{.214,.919}){
                    double y=k*s;
                    rod({b+.036,y,1.235},{b+.036,y,h-.061},.023,rail,steel);
                    end(b+.045,y-.09,y+.087,1.978,2.013,tin,steel);
                }
                for(double z:{1.48,2.073,2.76,3.294})
                    end(b+.028,1.109*s,1.203*s,z,z+.103,rail,steel);
            }
        }
    }
    void brakeWheel(double x,double side,double height,double y=1.272){
        if(lod<2)return;
        V hub{x,y*side,height};
        rod(hub-V{0,.166*side,0.},hub+V{0,.019*side,0.},.045,sill,steel);
        int cuts=lod==3?12:7;
        for(int k=0;k<cuts;k++){
            auto at=[&](int j){double a=j*2.*M_PI/cuts;return hub+V{std::cos(a),0.,std::sin(a)}*.241;};
            rod(at(k),at(k+1),.019,ivory,paint,3);
            if(!(k%3))rod(hub,at(k),.016,ivory,paint,3);
        }
    }
    void frameBeams(double a,double pivot,bool open,bool tank){
        bogie(-pivot,.682,false,.459,.932);bogie(pivot,.682,false,.459,.932);
        if(!open)box({0.,0.,1.065},{a,1.132,.094},boot,steel);
        for(double s:{-1.,1.}){
            box({0.,s*1.113,1.026},{a,.101,.131},frame,blacktop);
            if(lod){
                buffer(s*a);
                box({s*(a-.17),0.,1.028},{.18,1.246,.126},boot,steel);
                if(!tank){
                    for(double u:{-2.82,-1.491,.401,2.721})
                        cheek(s*1.224,u-.141,u+.141,.982,1.062,u<0?sunflower:tin);
                }
                if(lod>=2){
                    for(double x:{-pivot,pivot}){
                        box({x,s*1.167,.986},{1.238,.069,.087},boot,steel);
                        for(double u:{-1.,1.})box({x+u*1.211,s*1.21,1.15},{.078,.058,.061},gold,steel);
                    }
                    if(!tank)brakeWheel(-pivot+1.964,s,.873);
                }
            }
        }
        if(open){
            box({0.,0.,1.064},{a,.18,.099},sill,steel);
            for(int i=-3;i<=3;i+=lod?1:2)box({i*1.824,0.,1.071},{.163,1.124,.09},boot,steel);
        }
    }


    void hopper(double half,int load){
        double w=1.298;
        // The sloping end panels are inset around the draw gear. A dark
        // cavity remains below the rim even when the hopper is loaded.
        double a=half-.156,b=a-1.398;
        Rib base{-b,b,1.091,.931,.091},belt{-b-.611,b+.611,w,1.768,.078};
        Rib lip{-a,a,w,3.431,.061},edge{-a-.057,a+.057,w+.052,3.556,.048};
        skin(base,belt,tint(body,.721));skin(belt,lip,body);skin(lip,edge,tint(body,.78));
        if(!lod){upper(-a,a,-w,w,3.449,load?(load==2?P{156,144,119}:boot):frame);return;}
        for(double s:{-1.,1.}){
            upper(-a-.056,a+.056,s*(w+.056),s*(w-.057),3.563,sill,steel);
            upper((a-.062)*s,(a+.062)*s,-w,w,3.564,sill,steel);
            polygon({-a,s*(w-.057),3.566},{a,s*(w-.057),3.566},
                    {b,s*.934,1.043},{-b,s*.934,1.043},boot,blacktop);
            polygon({a*s,-(w-.061),3.566},{a*s,w-.061,3.566},
                    {b*s,.931,1.045},{b*s,-.931,1.045},frame,blacktop);
            cheek(s*(w+.011),-a+.366,-a+1.443,2.012,2.317,tint(body,.79));
            cheek(s*(w+.024),-a+.42,-a+1.116,2.058,2.17,tint(tin,.818));
            if(lod>=2){
                // Angled end stiffeners and vertical side ribs, collars,
                // swing doors and opening gear under the centre bays.
                for(int k=-4;k<=4;k++){
                    double x=k*(a-.938)/4;
                    box({x,s*(w+.027),2.612},{.052,.034,.843},tint(body,.891));
                    rod({x,s*(w+.023),1.792},{x*.93,s*1.122,1.084},.046,boot,steel);
                }
                for(int k=-6;k<=6;k++){
                    double y=k*.18;
                    rod({(b+.562)*s,y,1.231},{(a+.091)*s,y,3.503},.044,tint(body,.843),steel,4);
                }
                rod({b*s,1.144,.989},{b*s,-1.144,.989},.083,frame,blacktop);
                for(int j=-1;j<=1;j++){
                    double x=j*1.732;
                    box({x,s*.61,.794},{.792,.341,.23},boot,blacktop);
                    box({x,s*1.108,.69},{.717,.089,.069},frame,steel);
                }
                box({s*(a-.742),0.,1.195},{.849,1.157,.069},sill,steel);
                rod({s*a,-.811,1.203},{s*a,-.807,1.829},.031,rail,steel);
                rod({s*(a-.837),-.807,1.868},{s*(a-.837),-.81,1.21},.029,rail,steel);
                rod({s*a,-.807,1.829},{s*(a-.837),-.807,1.868},.034,rail,steel);
            }
        }
        upper(-b,b,-1.027,1.027,1.173,frame,blacktop);
        if(!load)return;
        P stone=load==1?P{82,84,84}:P{158,143,119};
        int divisions=lod>=2?30:6;
        for(double sign:{-1.,1.})for(int i=0;i<divisions;i++){
            auto vertex=[&](int k,double u){
                double p=2.*k/divisions-1.;
                double mound=.156*std::sin(p*9.01+load*.519)+.041*std::sin(p*33.178);
                double top=(load==1?3.301:3.451)+mound-.176*std::pow(p,10.);
                return V{p*(a-.856+.503*u),u*sign*1.207,top-u*(.283+.031*std::sin(p*47.526))};
            };
            // Each side meets the same broken centre ridge.
            for(double u:{0.,.5}){
                double grade=.859+.189*uniform(397+i*1477+int(sign+u*173.));
                auto left=vertex(i,u),right=vertex(i+1,u),outside=vertex(i+1,u+.5),back=vertex(i,u+.5);
                if(sign>0)polygon(left,right,outside,back,tint(stone,grade),blacktop);
                else polygon(right,left,back,outside,tint(stone,grade),blacktop);
            }
        }
    }
    void tankBody(double half,int livery){
        constexpr double z=2.489,R=1.324;
        double length=half-.886;
        P paintwork=livery==1?P{158,157,151}:livery==2?P{100,103,102}:P{140,125,111};
        int n=lod==3?24:lod==2?16:lod?10:8;
        // Short dished ends share radial normals with the main cylinder.
        auto arc=[&](double x,double r,int k){
            double a=k*2.*M_PI/n;
            return V{x,r*std::cos(a),z+r*std::sin(a)};
        };
        auto strip=[&](double t,double r,double u,double q,P hue){
            for(int i=0;i<n;i++){
                double dim=.883+.117*std::sin((i+.5)*2.*M_PI/n);
                polygon(arc(t,r,i),arc(t,r,i+1),arc(u,q,i+1),arc(u,q,i),tint(hue,dim),steel);
                V nx=V{r-q,(u-t)*std::cos(2.*M_PI*i/n),(u-t)*std::sin(2.*M_PI*i/n)}.unit();
                V ny=V{r-q,(u-t)*std::cos(2.*M_PI*(i+1)/n),(u-t)*std::sin(2.*M_PI*(i+1)/n)}.unit();
                int j=int(parts.size())-6;
                for(V norm:{nx,ny,ny,nx,ny,nx})parts[j++].n=vector(u>t?norm:norm*(-1.));
            }
        };
        strip(-length,R,length,R,paintwork);
        for(double s:{-1.,1.}){
            double k=length*s;
            strip(k,R,k+.244*s,R*.898,paintwork);
            strip(k+.244*s,R*.898,k+.488*s,R*.519,paintwork);
            for(int i=0;i<n;i++)tri(arc(k+.488*s,R*.519,i),arc(k+.488*s,R*.519,i+1),{k+.578*s,0,z},paintwork,steel);
            if(lod){
                for(int j=0;j<2;j++){
                    double x=(length-.083-j*1.491)*s;
                    strip(x-.054,R+.028,x+.054,R+.028,tint(paintwork,.704));
                }
                box({s*(length-1.671),0.,1.325},{.329,.939,.191},sill,steel);
                cheek(s*1.338,2.617,3.591,2.249,2.731,frame,steel);
                cheek(s*1.344,2.779,3.414,2.311,2.647,tin,steel);
                brakeWheel(s*(length-1.947),s,.836,1.297);
                if(lod>=2){
                    // A narrow steel catwalk, a ladder at one end and
                    // piping below it. No placards identifying an operator.
                    box({0.,s*.673,3.715},{length-.477,.147,.041},sill,steel);
                    for(int j=-4;j<=4;j++){
                        double x=(length-.566)*j/4.;
                        rod({x,.553*s,3.649},{x,.766*s,4.037},.025,rail,steel);
                    }
                    rod({-length+.567,s*.766,4.033},{length-.571,s*.766,4.033},.023,rail,steel);
                    for(double x:{-1.214,1.214}){
                        rod({x,s*.63,3.727},{x,s*.63,4.231},.024,tin,steel);
                        rod({x,0.,4.228},{x,s*.631,4.228},.022,tin,steel);
                    }
                    rod({-1.213,.63*s,4.231},{1.213,.63*s,4.231},.026,tin,steel);
                    rod({length+.618,s*.213,1.196},{length+.618,s*.213,3.831},.029,sill,steel);
                    rod({length+.618,s*.213,3.831},{length-.841,s*.213,3.83},.027,sill,steel);
                    for(double x:{-3.,1.35}){
                        box({x,s*1.339,2.541},{.116,.021,.104},livery==1?falun:amber,steel);
                    }
                }
            }
        }
        if(lod>=2)for(int i=0;i<10;i++)rod({length+.618,-.223,1.31+i*.259},
                    {length+.618,.223,1.31+i*.259},.021,rail,steel);
        box({0.,0.,3.798},{1.281,.71,.048},sill,steel);
        if(lod<=1){
            box({0.,0.,3.916},{.36,.362,.104},boot,steel);
            return;
        }
        rod({0.,0.,3.827},{0.,0.,3.991},.377,boot,steel,10,true);
        rod({0.,0.,3.976},{0.,0.,4.018},.403,cool,steel,10,true);
    }
    void freightWagon(int style,int boxes){
        double a=.5*consist::wagon(style)-.338;
        frameBeams(a,consist::suspension(Freight,1,style),style==0,style==2);
        if(style==1)hopper(a,boxes);
        else if(style==2)tankBody(a,boxes);
        else if(boxes==1){container(-6.138,-.071,body);container(.079,6.137,band);}
        else if(boxes==2)container(-6.134,-.076,body);
        else container(-6.096,6.096,body);
    }
};
} // namespace groundfleet::trains
