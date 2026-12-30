#pragma once
#include "HerdForm.hpp"
namespace grazing {
// Anatomical profiles in metres at the size of a red deer. Lateral and
// vertical radii are independent. The shoulder stays put while the neck
// and face follow a graze. Coat marks use the very triangles of the back.
struct Cervid:Form{
    static constexpr V up{0.,0.,1.},left{0.,1.,0.};
    double mass,sag,raise,bite,brow,turnHead,longFace;
    bool heavy,small;
    double spine,croup,tuck,mane;
    V poll,nose;
    Frame head;
    C coat,cream,chin,stocking,dark;
    Cervid(Mesh& out,const Life& actor,Frame world,int detail):Form(out,actor,world,detail){
        heavy=actor.type==Stag&&!a.juvenile;
        small=a.deer==Muntjac||a.deer==WaterDeer;
        constexpr double lengths[]={1.057,.944,1.,.975,1.117,1.044};
        constexpr double chest[]={1.,.924,.977,1.028,1.192,1.114};
        constexpr double haunch[]={.014,.052,.008,.034,.126,.087};
        constexpr double brisket[]={-.012,.038,.012,-.019,-.081,-.056};
        constexpr double skull[]={1.,1.077,1.015,1.049,1.154,1.2};
        constexpr double jaw[]={1.,.869,.977,.918,.811,.717};
        constexpr double stance[]={.011,-.025,.008,-.023,-.168,-.101};
        double baby=a.baby;
        spine=lengths[a.deer]*(.97+.061*uniform(a.id+133))*(1.-baby*.149);
        croup=haunch[a.deer]+.018*baby-.091*a.nap;
        tuck=brisket[a.deer]+baby*.084;
        mass=(.955+.086*uniform(a.id+713))*chest[a.deer]*(heavy?1.117:.979)*(1.-.124*baby);
        mane=heavy?(a.deer==RedDeer?.083:a.deer==Sika?.052:a.deer==Fallow?.043:.011):0.;
        sag=(.521+tuck*.98)*a.nap;
        raise=.67*a.rise-sag;
        bite=a.feast;
        turnHead=a.look*(.912+uniform(a.id+92)*.199);
        brow=skull[a.deer]*(1.+.124*baby);
        longFace=jaw[a.deer]*(1.-.207*baby);
        double look=std::sin(turnHead),lift=stance[a.deer]+(heavy?.036:.0);
        double low=.074+.28*brow*longFace;
        double z=lerp(1.484+lift+raise-.079*baby-.128*a.nap,low,bite)+a.face*.678;
        double y=(.411+.136*bite)*look;
        // A gradual sweep through the lower neck. Stockier, low-necked
        // species graze closer to their feet, with the legs spread.
        double alert=(small?.817:.774)-.029*baby+.082*a.nap;
        poll={lerp(alert,.99-.108*baby-(small?.069:0.),bite)+.128*std::sin(3.14159265*bite),y,z};
        double drop=lerp(.135+(small?.004:.025),.282,bite)*brow*longFace;
        double reach=.341*brow*longFace;
        V along{std::cos(turnHead),look,0.};
        nose=poll+along*std::sqrt(std::max(.001,reach*reach-drop*drop))-up*drop;
        nose.z=std::max(.071*brow,nose.z);
        head=basis(poll,nose-poll);
        coat=a.shades.main;cream=mix(milkWhite,bone,.46);
        chin=mix(milkWhite,coat,.187);
        dark=mix(dim(coat,.584),coffee,.53);
        stocking=mix(coat,a.shades.leg,.43);
    }
    double back(double x)const{return .384+(x-.384)*spine;}
    double riseAt(double x)const{return croup*smooth((.175-x)*1.76);}
    void torso(){
        struct Arc{V centre,top;double breadth;};
        Arc sections[24];
        int n=0;
        double thick=std::clamp((mass-1.)*.141,-.023,.038);
        auto slice=[&](double x,double hi,double lo,double w){
            lo=lo-thick+tuck+riseAt(x)*.36;
            lo=std::max(.027-raise,lo);
            hi=hi+riseAt(x);
            V p{back(x),0.,(hi+lo)*.5+raise};
            sections[n++]={p,V{0.,0.,(hi-lo)*.5},mass*w};
        };
        slice(-.722,.893,.889,.002);slice(-.701,.991,.748,.091);
        slice(-.662,1.055,.666,.148);slice(-.592,1.103,.606,.18);
        slice(-.484,1.134,.596,.197);slice(-.372,1.128,.619,.193);
        slice(-.261,1.111,.634,.169);slice(-.151,1.099,.61,.169);
        slice(-.038,1.099,.573,.182);slice(.076,1.112,.546,.195);
        slice(.189,1.14,.536,.198);slice(.301,1.159,.534,.19);
        slice(.384,1.158,.548,.183);
        const int harness=n;
        // Depart the shoulder on a nearly horizontal tangent. The
        // underside forms a breast that tapers up into a narrow throat.
        V axis=(poll-V{.48,.0,.891+raise}).unit().cross(head.l).unit();
        V last=sections[n-1].centre,height=sections[n-1].top;
        V high=poll+axis*(.083*brow),low=poll-axis*(.095*brow);
        auto curve=[](V a,V b,V c,V d,double t){
            double u=1.-t;
            return a*(u*u*u)+b*(3.*u*u*t)+c*(3.*u*t*t)+d*(t*t*t);
        };
        auto segment=[&](double t,double w){
            V above=curve(last+height,{.537,0.,1.151+raise-.042*bite+mane*.75},
                high+V{-.157-.064*bite,-poll.y*.38,lerp(-.293,.184,bite)+mane*.54},high,t);
            V below=curve(last-height,{.667,0.,.588+tuck+raise+.115*bite-mane*.91},
                low+V{-.064-.183*bite,-poll.y*.32,lerp(-.212,.136,bite)-mane},low,t);
            sections[n++]={(above+below)*.5,(above-below)*.5,w};
        };
        segment(.078,.172*mass);segment(.167,.152*mass+mane*.179);
        segment(.272,.131*mass+mane*.306);segment(.39,.114*mass+mane*.353);
        segment(.51,.098*mass+mane*.439);segment(.646,.089*mass+mane*.396);
        segment(.787,.08*mass+mane*.291);segment(.913,.078*mass+mane*.125);
        segment(1.,.072*brow);
        const int count=lod>=4?22:lod==3?13:lod==2?7:lod==1?5:4;
        // A side-on animal at ridge height can be a handful of pixels.
        // Select sections of this very pose, including neck pitch and the
        // tops of the shoulder and rump. Keep texture at the first two.
        if(lod<=2){
            int keep[16]={};
            int m=0;
            if(lod==2){for(int i:{0,2,4,6,8,10,12,14,16,18,20,21})keep[m++]=i;}
            if(lod==1){for(int i:{0,2,4,8,11,14,17,21})keep[m++]=i;}
            if(lod==0){for(int i:{1,4,8,12,16,21})keep[m++]=i;}
            SkinPoint last[7];
            C pigment[7];
            for(int t=0;t<m;t++){
                int i=keep[t];
                const auto &r=sections[i];
                V transverse=i<harness?left:between(left,head.l,smooth((i-harness+.5)/3.)).unit();
                SkinPoint cur[7];
                C c[7];
                for(int j=0;j<count;j++){
                    // Rotate odd-sided rings to put a point on the spine.
                    auto v=directions()[count][j];
                    double y=v.z,z=v.y;
                    V u=(transverse*y+r.top.unit()*z).unit();
                    cur[j]={r.centre+transverse*(r.breadth*y)+r.top*z,u};
                    double pale=smooth((4.-i)/3.);
                    C rumpColour=a.deer==RedDeer?mix(bone,coat,.233):cream;
                    C colour=a.deer!=Muntjac&&a.deer!=WaterDeer?mix(coat,rumpColour,pale):coat;
                    if(i>=harness&&heavy)colour=mix(colour,dark,.473);
                    if(i>=3&&i<harness&&a.spots)colour=mix(colour,cream,.097*a.dapples);
                    c[j]=dim(colour,.91+z*.081);
                    if(t>0){
                        int k=(j+count-1)%count;
                        if(j>0){
                            vertex(last[k],pigment[k]);vertex(cur[k],c[k]);vertex(last[j],pigment[j]);
                            vertex(last[j],pigment[j]);vertex(cur[k],c[k]);vertex(cur[j],c[j]);
                        }
                    }
                }
                if(t>0){
                    int k=count-1;
                    vertex(last[k],pigment[k]);vertex(cur[k],c[k]);vertex(last[0],pigment[0]);
                    vertex(last[0],pigment[0]);vertex(cur[k],c[k]);vertex(cur[0],c[0]);
                }
                for(int j=0;j<count;j++){last[j]=cur[j];pigment[j]=c[j];}
            }
            return;
        }
        SkinPoint shell[24][24];
        C paints[24][24];
        for(int i=0;i<n;i++){
            V side=i<harness?left:between(left,head.l,smooth((i-harness+.5)/3.)).unit();
            double neck=smooth((i-harness+.492)/3.);
            for(int j=0;j<count;j++){
                auto d=directions()[count][j];
                const auto& r=sections[i];
                double plume=uniform(a.id+5921+i*19+j*734)-.5;
                double edge=neck*smooth((n-i)*.42);
                double breadth=r.breadth*(1.+plume*(.018+.43*edge*mane));
                auto p=r.centre+side*(breadth*d.y)+r.top*d.z;
                p.z-=edge*mane*smooth(-d.z*1.263)*(.234+.447*plume);
                shell[i][j].p=p;
                C base=mix(coat,dark,neck*(heavy?.53:.136));
                double spinal=smooth((d.z-.922)*13.);
                if(a.deer==Fallow||a.deer==Sika)
                    base=mix(base,dark,spinal*(a.deer==Fallow?.84:.443));
                else base=mix(base,dark,spinal*(.19+.226*a.baby));
                double under=smooth((-.377-d.z)*1.765);
                base=mix(base,cream,under*lerp(.596,heavy?.044:.33,neck));
                if(i>=n-4&&(a.deer==Roe||a.deer==Sika))
                    base=mix(base,cream,under*.414);
                if(i<6&&a.deer!=Muntjac&&a.deer!=WaterDeer){
                    // Follow the round of each haunch, with a central
                    // notch. Water deer lack a distinct white mirror.
                    double x=.384+(p.x-.384)/spine;
                    double z=p.z-raise-riseAt(x);
                    double patch=(-.571-x)*9.9-smooth((z-.962)*7.)*.438
                                 -smooth((.844-z)*4.)*.411;
                    if(a.deer==Roe)patch+=.278-.332*smooth(1.-std::abs(p.y)*17.);
                    if(a.deer==Fallow)base=mix(base,iron,.981*smooth((patch+.39)*3.7));
                    if(a.deer==Sika)base=mix(base,dark,smooth((patch+.26)*4.)*smooth((z-.719)*3.));
                    C pigment=a.deer==RedDeer?mix(bone,coat,.207):milkWhite;
                    base=mix(base,pigment,smooth((patch-.113)*2.57)*(.965+.035*under));
                }
                double hair=uniform(a.id+717u*i+47u*j);
                paints[i][j]=dim(base,(.934+.052*d.z)*(.969+.057*hair));
            }
        }
        for(int i=0;i<n;i++)for(int j=0;j<count;j++){
            V span=shell[std::min(n-1,i+1)][j].p-shell[std::max(0,i-1)][j].p;
            V side=shell[i][(j+1)%count].p-shell[i][(j+count-1)%count].p;
            V normal=side.cross(span).unit();
            if(i==0)normal={-1.,0.,0.};
            if(normal.length()<.98)normal=up;
            shell[i][j].n=normal;
        }
        auto add=[&](int i,int j){vertex(shell[i][j],paints[i][j]);};
        for(int i=1;i<n;i++)for(int j=0;j<count;j++){
            int k=(j+1)%count;
            add(i-1,j);add(i-1,k);add(i,j);
            add(i-1,k);add(i,k);add(i,j);
        }
        // Close the small opening at the back without a dark centre.
        for(int j=1;j<count-1;j++){add(0,0);add(0,j+1);add(0,j);}
        if(!a.spots||lod<3)return;
        // Clip-free spot placement. Interpolate on the same diagonal as
        // the coat. A narrow fan follows curvature across an edge.
        auto sample=[&](double station,double angle){
            int i=int(station);
            double u=station-i;
            double pos=std::fmod(angle+turn,turn)*count/turn;
            int j=int(pos)%count,k=(j+1)%count;
            double v=pos-int(pos);
            auto get=[&](V a,V b,V c){return a+(b-a)*u+(c-a)*v;};
            auto *p=&shell[i][j],*q=&shell[i+1][j],*r=&shell[i][k];
            if(u+v>1.){
                p=&shell[i+1][k];
                std::swap(q,r);
                u=1.-u;v=1.-v;
            }
            V s=get(p->p,q->p,r->p),normal=get(p->n,q->n,r->n).unit();
            return SkinPoint{s+normal*(lod>=4?.0014:.0025),normal};
        };
        // Broken longitudinal rows with offset centres. Fade back into
        // the local coat colour at each tuft's edge so these stay markings
        // in fur, even on a tightly framed photograph of a fawn.
        const bool stripy=a.deer==WaterDeer;
        const double fresh=a.baby;
        for(int sign:{-1,1})for(int row=0;row<5;row++)for(int i=0;i<14;i++){
            uint32_t key=a.id+18141+237*i+43*row+sign;
            if(uniform(key+3)<(row<1?.472:row==4?.205:.149))continue;
            double centre=2.669+i*.631+.302*(uniform(key+8)-.5)+(row%2?.274:0.);
            double height=-.173+.322*row+.188*(uniform(key+4)-.5)+.085*std::sin(centre*.886);
            double radius=(.0081+.0103*uniform(key+88))*(a.deer==Sika?.842:1.)*(1.+.057*fresh);
            double step=radius*(1.13+.587*uniform(key+2))/.114;
            double across=radius/(.267+.032*(.5-uniform(key+913)));
            if(stripy&&row>2){step*=1.452;across*=.587;}
            int sides=lod>=4?7:4;
            double light=(.631+.29*uniform(key+623))*a.dapples;
            C fill=mix(coat,milkWhite,light);
            auto at=[&](double x,double y){
                double alpha=height+across*(y+.28*x*std::sin(centre*.593));
                return sample(centre+step*x,sign==1?alpha:3.14159265-alpha);
            };
            auto rim=[&](int k){
                auto q=directions()[sides][k%sides];
                double wiggle=.827+.403*uniform(key+273*k);
                return at(q.y*wiggle,q.z*wiggle);
            };
            auto previous=rim(0),mid=at(0.,0.);
            C border=mix(coat,milkWhite,.175*light);
            for(int k=1;k<=sides;k++){
                auto cur=rim(k%sides);
                vertex(previous,border);vertex(mid,fill);vertex(cur,border);
                previous=cur;
            }
        }
    }
    V mark(double x,double y,double z)const{
        return head.point({x*brow*longFace,y*brow,z*brow});
    }
    void face(){
        int n=lod>=4?16:lod==3?10:6;
        auto line=[&](double x,double z,double w,double h){return Station(mark(x,0,z),w*brow,h*brow);};
        auto hair=mix(coat,dark,heavy?.264:.09);
        bool round=a.deer==WaterDeer;
        double browHigh=round?.016:a.deer==Roe?.012:.0;
        double jaw=round?.008:.0;
        if(lod<=1){
            if(lod==1){
                loft({line(-.099,.0,.007,.014),line(.009,.002,.098,.119+browHigh),
                      line(.105,.002,.1,.117),line(.261,-.022,.067,.067),line(.32,-.012,.057,.047)},
                     head.l,head.u,5,hair);
                limb(mark(.319,0.,-.004),nose,.051*brow,.034*brow,iron,4);
            }else{
                loft({line(-.087,0.,.012,.013),line(.058,0.,.098,.111+browHigh),
                      line(.326,-.005,.041,.04)},head.l,head.u,4,hair);
            }
        }else if(lod==2){
            loft({line(-.107,0.,.008,.013),line(.009,.0,.101,.116+browHigh),
                  line(.097,0.,.096,.116),line(.2,-.022,.068,.071),
                  line(.301,-.013,.063,.052),line(.336,-.009,.023,.026)},
                  head.l,head.u,5,hair);
        }else loft({line(-.12,-.019,.003,.004),line(-.092,-.009,.062,.074),
              line(-.053,-.005,.088,.099),line(.002,.0,.097,.113+browHigh),line(.049,.003,.101,.119+browHigh),
              line(.093,.001,.097,.11+browHigh),line(.132,-.008,.091,.093),
              line(.164,-.021,.078,.078),line(.206,-.026,.067+jaw,.069),
              line(.253,-.019,.058+jaw,.062),line(.287,-.014,.064+jaw,.054),
              line(.316,-.017,.059,.052),line(.336,-.019,.025,.029)},
             head.l,head.u,n,hair);
        auto noseLight=mix(chin,coat,.211);
        if(lod>=2)pod(mark(.321,0.,.009),head.f,.035*brow,.053*brow,.032*brow,dim(iron,.915),lod>=4?10:6);
        if(lod>2){
            pod(mark(.261,0.,-.051),head.f+head.u*.062,.071*brow,.055*brow,.032*brow,noseLight,lod==4?10:6);
            for(double side:{-1.,1.}){
                limb(mark(.199,side*.057,-.038),mark(.281,side*.063,-.027),.0048,.0041,dark,5);
                limb(mark(.281,side*.063,-.027),mark(.339,side*.021,-.023),.0041,.003,iron,5);
                if(heavy&&(round||a.deer==Muntjac)){
                    double extent=round?.132:.065;
                    V p=mark(.25,side*.061,-.022),elbow=mark(.25+extent*.113,side*.074,-.022-extent*.405);
                    limb(p,elbow,.012,.010,bone,6);
                    limb(elbow,mark(.241-extent*.177,side*.067,-.022-extent),.01,.0018,mix(milkWhite,bone,.3),6);
                }
                // A recessed dark almond below a lighter brow.
                V pupil=mark(.106,side*.092,.018);
                V f=(head.f+head.u*.121-head.l*(side*.161)).unit();
                C socket=mix(dark,hair,.368);
                pod(pupil-head.l*side*.015,f,.044*brow,.019*brow,.031*brow,socket,lod==4?9:6);
                pod(pupil,f,.024*brow,.012*brow,.016*brow,{.119f,.098f,.08f},lod==4?9:6);
                if(lod>=4){
                    orb(pupil+(head.l*(side*.011)+head.u*.005+head.f*.006)*brow,.0026,dim(milkWhite,.884));
                    pod(mark(.332,side*.045,.013),head.f-head.u*.411-head.l*(side*.469),
                        .017*brow,.006*brow,.007*brow,dim(iron,.32),6);
                    if(a.deer==Roe||a.deer==Sika)
                        pod(mark(.277,side*.052,-.014),f,.029*brow,.014*brow,.022*brow,mix(noseLight,coat,.354),8);
                    limb(mark(.061,side*.087,.045),mark(.131,side*.069,.049),.011,.007,mix(coat,cream,.184),6);
                    limb(mark(.127,side*.086,.018),mark(.187,side*.066,-.006),.007,.002,mix(iron,coat,.267),6);
                    if(a.deer==Muntjac){
                        V lo=mark(.181,side*.008,.055),mid=mark(.095,side*.043,.111),hi=mark(-.008,side*.054,.109);
                        limb(lo,mid,.008,.015,coffee,6);limb(mid,hi,.015,.013,coffee,6);
                    }
                }
            }
        }
        for(double side:{-1.,1.}){
            V root=mark(-.048,side*.071,.039);
            double length=(round?.199:small?.163:a.deer==Roe?.22:.184)*brow*(.957+.174*uniform(a.id+111));
            double prick=uniform(a.id+(side<0?4362:7937));
            V dir=(head.u*(.244+.413*prick+.169*a.flick)-head.f*(.427+.218*prick)
                    +head.l*(side*(.674-.29*prick))).unit();
            V lateral=dir.cross(head.f).unit();
            V inside=lateral.cross(dir).unit();
            auto q=[&](double u,double w,double h){
                return root+dir*(length*u)+(lateral*w+inside*h)*brow;
            };
            int slices=lod>=4?8:lod>=3?5:0;
            if(lod<=2){
                V tip=q(1.,0.,0.),p=q(.47,.05,.02),u=q(.47,-.05,.02);
                flat(root,p,tip,dark);flat(root,tip,u,coat);
                if(lod>0){flat(root,p,u,coat);flat(p,tip,u,mix(coat,cream,.268));}
            }
            for(int k=0;k<slices;k++){
                double u=double(k)/slices,v=double(k+1)/slices;
                auto edge=[&](double t,double j){
                    double wave=std::max(0.,std::sin(t*3.1415926536));
                    double size=.002+(round?.066:.051)*std::pow(wave,round?.477:.754)*(1.+(round?.42:.116)*(t-.5));
                    return q(t,size*j,(j==0.?.182:1.)*.525*size);
                };
                C lining=mix(cream,coat,.319);
                for(double k:{-1.,1.}){
                    quad(edge(u,k),edge(u,k*.774),edge(v,k*.774),edge(v,k),dark);
                    quad(edge(u,k*.774),edge(u,0.),edge(v,0.),edge(v,k*.774),lining);
                    quad(edge(u,k),q(u,0.,-.012),q(v,0.,-.012),edge(v,k),coat);
                }
            }
            if(a.rack)rack(mark(-.007,.054*side,.068),side);
        }
    }

