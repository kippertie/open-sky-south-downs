// Body member geometry. The surveyed stride supplies joints and pad contact.
// Skin profiles and coat patterns are resolved independently of that motion.
#include "TrailDogSurface.hpp"

static double dogSquare(double x){return x*x;}
static double dogPatch(double arc,double t,double centre,double at,double width,double length,double bias){
    const double a=std::remainder(arc-centre,tau);
    return 1.-dogSquare(a/width)-dogSquare((t-at)/length)
        +.13*sin(4.1*arc+16.*t+bias)+.071*cos(7.9*arc-13.1*t+bias);
}
DogFur dogTrunkFur(const trailfit::DogCoat& k,trailfit::Breed kind,double a,double u,P p,uint32_t seed){
    using namespace trailfit;
    const double dorsal=sin(a),bias=uniform(seed+533u)*tau;
    const double fleck=.5+.5*sin(158.*p.x+133.*p.y+165.*p.z+bias)*cos(208.*p.y-173.*p.z);
    const double scallop=.09*sin(5.*a+18.*u+bias)+.06*cos(7.*a-10.*u);
    const auto base=k.base*float(.94+.082*fleck+.032*dorsal);
    const auto cream=k.pale*float(.935+.054*fleck+.036*dorsal);
    switch(kind){
        case Collie:
            return {base,cream,float(-.63-dorsal+.97*std::pow(u,3.1)+scallop)};
        case Springer:{
            const double side=seed&8u?0.:airside::pi;
            const double saddle=dogPatch(a,u,1.36,.83,.99,.29,bias);
            const double flank=dogPatch(a,u,side+.26,.48+.10*sin(bias),.65,.20,bias);
            const double rump=dogPatch(a,u,airside::pi-side-.30,.16,.86,.23,bias);
            const double ticking=.043*double(fleck>.92);
            return {base,mix(cream,k.base,ticking),float(-std::max({saddle,flank,rump}))};
        }
        case Terrier:{
            const double patch=dogPatch(a,u,(seed&4u)?2.8:.52,.19,.67,.19,bias);
            const double neck=dogPatch(a,u,1.43,.94,.72,.16,bias);
            return {base,cream,float(-std::max(patch,neck))};
        }
        case Corgi:
            return {mix(base,k.points,.21*std::max(0.,-dorsal)),cream,float(-.52-dorsal+.68*u*u*u+scallop)};
        case Beagle:{
            const auto side=mix(k.points,base,std::clamp(.06+.12*dorsal,0.,.19))*
                float(.96+.04*fleck);
            const auto tan=(k.mark&1u)?side:mix(side,base,.19);
            const double saddle=dogPatch(a,u,1.5,.48,1.42,.40,bias);
            return {mix(tan,base,std::clamp(.5+saddle*4.,0.,1.)),
                cream,float(-.58-dorsal+.64*std::pow(u,4.)+scallop)};
        }
        case Whippet:{
            const double pattern=sin(20.*a+59.*u-6.*sin(u*7.2)+bias);
            const auto tone=(k.mark&5u)==5u?mix(base,k.nose,.02+.19*std::pow(.5+.5*pattern,3.)):base;
            return {tone,cream,float(dogPatch(a,u,-1.57,.88,.51,.22,bias)-.35)};
        }
        case Dachshund:
            return {mix(base,k.points,.19*std::pow(std::max(0.,-dorsal),3.)),cream,-1.f};
        default:
            return {mix(base,k.pale,.14*std::pow(std::max(0.,-dorsal),2.)),cream,-1.f};
    }
}

