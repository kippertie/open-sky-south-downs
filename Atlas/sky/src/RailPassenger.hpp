#pragma once
#include "RailBuilder.hpp"
namespace groundfleet::trains {

// Approximate British regional, commuter, intercity and street stock.
// The final two doors of a diesel saloon are close to the ends, while
// sliding pairs divide the electric unit into three passenger bays.
struct Passenger:RailBuilder{
    using RailBuilder::RailBuilder;

    void saloon(double a,double b,double w,double z,double h,int panes,bool tinted,int seed=0){
        if(b-a<.29)return;
        for(double s:{1.,-1.}){
            if(lod==0){cheek(s*(w+.018),a,b,z,h,screen,glass);continue;}
            if(tinted)cheek(s*(w+.006),a,b,z-.049,h+.048,rubberEdge,blacktop);
            double step=(b-a)/panes;
            for(int i=0;i<panes;++i){
                double x=a+i*step;
                double left=x+step*.058,right=x+step*.942,wide=right-left;
                if(lod>=2)insert(s*(w+.012),left,right,z,h,.103,frame,blacktop);
                P shade=(seed+i)%5==2?P{50,69,78}:glazing;
                insert(s*(w+.019),left+.037,right-.037,z+.039,h-.044,.084,shade,glass);
                if(lod==3){
                    // Interior pelmet and an uneven line of seat backs
                    // behind a very dark, rubber-bonded window.
                    double drop=(i+seed)%7==1?.199:.128;
                    cheek(s*(w+.022),left+.118,right-.12,h-drop,h-.071,interior,glass);
                    cheek(s*(w+.023),left+.113,right-.103,z+.043,z+.079,visor,glass);
                    if(wide>.74)for(double k:{.181,.603}){
                        double start=left+k*wide;
                        insert(s*(w+.024),start,start+.168*wide,z+.059,z+.161,.032,screen,glass);
                    }
                    if(!tinted&&wide>1.32){
                        cheek(s*(w+.027),left+.059,right-.059,h-.316,h-.283,frame,blacktop);
                        cheek(s*(w+.029),left+.44*wide,left+.44*wide+.027,h-.288,h-.042,rubberEdge,blacktop);
                    }
                }
            }
        }
    }
    void entry(double x,double w,double r,double threshold,double top,bool doubleLeaf,bool tram=false){
        for(double s:{-1.,1.}){
            if(!lod){cheek(s*(w+.023),x-r,x+r,threshold,top,band);continue;}
            insert(s*(w+.027),x-r-.041,x+r+.041,threshold-.033,top+.028,.056,frame,blacktop);
            insert(s*(w+.034),x-r,x+r,threshold,top,.053,band);
            int n=doubleLeaf?2:1;
            for(int i=0;i<n;i++){
                double centre=x+(i-.5*(n-1))*(2.*r/n);
                double half=r/n-.076;
                double base=tram?threshold+.264:threshold+.787;
                insert(s*(w+.038),centre-half,centre+half,base,top-.159,.106,rubberEdge,blacktop);
                if(lod>=2){
                    insert(s*(w+.043),centre-half+.031,centre+half-.031,base+.035,top-.194,.081,screen,glass);
                    if(lod==3)cheek(s*(w+.047),centre-half+.089,centre+half-.084,top-.281,top-.205,interior,glass);
                }
            }
            if(lod<2)continue;
            cheek(s*(w+.045),x-r,x+r,threshold,threshold+.046,tint(sunflower,.94));
            if(doubleLeaf)cheek(s*(w+.052),x-.014,x+.014,threshold+.047,top,rubberEdge,blacktop);
            if(!tram)box({x,s*(w-.051),threshold-.129},{r+.03,.119,.041},boot,steel);
            if(lod==3){
                double u=x+r+.084;
                insert(s*(w+.027),u-.044,u+.044,threshold+.814,threshold+.984,.022,frame,steel);
                cheek(s*(w+.035),u-.02,u+.019,threshold+.882,threshold+.927,jacket,lens);
                cheek(s*(w+.039),x-r+.026,x-r+.099,threshold+.513,threshold+.572,ivory);
                if(!tram)cheek(s*(w+.069),x-r,x+r,threshold-.128,threshold-.093,sill,steel);
            }
        }
    }
    void gangway(double face,double w,double base,double top,bool tram=false){
        double d=face>0.?1.:-1.;
        double reach=tram?.269:.232;
        double far=face+d*reach;
        if(!lod){if(tram)box({face,0.,(top+base)*.5},{reach,w,.5*(top-base)},frame,blacktop);return;}
        fluted(std::min(face,far),std::max(face,far),w,base,top,tram?.093:.085);
        if(!tram){
            box({face+d*.101,0.,.774},{.159,.354,.125},frame,blacktop);
            if(lod>=2){
                endPlate(far+d*.014,-w+.138,w-.138,base+.028,top-.14,.08,coal,blacktop);
                endPlate(far+d*.022,-.337,.337,base+.131,top-.229,.098,boot,steel);
                endPlate(far+d*.034,-.237,.237,top-.991,top-.296,.039,visor,glass);
                for(double s:{-1.,1.})rod({face,s*.82,1.041},{far,s*.801,.952},.063,frame,blacktop,5);
            }
        }
    }
    void autoCoupling(double x){
        if(!lod)return;
        box({x-.15,0.,.695},{.181,.292,.141},frame,blacktop);
        box({x+.034,0.,.672},{.079,.191,.089},boot,steel);
        if(lod<2)return;
        rod({x+.061,-.1,.742},{x+.151,-.1,.742},.078,sill,steel,7,true);
        rod({x+.079,.1,.719},{x+.153,.1,.719},.069,rubberEdge,steel,7,true);
        for(double y:{-.222,.222}){
            rod({x-.168,y,.873},{x+.094,y,.552},.033,coal,blacktop);
            rod({x-.137,y,.587},{x+.052,y,.481},.026,rail,steel);
        }
    }
    void taxiWindow(double x,double w,double z,double top,bool diesel){
        for(double s:{-1.,1.}){
            double back=x-(diesel?.975:.843);
            polygon({back,s*(w+.009),z},{x-.088,s*(w-.012),z+.056},
                    {x-.161,s*(w-.023),top-.023},{back,s*(w+.009),top},visor,blacktop);
            polygon({back+.047,s*(w+.017),z+.062},{x-.152,s*(w-.002),z+.105},
                    {x-.234,s*(w-.016),top-.068},{back+.049,s*(w+.017),top-.044},screen,glass);
            if(lod>=2){
                insert(s*(w+.021),back+.104,back+.669,z-.368,z-.17,.016,frame,blacktop);
                cheek(s*(w+.024),back+.142,back+.406,z-.292,z-.211,boot,steel);
                rod({back+.322,s*(w+.027),z+.019},{back+.322,s*(w+.027),top-.06},.016,boot,steel);
            }
        }
    }
    void dieselFront(double front,double w,double z,double h,bool lead){
        // Compact 23 m regional diesel. Front corridor, narrow divided
        // windscreens, deep snowplough-shaped valance and inset coupler.
        const double face=front-.273;
        Section a{front-1.037,w,z,h},b{front-.569,w-.012,z+.021,h-.057},c{face,1.242,z+.043,h-.128};
        envelope(a,b,body,darkRoof);envelope(b,c,sunflower,sunflower);closeEnd(c,1,sunflower);
        taxiWindow(front-.749,w,2.016,2.937,true);
        double nose=front-.252;
        // Skirt sides taper inwards at rail level.
        Rib low{front-1.017,nose,.882,.249,.046},high{front-1.437,nose,1.234,1.052,.056};
        skin(low,high,sunflower,paint,true);
        endPlate(nose+.011,-.439,.439,.446,1.048,.027,coal,blacktop);
        autoCoupling(nose+.022);
        double bell=front+.094;
        box({(face+bell)*.5,0.,2.24},{(bell-face)*.5,.441,1.176},frame,blacktop);
        endPlate(bell+.008,-.395,.395,1.094,3.291,.031,boot,blacktop);
        endPlate(bell+.021,-.284,.284,1.189,3.159,.018,sunflower);
        for(double d:{-1.,1.}){
            double y=.811*d;
            endPlate(face+.028,y-.342,y+.342,1.908,2.963,.068,rubberEdge,blacktop);
            endPlate(face+.041,y-.29,y+.29,1.969,2.913,.052,screen,glass);
            endPlate(face+.031,y-.315,y+.315,3.036,3.287,.072,frame,blacktop);
            endPlate(face+.044,y-.356,y+.356,1.149,1.392,.066,rubberEdge,blacktop);
            endPlate(face+.033,y-.329,y+.329,1.561,1.824,.029,frame,blacktop);
            if(lod){
                double lamp=y+d*.136;
                endPlate(face+.041,y-.312,y+.307,1.591,1.798,.022,boot,steel);
                rod({face+.043,lamp,1.694},{face+.082,lamp,1.694},.089,lead?lumen:cherry,lens,9,true);
                rod({face+.044,y-d*.143,1.694},{face+.086,y-d*.143,1.694},.077,lead?falun:cool,lens,7,true);
                if(d<0.)endPlate(face+.048,y-.187,y+.144,3.104,3.161,.017,amber,lens);
                if(lod>=2){
                    rod({face+.062,y+d*.204,1.941},{face+.064,y-d*.177,2.29},.021,rubberEdge,blacktop);
                    rod({face+.074,y-d*.181,2.074},{face+.074,y-d*.169,2.703},.019,frame,blacktop);
                    endPlate(face+.061,y-.282,y+.246,2.805,2.908,.013,visor,glass);
                    box({bell+.032,d*.349,2.247},{.044,.031,1.128},coal,blacktop);
                    box({front-.039,d*.447,2.24},{.082,.017,1.082},boot,blacktop);
                    rod({bell+.068,d*.315,1.186},{bell+.068,d*.315,3.206},.017,weathered,steel);
                    if(lod==3){
                        endPlate(bell+.052,d*.169-.026,d*.169+.026,1.934,2.142,.005,boot,steel);
                        for(int j=0;j<4;j++)endPlate(face+.064,y-.217+j*.1,y-.163+j*.1,1.987,2.052,.001,ivory);
                    }
                }
            }
        }
        if(lod)endPlate(bell+.033,-.249,.249,3.257,3.356,.046,lead?ivory:frame,lens);
    }

