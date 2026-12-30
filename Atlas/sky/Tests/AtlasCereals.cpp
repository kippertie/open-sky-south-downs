// Drive a crop pass at an exact tour position. Check stable planting,
// repeatable geometry and the near-field cost before the Metal upload.
#include "XCInspection.hpp"
#include "FieldLife.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstring>
#include "../../atlas/surface/paint.hpp"
static void tracks(){
    size_t comparisons=0,centres=0,clear=0;
    for(unsigned early:{0u,256u})for(unsigned i=0;i<32;i++){
        unsigned tag=96u+i+early;
        auto& aerial=fields::Drill::table()[tag];
        auto& stalks=fieldlife::Wheels::layout(tag);
        assert(stalks.pitch==aerial.width&&stalks.offset==aerial.mid);
        for(int j=0;j<4096;j++){
            float e=75000.5f+float((j*3571)%580000);
            float n=22380.5f+float((j*7919)%964000);
            float x=e-502000.f,y=n-108000.f;
            float q=aerial.centre(e,n);
            float d=q-aerial.width*std::floor(q/aerial.width+.5f);
            assert(std::abs(d-stalks.band(x,y))<.001f);
            ++comparisons;
            // A pre-existing bare path always wins. Outside the tramline
            // there must be no penalty to a healthy stand.
            xcfootways::StalkClearance::Growth planted,footpath,headland;
            footpath.amount=0;
            stalks.press(x,y,19.f,planted);
            stalks.press(x,y,19.f,footpath);
            stalks.press(x,y,5.f,headland);
            assert(footpath.amount==0&&headland.amount==1);
            float r=std::abs(std::abs(d)-aerial.mid);
            if(r<.165f){assert(planted.amount<.001f);centres++;}
            if(r>.44f){assert(planted.amount==1);clear++;}
            assert(planted.amount>=0.f&&planted.amount<=1.f);
        }
    }
    assert(centres>4000&&clear>220000);
    printf("%zu checks, %zu tyre centres clear, %zu unmarked positions retained.\n",comparisons,centres,clear);
}
int main(int argc,char** argv){
    tracks();
    if(argc==1)return 0;
    if(argc!=2)return 2;
    auto scene=std::make_unique<Scene>();auto& s=*scene;
    if(!s.load(argv[1],false))return 1;
    s.parkSoftware();
    auto now=std::chrono::steady_clock::now;
    for(int i:{2,0,1,3,4,10,11,13,15,16,29,50,51,52,56,92}){
        auto& shot=xcinspection::series[i];
        for(int k=0;k<4;k++)xcinspection::observe(s,i,3.,16./9.);
        if(s.district.faults)return 3;
        auto draw=[&](){
            s.moving.clear();
            fieldlife::draw(s,float(s.cam.tanH*9./16.));
            assert(s.moving.size()%3==0);
        };
        draw();
        auto match=s.moving;
        std::vector<double> timings;
        for(int n=0;n<18;n++){
            auto t=now();
            draw();
            timings.push_back(std::chrono::duration<double,std::milli>(now()-t).count());
        }
        assert(match.size()==s.moving.size());
        if(match.size())assert(!std::memcmp(match.data(),s.moving.data(),match.size()*sizeof(Vertex)));
        double area=0;
        int high=0;
        for(size_t q=0;q<match.size();q+=3){
            Vec3 p=match[q].p,u=match[q+1].p,v=match[q+2].p;
            u={u.x-p.x,u.y-p.y,u.z-p.z};v={v.x-p.x,v.y-p.y,v.z-p.z};
            Vec3 cross{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
            double r=std::hypot(p.x-s.cam.eye.x,p.y-s.cam.eye.y,p.z-s.cam.eye.z);
            double projected=(cross.x*s.cam.front.x+cross.y*s.cam.front.y+cross.z*s.cam.front.z);
            assert(std::isfinite(projected)&&std::isfinite(match[q].c.x)&&r<130);
            if(r<25)area+=fabs(projected)/std::max(1.,r*r);
            if(r<25&&p.z>fieldlife::floorAt(s,p.x,p.y)+.39f)high++;
        }
        if(i==92)assert(match.empty());
        if(i==10)assert(high>1000);
        if(i==11)assert(high==0);
        if(i==0||i==2||i==10){
            double peak=0.;
            std::vector<Vec3> previous(match.size()/3);
            size_t changes=0;
            for(int frame=0;frame<=48;++frame){
                draw();
                assert(match.size()==s.moving.size());
                for(size_t q=0;q<match.size();q+=3){
                    auto a=s.moving[q].p,b=s.moving[q+1].p,c=s.moving[q+2].p;
                    // Compare centroids even as gusts reverse face winding.
                    Vec3 centre{float((double(a.x)+b.x+c.x)/3),
                                float((double(a.y)+b.y+c.y)/3), (a.z+b.z+c.z)/3};
                    auto& last=previous[q/3];
                    if(frame){
                        double move=std::hypot(centre.x-last.x,centre.y-last.y,centre.z-last.z);
                        assert(std::isfinite(move));
                        peak=std::max(peak,move);
                        changes+=move>.001;
                    }
                    last=centre;
                }
                s.breeze.travel+=float(6.7/30.);
            }
            printf("%s, 48 frame intervals, %zu moving samples, largest step %.3f m\n",shot.key,changes,peak);
            assert(peak<.22&&changes>300);
        }
        std::sort(timings.begin(),timings.end());
        printf("%s %zu triangles %.3f ms median  %.4f projected  %d upper  %.2f spring %.2f harvest\n",
              shot.key,match.size()/3,timings[9],area,high,s.breeze.springCover,s.breeze.stubble);
        std::fflush(stdout);
    }
}
