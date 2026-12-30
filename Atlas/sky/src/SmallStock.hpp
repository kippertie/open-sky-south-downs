#pragma once
#include "HerdForm.hpp"

namespace grazing {
// Sheep and goats share foot bones, but not the same fleece, chest,
// neck carriage or horn growth. A few broken locks soften the lower
// edge of the fleece without adding a mass of particles to a flock.
struct SmallStock:Form {
    static constexpr V up{0.,0.,1.},left{0.,1.,0.},along{1.,0.,0.};
    bool goat,feral,spiral,horned,flecked;
    double baby,depth,length,girth,rest,feed,drop,leggy,skull;
    V poll,muzzle;
    C body,face,leg,nose,tip,tag;
    Frame head;
    SmallStock(Mesh& dst,const Life& life,Frame axes,int tier):Form(dst,life,axes,tier){
        goat=a.m==Caprine;
        feral=a.type==WildGoat;
        spiral=a.type==Blackface||(a.type==GreyHill&&uniform(a.id+336)<.116);
        horned=(goat||spiral)&&!a.juvenile;
        flecked=!goat&&(a.type==Speckle||a.type==Mule||a.type==Blackface);
        baby=a.baby;
        depth=goat?(feral?.029:.006):a.fleece*(a.type==Downland?.058:.075);
        length=(1.-.145*baby)*(.96+.081*uniform(a.id+79))*(goat?.986:a.type==Heath?.954:1.);
        girth=(goat?.872:1.)*(1.-.137*baby)*(.944+.116*uniform(a.id+1007));
        leggy=.074*baby+(goat?.05:0.);
        rest=a.nap;feed=a.feast;
        drop=(.299+leggy-.77*depth)*rest-a.rise;
        skull=(1.+.117*baby)*(goat?.954:1.);
        double jaw=(goat?.236:.258)*(1.-.214*baby)*skull;
        double down=jaw*lerp(goat?.578:.518,.886,feed);
        double dx=std::sqrt(jaw*jaw-down*down);
        double high=(goat?1.058:.929)-drop-.053*rest-.041*baby+a.face*.368;
        double low=.071*skull+.888*jaw+.162*a.face;
        double turn=a.look*(goat?1.16:.929);
        double stretch=(.495+.173*feed)*(1.-.068*baby);
        poll={stretch+.09*std::sin(feed*3.14159265),(.213+.168*feed)*std::sin(turn),lerp(high,low,feed)};
        muzzle=poll+V{std::cos(turn)*dx,std::sin(turn)*dx,-down};
        head=basis(poll,muzzle-poll);
        body=a.shades.main;face=a.shades.brow;leg=a.shades.leg;
        bool dark=a.type==Blackface||a.type==Downland||a.type==DarkFleece;
        tip=dark?mix(iron,body,.062):mix(face,coffee,.518);
        nose=dark||goat?iron:mix(coffee,skin,.294);
        constexpr C dye[]={rgb(66,128,158),rgb(163,67,78),rgb(83,143,95),rgb(187,128,78),rgb(119,84,149)};
        tag=mix(dye[int(a.tag)%5],body,.169);
    }
    double back(double x)const{return .263+(x-.263)*length;}
    struct Slice{V c,w,h;};
    void fleece(){
        Slice ribs[20];
        int count=0;
        auto rib=[&](double x,double top,double base,double half,double scale=1.){
            top+=depth*scale;
            base=std::max(drop+.029,base+leggy-.77*depth*scale);
            double w=(half+depth*scale*.844)*girth;
            ribs[count++]={{back(x),0.,(top+base)*.5-drop},left*w,up*((top-base)*.5)};
        };
        rib(-.538,.564,.563,.001,.001);rib(-.516,.641,.438,.091,.507);
        rib(-.473,.699,.372,.138,.855);rib(-.409,.728,.34,.157);
        rib(-.314,.728,.336,.164);rib(-.214,.718,.333,.161);
        rib(-.119,.71,.326,.166);rib(-.026,.709,.318,.171);
        rib(.077,.718,.323,.169);rib(.163,.731,.335,.162);
        rib(.227,.744,.351,.153);rib(.263,.751,.362,.148);
        V high=ribs[11].c+ribs[11].h,low=ribs[11].c-ribs[11].h;
        V upper=poll-head.f*.081+head.u*.024;
        V lower=poll+head.f*.056-head.u*.093;
        auto spline=[](V a,V b,V c,V d,double t){
            double s=1.-t;
            return a*(s*s*s)+b*(3.*s*s*t)+c*(3.*s*t*t)+d*(t*t*t);
        };
        auto neck=[&](double t,double width){
            V h=spline(high,{.378,0.,.774+depth-drop-feed*.059},
                       upper+V{-.123,-poll.y*.473,lerp(-.164,.176,feed)},upper,t);
            V l=spline(low,{.491,0.,.373+leggy-drop-.547*depth+.055*feed},
                       lower+V{-.043-.061*feed,-poll.y*.29,lerp(-.203,.105,feed)},lower,t);
            V y=between(left,head.l,smooth(t)).unit();
            ribs[count++]={(l+h)*.5,y*(girth*width+depth*(1.-t)*.71),(h-l)*.5};
        };
        neck(.094,.137);neck(.227,.126);neck(.391,.113);
        neck(.563,.094);neck(.741,.082);neck(.893,.076);neck(1.,.068);
        if(lod<=1){
            auto band=[&](int k){
                auto& r=ribs[k];
                C dye=a.tag>0.&&k==5?mix(body,tag,.548):body;
                return Band{r.c,r.w*(lod==0?1.178:1.096),r.h,dye};
            };
            if(lod==0)bands({band(1),band(4),band(10),band(14),band(18)},4);
            else bands({band(1),band(3),band(5),band(8),band(11),band(14),band(18)},6);
            return;
        }
        int n=lod==4?20:lod==3?12:8,stride=lod==2?2:1;
        SkinPoint shell[2][20];
        C colour[2][20];
        int step=0;
        double farm=4.8+1.2*(uniform(a.id+97)-.5);
        for(int i=0;i<count;i+=stride){
            const auto& r=ribs[i];
            const auto& prev=ribs[std::max(0,i-stride)];
            const auto& next=ribs[std::min(count-1,i+stride)];
            auto row=shell[step&1],last=shell[1-(step&1)];
            auto tint=colour[step&1],old=colour[1-(step&1)];
            for(int j=0;j<n;j++){
                auto sc=directions()[n][j];
                V v=r.w*sc.y+r.h*sc.z;
                V tangent=r.h*sc.y-r.w*sc.z;
                V axis=next.c-prev.c+(next.w-prev.w)*sc.y+(next.h-prev.h)*sc.z;
                V normal=tangent.cross(axis).unit();
                if(!i)normal=along*(-1.);
                double curls=uniform(a.id+i*356+j*77);
                double roll=std::sin(.76*j+shift+1.993*i);
                double fuzzy=depth*(i==0?0.:i>=12?(18.-i)/6.:1.);
                double uneven=fuzzy*(.17*(curls-.5)+.057*roll);
                V p=r.c+v+normal*uneven;
                if(lod==4&&depth>.019&&i>1&&i<15){
                    double skew=(uniform(a.id+311*i+419*j)-.5)*.465;
                    p=p+axis*(skew*.5)+tangent*(.086*roll);
                }
                p.z=std::max(.019,p.z-.184*fuzzy*sat(-sc.z+.2)*curls);
                if(lod>=3&&i>0){
                    V rough=along*(curls-.5)+tangent*(1.474*roll);
                    normal=(normal+rough*(5.29*fuzzy)).unit();
                }
                double shade=.868+.132*sc.z+(.051+1.42*fuzzy)*(curls-.5);
                row[j]={p,normal,.0,shade};
                tint[j]=body;
                // A coloured farm mark is part of the surface, including
                // on a newly shorn back. Mark colour is shared by a group.
                if(a.tag&&sc.z>.887){
                    double edge=(i-farm-.23*sc.y)/(stride*.749);
                    tint[j]=mix(body,tag,1.-smooth(std::abs(edge)));
                }
                if(goat&&a.hill&&sc.z>.924)tint[j]=mix(body,face,.224);
            }
            if(step)for(int j=0,k=n-1;j<n;k=j++){
                // Larger locks bridge four corners of this patch. No
                // overlapping cards or floating fibres at the silhouette.
                bool fringe=lod==4&&depth>.019&&i>1&&i<15&&std::abs(directions()[n][j].z)<.884;
                if(fringe){
                    uint32_t q=a.id+827u*i+27311u*j;
                    double length=depth*(.046+.127*uniform(q+3));
                    auto centre=[&](V a,V b,V c,V d){
                        double u=.31+.365*uniform(q+14),v=.287+.41*uniform(q+761);
                        return between(between(a,b,u),between(c,d,u),v);
                    };
                    V local=centre(last[k].n,last[j].n,row[k].n,row[j].n).unit();
                    V p=centre(last[k].p,last[j].p,row[k].p,row[j].p);
                    p=p+local*(length*.418)-up*std::min(.40*p.z,length*.711);
                    V v=(local+up*(.11*uniform(q))+along*(.253*(uniform(q+12)-.5))).unit();
                    SkinPoint clip{p,v,0.,.839+.132*local.z+.071*uniform(q+10)};
                    patch(last[k],last[j],clip,body);patch(last[j],row[j],clip,body);
                    patch(row[j],row[k],clip,body);patch(row[k],last[k],clip,body);
                }else{
                    vertex(last[k],old[k]);vertex(last[j],old[j]);vertex(row[j],tint[j]);
                    vertex(last[k],old[k]);vertex(row[j],tint[j]);vertex(row[k],tint[k]);
                }
            }
            step++;
        }
    }