    // Wide-front electric. The yellow panel is carried into curved cheeks,
    // with a low cutout around the coupling and flush lamps on each side.
    void electricFront(double x,double w,double z,double h,bool lead){
        const double face=x-.109;
        Section a{x-1.414,w,z,h},b{x-.828,1.378,z-.014,h-.026};
        Section c{face-.297,1.304,z-.032,h-.089},d{face,1.131,z+.084,h-.206};
        envelope(a,b,body);envelope(b,c,body,body);envelope(c,d,body,body);closeEnd(d,1,body);
        taxiWindow(x-1.154,w,2.06,3.013,false);
        Rib low{x-1.301,face-.061,1.046,.264,.229},high{x-1.856,face+.008,1.288,1.068,.179};
        skin(low,high,body,paint,true);
        endPlate(face+.029,-.463,.463,.374,1.043,.088,rubberEdge,blacktop);
        autoCoupling(face-.039);
        // Raked front mask and two large panes. Keep the lower taper
        // visible when the train is only a few pixels high.
        double lip=face+.079;
        for(double s:{-1.,1.}){
            polygon({lip,0,1.179},{lip-.012,s*.62,1.179},
                    {lip-.013,s*.955,1.842},{lip,0.,1.842},sunflower);
            polygon({lip,0,1.827},{lip-.013,s*.955,1.827},
                    {lip-.029,s*.929,3.106},{lip-.027,0.,3.106},rubberEdge,blacktop);
            double y=.473*s;
            endPlate(lip+.013,y-.412,y+.412,1.978,2.94,.076,glazing,glass);
            if(lod){
                endPlate(lip+.018,y-.361,y+.356,2.729,2.927,.008,visor,glass);
                if(s<0.)endPlate(lip+.03,y-.301,y+.239,2.812,2.871,.011,amber,lens);
                for(int k=0;k<3;k++){
                    V p{face+.034,s*(.836+.111*k),1.344+.099*k};
                    double r=k==2?.091:.066;
                    rod(p,p+V{.027,0,0},r+.024,boot,steel,8);
                    rod(p+V{.026,0,0},p+V{.041,0,0},r,k==2?(lead?lumen:cherry):k?cool:falun,lens,8,true);
                }
                rod({face+.048,.487*s,1.111},{face+.044,1.062*s,1.111},.05,boot,blacktop,6);
                if(lod>=2){
                    rod({lip+.034,y-.233*s,1.901},{lip+.036,y+.229*s,2.266},.021,coal,blacktop);
                    rod({lip+.041,y+.236*s,2.039},{lip+.043,y+.223*s,2.684},.017,boot,blacktop);
                    for(int j=0;j<3;j++)endPlate(lip+.02,y-.094+.069*j,y-.05+.069*j,1.641,1.709,.003,frame);
                    rod({face+.074,.339*s,1.069},{face+.081,.418*s,.717},.034,coal,blacktop);
                }
            }
        }
        endPlate(lip-.031,-.922,.922,3.108,3.311,.143,sunflower);
        if(lod){
            endPlate(lip+.01,-.112,.112,3.161,3.261,.031,lead?lumen:boot,lens);
            endPlate(lip+.026,-.029,.029,1.944,3.021,.006,boot,blacktop);
        }
    }

