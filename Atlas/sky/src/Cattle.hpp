#pragma once
#include "HerdForm.hpp"

namespace grazing {
// A heavy animal leans into its forelegs to graze. A single skin passes
// over the hips, ribs, withers and neck. The top and bottom rails follow
// different arcs to preserve the throat and shoulder in a lowered pose.
struct Cattle:Form {
    bool dairy,calf,hairy,whiteFace,whiteLeg;
    double bite,kneel,sag,bob,condition,breadth,twist,breed,headScale;
    const BovineBuild& shape;
    double backScale,leggy;
    V poll,snout;
    Frame mask;
    C hair,cream,scalp,shank;
    Cattle(Mesh& out,const Life& animal,Frame world,int quality):Form(out,animal,world,quality),shape(cattleFrame[animal.type-Angus]) {
        dairy=a.m==Milk;
        calf=a.juvenile;
        hairy=a.type==Highland;
        whiteFace=a.type==Hereford;
        whiteLeg=whiteFace||a.type==Friesian||a.type==RedPied||a.type==Ayrshire;
        bite=a.feast;kneel=a.nap;bob=a.rise;
        breed=uniform(a.id+311);
        condition=uniform(a.id+416)-.5;
        backScale=shape.back*(1.-.146*a.baby)*(.979+.042*uniform(a.id+147));
        leggy=.112*a.baby;
        breadth=shape.ribs*(dairy?.934:1.)*(1.+condition*.126)*(1.-a.baby*.143);
        sag=(.46+shape.belly+leggy-.029*condition)*kneel;
        twist=std::sin(a.look)*(.417+.211*bite);
        headScale=shape.head*(1.+.105*a.baby)*(.963+.073*uniform(a.id+174));
        double lift=.112*(uniform(a.id+394)-.5);
        double len=(hairy?.389:dairy?.49:.452)*headScale*(1.-a.baby*.146);
        double dz=lerp((dairy?.683:.668)+lift*.836,.876,bite)*len;
        double low=.106*headScale+.876*len+.314*a.face;
        double z=lerp(1.336-sag+lift+bob+.064*a.baby,low,bite)+.536*a.face;
        poll={1.171+.161*bite+.062*std::sin(3.14159265*bite)-.052*a.baby,twist,z};
        V axis{std::cos(a.look),std::sin(a.look),0.};
        snout=poll+axis*std::sqrt(len*len-dz*dz)-V{0.,0.,dz};
        snout.z=std::max(.096*headScale,snout.z);
        mask=basis(poll,snout-poll);
        hair=a.shades.main;
        scalp=a.shades.brow;
        cream=a.shades.patch;
        shank=a.shades.leg;
        if(dairy&&a.type!=Jersey&&uniform(a.id+192)>.855)scalp=cream;
    }

    double backX(double x)const{return .565+(x-.565)*backScale;}
    struct Rib {
        V c,left,up;
        // Coordinates of a marking live on the undeformed animal. A
        // moving jaw or a reclining flank cannot move the coat pattern.
        double x,y,z;
    };

    double markingAt(double x,double y,double z,double sinTheta)const{
        double t=shift;
        double m=.016*std::sin(35.31*x+8.*y+21.45*z+t)+.013*std::cos(-29.8*z+19.*x+9.*y);
        if(whiteFace){
            // The light line on a Hereford runs from the brisket along
            // the belly, and from the crown to just behind the shoulders.
            double bib=(x-.763)*.482-sinTheta-.741;
            double belly=-sinTheta-.874+.047*std::cos(15.*x+t+7.*y);
            double crest=std::min((x-.481)*.36,sinTheta-.951+.038*std::sin(20.*x+2.*t+2.*y));
            return std::max({bib,belly,crest})+1.72*m;
        }
        if(a.type==Galloway)return .22+.122*breed-std::abs(x+.107+.077*std::sin(6.*z+4.*y+t))+.67*m;
        double u=x+.102*std::sin(5.17*z+6.15*y+t)+.038*std::cos(11.*z-7.1*x-4.8*y+t);
        double v=z+.084*std::cos(4.1*x-8.11*y+.81*t);
        double saddle=.621*std::cos((4.56+grain*.715)*u+1.54*y+t)+.432*std::cos(7.49*u+4.6*v-4.43*y+2.17*t);
        saddle+=.342*std::sin(6.86*v+5.47*y-2.43*t)-.285*std::sin(11.65*u-4.6*v+2.737*t);
        saddle+=.151*std::cos(18.47*x+15.23*v+8.4*y+t)+5.7*m;
        // Bias varies from a mostly dark to a mostly pale individual.
        return saddle+(breed-.55)*1.385+.867*sat((.91-z)*2.87)-.504*sat((x-.47)*1.697);
    }

