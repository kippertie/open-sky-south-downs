#include "PlacesExhibit.hpp"
#include <cstdio>
#include <stdexcept>
#include <limits>
using namespace activity::places;
static void need(bool b,const char* msg){ if(!b)throw std::runtime_error(msg); }
static constexpr char const* names[]={"Stand","Walk","Jog","Sprint","Kick","Bowl","Bat","Catch","Clap","Umpire","Deliver","Serve","Swing","Sit","Tug","Fling","CaberLift","Carry","PointFlag","MorrisStep","Piping","Backhold","Sip","FoldArms","Scorecard","CabDrive"};
static Kit dress(Action a,uint32_t seed){
    switch(a){
    case Bat:return cricketKit(CricketHelmet,seed);
    case Bowl:return cricketKit(CricketWhite,seed);
    case Catch:return cricketKit(CricketKeeper,seed);
    case Sprint:return fellKit(seed);
    case activity::places::Stand:case Clap:case FoldArms:case Sip:case Sit:return spectatorKit(seed,seed&1);
    case Piping:return highlandKit(PipingUniform,seed);
    case CaberLift:return highlandKit(HeavyKilt,seed);
    case Fling:return highlandKit(HighlandDance,seed);
    case Carry:case Tug:return tugKit(seed,seed&1);
    case Deliver:return bowlsKit(seed,seed&1);
    case Serve:case Swing:return tennisKit(seed,seed&1);
    case Backhold:return backholdKit(seed);
    case MorrisStep:return morrisKit(seed);
    case PointFlag:case Umpire:return refereeKit(seed,a==Umpire);
    case Scorecard:return volunteerKit(seed);
    default:return homeKits[seed%std::size(homeKits)];
    }
}
static void testSports(){
    double worst=0.,low=1.,releaseHeight=0.,gripGap=0.,bodyDistance=0.,contact=0.;
    unsigned samples=0;
    for(unsigned k=0;k<47;k++){
        const uint32_t seed=7483u+883u*k;
        const double slope=(int(k%7)-3)*.031;
        auto surface=[&](V p){return slope*p.y;};
        auto scale=fitFor(dress(CaberLift,seed),seed);
        const double s=scale.size;
        auto m=fittedPose({CaberLift,caberRelease},1.,seed,scale);
        auto hand=caberHeel(m,s);
        const auto initial=caberFlight(0.,hand,s,surface);
        need((initial.heel-hand).length()<1.e-8,"hand to flight");
        need((initial.axis-caberAxis(caberRelease)).length()<1.e-8,"launch angle");
        const double pivot=1.066*std::sqrt(s);
        const auto at=caberFlight(pivot,hand,s,surface);
        V contactPoint=at.heel+at.axis*(s*caberLength);
        for(int i=0;i<=800;i++){
            const double t=2.6*i/800;
            auto p=caberFlight(t,hand,s,surface);
            V tip=p.heel+p.axis*(s*caberLength);
            worst=std::max(worst,std::abs((tip-p.heel).length()-s*caberLength));
            low=std::min({low,tip.z-surface(tip)-.114*s,p.heel.z-surface(p.heel)-.061*s});
            if(t>=pivot)need((tip-contactPoint).length()<1.e-7,"no sliding at the broad end");
            if(i==800){
                need(p.heel.y>tip.y,"caber must turn right over");
                contact=std::max(contact,std::abs(p.heel.z-surface(p.heel)-.061*s));
            }
            samples++;
        }
        auto bowl=fitFor(dress(Deliver,seed),seed);
        auto launch=fittedPose({Deliver,bowlRelease},1.,seed,bowl);
        releaseHeight=std::max(releaseHeight,std::abs(greenBowl(launch,bowl.size).z-.069*bowl.size));
        for(int i=0;i<21;i++){
            auto hold=fitFor(backholdKit(seed),seed);
            const auto pose=fittedPose({Backhold,i*.05},1.,seed,hold);
            gripGap=std::max(gripGap,(pose.hands[0]-pose.hands[1]).length());
            bodyDistance=std::max(bodyDistance,std::abs(2.*(holdBehind*hold.size-pose.chest.y)-.202));
        }
    }
    std::printf("%u caber poses. Length variation %.4f mm, min clearance %.3f mm, final heel %.3f mm; bowl release %.3f mm, backhold grip centres %.1f mm, chest spacing error %.1f mm.\n",
                samples,worst*1000,low*1000,contact*1000,releaseHeight*1000,gripGap*1000,bodyDistance*1000);
    need(worst<1.e-7&&low>-.001&&contact<.001,"caber ground contact");
    need(releaseHeight<.007,"bowl above green");
    need(gripGap<.062&&bodyDistance<.034,"backhold contact");
}
int main(){
    try{
        unsigned count=0;
        double lengthError=0.,worstGrip=0.,worstBat=0.,maxRate=0.;
        for(int action=0;action<=CabDrive;++action){
            Action a=Action(action);
            double maxPush=0.,minFoot=10.,lowHand=10.,lowKnee=10.,minNeck=10.,maxJoint=0.,worstAt=0.;
            for(int k=0;k<61;++k){
                uint32_t seed=151u+198379u*k;
                auto kit=dress(a,seed);
                const auto fit=fitFor(kit,seed);
                double s=fit.size;
                Limb prev;
                for(int n=0;n<=180;++n){
                    double u=double(n)/180.,t=u*1.29;
                    const Gesture g{a,u};
                    const auto raw=pose(g,t,seed,s);
                    auto m=raw;
                    const double slope=(k%5-2)*.055;
                    for(auto& p:m.ankles)p.z+=slope*p.y;
                    articulate(m,g,fit);
                    for(int i=0;i<2;i++){
                        ++count;
                        for(auto p:{m.hands[i],m.elbow[i],m.shoulder[i],m.knee[i],m.ankles[i],m.hip,m.chest,m.face})
                            need(std::isfinite(p.x+p.y+p.z),"non-finite joint");
                        auto check=[&](V p,V q,double v){
                            lengthError=std::max(lengthError,std::abs((p-q).length()/s-v));};
                        check(m.shoulder[i],m.elbow[i],.312);check(m.hands[i],m.elbow[i],.332);
                        check(m.pelvis[i],m.knee[i],.434);check(m.ankles[i],m.knee[i],.436);
                        double turn=m.toe[i];
                        minFoot=std::min(minFoot,raw.ankles[i].z/s-std::max({.069*std::cos(turn),
                                    .166*std::sin(turn)+.061*std::cos(turn),.193*std::sin(turn)+.048*std::cos(turn)}));
                        minNeck=std::min(minNeck,(m.face-m.chest).length()/s);
                        lowHand=std::min(lowHand,m.hands[i].z/s);
                        lowKnee=std::min(lowKnee,m.knee[i].z/s);
                        maxPush=std::max(maxPush,(m.hands[i]-raw.hands[i]).length()/s);
                        if(n){
                            double jump=(m.elbow[i]-prev.elbow[i]).length()/s;
                            if(jump>maxJoint){
                                maxJoint=jump;worstAt=u;
                                if(k==0&&jump>.080){
                                    const auto d=(raw.hands[i]-m.shoulder[i])*(1./s);
                                    std::printf("Check %s %d %.3f ray %.2f %.2f %.2f jump %.3f\n",names[action],i,u,d.x,d.y,d.z,jump);
                                }
                            }
                        }
                        if(a==Tug)worstGrip=std::max(worstGrip,(m.hands[i]-raw.hands[i]).length());
                    }
                    if(a==Bat)worstBat=std::max(worstBat,(m.hands[1]-m.hands[0]-batAxis(sweep(g))*(.099*s)).length());
                    prev=m;
                }
            }
            maxRate=std::max(maxRate,maxJoint);
            std::printf("%-11s hand shift %3.0f, elbow step %3.0f at %.2f, min hand %4.0f knee %3.0f toe %2.1f neck %3.0f mm\n",
                names[action],maxPush*1000,maxJoint*1000,worstAt,lowHand*1000,lowKnee*1000,minFoot*1000,minNeck*1000);
        }
        std::printf("%u arm/leg pairs. Max length error %.3f mm, rope %.3f mm, bat %.3f mm, peak elbow step %.1f mm.\n",
                count,lengthError*1.e3,worstGrip*1.e3,worstBat*1.e3,maxRate*1.e3);
        testSports();
        need(lengthError<1.e-5,"bone stretch");
        need(worstGrip<1.e-5,"tug contact");
        need(worstBat<1.e-5,"cricket grip");
        need(maxRate<.109,"elbow discontinuity");
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());return 1;}
}
