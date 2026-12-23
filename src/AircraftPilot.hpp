#pragma once
// Included in the local construction namespace in Aircraft.cpp. These upper
// body moulds meet the cockpit rig's seated legs and use the same controls.
namespace crew18 {
constexpr A skin{.733,.506,.418}, cloth{.318,.427,.479}, visor{.033,.061,.073};
constexpr A sunHat{.864,.84,.758}, harness{.067,.085,.099};

struct BodySection {
    double z,front,back,width,shade;
    A point(double t) const {
        return {ship::mix(back,front,.5+.5*cos(t)),width*sin(t),z};
    }
};
enum class Form {Plain,Face,Shirt};
inline double soft(double x){return exp(-x*x);}
template<size_t rows>
void contour(Builder& b,const BodySection (&shape)[rows],A paint,int count,Form form=Form::Plain){
    Vertex last[49]{};
    // Shape, normals, small relief and skin tone all use the same surface.
    // Body geometry is baked once in FixedParts, independent of the camera.
    auto at=[&](size_t index,double t,A* colour=nullptr){
        auto sec=shape[index];
        auto p=sec.point(t);
        double z=p.z,y=std::abs(p.y),c=cos(t),s=sin(t);
        double front=std::clamp(2.4*c,0.,1.);
        A albedo=paint*sec.shade;
        if(form==Form::Face){
            double hollow=soft((z-.382)/.017)*soft((y-.050)/.021);
            double cheek=soft((z-.409)/.015)*soft((y-.041)/.020);
            double socket=soft((z-.436)/.012)*soft((y-.031)/.019);
            double bag=soft((z-.419)/.006)*soft((y-.033)/.022);
            double chin=soft((z-.35)/.011)*soft(y/.020);
            double smile=soft((y-.018-(.395-z)*.41)/.004)*soft((z-.383)/.015);
            double stubble=1./(1.+exp((z-.375-.027*soft((y-.051)/.021))/.005));
            p.x+=front*(.0056*cheek-.004*socket-.0031*hollow+.0027*chin-.0019*smile);
            p.y+=front*s*(.003*cheek-.003*hollow-.003*stubble);
            albedo=albedo*(1.-.14*stubble-.12*bag-.10*hollow-.13*smile-.18*socket);
            albedo=albedo+A{.073,.012,-.002}*(cheek*front)+A{-.015,.011,.017}*stubble;
            // Soft visor shadow over the brow, and some warmth in the ear.
            albedo=albedo*(1.-.24*soft((z-.45)/.027)*front);
        }
        if(form==Form::Shirt){
            double fold=sin(7*t+z*33)+.6*cos(14*t-z*66)+.22*sin(29*t+z*97);
            double strap=soft((y-(.031+.30*z))/.032);
            p.x+=.002*fold*front;
            albedo=albedo*(.97+.061*fold-.23*strap*front-.1*soft((z-.265)/.033));
        }
        if(colour)*colour=albedo;
        return p;
    };
    for(size_t j=0;j<rows;++j){
        Vertex before{},old{};
        for(int i=0;i<=count;++i){
            double t=2*pi*i/count;
            A tangent=at(j,t+.048)-at(j,t-.048);
            A along=at(std::min(rows-1,j+1),t)-at(j?j-1:0,t);
            auto n=tangent.cross(along).unit();
            A colour;
            auto p=at(j,t,&colour);
            auto v=b.point(p,n,colour);
            if(i&&j)b.quad(old,last[i],v,before);
            old=last[i];before=v;last[i]=v;
        }
    }
}

void hat(Builder& b){
    // Soft cotton bucket hat. A slight forward tilt, stitched brim and
    // irregular folds keep its silhouette off the shiny acrylic.
    struct Band {double radius,height,light;};
    constexpr Band hat[]={{.132,-.020,.69},{.134,-.017,.87},{.131,-.013,.97},
        {.123,-.010,.91},{.121,-.009,.74},{.119,-.008,1},
        {.108,-.002,1.},{.098,.002,.84},{.099,.008,.70},{.100,.012,.84},
        {.095,.017,.94},{.096,.025,.89},{.091,.039,.98},{.089,.046,.90},
        {.086,.051,.83},{.085,.055,.96},{.076,.063,.98},{.054,.068,1.},
        {.028,.071,.97},{.001,.072,.91}};
    constexpr int n=40,levels=sizeof(hat)/sizeof(*hat);
    Vertex last[n+1]{};
    for(int j=0;j<levels;++j){
        auto a=hat[j],prev=hat[j?j-1:0],next=hat[std::min(levels-1,j+1)];
        Vertex before{},old{};
        for(int i=0;i<=n;++i){
            double t=2*pi*i/n,s=sin(t),c=cos(t);
            double fold=(sin(4*t+.9)+.48*cos(7*t))*a.radius;
            double r=a.radius+.013*fold;
            double z=.470+.84*a.height+.117*c*r+.040*fold+.0022*sin(2*t-.7)*std::max(.0,r-.095)/.035;
            A p{.567+r*c,.91*r*s,z};
            A normal=A{c*(next.height-prev.height),s*(next.height-prev.height),
                       prev.radius-next.radius}.unit();
            double shade=a.light+.036*cos(6*t)+.020*sin(9*t)+.012*sin(t*13.-.44*j);
            A textile=(j>=8&&j<=11)?A{.225,.277,.298}:sunHat;
            if(j==7||j==12)textile=textile*.78;
            auto v=b.point(p,normal,textile*shade);
            if(j&&i)b.quad(old,last[i],v,before);
            old=last[i];before=v;last[i]=v;
        }
    }
    for(int s:{-1,1}){
        for(double x:{.541,.588}){
            b.oval({x,s*.083,.503},{.0034,.0032,.0034},steel,9,4);
            b.oval({x,s*.0859,.503},{.002,.001,.002},soot,8,4);
        }
    }
}
void head(Builder& b) {
    constexpr BodySection face[]={
        {.328,.619,.564,.019,.58},{.335,.641,.550,.033,.66},
        {.342,.651,.539,.044,.74},{.351,.654,.528,.051,.82},
        {.361,.652,.519,.057,.77},{.371,.652,.511,.061,.84},
        {.383,.656,.501,.067,.95},{.395,.653,.489,.072,.93},
        {.411,.655,.477,.077,.96},{.422,.657,.474,.078,.92},
        {.434,.649,.474,.078,.84},{.446,.651,.477,.078,.82},
        {.455,.659,.482,.078,.78},{.466,.656,.488,.074,.76},
        {.496,.644,.497,.072,.69},{.509,.597,.527,.041,.63}
    };
    contour(b,face,skin,44,Form::Face);
    constexpr BodySection nose[]={{.395,.652,.640,.011,.72},{.400,.664,.642,.014,.76},
        {.405,.674,.644,.013,.88},{.409,.678,.643,.010,.96},
        {.416,.675,.641,.010,.91},{.432,.662,.641,.009,.92},
        {.450,.656,.640,.011,.79}};
    contour(b,nose,skin,16);
    // Curved vermilion borders with a faint central cleft.
    auto lip=[](double t,double height){
        double z=.375+.0016*t*t+.00065*cos(2*pi*t);
        return A{.658-.0063*t*t,.020*t,z+height*(1.-.92*t*t)};
    };
    for(int i=0;i<20;i++){
        double u=(i-10)/10.,v=(i-9)/10.;
        auto segment=[&](double a,double h,A colour){
            b.panel(lip(u,a),lip(v,a),lip(v,h),lip(u,h),A{1,0,.15}.unit(),colour);
        };
        segment(-.0038,-.0007,{.62,.327,.262});
        segment(-.0007,.0008,{.24,.114,.089});
        segment(.0008,.0029,{.49,.249,.205});
    }
    b.oval({.549,0,.437},{.077,.080,.063},{.184,.157,.132},16,8,.32);
    for(int s:{-1,1}){
        b.oval({.659,.009*s,.403},{.009,.006,.005},skin*.89,10,5);
        b.oval({.664,.008*s,.400},{.0041,.003,.0018},{.247,.119,.092},8,4);
        b.oval({.563,.077*s,.416},{.014,.008,.026},skin*.85,13,7,.19);
        b.oval({.562,.081*s,.397},{.006,.005,.009},skin*.95,9,5,.13);
        b.oval({.573,.082*s,.416},{.0065,.0039,.007},skin*.93,8,4);
        b.oval({.565,.083*s,.417},{.008,.0028,.017},skin*.60,8,5,.20);
        b.oval({.561,.084*s,.410},{.004,.002,.009},skin*.87,6,4,.40);
        // Thin curved wraparound lenses and temples, following the cheek.
        auto eye=[&](double t,double scale){
            double w=.0395+.032*scale*cos(t);
            return A{.672-.035*sq(w/.072),s*w,.438+scale*(.017*sin(t)+.002*cos(t))};
        };
        A c=eye(0,0);
        auto lens=[&](A p){
            A n=A{1.,14*p.y,11*(p.z-.438)}.unit();
            double e=(p.z-.438)/.017;
            double reflection=.5+.5*std::tanh((e-.17)*6.);
            A coat=visor+A{.103,.177,.201}*reflection+A{.076,.067,.018}*(1.-reflection);
            coat=coat+A{.223,.205,.161}*(soft((e-.26)/.18)*soft((std::abs(p.y)-.023)/.009));
            return b.point(p,n,coat);
        };
        for(int i=0;i<24;++i){
            double t=2*pi*i/24,v=2*pi*(i+1)/24;
            b.tri(lens(c),lens(eye(t,.25)),lens(eye(v,.25)));
            for(int k=1;k<4;k++){
                double l=.25*k,r=l+.25;
                b.quad(lens(eye(t,l)),lens(eye(t,r)),lens(eye(v,r)),lens(eye(v,l)));
            }
            b.tube(eye(t,1),eye(v,1),.0018,soot,5);
        }
        b.tube({.636,.071*s,.443},{.558,.081*s,.440},.0026,soot,5);
        b.tube({.635,.073*s,.444},{.614,.077*s,.443},.001,steel,5);
    }
    b.tube({.672,-.012,.443},{.672,.012,.443},.0021,soot,5);
    hat(b);
}

// Model each arm as tapered sections aligned with the corresponding limb.
void belt(Builder& b,int s){
    constexpr A route[]={{.37,.109,.285},{.497,.115,.309},{.576,.116,.318},
        {.611,.114,.315},{.649,.111,.298},{.679,.107,.273},
        {.705,.099,.228},{.736,.087,.181},{.774,.075,.115},
        {.809,.062,.068},{.837,.037,.010},{.852,.015,-.039}};
    auto reflect=[&](A p){
        p.y*=s;p.x+=.225*(.19-p.z);p.z-=.009;
        return p;
    };
    A span{0,.024*s,0};
    for(size_t i=1;i<sizeof(route)/sizeof(*route);++i){
        A a=reflect(route[i-1]),c=reflect(route[i]);
        A n=(c-a).cross({0,1,0}).unit();
        b.panel(a-span,c-span,c+span,a+span,n,harness);
        for(int k:{-1,1}){
            A edge=span*k;
            b.panel(a+edge,c+edge,c+edge*.90,a+edge*.90,n,harness*1.7);
            b.tube(a+edge,c+edge,.0015,harness*.84,4);
        }
        if(i==7||i==8){
            A along=(c-a).unit()*.004;
            A u=a+n*.0015;
            b.panel(u-span,u+span,u+span+along,u-span+along,n,steel);
            if(i==7) {
                for(int k:{-1,1})b.tube(a+span*k,c+span*k,.002,steel,5);
                b.tube((a+c)*.5-span,(a+c)*.5+span,.003,seam,6);
                A tag=u+along*2+n*.002;
                b.panel(tag,tag+span*.70,tag+span*.70+along*2,tag+along*2,n,gold);
            }
        }
    }
}
void seated(Builder& b,size_t& neckStart,size_t& neckEnd){
    constexpr BodySection shirt[]={
        {-.110,.839,.511,.132,.57},{-.055,.844,.487,.147,.72},
        {-.008,.827,.472,.157,.75},{.028,.805,.465,.164,.84},
        {.053,.794,.463,.168,.79},{.062,.799,.462,.168,.92},
        {.079,.786,.461,.171,.86},{.135,.749,.463,.177,.92},
        {.192,.711,.468,.186,.97},{.238,.681,.471,.191,1.},
        {.263,.659,.486,.174,.92},{.281,.640,.498,.139,.98},
        {.298,.612,.524,.093,.94},{.301,.603,.530,.064,.88}};
    // Recline the torso into the cushion while preserving eye position.
    BodySection seated[sizeof(shirt)/sizeof(*shirt)]{};
    for(size_t i=0;i<sizeof(shirt)/sizeof(*shirt);++i){
        auto v=shirt[i];
        double offset=.225*(.19-v.z);
        v.front+=offset;v.back+=offset;v.z-=.009;
        seated[i]=v;
    }
    contour(b,seated,cloth,36,Form::Shirt);
    b.oval({.536,0,.126},{.102,.198,.204},harness,14,7,-.46);
    constexpr BodySection neck[]={
        {.261,.619,.465,.085,.62},{.292,.612,.480,.069,.71},
        {.324,.603,.492,.057,.70},{.347,.610,.490,.055,.59},
        {.367,.621,.498,.056,.49},{.383,.615,.503,.056,.53}};
    neckStart=b.m.size();
    contour(b,neck,skin,16);
    neckEnd=b.m.size();
    b.oval({.547,0,.285},{.089,.100,.030},cloth*.69,16,5,-.58);
    b.oval({.546,0,.300},{.080,.083,.020},cloth*.82,22,7,-.61);
    // Folded polo collar, dark inset and a short button placket.
    constexpr A collar{.243,.335,.375};
    A throat{.640,0,.280},breast{.738,0,.177};
    A across{0,.013,0},front=A{1.,0,1.}.unit();
    b.panel(throat-across,throat+across,breast+across,breast-across,front,collar);
    for(int s:{-1,1}){
        A a{.550,.078*s,.293},c{.627,.032*s,.285};
        A d{.647,.086*s,.264},tip{.694,.051*s,.219};
        b.panel(a,c,tip,d,front,cloth*1.12);
        b.tube(c,tip,.0013,collar,5);b.tube(tip,d,.0011,collar,5);
    }
    for(double u:{.43,.72}){
        auto at=throat+(breast-throat)*u;
        b.oval(at,{.0048,.005,.0047},sunHat*.82,9,4);
    }
    b.oval({.893,0,-.031},{.017,.034,.035},steel,10,6,.54);
    b.oval({.904,0,-.031},{.013,.026,.025},soot,10,6,.54);
    for(int side:{-1,1})belt(b,side);
}
} // namespace crew18