// Blend pigment and surface direction at the shoulder, thigh and
// withers. At the join the contour follows the ribcage. A little further
// out the foreleg has its own muscle, sock marking and highlights.
DogFur dogJoin(const DogRing (&body)[10],P p,P& normal,DogFur colour,float influence,
        const trailfit::DogCoat& coat,trailfit::Breed breed,uint32_t seed){
    using namespace trailfit;
    if(influence<=.001f||p.y<body[0].y||p.y>body[9].y)return colour;
    int j=0;
    while(j<8&&body[j+1].y<p.y)++j;
    const auto& a=body[j];
    const auto& b=body[j+1];
    const float dy=std::max(.001f,b.y-a.y);
    const float v=std::clamp((p.y-a.y)/dy,0.f,1.f);
    const float z=a.z+v*(b.z-a.z),rx=a.xRadius+v*(b.xRadius-a.xRadius),rz=a.zRadius+v*(b.zRadius-a.zRadius);
    const float x=p.x/rx,h=(p.z-z)/rz;
    const float depth=std::sqrt(x*x+h*h);
    const float amount=influence*std::clamp((1.42f-depth)*2.68f,0.f,1.f);
    if(amount<.001f||depth<.01f)return colour;
    const float d=(x*x*(b.xRadius-a.xRadius)/rx+h*((b.z-a.z)+h*(b.zRadius-a.zRadius))/rz)/dy;
    const auto n=norm({x/rx,-d,h/rz});
    normal=norm(mix(normal,n,.953*amount));
    const auto angle=std::atan2(h,x);
    const float along=(p.y-body[0].y)/(body[9].y-body[0].y);
    const auto fur=dogTrunkFur(coat,breed,angle<0?angle+tau:angle,along,p,seed);
    return {mix(colour.dark,fur.dark,amount),mix(colour.light,fur.light,amount),
            colour.edge+(fur.edge-colour.edge)*amount};
}

void dogEar(P head,float side,const trailfit::BreedForm& f,const trailfit::DogCoat& coat,
            double roll,int lod){
    using namespace trailfit;
    const float w=f.head,l=f.ear;
    const bool perk=f.ears==SemiPrick||f.ears==Upright;
    const bool drop=f.ears==Drop||f.ears==BroadDrop||f.ears==Feathered;
    const P root=head+P{side*w*(drop?.654f:.554f),-w*.309f,w*(drop?.469f:.525f)};
    const float flick=.054f*float(sin(roll+side*.83));
    P shoulder,bend,tip;
    float wide,thick;
    switch(f.ears){
        case Upright:
            shoulder={side*l*.203f,-l*.011f,l*.329f};
            bend={side*l*.365f,l*.013f,l*.602f};
            tip={side*l*.413f,l*.084f,l*.814f};
            wide=l*.368f;thick=l*.099f;break;
        case SemiPrick:
            shoulder={side*l*.169f,-l*.04f,l*.326f};
            bend={side*l*.321f,l*.01f,l*.54f};
            tip={side*l*(.497f+flick),l*.37f,l*(.352f+flick)};
            wide=l*.314f;thick=l*.098f;break;
        case Folded:
            shoulder={side*l*.24f,-.001f,l*.215f};
            bend={side*l*.53f,l*.18f,l*.226f};
            tip={side*l*.54f,l*.49f,-l*.22f};
            wide=l*.38f;thick=l*.09f;break;
        case Rose:
            shoulder={side*l*.215f,-l*.16f,l*.22f};
            bend={side*l*.54f,-l*.30f,l*.32f};
            tip={side*l*.64f,-l*.64f,-l*.115f};
            wide=l*.323f;thick=l*.093f;break;
        default:{
            const bool feather=f.ears==Feathered,broad=f.ears==BroadDrop;
            shoulder={side*l*(.249f+flick),-l*.019f,-l*.128f};
            bend={side*l*(.236f+flick),-l*.037f,-l*.506f};
            tip={side*l*(.241f+flick),l*(feather?-.02f:.19f),-l*(feather?.946f:.792f)};
            wide=l*(feather?.262f:broad?.308f:.309f);thick=l*(feather?.124f:.084f);
            break;
        }
    }
    const DogJoint leaf[]={
        {root,wide*.64f,thick*.83f},
        {root+shoulder,wide,thick},
        {root+bend,wide*(perk?.694f:.972f),thick*(perk?.873f:.942f)},
        {root+bend+(tip-bend)*.72f,wide*(perk?.397f:.708f),thick*.514f},
        {root+tip,wide*.032f,thick*.112f},
    };
    dogSkin(leaf,perk?P{.92f,-side*.34f,0}:P{0,1,0},lod,[&](double a,double u,P){
        const double warm=(perk?.41:f.ears==Rose?.39:.23)*std::pow(std::max(0.,
            sin(a)*(perk?1.:-side)),1.88)*sin(airside::pi*std::pow(u,.63));
        const auto pigment=mix(coat.ears,{.429f,.300f,.244f},warm)*
            float(.97+.067*cos(a*2.+u*5.)+(f.ears==Feathered?.025*sin(a*9.+u*4.):0.));
        return DogFur{pigment,pigment,-1.f};
    },lod>1?7:4);
}