    // The leg sockets are holes in the lower flanks. Trace their rims
    // starting on the left and walking clockwise from above. The four
    // seams and their normals are shared with the body, even at rest.
    SkinPoint rim[4][20];
    int jointSize()const{return lod>=4?20:16;}
    void trace(int i,int n,const SkinPoint* row){
        int front=i>=16;
        int x=i-(front?16:2);
        if(x<0||x>6)return;
        int h=n/6,count=jointSize();
        for(int s:{-1,1}){
            int id=front*2+(s>0);
            for(int y=0;y<=h;++y){
                int offset;
                if(y==0)offset=x-3;
                else if(x==6)offset=3+y;
                else if(y==h)offset=3+h+6-x;
                else if(!x)offset=9+2*h-y;
                else continue;
                int j=(count+(s>0?offset:count/2-offset))%count;
                int t=s<0?n/2+y:(n-y)%n;
                rim[id][j]=row[t];
            }
        }
    }
    static bool gap(int x,int j,int n){
        return ((x>2&&x<=8)||(x>16&&x<=22))&&
                ((j>n/2&&j<=n/2+n/6)||j==0||j>n-n/6);
    }
    void connect(int id,int n,const SkinPoint* foot){
        bool front=id>=2;
        double sign=id%2?1.:-1.;
        const int count=jointSize();
        SkinPoint* prev=rim[id];
        SkinPoint ring[2][20];
        auto join=[&](const SkinPoint& p,const SkinPoint& q,const SkinPoint& r){
            if(pied(a.type))marking(p,q,r,hair,cream);
            else patch(p,q,r,hair);
        };
        int intervals=lod==4?3:2;
        for(int l=1;l<intervals;l++){
            double t=double(l)/intervals;
            SkinPoint* row=ring[l-1];
            for(int j=0;j<count;j++){
                const auto& top=rim[id][j];
                const auto& bottom=foot[j/2];
                SkinPoint low=bottom;
                if(j%2){
                    const auto& next=foot[(j/2+1)%n];
                    low={between(bottom.p,next.p,.5),between(bottom.n,next.n,.5).unit(),
                         .5*(bottom.spot+next.spot),.5*(bottom.shade+next.shade)};
                }
                V diff=low.p-top.p;
                V outer=diff-top.n*diff.dot(top.n);
                V inner=diff-low.n*diff.dot(low.n);
                V p=between(top.p,low.p,smooth(t))+
                    (outer*(1.-t)-inner*t)*(t*(1.-t));
                // A fuller hindquarter, with the side of the stifle
                // emerging gently from the round of the rump.
                double round=std::max(0.,sign*low.n.y);
                double muscle=front?.028:dairy?.029:.053;
                p.y+=sign*round*muscle*breadth*4.*t*(1.-t);
                p.x+=low.n.x*(front?.014:dairy?.02:.04)*4.*t*(1.-t);
                double f=1.-std::pow(1.-t,1.1);
                V normal=between(top.n,low.n,f).unit();
                double spot=lerp(top.spot,low.spot,t);
                if(whiteFace)spot=std::min(spot,-.128);
                else if(pied(a.type)){
                    double natural=markingAt(p.x,p.y,p.z+sag-bob,-.476);
                    spot=lerp(spot,natural,.457);
                }
                row[j]={p,normal,spot,lerp(top.shade,low.shade,t)};
            }
            for(int j=0,k=count-1;j<count;k=j++){
                join(prev[k],prev[j],row[j]);join(prev[k],row[j],row[k]);
            }
            prev=row;
        }
        // Half as many samples are sufficient beneath the elbow.
        for(int k=0;k<n;k++){
            int j=(k+1)%n;
            join(prev[2*k],prev[2*k+1],foot[k]);
            join(prev[2*k+1],foot[j],foot[k]);
            join(prev[2*k+1],prev[2*j],foot[j]);
        }
    }

    // The two rails are allowed to turn in 3D. Tangents follow the
    // neighbouring ribs, so the neck has no cut edge even when bent.
    template<class Paint>
    void skinRows(std::initializer_list<Rib> ribs,int steps,C base,C accent,bool twoTone,Paint paint,int slot=-1){
        const auto& circle=directions()[steps];
        SkinPoint rings[2][26];
        auto rows=ribs.begin();
        int count=int(ribs.size());
        for(int i=0;i<count;i++){
            const Rib& r=rows[i];
            const Rib& prev=rows[std::max(0,i-1)];
            const Rib& next=rows[std::min(count-1,i+1)];
            auto* ring=rings[i&1];auto* last=rings[1-(i&1)];
            V delta=next.c-prev.c,dl=next.left-prev.left,du=next.up-prev.up;
            for(int j=0;j<steps;++j){
                const V& sc=circle[j];
                double u=sc.y,v=sc.z;
                double corner=slot==4?(dairy?.169:.269):.179;
                double q=1.+corner*u*u*v*v;
                V p=r.c+(r.left*u+r.up*v)*q;
                V axis=delta+(dl*u+du*v)*q;
                V theta=(r.up*u-r.left*v)*q+(r.left*u+r.up*v)*(2.*corner*u*v*(u*u-v*v));
                V normal=theta.cross(axis).unit();
                if((!i||i+1==count)&&r.left.dot(r.left)<.00016)
                    normal=(r.left.cross(r.up)).unit()*(i?1.:-1.);
                SkinPoint& pt=ring[j];
                pt={p,normal,0.,1.};
                paint(pt,r,u,v,i,j);
            }
            if(slot==4)trace(i,steps,ring);
            else if(!i&&slot>=0)connect(slot,steps,ring);
            if(!i)continue;
            if(slot==4&&hairy&&i>1&&i<=23)locks(last,ring,i,steps);
            int k=steps-1;
            for(int j=0;j<steps;k=j++){
                if(slot==4&&gap(i,j,steps))continue;
                if(twoTone){
                    marking(last[k],last[j],ring[j],base,accent);
                    marking(last[k],ring[j],ring[k],base,accent);
                }else{
                    patch(last[k],last[j],ring[j],base);
                    patch(last[k],ring[j],ring[k],base);
                }
            }
        }
    }