    void expressCab(double x,double w,double base,double h,bool lead){
        // A curved windscreen and split coupling cover share one
        // continuous shell. Wipers and light recesses follow its sections.
        const Section ribs[]={
            {x-5.95,w,base,h},{x-5.154,w-.002,.475,h-.003},{x-4.309,1.352,.472,3.767},
            {x-3.842,1.346,.466,3.699},{x-3.396,1.331,.462,3.565},
            {x-3.114,1.32,.451,3.448},{x-2.676,1.304,.444,3.207},
            {x-2.143,1.277,.434,2.809},{x-1.824,1.245,.453,2.529},
            {x-1.746,1.231,.466,2.455},{x-1.415,1.203,.496,2.209},
            {x-1.166,1.164,.523,2.047},{x-.847,1.111,.573,1.893},
            {x-.566,1.007,.653,1.763},{x-.366,.883,.737,1.681},
            {x-.2,.747,.834,1.581},{x-.069,.581,.935,1.466},
            {x-.008,.386,1.014,1.36},{x,.079,1.096,1.307}};
        constexpr double ny[]={0.,.632,.796,.908,.981,1.,.979,.901,.764,.641,.502,.343,.179,0.};
        constexpr double nz[]={0.,.036,.102,.219,.38,.571,.728,.841,.921,.965,.985,.996,.999,1.};
        auto sample=[&](int i,int j,double s){
            Section u=ribs[i];
            V p=at(u,j,s);
            double blend=std::min(1.,.082*i+.014*i*i);
            return p+(V{u.x,u.w*ny[j]*s,u.base+(u.roof-u.base)*nz[j]}-p)*blend;
        };
        // Align the paint break to a single continuous curve over the
        // front. Interpolating the ring avoids a stair-step on the cheek.
        auto point=[&](int i,int j,double s){
            if(i<10||j==13||!j)return sample(i,j,s);
            constexpr double boundary[]={9.031,9.084,9.113,9.092,8.928,8.586,7.781,6.065,4.577};
            double edge=boundary[i-10];
            double t=j<=9?j*edge/9.:edge+(j-9)*.25*(13.-edge);
            int k=int(t);
            return sample(i,k,s)*(1.-(t-k))+sample(i,k+1,s)*(t-k);
        };
        auto normal=[&](int i,int j,double s){
            V along=point(std::min(18,i+1),j,s)-point(std::max(0,i-1),j,s);
            V across=point(i,std::min(13,j+1),s)-point(i,std::max(0,j-1),s);
            if(j==13||!j)across.z=0.;
            return (across.cross(along)*s).unit();
        };
        for(double s:{-1.,1.}){
            int prev=0;
            for(int i=1;i<=18;++i){
                if(!lod&&i!=4&&i!=8&&i!=12&&i!=16&&i!=18)continue;
                if(lod==1&&(i==1||i==3||i==6||i==9||i==11||i==14||i==15||i==17))continue;
                int old=0;
                for(int j=1;j<=13;j++){
                    if(!lod&&j!=3&&j!=6&&j!=8&&j!=9&&j!=13)continue;
                    if(lod==1&&(j==1||j==3||j==5||j==7||j==11||j==12))continue;
                    if(lod==2&&(j==1||j==3||j==12))continue;
                    bool screenFront=i>=6&&i<=9&&j>=9;
                    bool blackMask=i>=5&&i<=9&&j>=9;
                    bool yellowTip=i>=10&&j>=10;
                    P tint=screenFront?glazing:blackMask?visor:yellowTip?sunflower:
                           j<=3?boot:i<=3&&j>=10?darkRoof:body;
                    auto A=point(prev,old,s),B=point(i,old,s),C=point(i,j,s),D=point(prev,j,s);
                    if(s>0.)polygon(B,A,D,C,tint,screenFront?glass:paint);
                    else polygon(A,B,C,D,tint,screenFront?glass:paint);
                    if(lod>=1){
                        V n0=normal(prev,old,s),n1=normal(i,old,s),n2=normal(i,j,s),n3=normal(prev,j,s);
                        if(s>0.){std::swap(n0,n1);std::swap(n2,n3);}
                        int jv=int(parts.size())-6;
                        for(V n:{n0,n1,n2,n0,n2,n3})parts[jv++].n=vector(n);
                    }
                    old=j;
                }
                prev=i;
            }
            if(!lod)continue;
            // Cab side glass. Draw the glazing across the long shoulder
            // between the first door and the driver's screen.
            V back{x-5.253,s*(w+.014),2.128},front{x-3.842,s*1.374,2.141};
            polygon(back,front,{x-4.216,s*1.343,3.134},{x-5.162,s*1.368,3.037},frame,blacktop);
            polygon(back+V{.059,s*.006,.078},front+V{-.081,s*.011,.044},
                    {x-4.282,s*1.365,3.074},{x-5.126,s*1.378,2.982},screen,glass);
            // Follow the shoulder below the outer edge of the windscreen.
            for(int i=9;i<=12;i++){
                auto pad=[&](int k,int j,double t,double d){
                    return point(k,j,s)*(1.-t)+point(k,j+1,s)*t+normal(k,j,s)*d;
                };
                V a=pad(i-1,6,.069,.012),b=pad(i,6,.069,.012),c=pad(i,7,.76,.012),d=pad(i-1,7,.76,.012);
                polygon(a,b,c,d,visor,blacktop);
                if(lod>=2&&(i==11||i==12)){
                    V start=pad(i-1,6,.655,.028),end=pad(i,6,.63,.028);
                    rod(start,end,.043,lead?lumen:cherry,lens,5);
                    if(i==11)rod(pad(10,7,.33,.013),pad(10,7,.33,.051),.064,lead?ivory:cherry,lens,8,true);
                }
            }
            if(lod>=2){
                for(int i=6;i<=9;i++){
                    auto edge=[&](int k,int j){return point(k,j,s)+normal(k,j,s)*.016;};
                    rod(edge(i-1,8),edge(i,8),.028,rubberEdge,blacktop);
                    rod(edge(i-1,10),edge(i,10),.019,frame,blacktop);
                    if(i>=8)rod(edge(i,i+3),edge(i-1,i+2),.017,boot,blacktop);
                }
                // Covers meet in a shallow seam at the crest of the nose.
                for(int i=10;i<18;i++){
                    if(s<0.)rod(point(i,13,s),point(i+1,13,s),.011,tint(sunflower,.726),steel,4);
                }
                for(int j=9;j<13;j++)rod(point(11,j,s),point(11,j+1,s),.017,boot,blacktop,4);
                rod({x-4.826,s*1.401,2.149},{x-4.852,s*1.402,3.067},.023,frame,blacktop);
            }
        }
        for(int i=1;i<=13;i++){
            V mid{x,0.,1.203};
            tri(point(18,i-1,1.),point(18,i,1.),mid,i>=10?sunflower:body);
            tri(point(18,i,-1.),point(18,i-1,-1.),mid,i>=10?sunflower:body);
        }
        if(lod>=2){
            V c=point(4,13,1.);
            rod(c-V{.073,0,.021},c+V{.035,0,.026},.077,lead?ivory:boot,lens,7,true);
        }
    }