void dogTail(const trailfit::BreedForm& f,const trailfit::DogCoat& coat,trailfit::Breed kind,
             P start,double phase,double seconds,double alert,uint32_t seed,int lod){
    using namespace trailfit;
    const double motion=3.71*seconds+uniform(seed+741u)*7.;
    const float length=f.tail*((kind==Corgi&&uniform(seed+1127u)<.29)?.54f:1.f);
    const bool plumage=f.brush>.019f;
    auto ring=[&](float u){
        const float wag=float(sin(motion-2.36*u)),
            swing=(.046f+.038f*float(alert))*u*u*wag*(length/.404f),
            turn=float(sin(seconds*1.63+phase*tau-2.1*u));
        const bool curled=kind==Collie||kind==Whippet;
        const bool high=kind==Terrier||kind==Beagle;
        const float rise=curled?f.tailCarriage*u*(2.202f-.751f*u)-u*(1.f-u)*f.tail*.259f+
                std::pow(u,5.f)*f.tail*.122f+length*.075f*u*turn:
            f.tailCarriage*u*(high?1.27f:1.074f)+u*(1.f-u)*f.tail*(high?.39f:-.16f)+
                .028f*u*turn;
        const float taper=f.tailRoot*(.699f-.593f*u);
        const float plume=f.brush*float(sin(airside::pi*std::pow(u,1.16f)))*.744f;
        const P point=start+P{swing,.021f*(1.f-u)-length*u*(high?.737f:curled?.81f:1.f)+
            (high?length*.393f:0.f)*u*u,rise-plume*.36f};
        return DogJoint{point,taper+plume*.53f,taper+plume};
    };
    DogJoint flag[]={ring(0.f),ring(.175f),ring(.374f),ring(.560f),ring(.74f),ring(.901f),ring(1.f)};
    const auto base=kind==Beagle?coat.points:coat.base;
    dogSkin(flag,{1,0,0},lod,[&](double a,double u,P){
        const float ripple=plumage?float(.035*sin(a*5.+u*11.)):.012f;
        const float edge=(kind==Collie||kind==Beagle||kind==Terrier)?
            float(u-(kind==Beagle?.713:.786)-.047*sin(a+u*8.)-.021*sin(a*4.0)):-1.f;
        return DogFur{base*(.958f+ripple),coat.pale*.970f,edge};
    },lod>1?7:4);
}