    // The long overcoat follows the contour in overlapping waves,
    // ending against the leg above each hock. Start each strip at the
    // body section so the upper coat and flank shade into one another.
    void locks(SkinPoint* old,SkinPoint* next,int i,int n){
        const int across=lod==4?4:2;
        double weight=(a.warm?.832:1.)*(1.-.211*a.baby);
        for(int sign:{-1,1}){
            int k=sign<0?n/2+n/12:n-n/12;
            int low=sign<0?n/2+n/6:n-n/6;
            SkinPoint previous[4];
            for(int j=0;j<=across;j++){
                int idx=across*(i-1)+j;
                double t=double(j)/across;
                uint32_t key=a.id+idx*257+sign*1381;
                double jitter=uniform(key),wave=std::sin(idx*.579+shift);
                V start=between(old[k].p,next[k].p,t);
                V base=between(old[low].p,next[low].p,t);
                V normal=between(old[k].n,next[k].n,t).unit();
                double flank=.62+.38*smooth(1.-std::abs(12.5-double(idx)/across)*.166);
                double hang=(.037+.044*jitter+.02*wave)*weight*flank;
                V end={start.x-.027+.016*wave,
                       lerp(start.y,base.y,.292)+sign*(.01+.013*jitter),
                       std::max(.018,base.z-hang)};
                double part=smooth((start.z-.018)/.319);
                end=between(start,end,part);
                // Curved ends keep the strands from looking like spikes.
                V middle=between(start,end,.527);
                middle.y+=sign*(.018+.009*wave);
                double ridge=uniform(key+144)-.5;
                V side=V{.216*ridge,double(sign),-.371}.unit();
                SkinPoint row[4]={
                    {start,normal,0.,old[k].shade*(1.-t)+next[k].shade*t},
                    {middle,side,0.,.81+.081*ridge},
                    {between(middle,end,.859)+V{.004,sign*.006,0.},side,0.,.764+.147*ridge},
                    {end,V{.237*ridge,double(sign),-.625}.unit(),0.,.723+.134*ridge}
                };
                for(int l=0;l<4;l++){
                    if(j&&l){
                        patch(previous[l-1],previous[l],row[l-1],hair);
                        patch(previous[l],row[l],row[l-1],hair);
                    }
                }
                for(int l=0;l<4;l++)previous[l]=row[l];
            }
        }
    }