    void tramFace(double x,double start,double w,bool lead){
        // Tilt the glazing and the supporting corner posts together. The
        // plan view of the front is curved as well as swept back at eye level.
        struct Rim{double z,depth,width,post;};
        const Rim shape[]={
            {.128,.076,.942,.51},{.216,.013,.975,.51},{.408,0.,.997,.49},
            {.709,.012,1.,.48},{.816,.017,1.,.467},{1.011,.058,1.,.461},
            {1.218,.086,1.,.458},{1.284,.101,1.,.46},{1.442,.135,.998,.459},
            {2.688,.489,.983,.383},{2.914,.549,.976,.362},
            {3.122,.611,.952,.349},{3.208,.649,.936,.35},
            {3.325,.759,.872,.352},{3.383,.956,.787,.387}};
        auto ring=[&](int k,int i,double d){
            const auto& s=shape[k];
            double front=x-s.depth,side=d*w*s.width;
            switch(i){
                case 0:return V{start,side,s.z};
                case 1:return V{start+.079,side,s.z};
                case 2:return V{front-s.post,side*.946,s.z};
                case 3:return V{front-.282,side*.891,s.z};
                case 4:return V{front-.173,side*.809,s.z};
                case 5:return V{front-.091,side*.691,s.z};
                case 6:return V{front-.026,side*.411,s.z};
                default:return V{front,0.,s.z};
            }
        };
        for(double s:{1.,-1.}){
            int prev=0;
            for(int k=1;k<int(std::size(shape));k++){
                if(lod==0&&k!=4&&k!=7&&k!=10&&k!=14)continue;
                if(lod==1&&(k==1||k==3||k==6||k==8||k==12||k==13))continue;
                int old=0;
                for(int j=1;j<=7;j++){
                    if(lod==0&&j!=2&&j!=4&&j!=7)continue;
                    if(lod==1&&(j==1||j==5))continue;
                    V a=ring(prev,old,s),b=ring(prev,j,s),u=ring(k,j,s),v=ring(k,old,s);
                    const bool windscreen=j>=5&&(k>=8&&k<=13);
                    const bool flank=j==2&&k>=8&&k<=10;
                    const bool shine=windscreen||flank;
                    P coat=k==1?frame:k==5&&j>=4?rubberEdge:
                           shine?(k==9?screen:visor):j<=2&&k<=3?pane:
                           j<=2&&k<=7?body:band;
                    if(s<0.)polygon(a,b,u,v,coat,shine?glass:paint);
                    else polygon(b,a,v,u,coat,shine?glass:paint);
                    old=j;
                }
                prev=k;
            }
            for(int j=1;j<7;j++){
                V a=ring(14,j-1,s),b=ring(14,j,s),c=ring(14,7,s);
                if(s<0)tri(a,b,c,band);else tri(b,a,c,band);
            }
            if(lod>=1){
                V p{x-.075,s*.704,.902};
                for(int g=-1;g<=1;g++){
                    auto point=p+V{g*-.026,s*g*.154,0};
                    rod(point,point+V{.067,0.,0.},.063,boot,blacktop,8);
                    rod(point+V{.063,0.,0.},point+V{.072,0.,0.},.049,
                        g==0?(lead?lumen:cherry):g==1?falun:cool,lens,7,true);
                }
            }
        }
        tri(ring(14,0,-1.),ring(14,7,1.),ring(14,0,1.),band);
        polygon(ring(12,0,1.),ring(14,0,1.),ring(14,0,-1.),ring(12,0,-1.),band);
        if(lod){
            // Wipers and destination display lie in the raked screen.
            polygon({x-.453,-.601,2.681},{x-.453,.601,2.681},{x-.521,.601,2.941},{x-.521,-.601,2.941},rubberEdge,blacktop);
            polygon({x-.464,-.312,2.771},{x-.464,.218,2.771},{x-.482,.218,2.843},{x-.482,-.312,2.843},amber,lens);
            box({x-.021,0,.631},{.038,.198,.071},plate);
            if(lod>1){
                rod({x-.102,.409,1.319},{x-.324,-.205,2.192},.021,rubberEdge,blacktop);
                rod({x-.183,-.084,1.731},{x-.412,-.309,2.501},.019,coal,blacktop);
                rod({x-.115,.749,1.311},{x-.419,.612,2.401},.021,frame,blacktop);
                for(double d:{-1.,1.}){
                    rod({start+.646,d*1.173,2.591},{start+.766,d*1.474,2.673},.027,frame,blacktop);
                    box({start+.749,d*1.465,2.577},{.043,.048,.126},boot,blacktop);
                }
            }
        }
    }
    void street(bool lead,bool tail,bool wire,bool centre){
        // Five separately steered sections. Short fixed wheel modules
        // alternate with two suspended double-door passenger sections.
        bool cab=lead||tail;
        double a=.5*consist::tramPitch(cab?0:centre?2:1)-.234;
        const double w=1.303,h=3.261,z=.246;
        double stop=cab?a-1.643:a;
        Section left{-a,w,z,h},right{stop,w,z,h};
        envelope(left,right,pane,band);
        closeEnd(left,-1,frame);
        gangway(-a,1.214,.351,3.233,true);
        if(!cab){
            closeEnd(right,1,frame);
            gangway(a,1.214,.351,3.233,true);
        }
        for(double s:{-1.,1.}){
            cheek(s*(w+.003),-a,stop,.734,1.249,body);
            cheek(s*(w+.005),-a,stop,1.257,2.687,rubberEdge,blacktop);
            if(lod){
                cheek(s*(w+.009),-a,stop,.686,.773,band);
                cheek(s*(w+.008),-a,stop,2.644,2.808,body);
                if(lod>=2)cheek(s*(w+.018),-a,stop,.334,.401,tint(pane,.72));
            }
        }
        if(cab){
            tramFace(.5*consist::tramCab,stop,w,lead);
            saloon(-a+.133,.171,w,1.327,2.566,2,true);
            entry(.826,w,.531,.359,2.622,false,true);
        }else if(!centre){
            entry(-2.542,w,.692,.359,2.622,true,true);
            entry(2.542,w,.692,.359,2.622,true,true);
            saloon(-1.752,1.752,w,1.327,2.566,2,true);
        }else saloon(-a+.093,a-.093,w,1.327,2.566,2,true);
        if(centre||cab){
            double axle=cab?-1.171:0.;
            bogie(axle,.687,false,.325,.899);
            for(double s:{-1.,1.}){
                cheek(s*(w+.033),axle-1.322,axle+1.283,.237,.668,tint(pane,.841));
                if(lod>1)for(int k=-4;k<=4;k++){
                    double x=axle+.083*k;
                    cheek(s*(w+.041),x-.019,x+.019,.379,.564,tint(pane,.597),steel);
                }
            }
        }
        if(lod){
            double centreX=(stop-a)*.5,reach=(stop+a)*.5;
            box({centreX,0.,3.247},{reach-.094,.837,.089},darkRoof,steel);
            if(wire)pantograph(-.15,3.327,1.619);
            else roofAC(centreX,3.326,centre?.919:cab?1.206:1.76);
            // Short extensions along the roof sides screen the equipment.
            for(double s:{1.,-1.}){
                box({centreX,s*1.067,3.134},{reach-.016,.116,.237},band);
                if(lod>=2){
                    cheek(s*1.187,-a+.014,stop-.013,3.008,3.066,boot,steel);
                    for(int k:{-1,1}){
                        double x=centreX+k*reach*.743;
                        cheek(s*1.194,x-.061,x+.061,3.017,3.058,amber,lens);
                    }
                }
            }
        }
    }

