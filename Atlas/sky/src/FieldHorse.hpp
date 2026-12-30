#pragma once
#include "HerdForm.hpp"

namespace grazing {
// The point of the shoulder and the seat of the quarters sit about one
// wither-height apart in the relaxed stance. A foal fills this frame from
// the legs up. The strong pony types carry more crest, mane and feather.
struct FieldHorse:Form {
    static constexpr V up{0.,0.,1.},left{0.,1.,0.},along{1.,0.,0.};
    bool cob,pony,pinto,blaze;
    double age,back,girth,leggy,bite,rest,drop,crest,pitch,skull;
    V poll,nose;
    C coat,points,mane,stocking,muzzle;
    Frame head;
    FieldHorse(Mesh& dst,const Life& e,Frame f,int l):Form(dst,e,f,l){
        age=a.baby;
        pony=a.type==Dun||a.type==Fell;
        pinto=a.type==Piebald;
        cob=a.type==Fell||pinto;
        back=(1.-.172*age)*(pony?.981:1.)*(.962+.076*uniform(a.id+397));
        girth=(cob?1.124:pony?1.048:1.)*(.96+.098*uniform(a.id+801))*(1.-.185*age);
        leggy=.154*age-(cob?.045:0.);
        bite=a.feast;
        rest=a.nap;
        drop=(.659+leggy)*rest-a.rise;
        crest=(cob?.055:pony?.036:.006)+.022*uniform(a.id+813);
        double bob=.044*a.stroll*std::sin(2.*a.swing+.336);
        double watch=1.941+.082*(uniform(a.id+71)-.5)-.092*age+.716*a.face-bob;
        double turn=a.look*.927;
        skull=(.962+.065*uniform(a.id+433))*(1.+age*.095);
        double length=.528*skull*(1.-age*.133)*(pony?.95:1.);
        double high=watch-drop-.105*rest;
        double low=.119*skull+length*.902+.147*a.face;
        poll={1.039-.049*age+.055*rest+.273*bite+.143*std::sin(bite*3.14159265),
              (.546+.185*bite)*std::sin(turn),lerp(high,low,bite)};
        pitch=lerp(.833+.077*(uniform(a.id+759)-.5),.902,bite);
        double dx=length*std::sqrt(1.-pitch*pitch);
        nose=poll+V{std::cos(turn)*dx,std::sin(turn)*dx,-pitch*length};
        head=basis(poll,nose-poll);
        coat=e.shades.main;
        points=e.shades.leg;
        bool grey=a.type==Grey||a.type==Dapple;
        mane=a.type==Chestnut?mix(coat,mahogany,.613):grey?mix(coat,iron,a.type==Grey?.276:.621):mix(iron,coffee,.222);
        if(cob&&a.type==Fell)mane=dim(coat,.78);
        if(pinto&&uniform(a.id+44)<.368)mane=mix(wool,coat,.145);
        blaze=!grey&&a.type!=Fell&&uniform(a.id+49)<(pinto?.805:.384);
        muzzle=mix(iron,coat,grey?.388:.215);
        stocking=mix(wool,milkWhite,.503);
    }
    double x(double q)const{return .425+(q-.425)*back;}
    struct Rib {V c,w,h;double at;};
    C flank(const Rib& r,double sign)const{
        if(!pinto)return coat;
        double s=pattern({r.at,sign*.289,1.132},sign>0.?0.:3.14159265359);
        return mix(coat,stocking,sat(.483+.97*s));
    }
    static V cubic(V p,V q,V r,V s,double v){
        double u=1.-v;
        return p*(u*u*u)+q*(3.*u*u*v)+r*(3.*u*v*v)+s*(v*v*v);
    }
    void torso(){
        Rib ribs[24];
        int count=0;
        auto slice=[&](double t,double hi,double lo,double w){
            double rear=smooth((.098-t)*1.776);
            hi+=rear*(.056*age-.096*rest);
            lo=std::max(.027+drop,lo+leggy+rear*.048*age);
            ribs[count++]={{x(t),0.,(hi+lo)*.5-drop},left*(w*girth),up*((hi-lo)*.5),t};
        };
        slice(-.936,1.235,1.227,.005);slice(-.914,1.343,1.055,.136);
        slice(-.858,1.445,.935,.214);slice(-.783,1.505,.866,.267);
        slice(-.679,1.542,.844,.299);slice(-.568,1.553,.848,.302);
        slice(-.46,1.532,.861,.279);slice(-.337,1.505,.834,.262);
        slice(-.223,1.474,.774,.282);slice(-.103,1.452,.729,.31);
        slice(.029,1.445,.699,.324);slice(.161,1.468,.691,.327);
        slice(.272,1.505,.697,.306);slice(.362,1.55,.729,.283);
        slice(.425,1.57,.746,.268);
        int start=count-1;
        V ridge=ribs[start].c+ribs[start].h,chest=ribs[start].c-ribs[start].h;
        // Follow independent curves over the crest and under the throat.
        // They roll toward the poll as the nose swings down to the grass.
        V crown=poll+head.u*.029-head.f*.115;
        V jaw=poll-head.u*.136+head.f*.069;
        auto shoulder=[&](double t,double w){
            double phi=a.look*smooth(t)*.916;
            V hi=cubic(ridge,{.63,0.,1.603+crest-drop-.126*bite},
                       crown+V{-.26-.042*bite,-poll.y*.465,lerp(-.199,.31,bite)+crest},crown,t);
            V lo=cubic(chest,{.812,0.,.761+leggy-drop-.014*bite},
                       jaw+V{-.077-.186*bite,-poll.y*.298,lerp(-.327,.156,bite)-crest},jaw,t);
            V side{-std::sin(phi),std::cos(phi),0.};
            ribs[count++]={(hi+lo)*.5,side*(w*girth),(hi-lo)*.5,.425+.59*t};
        };
        shoulder(.084,.246);shoulder(.182,.222);shoulder(.306,.185);
        shoulder(.451,.156);shoulder(.589,.141);shoulder(.708,.127);
        shoulder(.837,.117);shoulder(.926,.11);shoulder(1.,.096);
        if(lod<=1){
            auto band=[&](int i){
                auto& r=ribs[i];
                C l=flank(r,1.),rr=flank(r,-1.);
                return Band{r.c,r.w*(lod==1?1.114:1.166),r.h,mix(l,rr,.5),l,rr,pinto};
            };
            if(lod==1)bands({band(1),band(4),band(7),band(10),band(14),band(17),band(20),band(23)},6);
            else bands({band(1),band(5),band(11),band(16),band(23)},4);
            return;
        }
        int n=lod==4?20:lod==3?12:8;
        SkinPoint rings[2][20];
        int step=0;
        int stride=lod==2?2:1;
        for(int i=0;i<count;i+=stride){
            if(i==count-2&&stride==2)i++;
            const auto& r=ribs[i];
            const auto& before=ribs[std::max(0,i-1)];
            const auto& after=ribs[std::min(i+1,count-1)];
            SkinPoint* row=rings[step&1],*prev=rings[1-(step&1)];
            for(int j=0;j<n;j++){
                auto sc=directions()[n][j];
                V p=r.c+r.w*sc.y+r.h*sc.z;
                V axis=after.c-before.c+(after.w-before.w)*sc.y+(after.h-before.h)*sc.z;
                V normal=(r.h*sc.y-r.w*sc.z).cross(axis).unit();
                if(i==0)normal=along*(-1.);
                V undeformed{r.at,.284*sc.y,1.143+sc.z*.363};
                double patternValue=pinto?pattern(undeformed,turn*j/n):0.;
                double shade=(.907+.093*sc.z)*(.965+uniform(a.id+553*i+j)*.071);
                if(a.type==Dapple&&i<15){
                    // Soft-edged irregular dapples, most visible over the
                    // quarters, instead of hard white spots on a grey horse.
                    double m=.592*std::sin(r.at*24.64+shift+6.5*sc.y+std::cos(sc.z*11.))+
                             .517*std::cos(sc.z*12.61+2.371*sc.y+std::cos(r.at*19.81));
                    shade*=.868+.205*smooth((m+.511)*.983);
                }
                if(a.type==Dun)shade*=1.-.206*smooth((sc.z-.921)*14.);
                row[j]={p,normal,patternValue,shade};
            }
            if(step)for(int j=0,k=n-1;j<n;k=j++){
                if(pinto){
                    marking(prev[k],prev[j],row[j],coat,stocking);marking(prev[k],row[j],row[k],coat,stocking);
                }else{
                    patch(prev[k],prev[j],row[j],coat);patch(prev[k],row[j],row[k],coat);
                }
            }
            step++;
        }
        // Drape the mane over the actual crest. Split the ends into locks
        // on the near version, with a heavier fall on the native ponies.
        double sign=uniform(a.id+612)<.527?1.:-1.;
        int splits=lod==4?5:lod==3?3:1;
        int layers=lod==2?2:4;
        SkinPoint old[5];
        for(int i=start;i<count-1;i++)for(int k=0;k<=splits;k++){
            if(k==0&&i>start)continue;
            unsigned idx=(i-start)*splits+k;
            double t=double(k)/splits;
            auto& r=ribs[i];auto& next=ribs[i+1];
            V y=between(r.w,next.w,t)*sign,z=between(r.h,next.h,t);
            V centre=between(r.c,next.c,t);
            double curl=uniform(a.id+41*idx);
            double amount=smooth((idx+.519)/(2.537*splits));
            double fall=(cob?.309:pony?.234:.192)*(1.-.253*age)*(.824+.346*curl);
            double arc=std::acos(std::clamp(1.-fall*(1.-.292*bite)/std::max(.05,z.length()),-.131,.868));
            SkinPoint across[5];
            for(int q=0;q<=layers;q++){
                double v=double(q)/layers;
                double beta=lerp(-.217,arc,v)*(.382+.618*amount);
                V outward=(z.unit()*std::cos(beta)+y.unit()*std::sin(beta)).unit();
                V p=centre+z*std::cos(beta)+y*std::sin(beta);
                p=p+outward*(.021+.009*curl)*(.44+.56*amount);
                if(q==0)p=p-outward*.027;
                if(q==layers)p=p+V{-.015,sign*.022,-(.012+.031*curl)*amount};
                across[q]={p,outward,0.,.786+.293*curl};
                if(idx&&q>0){
                    patch(old[q-1],across[q-1],across[q],mane);
                    patch(old[q-1],across[q],old[q],mane);
                    if(lod==4&&q==layers){
                        SkinPoint tip{between(old[q].p,p,.446)+V{-.007,sign*.007,-.047*curl},outward};
                        patch(old[q],across[q],tip,mane);
                    }
                }
            }
            for(int k=0;k<=layers;k++)old[k]=across[k];
        }
    }
    V at(double t,double y,double z)const{
        return between(poll,nose,t)+head.l*(y*skull)+head.u*(z*skull);
    }
    void face(){
        int n=lod>=4?16:lod==3?10:6;
        C dark=mix(coat,iron,.379);
        auto ring=[&](double t,double z,double w,double depth){
            return Station{at(t,0.,z),w*skull,depth*skull};
        };
        if(lod<=1){
            V y=head.l*skull,z=head.u*skull;
            bands({{poll,y*.121,z*.119,coat},{at(.281,0.,-.029),y*.139,z*.175,coat},
                   {nose,y*.095,z*.103,muzzle}},4);
        }else{
            loft({ring(-.174,-.012,.012,.022),ring(-.108,-.015,.092,.107),
                  ring(.01,-.005,.115,.139),ring(.154,-.013,.136,.154),
                  ring(.284,-.026,.138,.178),ring(.384,-.033,.129,.169),
                  ring(.51,-.03,.106,.143),ring(.663,-.026,.093,.126),
                  ring(.797,-.016,.09,.109),ring(.905,-.003,.094,.091),
                  ring(.997,.0,.078,.072),ring(1.032,-.002,.019,.015)},
                 head.l,head.u,n,coat);
            // A broad upper lip and mobile jaw meet well below the
            // projecting bridge of the nose. Keep the lips at grass level.
            double eat=a.face*.279;
            loft({ring(.819,-.003,.064,.073),ring(.924,.004,.1,.098),
                  ring(1.024,.017,.091,.079),ring(1.084,.016,.059,.043),
                  ring(1.104,.011,.009,.007)},head.l,head.u,lod>=4?12:7,muzzle);
            if(lod>=3){
                pod(at(.884,eat,-.081),head.f+head.u*.161,.101*skull,.083*skull,.052*skull,
                    mix(dark,muzzle,.6),lod==4?9:6);
                if(blaze){
                    double w=(.012+.043*uniform(a.id+761))*skull;
                    V p,q;
                    for(int i=0;i<11;i++){
                        double t=.084+.081*i;
                        double z[]={.14,.145,.152,.146,.135,.12,.108,.103,.102,.098,.108};
                        double spread=w*(.656+.397*uniform(a.id+i*535)+.26*std::cos(.692*i));
                        V m=at(t,.009*std::sin(t*6.713+shift),z[i]);
                        V u=m-head.l*spread,v=m+head.l*spread;
                        if(i)quad(p,u,v,q,stocking);
                        p=u;q=v;
                    }
                }
            }
        }
        for(double k:{-1.,1.}){
            V base=at(-.013,k*.064,.081);
            V ear=(head.u*(.523+.051*a.flick)-head.f*.888+head.l*(k*(.166+.337*uniform(a.id+int(k*26))))).unit();
            V tip=base+ear*skull*(pony?.162:.193);
            V side=ear.cross(head.u).unit();
            V front=side.cross(ear).unit();
            if(lod<3){
                flat(base-side*.046,tip,base+side*.046,coat);
                if(lod)flat(base-front*.035,tip,base+front*.035,mane);
                continue;
            }
            V oldL=base+side*.021,oldR=base-side*.021,oldC=base;
            int d=lod==4?7:4;
            for(int j=1;j<=d;j++){
                double u=double(j)/d;
                double w=skull*(.003+.046*std::pow(std::sin(u*3.14159265),.734));
                V centre=between(base,tip,u);
                V l=centre+(side+front*.38)*w,r=centre+(front*.38-side)*w;
                quad(oldL,l,centre,oldC,dark);quad(oldR,r,centre,oldC,mix(iron,coffee,.648));
                quad(oldR,r,l,oldL,coat);
                oldL=l;oldR=r;oldC=centre;
            }
            V eye=at(.314,k*.125,.064);
            V normal=(head.l*k+head.u*.434+head.f*.152).unit();
            pod(eye-normal*.011,head.f,.054*skull,.023*skull,.036*skull,mix(dark,coat,.457),7);
            pod(eye+normal*.007,head.f+head.u*.112,.025*skull,.015*skull,.018*skull,
                rgb(36,31,27),lod>=4?8:5);
            if(lod==4){
                orb(eye+normal*.022+head.u*.004,.0036,dim(milkWhite,.857));
                limb(at(.213,k*.103,.099),at(.356,k*.106,.08),.015,.01,dim(coat,1.071),6);
                V nostril=at(.963,k*.086,.053);
                pod(nostril,head.f-head.u*.428,.041*skull,.012*skull,.019*skull,dim(iron,.673),7);
                limb(at(.812,k*.082,-.064),at(.97,k*.08,-.058),.006,.005,dim(iron,.765),5);
                limb(at(.97,k*.08,-.058),at(1.074,k*.011,-.035),.005,.003,dim(iron,.765),5);
            }
        }
        if(lod>=3){
            int n=cob?9:6;
            for(int i=0;i<n;i++){
                double d=uniform(a.id+i*139);
                V start=at(-.058,.094*(d-.5),.126),mid=at(.062,.135*(d-.5),.162);
                V tip=at(.123+(cob?.256:.161)*d,.163*(d-.47),.144);
                limb(start,mid,.014,.021,mane,4);
                limb(mid,tip,.022,.002,mane,4);
            }
        }
    }
    void tail(){
        V dock{x(-.81),0.,1.433-drop+.046*age-.085*rest};
        double wag=.273*a.flick+.014*std::sin(a.swing);
        double thick=(cob?1.239:.967)*(1.-.483*age);
        double high=std::max(.119,.31-.264*rest+.449*std::abs(wag)+.394*age);
        V mid{x(-1.016),wag*.584,lerp(dock.z,high,.44)-.163*rest};
        V end{x(-1.155-rest*.369),wag,high};
        if(lod<=1){
            thinLeg(dock,mid,.069*thick,.071*thick,mane,lod==1);
            thinLeg(mid,end,.075*thick,.058*thick,mane,true);
            return;
        }
        V a0=between(dock,mid,.409)-V{.051,0.,0.};
        V lower=between(mid,end,.718);
        loft({{dock,.057,.061},{between(dock,a0,.473)-V{.018,0.,0.},.051*thick,.062},
              {a0,.054*thick,.067},{between(a0,mid,.451)-along*.018,.052*thick,.06},
              {mid,.049*thick,.062*thick},
              {between(mid,lower,.383),.064*thick,.074*thick},{lower,.068*thick,.064*thick},
              {end,.072*thick,.058*thick},{end-up*.029,.019*thick,.024*thick}},
             left,(mid-dock).cross(left).unit(),lod==4?11:lod==3?7:4,mane);
        if(lod>=3)for(int j=0;j<(lod==4?14:6);j++){
            double r=uniform(a.id+73*j),k=uniform(a.id+56*j+419);
            V p=between(mid,end,.612+.124*k)+V{-.043+.08*k,.085*(r-.5),.02*k}*thick;
            V tip=end+V{.105*k-.074,.163*(r-.5),-.037-.05*uniform(a.id+161*j)}*thick;
            tip.z=std::max(tip.z,.033);
            limb(p,tip,.027*thick,.009*thick,dim(mane,.784+.361*r),4);
        }
    }
    void legs(){
        // A four-beat walk. Fore knee flexes forward and the hock to the
        // rear. The pastern finishes the stance a little behind the toe.
        for(int k=0;k<4;++k){
            double sign=k<2?1.:-1.;
            bool front=k&1;
            double t=a.swing/turn-.25*k;
            t-=std::floor(t);
            double plant=front?.634:.615;
            double v=sat((t-plant)/(1.-plant));
            double sweep=v*v*v*(10.+v*(-15.+6.*v));
            double step=a.stroll*(.5*plant-t+sweep)*3.;
            double bend=std::sin(v*3.14159265);
            double lifted=a.stroll*bend*bend;
            double variance=uniform(a.id+k*29+2357)-.5;
            double stride=.264*step+.175*variance+(front?sign*bite*(.118+.078*age):0.);
            double hip=front?.49:x(-.583);
            double side=sign*girth*(front?.153:.179);
            double spread=side*(1.+.19*bite+.211*lifted)*(1.+.127*variance);
            double ankle=(front?.561:x(-.657))+stride;
            double lift=(front?.16:.134)*lifted;
            V root{hip,.584*side,(front?1.284:1.318+.063*age-.114*rest)-drop};
            V upper{front?.416:x(-.422),side*.917,(front?.849:.895)+.46*leggy-drop+.067*lifted};
            upper.x+=(front?.243:.231)*stride;
            V joint{(front?.53:x(-.743))+.714*stride+(front?.145:-.041)*lifted,
                    spread,(front?.537:.598)+.273*leggy+.703*lift};
            V fetlock{ankle-.052,spread,.205+lift};
            V heel{ankle-.013,spread,.118+lift};
            V sole{ankle+.018,spread,.011+lift};
            if(rest>0.){
                upper=between(upper,{front?.449:x(-.282),side*1.34,.202},rest);
                joint=between(joint,{front?.883:x(-.76),side*1.281,.101},rest);
                fetlock=between(fetlock,{front?.51:x(-.407),side*1.369,.085},rest);
                heel=between(heel,{front?.417:x(-.312),side*1.414,.076},rest);
                sole=between(sole,{front?.346:x(-.246),side*1.425,.014},rest);
            }
            auto val=uniform(a.id+377+k*451);
            C top=coat;
            if(pinto&&pattern({front?.561:-.634,sign*.224,.848},sign>0.?5.557:3.847)>0.)top=stocking;
            bool sock=(pinto?val<.809:val<.235&&a.type!=Dun&&a.type!=Fell);
            C below=sock?stocking:points;
            C hoof=dim(mix(coffee,iron,.49),sock?1.391:1.);
            double bulk=(cob?1.163:pony?1.084:1.)*(1.-.127*age);
            if(lod<=1){
                V high=between(root,upper,.581);
                thinLeg(high,joint,front?.113:.179,.056,top,lod==1);
                thinLeg(joint,sole,.045,.059,below,true);
                continue;
            }
            auto cap=between(root,upper,.558);
            cap.x+=front?.041:-.073*back;
            cap.y*=.932;
            auto low=between(upper,joint,.334);
            low.x-=front?.013:.013;
            double width=(front?.121:.155)*girth;
            double depth=(front?.181:.265)*back;
            int n=lod>=4?11:lod==3?7:4;
            if(lod>=3){
                JoinSkin socket{{hip,0.,(front?1.143:1.197)-drop},
                        {front?.324:.382,(front?.271:.302)*girth,front?.433:.367},a.type==Dapple?.781:.844};
                loft({{root+up*.104,width*.236,depth*.293},{root,width*.794,depth*.827},
                      {cap,width,depth},{between(cap,upper,.632),width*.849,depth*.786},
                      {upper,width*.718,depth*.576},{low,width*.579,depth*.386},
                      {between(low,joint,.696),.058*bulk,.072*bulk},
                      {joint,.051*bulk,.064*bulk}},
                     left,along,n,top,false,false,socket);
            }else{
                loft({{root,width*.784,depth*.693},{cap,width,depth},
                      {upper,width*.751,depth*.567},{joint,.052,.063}},
                     left,along,n,top);
            }
            V lower=(fetlock-joint).unit();
            V offset=lower.cross(left).unit();
            auto shin=between(joint,fetlock,.556);
            if(lod==2){
                limb(joint,fetlock,.051*bulk,.039*bulk,below,5);
                limb(fetlock,heel,.042*bulk,.051*bulk,below,5);
            }else{
                // The oval cannon narrows below the knee, and the
                // fetlock rounds out before the short, sloping pastern.
                C upperLeg=sock&&val<.149?stocking:points;
                if(rest>.141){
                    double v=smooth((rest-.117)/.57)*bulk;
                    pod(joint,along,.066*v,.051*v,.059*v,upperLeg,5);
                }
                loft({{joint-lower*.059,.023*bulk,.032*bulk},
                      {joint-lower*.027,.045*bulk,.058*bulk},{joint,.053*bulk,.067*bulk},
                      {between(joint,shin,.33),.038*bulk,.044*bulk},
                      {shin,.031*bulk,.039*bulk}},
                     left,offset,n,upperLeg);
                loft({{shin,.031*bulk,.039*bulk},{between(shin,fetlock,.617),.032*bulk,.041*bulk},
                      {fetlock,.046*bulk,.054*bulk},{between(fetlock,heel,.491),.039*bulk,.045*bulk},
                      {heel,.049*bulk,.053*bulk}},
                     left,offset,n,below);
                if(cob&&rest<.951){
                    // Hairs hang mostly behind the pastern. A continuous
                    // fringe at the coronet leaves the hoof visible.
                    V h=between(fetlock,heel,.74);
                    double w=(1.-smooth((rest-.647)/.313))*.073*bulk;
                    int feather=lod==4?10:6;
                    auto q=[&](int i,int row){
                        double t=2.*i/feather-1.;
                        double phi=t*2.027;
                        V offset=left*std::sin(phi)-along*std::cos(phi);
                        double droop=.634+.452*uniform(a.id+i*41+k*77);
                        V p=row==0?fetlock+offset*(w*.456):row==1?h+offset*(w*.883):
                                heel+offset*w-up*(w*droop*(1.-.357*t*t));
                        p.z=std::max(.025,p.z);
                        return SkinPoint{p,offset,.0,.913+.117*droop};
                    };
                    for(int i=0;i<feather;i++)for(int row:{0,1}){
                        auto p=q(i,row),r=q(i+1,row),t=q(i,row+1),u=q(i+1,row+1);
                        patch(p,r,t,below);patch(t,r,u,below);
                    }
                }
            }
            auto frontFoot=front?1.-2.*rest:1.;
            V forward{frontFoot,0.,0.};
            V centre=sole;
            loft({{centre,.061*bulk,.081*bulk},
                  {centre+up*.031-forward*.006,.061*bulk,.074*bulk},
                  {between(centre,heel,.823),.051*bulk,.06*bulk},
                  {heel+up*.005,.043*bulk,.053*bulk}},
                 along,left,lod==4?10:lod==3?7:5,hoof);
        }
    }
    void draw(){torso();legs();face();tail();}
};
} // namespace grazing