    // Tapered locks of undercoat. The first edge sits just inside the
    // parent surface. Turn the outer half slightly forward to catch the sun.
    void tuft(V p,V end,V normal,V tangent,double width,C tint,double wave){
        V q=between(p,end,.528)+normal*(.004+.007*wave)+tangent*(width*(wave-.5)*.534);
        C dark=dim(tint,.913+.08*wave),light=dim(tint,.95+.085*wave);
        SkinPoint tip{end,(normal*.95+(end-p).unit()*.134).unit()};
        V root=p-normal*.009;
        SkinPoint l{root-tangent*width,normal},r{root+tangent*width,normal};
        SkinPoint b{q-tangent*(width*.49),(normal-tangent*.093).unit()},
                  c{q+tangent*(width*.533),(normal+tangent*.094).unit()},
                  apex{q+normal*.003,normal};
        vertex(l,dark);vertex(r,dark);vertex(apex,light);
        vertex(l,dark);vertex(apex,light);vertex(b,dark);
        vertex(r,dark);vertex(c,light);vertex(apex,light);
        vertex(b,dark);vertex(apex,light);vertex(tip,dark);
        vertex(c,light);vertex(tip,dark);vertex(apex,light);
    }
    void body(){
        double down=sag-bob;
        auto rib=[&](double x,double top,double bottom,double width,double hip=0.,double shoulder=0.){
            double gain=condition*.032;
            double waist=std::max(.0,1.-std::abs(x+.407)/.291);
            bottom+=leggy+shape.belly-gain+(dairy?.042*hip:0.)+.03*waist;
            top+=gain+(dairy?hip*.037-.026*shoulder:0.)-.005*waist-.012*a.baby*hip;
            double w=width*breadth*(1.+(dairy?hip*.124-shoulder*.082:0.)-waist*(dairy?.089:.033));
            return Rib{{backX(x),0.,.5*(top+bottom)-down},{0.,w,0.},{0.,0.,.5*(top-bottom)},x,w,.5*(top+bottom)};
        };
        double dip=poll.z-lerp(1.336-down,.515,bite);
        auto throat=[&](double x,double top,double bottom,double w,double fraction,
                        double out,double high,double in,double low){
            // Lean a cross section progressively onto the line of the
            // bowed neck. The lower rail folds back into the brisket.
            double phi=a.look*fraction;
            double lateral=twist*fraction*fraction;
            double chest=1.-fraction;
            double dx=-.052*a.baby*fraction;
            double depth=shape.throat*chest;
            double width=w*breadth*(1.-(dairy?.134:.058)*std::sin(fraction*3.14159265));
            double highShoulder=(dairy?-.026:.0)*chest;
            V crest{lerp(x,out,bite)+dx,lateral,
                    lerp(top-down,high-down*chest,bite)+dip*fraction+highShoulder};
            V base{lerp(x,in,bite)+dx,lateral,
                   lerp(bottom-down,low-down*chest,bite)+dip*fraction+(leggy+shape.belly)*chest-depth};
            return Rib{(crest+base)*.5,V{-std::sin(phi),std::cos(phi),0.}*width,
                       (crest-base)*.5,x,w,.5*(top+bottom)};
        };
        bool piedCoat=pied(a.type);
        auto paint=[&](SkinPoint& pt,const Rib& r,double u,double v,int i,int j){
            double noise=uniform(a.id+uint32_t(233+i*173+j*31));
            double z=r.z+v*(r.x>.8?.244:.439);
            pt.shade=(.824+.202*sat(.626+.624*v))*(.973+.054*noise);
            pt.shade*=1.-.081*sat((.59-std::abs(r.x+.077))*3.)*sat(-v+.162);
            if(hairy){
                pt.shade*=.919+.149*noise;
                double length=(a.warm?.805:1.)*(1.-.247*a.baby);
                pt.p.z-=(.055+.054*noise)*sat(.464-v)*(1.-kneel)*length;
                pt.p.y+=.044*(noise-.246)*u;
            }else if(lod>3){
                pt.p=pt.p+pt.n*((noise-.5)*.009);
            }
            if(piedCoat)pt.spot=markingAt(r.x,r.y*u,z,v);
            if(pt.p.z<.045)pt.p.z=.008+.037*smooth((pt.p.z+.04)/.085);
        };
        auto loin=rib(-.707,1.439,.583,.348,1.);
        auto girth=rib(.061,1.379,.479,.384);
        auto blade=rib(.565,1.438,.544,.333,0.,1.);
        auto collar=throat(.791,1.399,.602,.252,.168,.924,1.285,.739,.57);
        auto nape=throat(.992,1.398,.904,.185,.61,1.294,.887,.917,.494);
        auto finish=throat(1.209,1.329,1.139,.062,1.,1.378,.556,1.294,.378);
        if(lod<=1){
            auto band=[&](const Rib& r){
                Band b{r.c,r.left*(lod==1?1.116:1.18),r.up,hair};
                if(a.type==Galloway&&r.x>-.44&&r.x<.163)b.colour=cream;
                else if(piedCoat&&!whiteFace&&a.type!=Galloway){
                    auto paintSide=[&](double side,double z){
                        return mix(hair,cream,sat(.519+1.117*markingAt(r.x,side*r.y,z,0.)));
                    };
                    if(lod){
                        b.left=paintSide(.94,1.024);b.right=paintSide(-.94,1.024);
                        b.colour=paintSide(0.,1.366);b.varied=true;
                    }else{
                        b.colour=mix(hair,cream,std::clamp(.195+breed*.653-.445*r.x,.163,.844));
                    }
                }
                if(whiteFace&&r.x>.93)b.colour=cream;
                return b;
            };
            if(lod==1){
                bands({band(rib(-1.009,1.27,.796,.067)),band(loin),band(rib(-.407,1.396,.523,.34)),
                       band(girth),band(rib(.288,1.409,.51,.348)),band(blade),
                       band(collar),band(nape),band(finish)},6);
            }else{
                bands({band(rib(-.998,1.31,.743,.119)),band(loin),band(girth),band(blade),band(finish)},4);
            }
        }else if(lod==2){
            skinRows({rib(-1.013,1.223,.834,.067),rib(-.912,1.361,.676,.263,.4),loin,
                      rib(-.381,1.387,.526,.335),girth,rib(.254,1.404,.503,.357),blade,collar,nape,finish},
                     8,hair,cream,piedCoat,paint);
        }else{
            skinRows({rib(-1.019,1.095,1.076,.005),rib(-1.002,1.251,.849,.133),
                      rib(-.962,1.336,.738,.204),rib(-.904,1.379,.666,.267,.4),
                      rib(-.817,1.407,.596,.324,.63),loin,rib(-.621,1.431,.594,.354,.87),
                      rib(-.549,1.416,.571,.34,.51),rib(-.447,1.406,.547,.335,.11),
                      rib(-.374,1.398,.513,.342),rib(-.285,1.391,.484,.361),
                      rib(-.147,1.382,.47,.386),rib(-.071,1.378,.469,.39),girth,
                      rib(.178,1.392,.488,.369),rib(.272,1.407,.501,.351,0.,.34),
                      rib(.374,1.424,.512,.333,0.,.64),rib(.481,1.436,.523,.329,0.,.92),blade,
                      throat(.644,1.434,.517,.314,.029,.703,1.419,.627,.513),
                      throat(.731,1.419,.535,.29,.089,.834,1.369,.695,.525),collar,
                      throat(.853,1.378,.729,.222,.312,1.064,1.162,.783,.565),
                      throat(.921,1.386,.828,.205,.477,1.184,1.037,.838,.542),nape,
                      throat(1.063,1.417,.998,.177,.812,1.366,.744,1.033,.444),
                      throat(1.146,1.396,1.09,.14,.975,1.38,.629,1.167,.389),finish},
                     lod==3?12:24,hair,cream,piedCoat,paint,4);
        }
    }

