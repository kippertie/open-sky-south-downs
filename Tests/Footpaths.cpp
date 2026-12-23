// Offline regression tests for both local and county footpath visuals.
#include "Scene.hpp"
#include "ClubDetail.hpp"
#include "PathTrot.hpp"
#include <cassert>
#include <cstdio>
#include <chrono>
#include <cstring>
#include <stdexcept>
static double now(){using namespace std::chrono;return duration<double>(steady_clock::now().time_since_epoch()).count();}
int main(int argc,char** argv){
    using namespace pathmotion;
    auto scene=std::make_unique<Scene>();
    scene->clubs=std::make_shared<airdrome::Detail>();
    auto& wardrobe=scene->clubs->people;
    assert(wardrobe.load("Data")&&wardrobe.rows==2);
    double start=now(),maxError=0.;
    for(int i=0;i<6;++i){
        auto& m=wardrobe.models[i];auto& p=soles(&wardrobe,i);
        for(int j=0;j<2;j++)for(int q=0;q<=Shoe::N;q+=5){
            double a=(q-Shoe::zero)*Shoe::dq;
            double support=0.;
            for(auto v:m.nodes){
                if(v.x*(j?1:-1)<=0||v.z>1430)continue;
                double y=v.y*.0001-m.bind[8].y,z=v.z*.0001-m.bind[8].z;
                support=std::max(support,y*sin(a)-z*cos(a));
            }
            maxError=std::max(maxError,std::abs(p[j].support[q]-support));
            assert(support>.06);
        }
    }
    assert(maxError<1e-10);
    printf("All twelve shoe envelopes compared to original boot meshes. Worst error %.8g m. Warm-up incl brute-force test %.2f ms.\n",maxError,1.e3*(now()-start));
    int samples=0;
    double slip=0.,dogSlip=0.,longest=0.,forearm=0.,maxPitch=0.;
    double oldY[2]{},oldDog[2][2]{};
    for(int id=0;id<24;id++){
        const auto& pair=soles(id<18?&wardrobe:nullptr,id%6);
        for(double grade:{-.39,-.26,-.105,0.,.065,.12,.27,.39}){
            Hiker prev{};Trot then{};
            double stature=1.017+.089*std::sin(id*1.5),speed=.96+.94*(id%7)/6.;
            double size=.988+.158*std::cos(id*2.39);
            for(int n=0;n<600;n++){
                double t=n/240.,d=t*speed,lead=1.22+.164*std::sin(t*.73);
                auto gait=pace(d,speed,stature,id);
                auto h=walk(gait,.03,.04,{grade,.18},pair);
                auto dog=trot(cycle((d+lead)/(size*canineStride)+id*.371),t);
                assert(std::abs(dog.leg[0][1].phase-dog.leg[1][0].phase)<1e-10);
                assert(std::abs(dog.leg[0][0].phase-dog.leg[1][1].phase)<1e-10);
                for(int j=0;j<2;++j){
                    auto& leg=h.pose.leg[j];
                    double q=h.ankleRoll[j];
                    auto& shoe=pair[j];
                    double arc=shoe.at(shoe.roll,q),radius=shoe.at(shoe.support,q)-shoe.support[Shoe::zero];
                    double y=d+(leg.end.y-(arc-grade*radius)/std::hypot(1.,grade))*stature;
                    if(n&&h.u[j]<=stance&&prev.u[j]<=stance)slip=std::max(slip,std::abs(y-oldY[j]));
                    oldY[j]=y;
                    assert(std::isfinite(y+leg.joint.z+h.pose.head.z+h.pose.arm[j].end.z));
                    longest=std::max(longest,(leg.root-leg.end).length());
                    if(n)maxPitch=std::max(maxPitch,std::abs(q-prev.ankleRoll[j]));
                    auto& arm=h.pose.arm[j];
                    forearm=std::max(forearm,std::abs((arm.end-arm.joint).length()-.262));
                    for(int f=0;f<2;f++){
                        auto& leg=dog.leg[j][f];double y=d+lead+leg.pad.y*size;
                        if(n&&leg.phase<=plant&&then.leg[j][f].phase<=plant)
                            dogSlip=std::max(dogSlip,std::abs(y-oldDog[j][f]));
                        oldDog[j][f]=y;
                    }
                }
                samples++;prev=h;then=dog;
            }
        }
    }
    printf("%d paired rig samples over slopes -39%% through +39%%. Max planted stride residual %.8g m, canine %.8g m. Leg reach %.5f m, forearm error %.4g m, ankle max increment at 240 Hz %.4f rad.\n",samples,slip,dogSlip,longest,forearm,maxPitch);
    assert(slip<1e-9&&dogSlip<1e-9&&longest<.856&&forearm<1e-10&&maxPitch<.12);
    std::vector<Vec3> path{{0,0,0},{0,4,4},{4,4,8},{4,10,14}};
    auto last=onTrail(path,-1.5);
    for(int i=-1499;i<30100;i++){
        auto place=onTrail(path,i*.001);
        assert((place.point-last.point).length()<.00125);
        assert(place.dir.dot(last.dir)>.9999);
        last=place;
    }
    printf("Out-and-back position and direction continuous at both turns, path bends, and zero.\n");
    scene->cam.eye={0,-9,2};scene->cam.front={0,1,0};scene->cam.right={1,0,0};scene->cam.up={0,0,1};
    for(int detailed=0;detailed<2;++detailed){
        scene->portraitCrew=!detailed;scene->detailedTraffic=detailed;
        Mesh m;
        auto draw=[&](int i){
            double t=i/60.;
            m.clear();
            for(int j=0;j<2;j++){
                Life::trail(m,{0,j*2.1,0},{0,1,0},t*1.2,4-j*2,false,9.,1.,0.,{.4,.1,.8},scene.get(),1.2);
            }
            Life::companion(m,{.15,1.,0},{0,1,0},t*1.2,t,0,1.,0.,{.4,.1,.8},scene.get());
            assert(!m.empty()&&m.size()%3==0);
        };
        draw(0);
        auto ref=m;
        assert((m.size()>100000)==bool(detailed));
        scene->portraitCrew=detailed;
        draw(0);assert(m.size()==ref.size()&&!memcmp(m.data(),ref.data(),m.size()*sizeof(Vertex)));
        start=now();
        for(int n=0;n<120;n++)draw(n);
        double cost=(now()-start)*1000./120;
        draw(0);
        assert(ref.size()==m.size()&&!memcmp(m.data(),ref.data(),m.size()*sizeof(Vertex)));
        printf("2 walkers and dog at 9 m, %s mesh. %zu triangles, mean build %.3f ms, exact pose replay.\n",detailed?"full":"light",m.size()/3,cost);
        for(int n=0;n<12;n++){
            draw(n*5);
            for(auto& v:m)assert(std::isfinite(v.p.x+v.p.y+v.p.z+v.n.x+v.n.y+v.n.z));
            if(argc>1){
                char name[64];snprintf(name,sizeof name,"preview/mesh_%d_%02d.bin",detailed,n);
                auto fp=fopen(name,"wb");assert(fp);assert(fwrite(m.data(),sizeof(Vertex),m.size(),fp)==m.size());fclose(fp);
            }
        }
    }
}