    void passenger(Model model,bool lead,bool tail,bool wire,bool centre=false){
        if(model==Tram){street(lead,tail,wire,centre||wire);return;}
        const bool fast=model==Express,diesel=model==Diesel,cab=lead||tail;
        double pitch=fast?consist::intercity:diesel?consist::regional:consist::electric;
        double a=pitch*.5-.204,w=fast?1.363:diesel?1.349:1.391;
        double h=fast?3.789:diesel?3.718:3.631;
        double floor=fast?.475:diesel?.984:.947;
        double x=-a,stop=cab?a-(fast?5.95:diesel?1.037:1.414):a;
        double sillHeight=fast?1.966:diesel?1.92:1.854;
        double lintel=fast?2.954:diesel?2.941:2.946;
        double pivot=consist::suspension(model,0);
        Section rear{x,w,floor,h},front{stop,w,floor,h};
        envelope(rear,front,body);
        closeEnd(rear,-1,boot);
        gangway(-a,.688,1.033,3.182);
        if(cab){
            if(fast)expressCab(a,w,floor,h,lead);
            else if(diesel)dieselFront(a,w,floor,h,lead);
            else electricFront(a,w,floor,h,lead);
        }else{
            closeEnd(front,1,boot);
            gangway(a,.688,1.033,3.182);
        }
        if(!fast)bottom(a-(cab?.348:.0),pivot,true);
        else {
            // AC equipment beneath a dark skirt, relieved around bogies.
            bogie(-pivot);bogie(pivot);
            box({0.,0.,.503},{pivot-1.573,1.207,.176},boot,blacktop);
            for(double sign:{-1.,1.}){
                cheek(sign*(w+.007),x,stop,.667,1.152,tint(body,.813));
                if(lod){
                    for(int k=-3;k<=3;k++){
                        double u=k*1.962;
                        insert(sign*(w+.016),u-.911,u+.913,.718,1.053,.034,tint(body,.751),steel);
                        if(lod==3)cheek(sign*(w+.023),u-.752,u-.588,.946,.973,tin,steel);
                    }
                }
            }
        }
        for(double s:{-1.,1.}){
            double y=s*(w+.009);
            if(fast)cheek(y,x,stop,sillHeight-.081,lintel+.097,rubberEdge,blacktop);
            cheek(y,x,stop,1.321,fast?1.386:1.551,pane);
            if(lod){
                cheek(s*(w+.013),x+.018,stop,1.559,1.617,band);
                cheek(s*(w+.013),x+.036,stop,3.096,3.134,tint(amber,.902));
                if(lod>=2){
                    double q=cab?stop-1.748:stop-.83;
                    cheek(s*(w+.014),q-.272,q+.261,1.673,1.762,tint(pane,.774));
                    cheek(s*(w+.018),q-.19,q+.116,1.704,1.726,ivory);
                    for(double end:{x+.124,stop-.124})cheek(s*(w+.011),end-.019,end+.019,1.41,3.09,boot,steel);
                }
            }
        }
        if(fast||diesel){
            double left=x+(fast?1.05:1.134);
            double right=stop-(cab?(fast?.791:1.423):1.109);
            double radius=fast?.535:.476;
            entry(left,w,radius,1.117,3.019,false);
            entry(right,w,radius,1.117,3.019,false);
            double y0=left+radius+.427,y1=right-radius-.426;
            int panes=fast?(cab?8:11):10;
            if(diesel&&cab)y1-=.341;
            saloon(y0,y1,w,sillHeight,lintel,panes,fast,3);
            if(diesel&&cab&&lod)for(double d:{-1.,1.})cheek(d*(w+.008),right+.564,stop-.812,1.674,1.791,pane);
        }else{
            double left=-3.384,right=3.398;
            entry(left,w,.724,1.074,3.036,true);
            entry(right,w,.724,1.074,3.036,true);
            saloon(x+.193,left-.879,w,sillHeight,lintel,3,true);
            saloon(left+.88,right-.88,w,sillHeight,lintel,3,true,2);
            saloon(right+.88,stop-(cab?1.734:.187),w,sillHeight,lintel,cab?2:3,true,1);
            if(cab){
                entry(stop-1.232,w,.383,1.084,3.004,false);
                if(lod>1)for(double sign:{-1.,1.})cheek(sign*(w+.027),stop-.695,stop-.646,1.124,1.586,cool,steel);
            }
        }
        if(lod){
            double span=stop-x;
            if(wire)pantograph(x+.234*span,h);
            else roofAC(x+.274*span,h,fast?1.763:1.339);
            roofAC(x+.742*span,h,fast?1.82:1.274);
            if(lod>=2){
                for(double side:{1.,-1.}){
                    double y=side*.831;
                    rod({x+.244,y,h-.057},{stop-.291,y,h-.057},.023,rail,steel);
                    if(wire)rod({x+.763,side*.681,h-.023},{stop-.886,side*.681,h-.023},.043,boot,blacktop);
                }
                int lines=lod==3?14:6;
                double u=.5*(x+stop);
                box({u,0.,h-.039},{.804,.591,.068},boot,steel);
                for(int k=0;k<lines;k++){
                    double q=u-.731+k*1.462/(lines-1);
                    upper(q-.026,q+.026,-.545,.545,h+.044,weathered,steel);
                }
            }
        }
    }
};
} // namespace groundfleet::trains
