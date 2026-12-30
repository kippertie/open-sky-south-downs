// Deterministic studio and flight checks for small wheel contacts, joint
// limits, curved road signs, pedal poses, visibility bands and appearance.
#include "RoadRiders.hpp"
#include <iomanip>
#include <iostream>
#include <stdexcept>
using namespace groundfleet;
using namespace groundfleet::riders;
void need(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void fitting(){
    double longest=0.,handError=0.,legError=0.,gradeError=0.,minFlex=180.,maxFlex=0.;
    int count=0;
    for(int i=0;i<Count;i++)for(int style=0;style<Pair::builds;style++){
        const Pair full(i,3,style);
        for(int level=0;level<4;level++){
            const Pair test(i,level,style);
            for(double s:{-1.,1.}){
                const auto r=test.arm(s),q=full.arm(s);
                const auto fore=r.wrist-r.elbow,upper=r.elbow-r.shoulder;
                gradeError=std::max({gradeError,(r.elbow-q.elbow).length(),(r.hand-q.hand).length()});
                const double elbow=std::acos(std::clamp(upper.unit().dot(fore.unit()),-1.,1.))*180./M_PI;
                if(test.drop){
                    minFlex=std::min(minFlex,elbow);maxFlex=std::max(maxFlex,elbow);
                }
                handError=std::max({handError,std::abs(upper.length()-(test.cycle?.298:.302)*test.scale),
                      std::abs(fore.length()-(test.cycle?.262:.269)*test.scale),
                      (r.hand-V{0.,0.,.014}-test.grip(s)).length()});
                for(int k=0;k<72;k++){
                    const auto a=k*2.*M_PI/72.;
                    const auto l=test.leg(a,s),near=full.leg(a,s);
                    gradeError=std::max({gradeError,(l.ankle-near.ankle).length(),(l.knee-near.knee).length()});
                    const auto sole=l.ankle-l.up*.086-l.fore*(-.082)-V{0.,s*.003,0.};
                    const auto length=(l.hip-l.ankle).length();
                    longest=std::max(longest,length);
                    legError=std::max({legError,std::abs((l.hip-l.knee).length()-.438),
                        std::abs((l.knee-l.ankle).length()-.421),(sole-l.contact).length()});
                    if(test.cycle)need(std::abs(std::hypot(l.contact.x-test.crank.x,l.contact.z-test.crank.z)-.17)<1.e-8,"pedal orbit");
                    else need((l.contact-test.peg(s)).length()<1.e-8,"fixed footrest");
                    count++;
                }
            }
        }
    }
    size_t frames=0,people=0;
    const auto& bank=models();
    for(int i=0;i<Count;i++)for(int l=0;l<4;l++){
        frames+=bank.frames[i][l].size()*sizeof(Vertex);
        for(int j=0;j<Pair::builds;j++)people+=bank.people[i][l][j].size()*sizeof(Vertex);
    }
    std::cout<<count<<" leg checks, max span "<<longest<<", arm "<<handError<<", leg "<<legError<<", transition "<<gradeError
             <<", drop handlebar flexion "<<minFlex<<" to "<<maxFlex<<" degrees. Cached frame and rider bytes "<<frames<<" "<<people<<".\n";
    need(gradeError<1.e-6&&longest<.858,"preserve contact through tier changes");
    need(handError<1.e-6&&legError<1.e-6,"constant segment lengths and contact points");
    need(minFlex>17.5&&maxFlex<32.5,"recreational road posture");
}
int main(){
    fitting();
    int seen[Count]={},poses=0;
    auto arc=[](double radius,double turn){
        return [=](double x){return Axis{radius*std::sin(x/radius),turn*radius*(1.-std::cos(x/radius)),0.};};
    };
    using county::flow::riderBank;
    for(bool cycling:{false,true}){
        for(double speed:{.0,.45,2.,4.,8.,14.,26.,34.}){
            for(double radius:{12.,30.,50.,130.,460.,820.}){
                double l=riderBank(speed,cycling,arc(radius,1.));
                double r=riderBank(speed,cycling,arc(radius,-1.));
                double straight=riderBank(speed,cycling,arc(radius,0.));
                need(l>=0&&std::abs(l+r)<1.e-7&&straight==0&&
                    l<(cycling?.240:.408)&&(speed>.0||l==0.),"bank symmetry");
                if(speed==8.&&radius==130.)need(std::abs(l-.05015)<.002,"circular turn");
            }
        }
        for(unsigned i=0;i<24000;i++)++seen[choose(cycling,i)];
    }
    struct Ramp {
        double grade,tilt;
        double height(const Land&,double x,double y)const{return x*grade+y*tilt;}
    };
    static Land terrain;
    const Vec3 eye{0.,-3.,1.};
    double lift=0.,sink=0.;int contacts=0;
    std::cout<<"name count arm(shoulder–wrist) maximum-leg-span near medium small far max-contact-error\n";
    size_t vertices=0;
    double maxContact=0.;
    for(int i=0;i<Count;i++){
        auto& spec=catalogue[i];
        Pair pair(i,3);
        need(seen[i]>300,"selection missing");
        auto span=(pair.arm(1.).wrist-pair.arm(1.).shoulder).length();
        double maxLeg=0.,contact=0.;
        size_t triangles[4]={};
        for(int step=0;step<72;step++){
            double angle=step*2.*M_PI/72.;
            double roll=std::sin(3.*angle)*(pair.cycle?.233:.39);
            const auto leg=pair.leg(angle,1.);
            maxLeg=std::max(maxLeg,(leg.hip-leg.ankle).length());
            unsigned key=1;
            while(choose(pair.cycle,key)!=i)key++;
            for(int level=3;level>=0;level--){
                Mesh geometry;
                need(inspect(geometry,i,1334+step,level,step/72.,roll),"inspect");
                need(!geometry.empty()&&geometry.size()%3==0,"vertices");
                triangles[level]=std::max(triangles[level],geometry.size()/3);
                vertices+=geometry.size();
                double z[2]={5.,5.};
                for(auto& q:geometry){
                    double n=q.n.x*q.n.x+q.n.y*q.n.y+q.n.z*q.n.z;
                    need(std::abs(n-1.)<.005,"normal");
                    need(std::max({q.c.x,q.c.y,q.c.z})<=1.02&&std::min({q.c.x,q.c.y,q.c.z})>=0,"paint");
                    need(std::abs(q.p.x)<1.3&&std::abs(q.p.y)<1.3&&q.p.z<2.16&&q.p.z>-.036,"bounds");
                    if(std::abs(std::abs(q.p.x)-pair.ax)<.16){
                        auto& sole=z[q.p.x>0];
                        sole=std::min(sole,double(q.p.z));
                    }
                }
                for(int axle=0;axle<2;axle++){
                    double correction=groundfleet::riders::contact(i,level,axle,roll).z;
                    need(std::abs(z[axle]-correction)<.001,"wrong supporting edge");
                    double lift=(correction+groundfleet::riders::contact(i,level,1-axle,roll).z)*.5;
                    double pitch=(correction-lift);
                    contact=std::max(contact,std::abs(z[axle]-lift-pitch-.002));
                }
                if(step%2==0){
                    Ramp plane{.172*std::cos(angle),.092*std::sin(2.*angle)};
                    Mesh road,prints;
                    draw(road,terrain,plane,{0,0,0},{1,0,0},pair.cycle,key,
                         std::array<double,4>{193.,111.,34.,7.}[level],1.,angle,1.,&eye,roll,&prints);
                    double gap[2]={99,99};
                    for(const auto& v:road){
                        auto p=v.p;
                        double x=p.x+eye.x,y=p.y+eye.y,z=p.z+eye.z;
                        if(std::abs(std::abs(x)-pair.ax)<.2)
                            gap[x>0]=std::min(gap[x>0],z-plane.height(terrain,x,y));
                    }
                    for(double d:gap){lift=std::max(lift,d);sink=std::min(sink,d);contacts++;}
                    need(prints.size()==(level<2?0:pair.cycle?12:18),"contact stamp count");
                    for(const auto& v:prints){
                        double actual=v.p.z+eye.z-plane.height(terrain,v.p.x+eye.x,v.p.y+eye.y);
                        need(std::abs(actual-.009)<.0001,"contact slope");
                    }
                }
                poses++;
            }
        }
        for(int g=1;g<4;g++)need(triangles[g]>triangles[g-1],"non-monotonic level");
        std::cout<<std::fixed<<std::setprecision(4)<<spec.key<<" "<<seen[i]<<" "<<span<<" "<<maxLeg;
        for(int g=3;g>=0;g--)std::cout<<" "<<triangles[g];
        std::cout<<" "<<contact<<std::endl;
        need(contact<.003,"contact");maxContact=std::max(maxContact,contact);
        need(span<.582&&maxLeg<.865,"arm or leg overextended");
    }
    std::cout<<contacts<<" tyre contacts on sloping grades, diff "<<sink<<" to "<<lift<<" m."<<std::endl;
    need(lift<.021&&sink>-.03,"sloped contact");
    std::cout<<poses<<" poses "<<vertices<<" vertices. Max absolute tyre offset "<<maxContact<<" m.\n";
}