    V at(double t,double y,double z)const{
        return between(poll,muzzle,t)+head.l*(y*skull)+head.u*(z*skull);
    }
    void horns(double sign){
        V root=at(-.056,sign*.045,.075);
        // The horn is carried with the skull. A Scottish Blackface curls
        // around the ear. A goat sweeps back over the poll.
        double scale=(.718+.321*uniform(a.id+483))*(feral?1.18:goat?.857:1.);
        V right=head.l*sign;
        V high=head.u*.761-head.f*.649;
        V rear=head.u*(-.649)-head.f*.761;
        auto location=[&](double u){
            if(goat)return root+(rear*(.069*u+.243*u*u)+high*(.393*u-.183*u*u)+right*(.126*u))*scale;
            double t=4.793*u;
            return root+(rear*(.101*std::sin(t-.394)+.041*u+.038)+high*(.128*std::cos(t)-.119)
                       +right*(.208*u+.032*std::sin(t*.5)))*scale;
        };
        int count=lod==4?14:lod==3?9:lod==2?5:lod==1?3:2;
        C shade=goat?mix(bone,coffee,.338):mix(wool,bone,.633);
        // A single swept surface. Maintain the section orientation through
        // the crown of the curl, where a world-up frame would turn over.
        int n=lod==4?6:lod==3?4:3;
        SkinPoint ring[2][6];
        V side{},last{};
        for(int i=0;i<=count;i++){
            double t=double(i)/count;
            V p=location(t);
            V f=(location(t+.01)-location(t-.01)).unit();
            V u=f.cross(right).unit();
            V v=f.cross(u).unit();
            double w=.001+(goat?.029:.036)*scale*(1.-t*t);
            if(lod<2){
                V delta=u*w*1.12;
                if(i)quad(last+side,last-side,p-delta,p+delta,shade);
                last=p;side=delta;
                continue;
            }
            double colour=(1.-.217*t)*(.937+.113*uniform(a.id+111+i));
            auto row=ring[i&1],prev=ring[1-(i&1)];
            for(int j=0;j<n;j++){
                auto d=directions()[n][j];
                V r=u*d.y+v*d.z;
                row[j]={p+r*w,(r+f*(t*.19)).unit(),0.,colour};
            }
            if(i)for(int j=0,k=n-1;j<n;k=j++){
                patch(prev[k],prev[j],row[j],shade);
                patch(prev[k],row[j],row[k],shade);
            }
        }
    }
    void features(){
        auto row=[&](double t,double z,double width,double h){return Station(at(t,0.,z),skull*width,skull*h);};
        int n=lod==4?13:lod==3?8:5;
        if(lod>=3){
            loft({row(-.282,-.013,.005,.013),row(-.217,-.006,.068,.077),
                  row(-.111,.003,.089,.096),row(.04,.01,.094,.106),row(.209,.0,.097,.107),
                  row(.347,-.003,.093,.098),row(.517,-.013,.078,.088),row(.682,-.014,.066,.073),
                  row(.857,-.002,.057,.061),row(.966,.001,.058,.05),row(1.027,.002,.02,.024)},
                 head.l,head.u,n,face);
            pod(at(.968,0.,.011),head.f,.032*skull,.055*skull,.036*skull,nose,lod==4?8:5);
            pod(at(.846,a.face*.121,-.046),head.f+head.u*.196,.047*skull,.044*skull,.024*skull,tip,6);
        }else if(lod==2){
            loft({row(-.19,0.,.059,.06),row(.104,0.,.094,.11),row(.351,0.,.097,.101),
                  row(.816,-.002,.063,.069),row(1.025,0.,.039,.038)},
                 head.l,head.u,n,face);
        }else{
            V crown=at(.093,0.,.115),chin=at(.219,0.,-.096);
            V back=at(-.164,0.,-.017),tipTop=at(.971,0.,.049),tipBase=at(1.02,0.,-.033);
            for(double sign:{-1.,1.}){
                V cheek=at(.282,sign*.101,.01);
                flat(back,crown,cheek,face);flat(back,cheek,chin,face);
                flat(crown,cheek,tipTop,face);flat(cheek,chin,tipBase,face);
                flat(cheek,tipTop,tipBase,face);
            }
        }
        if(lod==0){
            if(goat&&horned){horns(-1.);horns(1.);}
            return;
        }
        for(double sign:{-1.,1.}){
            V ear=at(.024,sign*.07,.05);
            double roll=uniform(a.id+131+int(sign*13))-.53;
            double rise=goat?.497:flecked?.156:-.063;
            V d=(head.l*sign+V{-.147-.143*roll,0.,rise+.44*roll+.296*a.flick}).unit();
            V end=ear+d*(goat?.14:.137)*skull;
            V middle=between(ear,end,.558);
            V u=V{0.,0.,1.}.cross(d).unit()*(-sign);
            V w=(d.cross(u)*sign+u*.441).unit();
            if(lod>=3){
                V bend=middle+u*.014;
                V hi=bend+w*.039,lo=bend-w*.035;
                V inner=between(ear,middle,.44),outer=between(middle,end,.659);
                V mid=middle-u*.007;
                V innerTop=inner+u*.011+w*.028,innerLow=inner+u*.011-w*.027;
                V outerTop=outer+u*.004+w*.022,outerLow=outer+u*.004-w*.019;
                C pink=mix(face,skin,.328);
                // Two thin surfaces around a dark cupped centre.
                flat(ear,innerTop,mid,tip);flat(ear,mid,innerLow,tip);
                flat(innerTop,hi,mid,face);flat(innerLow,mid,lo,face);
                flat(mid,hi,outerTop,pink);flat(mid,outerLow,lo,pink);
                flat(mid,outerTop,end,pink);flat(mid,end,outerLow,pink);
                flat(ear,innerLow,innerTop,face);
                quad(innerTop,innerLow,lo,hi,face);
                quad(hi,lo,outerLow,outerTop,face);
                flat(outerTop,outerLow,end,tip);
                V eye=at(.287,sign*.092,.027);
                pod(eye,head.f+head.u*.193,.018*skull,.011*skull,.012*skull,dim(iron,.772),6);
                if(lod==4){
                    orb(eye+head.l*(sign*.009)+head.u*.004,.0023,creamEye());
                    limb(at(.147,sign*.084,.048),at(.355,sign*.086,.042),.008,.004,mix(face,body,.246),5);
                    pod(at(.993,sign*.038,.026),head.f-head.u*.37,.01,.006,.005,iron,4);
                    limb(at(.804,sign*.051,-.038),at(1.018,sign*.016,-.021),.003,.003,iron,4);
                    if(!feral&&uniform(a.id+428)<.876){
                        V pin=bend-w*.019;
                        V shift=u*.013;
                        V tag=pin-up*.036;
                        quad(pin-d*.013+shift,pin+d*.013+shift,tag+d*.011+shift,tag-d*.011+shift,tagYellow);
                        limb(pin,pin+shift,.006,.007,tagYellow,4);
                    }
                }
                if(flecked){
                    C mark=a.type==Blackface?mix(face,wool,.564):mix(iron,face,.276);
                    int dots=a.type==Blackface?3:7;
                    for(int i=0;i<dots;i++){
                        uint32_t key=a.id+115*i+(sign>0?36:17);
                        if(uniform(key)<.239)continue;
                        double f=.176+.482*uniform(key+77),h=.05*uniform(key+362)-.044;
                        double radius=.007+.008*uniform(key+129);
                        double t=sat((f-.207)/.475);
                        double plane=.097-.031*t*t-.005*t;
                        double lift=h+.011*std::sin(3.141593*t);
                        double away=std::sqrt(std::max(.0,plane*plane-.891*lift*lift));
                        V p=at(f,sign*(away-.0025),h);
                        pod(p,head.f,radius,.008,radius*.778,mark,4);
                    }
                }
            }else{
                flat(ear,middle+w*.044,end,face);flat(ear,middle-w*.042,end,tip);
            }
            if(horned)horns(sign);
        }
        if(goat&&!a.juvenile){
            V start=at(.658,0.,-.058);
            double reach=(feral?.173:.084)*(.784+.336*uniform(a.id+725));
            V end=start+V{-.024-.047*feed,.011*a.flick,-reach};
            end.z=std::max(end.z,.024);
            V mid=between(start,end,.48)+V{.012,0.,-.005};
            if(lod>=2){
                loft({{start,.033,.037},{mid,.026,.032},{end,.006,.005}},left,along,lod>=3?7:4,tip);
                if(lod==4)for(int k=0;k<5;k++){
                    V p=end+V{-.021+.009*k,.033*(uniform(a.id+k)-.5),.015*uniform(a.id+8*k)};
                    limb(mid+left*((k-2)*.011),p,.011,.001,dim(tip,.95+.073*k),3);
                }
            }else flat(start-along*.033,start+along*.033,end,tip);
        }
    }
    static C creamEye(){return dim(milkWhite,.803);}