void dogFace(P head,const trailfit::BreedForm& f,const trailfit::DogCoat& coat,
             trailfit::Breed breed,const trailfit::DogStride& stride,double phase,double seconds,int lod){
    using namespace trailfit;
    const float w=f.head,length=f.muzzle;
    const bool whip=breed==Whippet;
    const bool slim=breed==Dachshund||whip;
    const bool broad=breed==Labrador||breed==Springer||breed==Beagle;
    const float endZ=-w*(whip?.427f:.356f);
    const float jaw=w*(breed==Labrador?.571f:whip?.356f:broad?.515f:breed==Corgi?.42f:.431f);
    const float stem=w*(whip?1.36f:1.11f);
    const DogRing skull[]={
        {-stem*.87f,-w*.076f,w*.151f,w*.249f},
        {-stem*.67f,-w*.039f,w*.664f,w*.667f},
        {-stem*.33f,.001f,w*.924f,w*.869f},
        {stem*.109f,.003f,w,w*(whip?.793f:.859f)},
        {stem*.464f,-w*.027f,w*(whip?.819f:.898f),w*(whip?.656f:.752f)},
        {stem*.643f,-w*(slim?.134f:.226f),w*(whip?.649f:.744f),w*(slim?.532f:.56f)},
        {length*.593f,-w*(slim?.235f:.297f),jaw*1.167f,w*(slim?.429f:.465f)},
        {length*.747f,endZ+w*.07f,jaw*1.071f,w*(whip?.320f:.426f)},
        {length*.966f,endZ,jaw*.799f,w*(whip?.266f:.347f)},
        {length*1.037f,endZ+w*.051f,jaw*.482f,w*.203f},
    };
    const bool white=breed==Collie||breed==Springer||breed==Terrier||breed==Beagle||breed==Corgi;
    const auto base=breed==Beagle||breed==Corgi?mix(coat.base,coat.points,.77):coat.base;
    dogSurface(head,skull,lod,[&](double a,double u,P local){
        const double side=sin(a),x=local.x/w;
        const double top=side>.0?1.:0.;
        const double blaze=(.29+.13*((coat.mark>>5u)&1u))-std::abs(x+.082*sin(u*17.))+
            .055*sin(11.*a+u*19.);
        double edge=-1.;
        if(white){
            const double face=breed==Springer?.749:breed==Collie?.764:breed==Corgi?.771:.731;
            edge=std::max(u-face+.068*sin(a*2.+1.13)+.068*cos(a+u*8.),
                std::min(blaze,.30*top-.10+(u-.36)*.37));
            if(breed==Corgi)edge=std::max(edge,-side-.55+u*.42);
            if(breed==Terrier)edge=std::max(edge,u*.51-.306-side*.439);
        }
        const double lips=std::max(0.,1.-7.4*std::abs(side+.435))*std::clamp((u-.63)*4.,0.,1.);
        const double tint=(1.-.30*lips)*(.955+.069*side+.027*sin(19.*u+5.*a));
        const double mask=breed==Dachshund?std::clamp((u-.60)*2.14,0.,.95):0.;
        return DogFur{mix(base,coat.points,mask)*float(tint),coat.pale*float(tint),float(edge)};
    });
    const P nose=head+P{0,length*1.022f,endZ+w*.093f};
    oval(nose,{jaw*.786f,w*.204f,w*(whip?.181f:.209f)},coat.nose,lod>1?8:5);
    for(float side:{-1.f,1.f}){
        dogEar(head,side,f,coat,seconds*3.+phase*tau,lod);
        const P eye=head+P{side*w*(whip?.731f:.773f),stem*.532f,w*(whip?.179f:.172f)};
        if(lod==1){rod(eye-P{side*.007f,.001f,0},eye+P{side*.005f,.001f,0},.008f,.006f,coat.nose,4);continue;}
        const float r=.0047f+w*.066f;
        const P trim=mix(base,coat.nose,.70);
        const P brown=mix(coat.nose,{.208f,.114f,.069f},.36);
        oval(eye-P{side*.0031f,0,.0005f},{r*.716f,r*1.265f,r*.877f},trim,6);
        oval(eye+P{side*r*.221f,r*.091f,0},{r*.54f,r*.954f,r*.691f},brown,7);
        oval(eye+P{side*r*.664f,r*.41f,r*.27f},{r*.145f,r*.173f,r*.166f},coat.pale*.855f,4);
        if(breed==Dachshund||breed==Beagle){
            auto arch=eye+P{-.009f*side,-.004f,r*1.65f};
            oval(arch-P{side*r*.421f,0,.001f},{r*.752f,r*1.191f,.005f},mix(coat.points,base,.316),6);
        }
        P lip=head+P{side*jaw*.811f,length*.966f,endZ-w*.158f};
        P cheek=head+P{side*jaw*1.06f,length*.676f,endZ-w*.122f};
        rod(lip,cheek,w*.032f,w*.018f,coat.nose,4);
        rod(lip,nose+P{side*jaw*.461f,w*.046f,-w*.223f},w*.029f,w*.028f,coat.nose,4);
        const P pore=nose+P{side*jaw*.355f,w*.174f,w*.019f};
        rod(pore,pore+P{side*.001f,w*.017f,.0f},w*.066f,w*.041f,coat.nose*.466f,4);
    }
}

