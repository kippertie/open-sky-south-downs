#pragma once
#include "TrailAppearance.hpp"
#include "PathTrot.hpp"

namespace trailfit {
enum Breed:uint8_t { Collie, Labrador, Springer, Terrier, Whippet, Corgi, Beagle, Dachshund, BreedCount };
enum Ears:uint8_t { SemiPrick, Drop, Feathered, Folded, Rose, Upright, BroadDrop };
struct BreedForm {
    float withers,back,width,brisket,hip,waist,neck,head,muzzle,ear,tail,tailCarriage,tailRoot,brush,legs,paw;
    Ears ears;
};
// Original meshes following familiar breed silhouettes. Dimensions are
// metres. Back is the pelvis-to-shoulder length, without the neck or tail.
inline constexpr BreedForm breeds[BreedCount]={
    {.525f,.427f,.122f,.167f,.107f,.099f,.121f,.08f,.151f,.109f,.428f,-.135f,.047f,.044f,.94f,.04f,SemiPrick},
    {.558f,.460f,.146f,.187f,.126f,.119f,.131f,.096f,.158f,.118f,.432f,-.036f,.062f,.004f,1.02f,.048f,Drop},
    {.489f,.402f,.121f,.166f,.111f,.103f,.124f,.084f,.141f,.173f,.328f,.008f,.041f,.039f,1.01f,.036f,Feathered},
    {.294f,.291f,.070f,.116f,.065f,.062f,.071f,.057f,.094f,.076f,.164f,.135f,.027f,.004f,.912f,.026f,Folded},
    {.490f,.439f,.097f,.183f,.080f,.059f,.158f,.063f,.154f,.078f,.436f,-.207f,.024f,.001f,.742f,.032f,Rose},
    {.270f,.343f,.113f,.124f,.097f,.093f,.074f,.074f,.106f,.096f,.294f,.016f,.041f,.031f,.894f,.029f,Upright},
    {.366f,.372f,.101f,.129f,.092f,.083f,.094f,.076f,.119f,.135f,.246f,.174f,.035f,.009f,.953f,.035f,BroadDrop},
    {.219f,.398f,.090f,.108f,.074f,.073f,.062f,.063f,.125f,.113f,.248f,-.018f,.025f,.006f,.879f,.027f,Drop}
};
struct DogCoat {
    Vec3 base,pale,points,ears,nose,collar;
    unsigned mark;
    bool harness;
};
inline Breed dogBreed(uint32_t seed){
    const int n=int(scramble(seed+18731u)%100u);
    return n<28?Labrador:n<47?Collie:n<65?Springer:n<81?Terrier:n<88?Whippet:n<92?Beagle:n<96?Dachshund:Corgi;
}
inline double dogStature(uint32_t seed){return .932+.141*uniform(seed+1655u);}
inline DogCoat dogCoat(Breed kind,uint32_t seed){
    constexpr Vec3 white{.826f,.802f,.735f},coal{.159f,.178f,.189f},
        caramel{.421f,.255f,.151f},liver{.298f,.199f,.157f},
        gold{.643f,.459f,.233f},fawn{.589f,.427f,.276f},black{.077f,.077f,.074f};
    const double u=uniform(seed+773u),t=uniform(seed+626u);
    const auto collar=seed&4u?Vec3{.254f,.349f,.511f}:seed&8u?Vec3{.554f,.222f,.150f}:Vec3{.194f,.422f,.338f};
    const unsigned mark=scramble(seed+5627u);
    DogCoat k{coal,white,caramel,liver,black,collar,mark,t>.73};
    switch(kind){
        case Collie:k.base=u<.80?coal:mix(coal,liver,.70);k.ears=k.base;break;
        case Labrador:k.base=u<.435?coal:u<.774?mix(gold,white,.28):liver;
            k.pale=mix(k.base,white,.07);k.points=k.base;k.ears=mix(k.base,black,.19);break;
        case Springer:k.base=u<.45?coal:liver;k.ears=mix(k.base,black,.14);break;
        case Terrier:k.base=u<.191?coal:mix(caramel,fawn,.33);k.ears=mix(k.base,black,.14);break;
        case Whippet:k.base=u<.434?Vec3{.372f,.391f,.398f}:u<.74?fawn:mix(caramel,coal,.48);
            k.pale=mix(k.base,white,u<.71?.29:.63);k.ears=mix(k.base,coal,.30);break;
        case Corgi:k.base=u<.825?mix(caramel,gold,.45):mix(caramel,coal,.72);k.points=fawn;k.ears=mix(k.base,fawn,.59);break;
        case Beagle:k.base=u<.91?coal:mix(caramel,gold,.48);k.points=mix(caramel,gold,.39);k.ears=k.points;break;
        case Dachshund:k.base=u<.44?coal:mix(caramel,liver,.44);k.points=mix(caramel,gold,.41);
            k.pale=mix(k.base,k.points,.38);k.ears=mix(k.base,coal,.31);break;
        default:break;
    }
    k.base=mix(k.base,k.points,(t-.5)*.09);
    k.pale=mix(k.pale,{.707f,.665f,.603f},uniform(seed+779u)*.091);
    return k;
}
struct DogStride {
    pathmotion::Trot joints;
    pathmotion::V tailRoot;
    double left,alert,sniff;
};
inline double dogStep(Breed b){return std::clamp(breeds[b].withers/.433,.496,1.23);}
inline DogStride caninePose(Breed kind,uint32_t seed,double phase,double seconds){
    const auto& k=breeds[kind];
    auto t=pathmotion::trot(phase,seconds);
    const double sy=k.back/.360,sz=k.withers/.433,sx=k.width/.113;
    const bool low=kind==Corgi||kind==Dachshund;
    const auto retarget=[&](pathmotion::V p){return pathmotion::V{sx*p.x,sy*p.y,sz*p.z};};
    auto withers=retarget(t.withers),hip=retarget(t.hip);
    const double sniff=std::pow(std::max(0.,std::cos(seconds*.91+uniform(seed+315u)*7.)),10.)*
                       (.058+.104*uniform(seed+74u));
    const double alert=.76+.24*std::sin(1.35*seconds+uniform(seed+218u)*6.2);
    const double look=(.020+.044*std::pow(std::max(0.,std::cos(seconds*.487)+.09),2.))*
                      std::sin(seconds*.683+uniform(seed+891u)*13.);
    const pathmotion::V head{look,withers.y+k.back*.162+k.neck*.795+sniff*.29,
            withers.z+k.neck*(kind==Whippet?.837:low?.703:.755)-sniff*(.594+k.withers*.63)+.009*std::sin(4.*airside::pi*phase)};
    t.withers=withers;t.hip=hip;t.head=head;
    for(int i=0;i<2;++i)for(int j=0;j<2;++j){
        const double side=i?1.:-1.;
        auto& leg=t.leg[i][j];
        const double baseline=j?.241:-.237;
        const double pitch=dogStep(kind);
        const auto rest=leg.pad;
        leg.pad=retarget(rest);
        // Long-backed dogs have short wrists. Scale ankle radii and foreleg
        // advance with leg length rather than the length of the spine.
        const double reach=std::min(sy,sz*1.11);
        const double pivot=j?.139:-.221;
        const double shift=j?-.028*sz:.014*sz;
        leg.pad.y=pivot*sy+(baseline-pivot)*reach+(rest.y-baseline)*pitch+shift;
        const auto distal=leg.ankle-rest;
        leg.ankle=leg.pad+distal.unit()*(sz*(j?.078:.114));
        leg.root=pathmotion::V{leg.root.x*sx,pivot*sy+(leg.root.y-pivot)*reach+shift,leg.root.z*sz};
        // The solver's folded-joint tolerance is expressed in metres.
        // Solve at the reference size so it scales even for a short leg.
        leg.joint=launchview::joint(leg.root*(1./sz),leg.ankle*(1./sz),j?.139:.158,j?.182:.171,
                                   {side*.061,j?-1.:1.,.04})*sz;
    }
    const pathmotion::V tail=hip+pathmotion::V{0,-k.back*.217,-k.brisket*.25};
    return {t,tail,look,alert,sniff};
}
struct DogNeck {Axis nape,collar,throat,lead;};
inline DogNeck dogNeck(Breed kind,const DogStride& stride){
    const auto& f=breeds[kind];
    const Axis chest=stride.joints.withers,head=stride.joints.head;
    const Axis nape=chest+(head-chest)*.343+Axis{0.,-f.back*.013,-f.brisket*.354};
    const Axis collar=head+(chest-head)*.354+Axis{0.,-f.head*.076,-f.head*.346};
    const Axis throat=head+Axis{0.,-f.head*.299,-f.head*.244};
    const Axis dorsal=Axis{1.,0.,0.}.cross(throat-nape).unit();
    return {nape,collar,throat,collar+dorsal*(f.head*.856+.002)};
}
inline double caninePhase(Breed kind,uint32_t seed,double travelled,double stature){
    return pathmotion::cycle(travelled/(pathmotion::canineStride*dogStep(kind)*stature)+.371*seed);
}
} // namespace trailfit