    void legs(){
        int n=lod==4?9:lod==3?6:4;
        for(int i=0;i<4;i++){
            double side=i>=2?1.:-1.;
            bool front=i&1;
            double phase=a.swing-i*1.57079632679;
            double step=a.stroll*std::sin(phase)*.127;
            double lift=a.stroll*smooth(std::cos(phase))*.073;
            double stance=(uniform(a.id+371+11*i)-.5)*.146;
            double width=(front?.107:.119)*side*girth;
            double spread=width*(1.+.14*feed);
            double hip=front?.276:back(-.324);
            double x=(front?.337:back(-.346))+step+stance+(front?.051*feed*side:0.);
            V root{hip,width*.702,.614-drop};
            V upper{(front?.296:back(-.281))+.204*step,width*.886,.342+leggy-drop+.329*lift};
            V joint{(front?.323:back(-.367))+.634*(step+stance)+(front?.57:-.36)*lift,
                    spread,(front?.206:.218)+.341*leggy+.665*lift};
            V ankle{x-.018,spread,.078+lift};
            V foot{x+.012,spread,.031+lift};
            if(rest>0.){
                upper=between(upper,{front?.293:back(-.203),width,.118},rest);
                joint=between(joint,{front?.48:back(-.429),spread*1.173,.057},rest);
                ankle=between(ankle,{front?.323:back(-.297),spread*1.219,.037},rest);
                foot=between(foot,{front?.241:back(-.213),spread*1.234,.032},rest);
            }
            double w=(front?.066:.086)*girth+.15*depth;
            double d=front?.086:.119;
            if(lod<2){
                if(lod==0){
                    thinLeg(between(root,upper,.654),foot,.051,.021,leg,false);
                }else{
                    thinLeg(between(root,upper,.654),joint,d*.674,.03,body,true);
                    thinLeg(joint,foot,.028,.016,leg,true);
                }
                continue;
            }
            V p=between(root,upper,.421);
            p.x+=front?.014:-.039;
            if(lod>=3){
                JoinSkin shoulder{{hip,0.,.516-drop},
                    {front?.182:.194,(front?.144:.162)*girth+.836*depth,.209+depth},.865};
                loft({{root,w*.528,d*.629},{p,w,d},{upper,w*.781,d*.691},
                      {between(upper,joint,.642),.035,.043},{joint,.03,.031},{joint-up*.017,.022,.021}},
                     left,along,n,body,false,false,shoulder);
                V axis=(ankle-joint).unit();
                C tone=flecked&&uniform(a.id+i*15)<.275?mix(leg,body,.43):leg;
                loft({{joint-axis*.031,.011,.012},{joint,.03,.033},
                      {between(joint,ankle,.477),.019,.021},{ankle,.023,.027},
                      {between(ankle,foot,.909),.019,.021}},left,axis.cross(left).unit(),n,tone);
                if(lod==4){
                    for(int sign:{-1,1}){
                        V v=foot+left*(.011*sign);
                        V dir=V{front?1.-rest*1.96:1.,sign*.072,-.119}.unit();
                        pod(v,dir,.039,.011,.022,dim(iron,1.153),5);
                    }
                }else pod(foot,along,.042,.024,.021,iron,4);
            }else{
                loft({{p,w,d},{upper,.74*w,.71*d},{joint,.029,.034}},left,along,4,body);
                limb(joint,ankle,.029,.022,leg,4);
                limb(ankle,foot-up*.017,.023,.024,leg,4);
            }
        }
    }
    void tail(){
        if(!lod)return;
        V root{back(-.443),0.,.671+depth*.782-drop};
        V middle=root+V{-.087,.03*a.flick,goat?.04:-.04};
        V tip=middle+V{goat?-.061:-.03,.03*a.flick,goat?.084:(a.hill?-.139:-.084)};
        if(lod<=2){thinLeg(root,tip,.05,.024,body,lod==2);return;}
        C shade=goat?mix(face,body,.589):dim(body,.947);
        V out=(tip-root).cross(left).unit();
        loft({{root,.038,.042},{middle,.057,.041},{between(middle,tip,.702),.044,.031},
              {tip,.011,.007}},left,out,lod==4?9:6,shade);
    }
    void draw(){fleece();legs();features();tail();}
};
} // namespace grazing