void dogLeg(const pathmotion::Paw& leg,const trailfit::BreedForm& f,const trailfit::DogCoat& coat,
            trailfit::Breed breed,P torso,bool fore,float side,int lod,const DogRing (&barrel)[10],uint32_t seed){
    using namespace trailfit;
    const P pad=airside::point(leg.pad),ankle=airside::point(leg.ankle),
        joint=airside::point(leg.joint),root=airside::point(leg.root);
    const float w=f.width*f.legs;
    const float toe=f.paw,heel=f.paw*(fore?.756f:.716f);
    const float height=std::min(f.withers*.053f,toe*.739f);
    const P sole=pad-P{0,0,.0239f*f.withers/.433f};
    // Scapula and thigh lie against the ribs instead of hanging from a
    // round joint outside them. Retain the wrist above the front paw
    // and the longer metatarsus behind each back paw.
    const bool shortLeg=breed==Dachshund||breed==Corgi;
    const float bone=shortLeg?.861f:1.f;
    const float shoulder=fore?std::min(root.y-f.back*.061f,torso.y+f.back*.101f):root.y+f.back*.028f;
    const P start{root.x*.703f,shoulder,torso.z-f.brisket*.289f};
    const P muscle=start+(joint-start)*.403f+P{side*w*.077f,fore?.091f*w:-.091f*w,0};
    const P upperLeg=start+(joint-start)*.776f+P{side*w*.039f,0,0};
    const P calf=joint+(ankle-joint)*.341f;
    const P tendon=joint+(ankle-joint)*.775f;
    const float plume=(breed==Collie||breed==Springer)?1.175f:1.f;
    const float lean=(breed==Whippet?.923f:1.f)*bone;
    const float rib=std::min(w,f.withers*.301f);
    const DogJoint legSkin[]={
        {start,rib*(fore?.219f:.233f),rib*(fore?.317f:.316f)},
        {muscle,rib*(fore?.376f:.431f),rib*(fore?.505f:.659f)},
        {upperLeg,rib*(fore?.346f:.386f),rib*(fore?.459f:.584f)*plume},
        {joint,rib*(fore?.284f:.319f),rib*(fore?.358f:.398f)},
        {calf,rib*(fore?.207f:.254f)*lean,rib*(fore?.253f:.347f)*plume*lean},
        {tendon,heel*.699f,heel*(fore?.837f:.979f)},
        {ankle,heel*.791f,heel*(fore?.86f:.918f)},
        {sole+(ankle-sole)*.51f+P{0,-toe*.134f,0},heel*.646f,heel*.809f},
        {sole+P{0,-toe*.212f,height*.94f},heel*.846f,heel*.796f},
    };
    const bool socks=breed==Collie||breed==Springer||breed==Beagle||breed==Corgi||
        breed==Terrier||(breed==Whippet&&(coat.mark&3u)==1u);
    const auto upper=breed==Beagle?coat.points:breed==Terrier?mix(coat.base,coat.pale,.89):coat.base;
    const auto lower=breed==Dachshund?coat.points:socks?coat.pale:mix(coat.base,coat.pale,.06);
    const double cuff=breed==Springer?.34:breed==Corgi?.55:breed==Terrier?.46:breed==Dachshund?.55:.68;
    dogSkin(legSkin,{1,0,0},lod,[&](double a,double u,P position,P& normal){
        const double dip=.073*sin(a*1.14+side+.97*int(fore))+.048*cos(a*3.17+position.y*37.);
        const double edge=socks||breed==Dachshund?u-cuff+dip:-1.;
        return dogJoin(barrel,position,normal,{upper*float(.937+.058*cos(a+u*2.)),lower*float(.951+.041*cos(a)),
            float(edge)},float(std::min(1.,(fore?.587:.521)*3.15-u*3.15)),coat,breed,seed);
    },lod>1?7:4);
    const auto fur=lower*.954f;
    const float pitch=float(sin(leg.tip));
    const P wrist=sole+P{0,-toe*.692f,height*.631f};
    const P toeRise{0,toe*.75f,-pitch*toe*.509f};
    // A shallow arch to the pads, broader at the base of the toes.
    // Close views carry a line of dark claws and two furrow shadows.
    if(lod==1){
        rod(wrist,sole+P{0,toe*.876f,height*.605f}+toeRise*.196f,
            height*.698f,height*.603f,fur,4);
        return;
    }
    const DogJoint pod[]={
        {wrist,heel*.63f,height*.541f},
        {sole+P{0,-toe*.331f,height*.773f},toe*.767f,height*.76f},
        {sole+P{0,toe*.226f,height*.642f}+toeRise*.246f,toe*.838f,height*.631f},
        {sole+P{0,toe*.458f,height*.492f}+toeRise*.654f,toe*.743f,height*.473f},
        {sole+P{0,toe*.551f,height*.383f}+toeRise*.77f,toe*.478f,height*.348f},
        {sole+P{0,toe*.613f,height*.335f}+toeRise*.82f,toe*.097f,height*.111f},
    };
    dogSkin(pod,{1,0,0},lod,[&](double a,double u,P position){
        const double spread=position.x-pad.x;
        const double furrow=std::pow(std::max(0.,cos(spread/toe*15.71)),3.);
        const auto tone=fur*float(.964-.386*furrow*std::max(0.,u-.31)*std::max(0.,sin(a)));
        return DogFur{tone,tone,-1.f};
    },7);
    if(pitch<.234f)for(float x:{-.362f,.0f,.362f}){
        P claw=sole+P{toe*x,toe*(x?.99f:1.113f),height*.222f}+P{0,0,toeRise.z*.671f};
        rod(claw,claw+P{0,toe*.159f,-.001f},toe*.08f,toe*.027f,coat.nose,3);
    }
}