    void rack(V root,double side){
        // Pedicle, burr, beam and tines. Follow the skull through a graze.
        double growth=a.beam;
        const double mature=(.733+.263*uniform(a.id+356))*(.982+.036*uniform(a.id+(side>0?81:72)));
        const double r=mature*(a.deer==Muntjac?1.207:a.deer==Fallow?.968:1.)*growth;
        V vertical=head.u*.835-head.f*.550;
        V rear=head.u*(-.550)-head.f*.835;
        auto pt=[&](double x,double y,double z){return root+(rear*x+head.l*(y*side)+vertical*z)*r;};
        const int n=lod>=4?7:lod==3?5:4;
        C base=mix(mix(coffee,bone,.387),mix(coffee,coat,.465),a.velvet);
        C tip=mix(base,cream,.846-a.velvet*.658);
        auto rod=[&](V p,V q,double s,double e,double t){
            double radius=mature*(.812+.188*growth)*(1.+.196*a.velvet);
            limb(p,q,s*radius,std::max(e,.007*a.velvet)*radius,mix(base,tip,t),n);
        };
        auto spur=[&](V p,V q,V h,double s){
            rod(p,q,s,s*.584,.37);rod(q,h,s*.6,.0019,.897);
        };
        auto burr=pt(.015,.025,.074);
        if(lod<2){
            // Tapered strips on both sides of the main beam. At the
            // longest range even large antlers are less than a pixel wide.
            auto shape=[&](V p,V q,double w,double end=.002){
                V axis=(q-p).unit();
                V b=axis.cross(head.l).unit();
                V u=b.cross(axis);
                p=p-axis*(w*.674);
                quad(p+b*w,p-b*w,q-b*end,q+b*end,base);
                if(lod)quad(p+u*w,p-u*w,q-u*end,q+u*end,base);
            };
            if(a.deer==Muntjac){shape(root,pt(.129,.034,.261),.032);return;}
            if(a.deer==Roe){
                shape(root,pt(.093,.067,.407),.026);
                if(lod)shape(pt(.051,.043,.162),pt(-.017,.067,.302),.018);
                return;
            }
            double scale=a.deer==Sika?.763:1.;
            V bend=pt(.149*scale,.279*scale,.339*scale);
            shape(root,bend,.031,.022);
            if(a.deer==Fallow){
                shape(bend,pt(.585,.31,.665),.031,.014);
                V lower=pt(.378,.313,.387),outer=pt(.581,.335,.598),inner=pt(.398,.314,.605);
                quad(bend,lower,outer,inner,mix(base,tip,.373));
            }else{
                V fork=pt(.367*scale,.343*scale,.532*scale);
                shape(bend,fork,.025,.019);
                shape(fork,pt(.471*scale,.28*scale,.807*scale),.021);
                shape(fork,pt(.549*scale,.412*scale,.696*scale),.016);
                if(lod&&a.deer==RedDeer)shape(fork,pt(.29,.294,.803),.015);
            }
            if(lod){
                shape(between(root,bend,.19),pt(-.191*scale,.109*scale,.216*scale),.017);
                shape(bend,pt(.058*scale,.276*scale,.574*scale),.019);
            }
            return;
        }
        rod(root,burr,.028,.022,.14);
        if(lod>=3)pod(burr,vertical,.017*mature,.029*mature,.029*mature,base,n);
        if(growth<.327){
            rod(burr,pt(.227,.237,.689),.032,.019,.437);
            return;
        }
        if(lod==2&&a.deer!=Muntjac&&a.deer!=Roe){
            double s=a.deer==Sika?.763:1.;
            V lower=pt(.133*s,.241*s,.314*s),mid=pt(.354*s,.329*s,.504*s);
            rod(burr,lower,.028,.023,.21);rod(lower,mid,.023,.024,.326);
            rod(burr,pt(-.182*s,.11*s,.241*s),.017,.003,.54);
            rod(lower,pt(.092*s,.237*s,.515*s),.014,.003,.731);
            if(a.deer==Fallow){
                V roll=(rear*.73-vertical*.683).unit();
                loft({{lower,.02*r,.022*r},{mid,.02*r,.099*r},{pt(.49,.33,.59),.017*r,.075*r},
                     {pt(.586,.31,.665),.002,.003}},head.l,roll,4,mix(base,tip,.474));
            }else{
                rod(mid,pt(.471*s,.28*s,.806*s),.022,.003,.754);
                rod(mid,pt(.549*s,.412*s,.696*s),.017,.003,.588);
                if(a.deer==RedDeer)rod(mid,pt(.296,.294,.803),.015,.003,.648);
            }
        }else if(a.deer==Muntjac){
            spur(burr,pt(.057,.038,.181),pt(.129,.034,.261),.019);
            rod(pt(.041,.035,.143),pt(.011,.041,.171),.011,.002,.465);
        }else if(a.deer==Roe){
            V lo=pt(.061,.068,.196),hi=pt(.114,.087,.296);
            rod(burr,lo,.021,.015,.19);rod(lo,hi,.016,.011,.323);
            rod(lo,pt(-.017,.067,.302),.011,.001,.649);
            rod(hi,pt(.185,.074,.373),.009,.001,.698);
            rod(hi,pt(.093,.067,.407),.012,.001,.81);
        }else if(a.deer==Fallow){
            auto h=pt(.082,.148,.211),mid=pt(.184,.227,.329),elbow=pt(.258,.254,.393);
            rod(burr,h,.023,.022,.092);rod(h,mid,.023,.019,.207);rod(mid,elbow,.02,.024,.214);
            spur(burr,pt(-.08,.084,.115),pt(-.161,.105,.214),.017);
            spur(between(h,mid,.512),pt(.117,.211,.354),pt(.087,.223,.463),.014);
            // There is real thickness to the palm. The trailing edge
            // carries several short points and the leading edge is smooth.
            V roll=(rear*.73-vertical*.683).unit();
            auto blade=pt(.391,.318,.524),end=pt(.52,.342,.594);
            loft({{mid,.019*r,.015*r},{elbow,.019*r,.051*r},
                  {pt(.327,.287,.464),.017*r,.092*r},
                  {blade,.015*r,.104*r},{pt(.453,.329,.568),.012*r,.077*r},
                  {end,.009*r,.044*r},{pt(.585,.31,.665),.001,.002}},
                 head.l,roll,n,mix(base,tip,.423));
            if(growth>.634)for(int i=0;i<5;i++){
                double t=i/4.,width=.047+.057*std::sin(t*3.14159);
                V p=between(elbow,end,t)+roll*(width*r*.721);
                V q=p+roll*(width*r*.41)+rear*r*(.041+.036*uniform(a.id+531+i));
                spur(p,q,q+vertical*r*.038+rear*r*.047,.015);
            }
        }else{
            bool red=a.deer==RedDeer;
            double spread=red?1.:.763;
            auto b=[&](double x,double y,double z){return pt(x*spread,y*spread,z*spread);};
            V b1=b(.045,.144,.173),b2=b(.121,.255,.304),b3=b(.235,.319,.405),
              b4=b(.369,.346,.536),b5=b(.453,.322,.673);
            rod(burr,b1,.03,.028,.121);rod(b1,b2,.028,.024,.184);
            rod(b2,b3,.025,.023,.231);rod(b3,b4,.024,.021,.264);
            rod(b4,b5,.022,.016,.441);rod(b5,b(.471,.28,.806),.017,.001,.744);
            spur(between(burr,b1,.28),b(-.114,.131,.137),b(-.24,.163,.249),.02);
            if(red)spur(between(b1,b2,.312),b(-.043,.213,.284),b(-.119,.217,.413),.016);
            spur(between(b2,b3,.461),b(.126,.319,.462),b(.044,.311,.604),.018);
            spur(b4,b(.444,.415,.575),b(.549,.412,.696),.018);
            if(red&&growth>.732){
                spur(between(b4,b5,.443),b(.365,.338,.679),b(.296,.294,.803),.014);
                spur(b5,b(.553,.315,.752),b(.581,.284,.866),.013);
                if(uniform(a.id+223)>.684)
                    spur(b5,b(.455,.238,.768),b(.391,.219,.851),.014);
            }
        }
    }
    void legs(){
        const int n=lod>=4?10:lod==3?6:4;
        for(int end:{-1,1})for(int side:{-1,1}){
            bool front=end>0;
            double phase=a.swing+(side>0?3.14159:0.)+(front?0.:1.969);
            double reach=a.stroll*std::sin(phase);
            double bend=a.stroll*std::max(.0,std::cos(phase));
            double stance=uniform(a.id+218+3*side+end)-.5;
            double spread=(front?.126:.136)*mass*side;
            double y=spread*(1.+.182*stance+(.126+.319*a.baby)*bite);
            double x=(front?.427:back(-.486))+.161*reach+.148*stance;
            if(front)x+=bite*side*(.106+.093*a.baby);
            double lift=bend*.098;
            V hip{front?.365:back(-.492),.621*spread,(front?.938:.957+croup)+raise};
            V stifle{front?.384:back(-.365),.888*spread,(front?.593:.618)+raise+.077*bend+tuck*.653};
            V hock{(front?.426:back(-.576))+.114*reach+.079*stance+(front?.065:-.028)*bend,
                    y,(front?.334:.389)+lift*.847+tuck*.327};
            V ankle{x-.022,y,.105+lift};
            V hoof{x+.004,y,.037+lift};
            const double sit=a.nap;
            if(sit>.0){
                stifle=between(stifle,{front?.396:back(-.274),spread*(front?.823:1.153),.157},sit);
                hock=between(hock,{front?.611:back(-.566),spread*(front?1.125:1.108),.056},sit);
                ankle=between(ankle,{front?.342:back(-.327),spread*1.073,.043},sit);
                hoof=between(hoof,{front?.251:back(-.234),spread*1.161,.037},sit);
            }
            double w=(front?.084:.118)*mass;
            C leg=dim(mix(coat,stocking,.229),.925);
            V along{1.,.0,.0};
            double d=(front?.131:.189)*spine;
            auto p=between(hip,stifle,.432);
            p.x-=front?-.037:.027*spine;
            p.y*=.912;
            auto q=between(stifle,hock,.336);
            q.x-=front?.011:.002;
            if(lod<=1){
                // Preserve both kinks of the hind leg and the split stance
                // during grazing. Keep the tiny foot visible from above.
                if(lod==0){
                    V root=between(p,stifle,.453);
                    root.y*=.762;
                    V width=along*d*.583;
                    V half=along*.039;
                    V end=along*.024;
                    V drop=hoof+along*.021-up*.026;
                    quad(root-width,root+width,hock+half,hock-half,leg);
                    quad(hock-half,hock+half,drop+end,drop-end,stocking);
                    quad(root-left*.076,root+left*.076,hock+left*.035,hock-left*.035,leg);
                    quad(hock-left*.035,hock+left*.035,drop+left*.022,drop-left*.022,stocking);
                }else{
                    limb(p,stifle,w,.08,leg,4);
                    limb(stifle+up*.033,hock,.079,.034,leg,4);
                    limb(hock+up*.023,ankle,.033,.023,stocking,4);
                    limb(ankle+up*.012,hoof+along*.025-up*.027,.025,.028,iron,3);
                }
                continue;
            }
            if(lod>=3){
                loft({{hip+up*.071,w*.287,d*.301},{hip,w*.796,d*.719},
                      {p,w,d},{between(p,stifle,.642),w*.942,d*.821},
                      {stifle,w*.748,d*.589},{q,w*.548,d*.386},
                      {between(q,hock,.616),.034,front?.042:.059},
                      {between(q,hock,.854),.031,front?.036:.045},
                      {hock,.033,front?.038:.042},
                      {between(hock,ankle,.127),.025,.029}},
                    left,along,n,leg);
            }else{
                limb(hip,stifle,w,.07,leg,n);limb(stifle,hock,.071,.032,leg,n);
            }
            if(!front&&a.deer==Sika){
                V gland=between(q,hock,.708)+left*(side*.029);
                pod(gland,(hock-q).unit(),.052,.011,.016,cream,5);
            }
            C ankleColour=mix(stocking,coat,.328);
            V f=between(hock,ankle,.63),toe=between(ankle,hoof,.797);
            if(lod<3){
                limb(hock,ankle,.028,.024,ankleColour,n);
                limb(ankle,hoof,.025,.024,ankleColour,n);
            }else{
                // Follow the folded cannon when resting, too.
                V acrossCannon=(ankle-hock).cross(left).unit();
                V forwardCannon=(ankle-hock).unit();
                loft({{hock-forwardCannon*.042,.002,.002},
                      {hock-forwardCannon*.024,.027,.031},
                      {hock,.033,.039},{between(hock,f,.357),.024,.027},
                      {f,.019,.022},{between(f,ankle,.671),.021,.025},
                      {ankle,.026,.033},{between(ankle,toe,.552),.021,.026},{toe,.023,.024}},
                      left,acrossCannon,n,ankleColour);
            }
            if(lod>=3){
                for(int j:{-1,1}){
                    V toe=hoof+left*(j*.015);
                    V fore=V{1.-sit*1.97,j*.103,-.191}.unit();
                    V normal=fore.cross(left).unit();
                    if(normal.z<0.)normal=normal*(-1.);
                    const auto c=mix(iron,coffee,.283);
                    loft({{toe-fore*.035,.003,.008},{toe-fore*.023,.013,.027},
                          {toe+fore*.003,.015,.032},{toe+fore*.042,.014,.02},
                          {toe+fore*.059,.004,.006}},left,normal,lod>=4?6:4,c);
                }
                if(lod>3)limb(ankle-along*.018,ankle-along*.032-up*.026,.008,.003,dark,5);
            }else pod(hoof,along,.055,.029,.027,iron,4);
        }
    }
    void tail(){
        if(a.deer==Roe||a.deer==WaterDeer)return;
        V root{back(-.624),0.,1.022+raise+croup};
        V joint=root+V{-.099,.033*a.flick,-.038};
        V end=joint+V{-.035,.041*a.flick,a.deer==Muntjac?-.149+.16*std::max(.0,a.flick):a.deer==Fallow?-.219:-.115};
        C c=a.deer==RedDeer?mix(coat,bone,.574):a.deer==Muntjac?mix(coat,coffee,.28):dim(dark,.724);
        int n=lod>=3?7:4;
        if(lod<2){
            V base=joint+up*.041;
            quad(base+left*.048,base-left*.048,end-left*.021,end+left*.021,c);
            quad(base-V{.036,0.,0.},base+V{.026,0.,0.},end+V{.031,0.,0.},end-V{.013,0.,0.},c);
            return;
        }
        limb(root,joint,.035,.037,c,n);
        if(a.deer==Fallow||a.deer==Sika){
            double stripe=a.deer==Fallow?.019:.009;
            auto axis=(end-joint).unit();
            auto below=axis.cross(left).unit();
            loft({{joint+up*.014,.019,.015},{joint,.048,.041},
                  {between(joint,end,.632),.041,.029},{end,.026,.023},
                  {end+axis*.033,.003,.002}},left,below,n,cream);
            V ridge=joint-below*.028;
            loft({{ridge+up*.015,.018,.012},{ridge,stripe*1.428,.021},
                  {between(joint,end,.647)-below*.023,stripe*1.164,.014},
                  {end-below*.016,stripe*.897,.014},{end+axis*.033,.001,.001}},
                 left,below,n,c);
        }else{
            limb(joint,between(joint,end,.674),.039,.031,c,n);
            limb(between(joint,end,.674),end,.031,.009,c,n);
            if(lod>=3)limb(joint+V{.013,.0,-.011},end+V{.01,.0,.004},.032,.005,cream,6);
        }
    }
    void draw(){torso();legs();face();tail();}
};
} // namespace grazing