    void face(){
        const double s=headScale;
        V line=snout-poll;
        auto at=[&](double along,double y,double z){return poll+line*along+mask.l*(s*y)+mask.u*(s*z);};
        auto row=[&](double x,double hi,double lo,double w){
            return Rib{at(x,0.,(hi+lo)*.5),mask.l*(s*w),mask.u*(s*(hi-lo)*.5),x,w,(hi+lo)*.5};
        };
        C faceCream=whiteFace?scalp:a.type==Jersey?mix(scalp,bone,.591):cream;
        bool jersey=a.type==Jersey;
        bool blaze=(whiteLeg&&!whiteFace&&uniform(a.id+51)<.826)||jersey;
        double breadth=(.035+.078*uniform(a.id+518));
        auto paint=[&](SkinPoint& p,const Rib& r,double u,double v,int i,int j){
            double noise=uniform(a.id+184+i*23+j*419);
            p.shade=(.855+.156*sat(.558+v))*(.967+.061*noise);
            double mid=.019*std::sin(4.3*r.x+shift)+.009*std::cos(13.*r.x+3.*shift);
            double blazeWidth=breadth*(.87+.345*std::cos(7.18*r.x+.1*shift));
            p.spot=std::min(blazeWidth-std::abs(u*r.y+mid),.16*v)+.018*(noise-.5);
            if(r.x>.728)p.spot=std::max(p.spot,(r.x-.854)*.43+.014*v);
            if(jersey)p.spot=r.x-.793+.041*std::sin(v*4.31);
            if(!dairy&&!hairy&&r.x<.32)p.shade*=.966+.037*std::cos(31.*r.x+.63*u);
        };
        C muzzle=(whiteFace||a.type==Friesian||a.type==RedPied||a.type==Ayrshire||a.type==Charolais)?
            mix(skin,milkWhite,.179):mix(iron,hair,.16);
        auto crown=row(-.12,.143,-.139,.142);
        auto cheek=row(.229,.162,-.214,.172);
        auto bridge=row(.581,.121,-.163,.132);
        auto lip=row(1.,.086,-.066,.108);
        if(lod<3){
            if(lod==2){
                skinRows({row(-.266,.031,-.066,.027),crown,cheek,bridge,lip,row(1.111,.03,-.032,.037)},
                         6,scalp,faceCream,blaze,paint);
                limb(at(.977,0.,.012),at(1.097,0.,.013),.093*s,.071*s,muzzle,5);
            }else{
                V across=mask.l*s,up=mask.u*s;
                bands({{at(-.141,0.,0.),across*.119,up*.138,scalp},
                       {at(.261,0.,-.006),across*.171,up*.19,scalp},
                       {at(1.086,0.,.013),across*.089,up*.078,lod?muzzle:scalp}},4);
            }
            for(double k:{-1.,1.}){
                if(lod>0){
                    auto j=at(.011,k*.122,.028),tip=at(-.05,k*.349,.027);
                    flat(j-mask.u*.067,j+mask.u*.067,tip,hair);
                    flat(j-mask.f*.064,j+mask.f*.064,tip,hair);
                }
                if(hairy&&!calf){
                    V heel=at(-.023,k*.136,.125);
                    double reach=.489+.162*uniform(a.id+92);
                    V up=mask.u*.799-mask.f*.57;
                    V edge=heel+mask.l*(reach*k*.691)+up*.112+mask.f*.034;
                    V end=heel+mask.l*(reach*k)+up*.288+mask.f*.101;
                    if(lod==2){
                        limb(heel,edge,.051,.028,bone,4);limb(edge,end,.029,.002,coffee,4);
                    }else{
                        quad(heel+up*.055,heel-up*.055,edge-up*.036,edge+up*.036,bone);
                        flat(edge+up*.032,edge-up*.032,end,coffee);
                    }
                }
            }
            return;
        }
        skinRows({row(-.292,-.033,-.041,.004),row(-.246,.059,-.111,.083),
                  crown,row(.004,.169,-.166,.156),row(.135,.171,-.196,.171),cheek,
                  row(.318,.143,-.219,.172),row(.394,.129,-.207,.16),row(.483,.12,-.182,.148),
                  bridge,row(.726,.112,-.117,.114),row(.834,.111,-.097,.117),
                  row(.938,.097,-.087,.121),lip,row(1.059,.042,-.036,.071)},
                 lod>=4?18:9,scalp,faceCream,blaze,paint);
        // The mobile lower jaw is separate from the broad, hairless pad.
        double chew=.37*a.face;
        C chin=(whiteFace||whiteLeg)?dim(cream,.966):mix(scalp,bone,.19);
        pod(at(.795,chew,-.079),mask.f+mask.u*.139,.129*s,.094*s,.046*s,chin,lod>=4?10:5);
        loft({{at(.911,0.,.027),.107*s,.05*s},
              {at(.976,0.,.022),.125*s,.073*s},
              {at(1.044,0.,.016),.117*s,.069*s},
              {at(1.098,0.,.009),.083*s,.052*s},
              {at(1.12,0.,.008),.0002,.0002}},mask.l,mask.u,lod>=4?13:7,muzzle);
        for(int sign:{-1,1}){
            double k=double(sign);
            C charcoal=rgb(40,37,35);
            V eye=at(.286,k*.155,.057);
            V look=(mask.l*(k*.837)+mask.f*.372+mask.u*.472).unit();
            C socket=whiteFace?milkWhite:scalp;
            pod(eye-look*(.008*s),mask.f,.055*s,.028*s,.039*s,dim(socket,jersey?.516:.818),lod>=4?9:5);
            pod(eye+look*(.012*s),mask.f+mask.u*.127,.03*s,.018*s,.017*s,rgb(48,37,28),lod>=4?9:5);
            if(lod>=4){
                pod(eye+look*(.026*s),mask.f,.019*s,.014*s,.014*s,iron,7);
                orb(eye+look*(.036*s)+mask.u*(.006*s)+mask.f*(.005*s),.0045*s,milkWhite);
                V brow=eye+mask.u*(.034*s)-look*(.004*s);
                pod(brow,mask.f-mask.u*.183,.059*s,.018*s,.014*s,dim(socket,.946),7);
                limb(at(.316,k*.162,.05),at(.386,k*.151,.019),.007*s,.002*s,dim(socket,.662),5);
                // Mouth line curves up into the cheek. The dark nostrils
                // are canted outwards rather than dots on the end.
                V corner=at(.779,k*.092+chew*.18,-.067);
                V edge=at(.967,k*.105+chew*.18,-.049);
                limb(corner,edge,.004*s,.005*s,charcoal,4);
                limb(edge,at(1.093,k*.009,-.043),.004*s,.004*s,charcoal,4);
                V nostril=at(1.077,k*.089,.036);
                pod(nostril,mask.l*k+mask.u*.48-mask.f*.62,.031*s,.014*s,.015*s,dim(muzzle,.573),8);
                pod(nostril+mask.f*(.008*s),mask.l*k+mask.u*.48-mask.f*.62,.024*s,.012*s,.012*s,iron,6);
            }
            V root=at(.011,k*.14,.027);
            double flick=(.738+.26*sign)*a.flick;
            V ray=mask.l*k+V{-.233+.134*flick,0.,.108+flick*.468+.472*(uniform(a.id+97+sign)-.413)};
            V span=ray.unit()*s*(calf?.21:dairy?.232:.227);
            V out=span.unit(),ld=V{0.,0.,1.}.cross(out).unit(),ud=out.cross(ld).unit();
            V front=ld*(-k);
            V wide=(ud+front*.43).unit();
            V inner=root+span*.58;
            // The pinna opens forwards. The tag is on the lower edge,
            // suspended in gravity even as the ear rotates.
            C shell=whiteFace||blaze?hair:scalp;
            int pleats=lod>=4?7:4;
            for(int j=0;j<pleats;j++){
                auto fold=[&](int line,double lat,double rear){
                    double t=double(line)/pleats;
                    double f=std::pow(std::max(.0,std::sin(3.14159265*t)),.763);
                    return root+span*t+wide*(s*((.001+.062*f)*lat-.036*t*t+.013*f))+
                        front*(s*(.029*f*(lat*lat-.354)-rear*f*.027+.029*t));
                };
                for(double side:{-1.,1.}){
                    C warm=mix(shell,skin,.474);
                    quad(fold(j,side,0.),fold(j+1,side,0.),fold(j+1,side*.743,0.),fold(j,side*.743,0.),shell);
                    quad(fold(j,side*.743,0.),fold(j+1,side*.743,0.),fold(j+1,0.,0.),fold(j,0.,0.),warm);
                    quad(fold(j,side,0.),fold(j,0.,1.),fold(j+1,0.,1.),fold(j+1,side,0.),dim(shell,.956));
                }
            }
            if(lod>=4){
                if(uniform(a.id+428)<.965){
                    V peg=inner+front*(.027*s)+V{0.,0.,-.018*s};
                    V tag=peg+V{.004*s,0.,-.027*s};
                    V base=tag+V{0.,0.,-.045*s};
                    V d=out*(.021*s);
                    orb(peg,.008*s,tagYellow);
                    quad(peg-d*.28,peg+d*.28,tag+d,tag-d,tagYellow);
                    quad(tag-d,tag+d,base+d,base-d,tagYellow);
                    for(int j=0;j<3;j++){
                        V ink=tag+V{.005,0.,-.012*s}+d*((j-1)*.488);
                        limb(ink,ink+V{0.,0.,-.013*s},.0026*s,.0026*s,coffee,3);
                    }
                }
            }
            if(!calf&&hairy){
                V heel=at(-.023,k*.136,.125);
                // Wide horns turn upwards then out. Each side follows
                // the rotation of the face as the animal grazes.
                double reach=.489+.162*uniform(a.id+92);
                V up=mask.u*.799-mask.f*.57;
                V last=heel;
                double w=.051;
                for(int i=1;i<=8;i++){
                    double t=i/8.;
                    V p=heel+mask.l*(reach*k*t)+up*(.056*t+.232*t*t*t)
                        +mask.f*(.158*t*t-.057*t);
                    double end=.051*(1.-.984*t*t);
                    limb(last,p,w,end,i<7?dim(bone,1.042-.079*t):dim(coffee,1.493-1.04*(t-.75)),lod>=4?9:5);
                    last=p;w=end;
                }
            }
        }
        if(hairy){
            // A broad, uneven forelock, including the longer hair in front
            // of the eyes. Vary the parting, curls and tone by animal.
            int layers=lod==4?34:15;
            for(int i=0;i<layers;i++){
                double q=uniform(a.id+283+i),d=(i+.103+.78*uniform(a.id+544+i))/layers-.5;
                double y=.341*d;
                double side=std::abs(d)*2.;
                V root=at(-.019+.175*q,y,.173-.057*side*side);
                V tip=at(.302+.262*q,.368*d+.053*(q-.5),.145-.115*side*side);
                V norm=(mask.u+mask.l*(side*d*2.)).unit();
                tuft(root,tip,norm,mask.l,(.014+.022*q)*s,mix(scalp,bone,.069+.144*q),uniform(a.id+1213+i));
            }
            for(double sign:{-1.,1.})for(int i=0;i<(lod==4?10:4);i++){
                double q=uniform(a.id+int(283*sign)+i),d=uniform(a.id+152+i);
                V root=at(.014+.189*d,sign*.144,.025-.107*q);
                V end=at(.126+.288*d,sign*(.153+.021*q),-.178-.087*q);
                tuft(root,end,mask.l*sign,mask.f,.039*s,scalp,d);
            }
        }else if(lod>=4&&whiteFace){
            for(int i=0;i<14;i++){
                double d=uniform(a.id+152+i)-.5,q=uniform(a.id+581+i);
                tuft(at(-.061,.218*d,.159-.055*std::abs(d)),at(.093+.147*q,.273*d,.181-.071*std::abs(d)),
                     mask.u,mask.l,.031*s,scalp,q);
            }
        }
    }