// The whole dog can occupy fewer than ten pixels. Keep the gait, ears,
// drop of the muzzle and carriage of the tail. All use the close pose.
void dogOutline(const trailfit::DogStride& motion,const trailfit::BreedForm& f,
                const trailfit::DogCoat& k,trailfit::Breed breed,double phase,double time,uint32_t seed){
    using namespace trailfit;
    const auto& pose=motion.joints;
    const P hip=airside::point(pose.hip),neck=airside::point(pose.withers);
    const P head=airside::point(pose.head);
    const float z=f.brisket,w=f.width,r=f.head;
    const bool hound=breed==Whippet;
    const bool white=breed==Collie||breed==Springer||breed==Terrier||breed==Beagle||breed==Corgi;
    auto coat=breed==Springer||breed==Terrier?k.pale:k.base;
    const auto fore=neck-up*(z*.713f);
    const auto hind=hip-up*(z*.554f);
    const auto mid=(fore+hind)*.5f+up*(z*(hound?.273f:.055f));
    trailLimb({{hind-P{0,f.back*.259f,0},f.hip*.59f,z*.418f,coat},
               {hind,f.hip,z*.618f,coat},{mid,f.waist,z*(hound?.456f:.639f),coat},
               {fore,w,z*.757f,coat},{fore+P{0,f.back*.222f,0},w*.612f,z*.547f,white?k.pale:coat}},5);
    const auto throat=head-P{0,r*.36f,r*.231f};
    rod(fore+up*(z*.187f),throat,w*.809f,r*.79f,white?mix(k.base,k.pale,.612):coat,5);
    const auto nose=head+P{float(motion.left*.49),f.muzzle,-r*.328f-float(motion.sniff)*.491f};
    const auto brow=breed==Beagle?k.points:k.base;
    rod(throat-P{0,r*.202f,0},head+P{0,r*.559f,0},r*.834f,r*.91f,brow,6);
    rod(head+P{0,r*.282f,0},nose,r*.778f,r*.327f,white?k.pale:brow,5);
    for(float side:{-1.f,1.f}){
        const bool perk=f.ears==SemiPrick||f.ears==Upright;
        auto root=head+P{r*.69f*side,-r*.18f,r*.448f};
        auto tip=root+P{.029f*side,-.017f,f.ear*(perk?.739f:f.ears==Rose?-.035f:-.779f)};
        rod(root,tip,f.ear*.281f,f.ear*(perk?.014f:.136f),k.ears,3);
    }
    const auto tail=airside::point(motion.tailRoot);
    const bool upright=breed==Terrier||breed==Beagle;
    const float len=f.tail*(breed==Corgi&&uniform(seed+1127u)<.29?.54f:1.f);
    const auto tip=tail+P{float(std::sin(time*3.71+uniform(seed+741u)*7.-2.36))*len*.151f,
                          -len*(upright?.332f:.855f),1.31f*f.tailCarriage};
    auto h=tail+(tip-tail)*.534f+P{0,-.017f,-.052f};
    float feather=f.tailRoot*.388f+f.brush*.539f;
    rod(tail,h,f.tailRoot*.857f,feather,k.base,4);
    rod(h,tip,feather,.006f,breed==Beagle?k.pale:k.base,4);
    for(auto& pair:pose.leg)for(auto& foot:pair){
        const P a=airside::point(foot.root),b=airside::point(foot.joint),c=airside::point(foot.ankle);
        const P d=airside::point(foot.pad)-up*(.0239f*f.withers/.433f);
        const P sock=white?k.pale:breed==Dachshund?k.points:k.base;
        const auto p=a+(b-a)*.322f;
        const auto q=d+up*(f.paw*.441f);
        rod(p,b,w*.384f,w*.282f,coat,3);
        rod(b,c,w*.244f,f.paw*.688f,sock,3);
        rod(c,q,f.paw*.701f,f.paw*.535f,sock,3);
        rod(q-P{0,f.paw*.551f,0},q+P{0,f.paw*1.07f,0},f.paw*.491f,f.paw*.404f,sock,3);
    }
}

void pathDog(double phase,double seconds,trailfit::Breed breed,uint32_t seed,int lod){
    using namespace trailfit;
    const auto& f=breeds[breed];
    const auto coat=dogCoat(breed,seed);
    const auto movement=caninePose(breed,seed,phase,seconds);
    const auto& p=movement.joints;
    if(support){
        for(const auto& pair:p.leg)for(const auto& paw:pair){
            double clearance=std::max(0.,paw.pad.z-.024*f.withers/.433);
            support->add(paw.pad.x,paw.pad.y,f.paw*1.61,f.paw*2.11,.485*std::exp(-clearance*68.),top.z);
        }
        support->add(0.,-.016,f.width*1.67,f.back*.901,.162,top.z);
    }
    if(!lod){dogOutline(movement,f,coat,breed,phase,seconds,seed);return;}
    const P hip=airside::point(p.hip),chest=airside::point(p.withers),head=airside::point(p.head);
    const float x=f.width,z=f.brisket,y=f.back;
    const bool low=breed==Dachshund||breed==Corgi;
    const bool hound=breed==Whippet;
    const DogRing barrel[]={
        {hip.y-y*.278f,hip.z-z*.49f,f.hip*.164f,z*.136f},
        {hip.y-y*.214f,hip.z-z*.514f,f.hip*.674f,z*.440f},
        {hip.y-y*.065f,hip.z-z*.547f,f.hip*.961f,z*.590f},
        {hip.y+y*.120f,hip.z-z*(hound?.371f:.541f),f.hip*(hound?.879f:.923f),z*(hound?.476f:.586f)},
        {hip.y+y*.338f,hip.z*.68f+chest.z*.32f-z*(hound?.256f:low?.582f:.595f),f.waist*.937f,z*(hound?.406f:.541f)},
        {hip.y+y*.526f,hip.z*.46f+chest.z*.54f-z*(hound?.527f:low?.642f:.729f),x*(hound?.801f:.922f),z*(hound?.577f:low?.572f:.662f)},
        {hip.y+y*.735f,chest.z-z*(hound?.804f:low?.71f:.794f),x*.959f,z*(hound?.812f:low?.626f:.758f)},
        {chest.y-y*.023f,chest.z-z*(hound?.732f:low?.616f:.744f),x*.948f,z*(hound?.771f:low?.611f:.749f)},
        {chest.y+y*.183f,chest.z-z*.631f,x*.772f,z*(low?.542f:.664f)},
        {chest.y+y*.303f,chest.z-z*.619f,x*.237f,z*.257f},
    };
    dogSurface({},barrel,lod,[&](double a,double u,P at){return dogTrunkFur(coat,breed,a,u,at,seed);});
    const auto neckPose=dogNeck(breed,movement);
    const P brisket=chest+P{0,-y*.094f,-z*.574f},
        nape=airside::point(neckPose.nape),collar=airside::point(neckPose.collar),throat=airside::point(neckPose.throat);
    const DogJoint neck[]={
        {brisket,x*.746f,z*.437f},
        {nape,x*(hound?.686f:.838f),f.head*(hound?1.078f:1.122f)},
        {collar,f.head*.760f,f.head*.799f},
        {throat,f.head*.726f,f.head*.801f},
        {head+P{0,-f.head*.23f,f.head*.062f},f.head*.529f,f.head*.459f},
    };
    const bool bib=breed==Collie||breed==Corgi||breed==Springer||breed==Terrier||breed==Beagle;
    dogSkin(neck,{1,0,0},lod,[&](double a,double u,P p,P& n){
        const double edge=bib?-sin(a)+(breed==Collie?.37:.09)-.82*u*u+.074*sin(4.*a+u*9.):-1.;
        const auto base=breed==Beagle?coat.points:coat.base;
        const float tint=float(.963+.055*cos(a+u*4.5));
        return dogJoin(barrel,p,n,{base*tint,coat.pale*tint,float(edge)},float(std::min(1.,1.72-3.34*u)),coat,breed,seed);
    });
    if(lod){
        const float w=f.head;
        const P axis=norm(throat-nape);
        const float r=w*.818f,d=w*.874f;
        const float width=(coat.harness?.191f:breed==Whippet?.147f:.104f)*w;
        const DogJoint collarBand[]={
            {collar-axis*width,r*1.017f,d*1.017f},
            {collar,r*1.005f,d*1.005f},
            {collar+axis*width,r*.989f,d*.989f},
        };
        dogSkin(collarBand,{1,0,0},lod,[&](double a,double u,P){
            const auto colour=coat.collar*float(.91+.087*sin(a)+.035*cos(u*tau));
            return DogFur{colour,colour,-1.f};
        },lod>1?11:6);
        if(lod>1){
            const P ring=airside::point(neckPose.lead);
            const P metal{.443f,.423f,.388f};
            oval(ring-axis*.0018f,{.009f,f.head*.061f,.004f},metal,7);
        }
    }
    // Rotate muzzle, cheek, ears and eyes together around the skull.
    // A dog sniffing the verge looks down, and then looks up as a unit.
    auto face=*this;
    face.origin=origin+rotate(head);
    const float yaw=float(movement.left/f.neck*.639);
    const float pitch=float(-movement.sniff*3.18+.028*std::sin(phase*tau));
    const P forward=fore*std::cos(yaw)+right*std::sin(yaw);
    face.fore=forward*std::cos(pitch)+top*std::sin(pitch);
    face.top=top*std::cos(pitch)-forward*std::sin(pitch);
    face.right=right*std::cos(yaw)-fore*std::sin(yaw);
    face.dogFace({},f,coat,breed,movement,phase,seconds,lod);
    for(int i=0;i<2;++i)for(int j=0;j<2;++j)
        dogLeg(p.leg[i][j],f,coat,breed,j?chest:hip,j==1,i?1.f:-1.f,lod,barrel,seed);
    dogTail(f,coat,breed,airside::point(movement.tailRoot),phase,seconds,movement.alert,seed,lod);
}