    void legs(){
        for(int k:{-1,1})for(int end:{-1,1}){
            bool front=end>0;
            double phase=a.swing+(k>0?3.14159265:0.)+(front?0.:1.835);
            double swing=a.stroll*std::sin(phase);
            double step=.084*a.stroll*std::max(0.,std::cos(phase));
            double stagger=uniform(a.id+436+21*end+7*k)-.5;
            double stride=.204*swing+.096*stagger+.032*k+(front?.059*bite*k:0.);
            double lean=front?.043*bite:0.;
            double foot=(front?.588:backX(-.733))+stride+lean;
            double b=double(k)*(front?.217:.218)*breadth;
            double w=(dairy?.909:1.)*(calf?.916:1.)*(1.+.103*condition);
            double sock=whiteFace?(front?.259:.283)+.281*stagger:
                whiteLeg?.497+.392*uniform(a.id+172+end+5*k):-.167;
            if(a.type==Shorthorn)sock=.245+.374*uniform(a.id+671+end+7*k);
            C lower=sock>0.?shank:mix(hair,shank,.711);
            C upper=hair;
            if(pied(a.type)&&!whiteFace){
                if(markingAt(front?.551:-.724,b*1.42,.852,-.332)>.0)upper=cream;
                if(whiteLeg)lower=dim(cream,.96);
            }
            double shift=sag-bob;
            double z=.112+step;
            V a0{front?.513:backX(-.712),b*.721,1.132-shift};
            V pivot{(front?.592:backX(-.824))+lean+.698*stride+(front?.034:-.04)*a.stroll,
                    b*1.023,(front?.414:.473)+step*.83+.191*leggy};
            V ankle{foot-.023,b*1.012,z+.019};
            V endFoot{foot+.023,b,z-.071};
            V joint=between(pivot,{front?.882:backX(-.868),b*1.161,.101},kneel);
            V fetlock=between(ankle,{front?.577:backX(-.511),b*1.196,.068},kneel);
            V toe=between(endFoot,{front?.422:backX(-.376),b*1.236,.062},kneel);
            if(lod<3){
                V stifle{lerp(front?.557:backX(-.612),joint.x,.158)+.161*stride,
                          b*1.019,lerp(.662+.413*leggy-.32*shift,.172,kneel)+.199*step};
                V foot=toe+V{.021,0.,-.032};
                if(lod==2){
                    V across{0.,1.,0.},along{1.,0.,0.};
                    loft({{a0,.096,.108},{between(a0,stifle,.616),front?.124:.153,front?.149:.216},
                          {stifle,front?.1:.128,front?.119:.191},
                          {between(stifle,joint,.662),.081,.103},
                          {joint,.066,.074}},across,along,5,upper);
                    limb(joint,fetlock,.064,.046,lower,5);
                    V footAxis=between(fetlock,toe,.894);
                    limb(fetlock+V{0.,0.,.017},footAxis,.048,.049,lower,4);
                    pod(footAxis,along,.089,.063,.046,iron,4);
                }else if(lod==1){
                    V thigh=between(a0,stifle,.627);
                    thinLeg(thigh,joint,front?.121:.184,.068,upper,true);
                    thinLeg(joint,foot,.063,.056,lower,true);
                }else{
                    thinLeg(between(a0,stifle,.833),foot,front?.113:.149,.05,lower,true);
                }
                continue;
            }
            double bend=kneel;
            auto row=[&](double x,double y,double h,double hw,double depth){
                V c{x,y,h};
                return Rib{c,{0.,hw*w,0.},{depth*w,0.,0.},x,y,h+shift};
            };
            auto bottom=[&](double x,double y,double h,double hw,double depth,double f){
                V v=between({x,y,h},between(joint,fetlock,f),bend);
                double t=bend*1.57*(front?-1.:1.);
                return Rib{v,{0.,hw*w,0.},{depth*w*std::cos(t),0.,depth*w*std::sin(t)},x,y,h};
            };
            auto paint=[&](SkinPoint& p,const Rib& r,double u,double v,int i,int j){
                double n=uniform(a.id+413+(k+1)*127+(end+1)*23+i*41+j);
                p.shade=(.927+.053*k*u+.049*n)*(.947+.053*sat(r.z*.97));
                p.spot=sock-r.z+.048*v+.069*(n-.5);
                if(whiteLeg&&!whiteFace&&r.z>.513){
                    p.spot=std::max(.558-r.z,markingAt(.565+(p.p.x-.565)/backScale,p.p.y,r.z,-.642));
                }
            };
            // Keep the thigh tucked under the rump. The point of the
            // hock is behind the stifle, above the almost vertical cannon.
            auto mid=row(lerp(front?.558:backX(-.612),joint.x,.158)+.161*stride,b*1.019,
                         lerp(.662+.413*leggy-.32*shift,.172,bend)+.199*step,
                         front?.099:dairy?.111:.135,front?.122:dairy?.178:.219);
            auto knee=row(joint.x,joint.y,joint.z,.064,.076);
            knee.up={knee.up.x*std::cos(1.016*bend),0.,knee.up.x*std::sin(1.016*bend)*(front?-1.:1.)};
            auto knuckle=row(lerp(mid.c.x,joint.x,.842)+(front?.006:-.022)*(1.-bend),joint.y,
                             lerp(mid.c.z,joint.z,.781),front?.06:.071,front?.073:.092);
            auto calfMuscle=row(lerp(mid.c.x,joint.x,.426)+(front?-.019:.011),b*1.024,
                                lerp(mid.c.z,joint.z,.421),front?.076:.106,front?.095:.162);
            auto shin=bottom(pivot.x*.734+ankle.x*.266,b,lerp(pivot.z,ankle.z,.264),.047,.053,.265);
            auto pastern=bottom(ankle.x,b,z+.072,.043,.051,.795);
            auto heel=bottom(ankle.x,b,z+.014,.056,.067,.983);
            auto hoof=bottom(foot+.011,b,z-.043,.052,.059,1.366);
            skinRows({mid,calfMuscle,knuckle,knee,shin,pastern,heel,hoof},
                     jointSize()/2,hair,pied(a.type)?cream:lower,true,paint,2*int(front)+int(k>0));
            // Paired toes with a dark cleft at the front.
            V point=between(toe,heel.c,.072);
            if(lod>=4){
                for(double side:{-1.,1.}){
                    V center=point+V{.003,side*.03,-.002};
                    // Avoid the abrupt half turn of a front hoof folding
                    // back under the brisket by following the hoof axis.
                    double yaw=front?k*bend*2.965:0.;
                    V f{std::cos(yaw),std::sin(yaw),0.},l{-f.y,f.x,0.};
                    f=(f+l*(side*.085)).unit();
                    loft({{center-f*.078,.004,.011},{center-f*.05,.024,.036},
                          {center+V{0.,0.,.007},.031,.048},{center+f*.051,.029,.04},
                          {center+f*.091-V{0.,0.,.008},.019,.024},
                          {center+f*.102-V{0.,0.,.015},.005,.008}},
                         l,{0.,0.,1.},6,dim(iron,1.25+.116*side));
                }
                V bi=heel.c+V{-.055,0.,.016};
                pod(bi,{.5,0.,-1.},.026,.024,.02,coffee,6);
            }else pod(point,{1.,0.,-.08},.099,.062,.043,iron,5);
        }
        if(dairy&&!calf&&lod>=3){
            V udder{backX(-.585),0.,.567-sag+bob};
            double visible=1.-smooth((kneel-.337)/.458);
            if(visible>.016){
                V base=udder+V{0.,0.,.158*(1.-visible)};
                C milk=mix(skin,milkWhite,.563);
                double full=.94+.131*uniform(a.id+771);
                double h=visible*full;
                loft({{base+V{-.283,0.,.15},.015,.035*h},
                      {base+V{-.226,0.,.038},.117,.172*h},
                      {base+V{-.136,0.,-.014},.178,.201*h},
                      {base-V{0.,0.,.022},.188,.191*h},
                      {base+V{.145,0.,.007},.155,.161*h},
                      {base+V{.274,0.,.063},.07,.106*h},
                      {base+V{.309,0.,.092},.007,.014*h}},
                     {0.,1.,0.},{0.,0.,1.},lod>=4?11:6,milk);
                if(lod>=4)for(int i=0;i<4;i++){
                    V p=base+V{(i<2?.083:-.108),(i%2?.071:-.072),-.143*h};
                    V q=p+V{-.009,(i%2?.011:-.011),-(i<2?.078:.1)*h};
                    limb(p,q,.023,.014,dim(skin,.971),6);
                    orb(q,.014,skin);
                }
            }
        }
    }
    void tail(){
        if(lod==0)return;
        V dock{backX(-.892),.008,1.351-sag+bob},arc{backX(-.994),.012,1.292-sag+bob};
        double wag=a.flick;
        V upper{backX(-1.054)-.064*std::abs(wag),.011+.099*wag,1.106-sag+bob};
        V mid{backX(-1.078)-.126*std::abs(wag),.019+.274*wag,.754-sag*.958+.067*std::abs(wag)};
        V lower{backX(-1.067)-.163*std::abs(wag)-.093*kneel,.027+.427*wag,std::max(.149,.514-sag+.167*std::abs(wag))};
        V end=lower+V{.006-.184*kneel,.072*wag,std::max(-.248,.024-lower.z)};
        C dark=a.shades.main,pale=a.type==RedPoll?wool:whiteLeg?dim(cream,.877):dim(dark,.735);
        C main=whiteFace?hair:(pied(a.type)&&markingAt(-.924,0.,1.286,.812)>0.?cream:hair);
        if(lod<=2){
            thinLeg(dock,upper,.047,.034,main,lod==2);
            thinLeg(upper,lower,.033,.021,main,lod==2);
            thinLeg(lower,end,.044,.032,pale,lod==2);
            if(dairy&&!calf&&kneel<.766){
                V base{backX(-.576),0.,.561-sag*.59+bob};
                pod(base,{1.,0.,.189},.26,.169,.203*(1.-smooth((kneel-.337)/.451)),mix(skin,milkWhite,.442),lod==2?5:3);
            }
            return;
        }
        limb(dock,arc,.048,.037,main,7);limb(arc,upper,.039,.029,main,6);
        limb(upper,mid,.031,.022,main,6);limb(mid,lower,.023,.019,whiteLeg?dim(cream,.916):dark,6);
        pod(between(lower,end,.407),end-lower,.126,.039,.042,pale,7);
        if(lod>=4)for(int j=0;j<7;++j){
            V tip=end+V{.036*uniform(a.id+214+j)-.021,.061*uniform(a.id+239+j)-.029,.057*uniform(a.id+154+j)};
            V q=between(lower,tip,.355);
            limb(q,tip,.02,.003,dim(pale,.794+.311*uniform(a.id+111+j)),4);
        }
    }
    void draw(){body();face();legs();tail();}
};
} // namespace grazing
