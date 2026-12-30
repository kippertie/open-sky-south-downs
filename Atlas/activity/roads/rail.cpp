// Run against the same builder, scale and spacing used by the renderer.
#include "RailExhibit.hpp"
#include <cassert>
#include <cstdio>
using namespace county::flow;
using namespace groundfleet;
namespace {
bool same(double a,double b){return std::abs(a-b)<1.e-8;}
void mechanical(double along,double sign,uint32_t key){
    using trains::southern::pose;
    auto standard=pose(along,sign);
    auto opposite=pose(along,-sign);
    assert(same(standard.offset.length(),.331));
    assert(same((standard.crank-standard.slider).length(),3.511));
    assert(same(standard.offset.dot(opposite.offset),0.));
    assert(same(standard.slider.z,.934)&&standard.slider.x>5.63&&standard.slider.x<6.36);
    auto next=pose(along+2.*M_PI*trains::southern::driver,sign);
    assert((standard.slider-next.slider).length()<1.e-7);
    for(bool rack:{true,false}){
        auto near=narrow::motionAt(rack,key,along,sign);
        auto far=narrow::motionAt(rack,key,along,-sign);
        assert(same(near.offset.dot(far.offset),0.));
        assert(same(near.offset.length(),rack?.144:.186));
        assert(same(near.slider.z,rack?.481:.54));
        assert(same((near.pin-near.slider).length(),rack?2.267:1.914));
        assert(near.slider.x>1.649&&near.slider.x<2.173);
        auto then=narrow::motionAt(rack,key,along+2.*M_PI*(rack?narrow::pinion:narrow::normalWheel),sign);
        assert((then.slider-near.slider).length()<1.e-7);
    }
}
int composition(Model model,uint32_t key,uint16_t flags,bool push=false){
    int n=cars(model,key,flags);
    bool narrow=(flags&32)&&model==Heritage,rack=narrow&&(flags&128);
    Actor actor;actor.model=model;actor.flags=flags;actor.push=push;
    if(rack)assert(n==2);
    double offset=0.,last=0.;
    for(int j=0;j<n;++j){
        double pitch=0.;
        int form=trains::variant(model,key,j,j==n-1,flags);
        switch(model){
            case Diesel:pitch=23.23;break;
            case EMU:pitch=20.02;break;
            case Express:pitch=25.94;break;
            case Freight:pitch=!j?21.34:consist::wagon(consist::cargo(key));break;
            case Heritage:
                if(!narrow)pitch=!j?17.63:18.10;
                else if(rack)pitch=(push?j==1:j==0)?6.5:15.386;
                else pitch=(j?11.61:6.89)*stockScale(flags);
                break;
            case Tram:
                assert(n==5);
                pitch=consist::tramPitch(j);
                if(j==2)assert(form==(flags&8?3:4));
                break;
            default:assert(false);
        }
        if(model==Express||model==EMU){
            bool electric=flags&8;
            assert((form==3)==(electric&&j==1&&j!=n-1));
        }
        if(j)offset+=(last+pitch)*.5;
        assert(same(offset,gap(model,j,flags,key))&&offset<276.);
        auto axle=railAxle(actor,key,j);
        assert(axle>0.&&axle<pitch*.5);
        if(!narrow)for(int level=0;level<4;level++)
            assert(!trains::depot().forms[model-Diesel][form][level].empty());
        last=pitch;
    }
    if(model==Tram)assert(same(offset+last,32.37));
    return n;
}
}
int main(){
    unsigned long long vertices=0,carsSeen=0;
    for(int i=0;i<16384;++i){
        uint32_t key=toss(1791+59*i);
        mechanical((i-8192)*.4567,i%2?1.:-1.,key);
        for(Model m:{Diesel,EMU,Express,Freight,Tram,Heritage})
            carsSeen+=composition(m,key,i%2?8:0);
        carsSeen+=composition(Heritage,key,32+((i%6+1)<<9));
        carsSeen+=composition(Heritage,key,32+128+(7<<9),i%2);
    }
    Mesh mesh;
    for(int item=0;item<int(std::size(railshow::book));++item)for(int level=0;level<4;++level){
        for(int t=-8;t<=8;++t){
            mesh.clear();
            assert(railshow::draw(mesh,item,97257+t*367,t/13.,level));
            assert(!mesh.empty()&&mesh.size()%3==0);
            double bottom=1.e9,top=-1.e9;
            for(auto v:mesh){
                V n{v.n.x,v.n.y,v.n.z};
                assert(std::isfinite(v.p.x+v.p.y+v.p.z+n.length()+v.kind+v.c.x+v.c.y+v.c.z));
                assert(std::abs(n.length()-1.)<1.e-5);
                assert(v.c.x>=0.&&v.c.y>=0.&&v.c.z>=0.);
                bottom=std::min(bottom,double(v.p.z));top=std::max(top,double(v.p.z));
            }
            // The long saloon of the articulated tram is suspended.
            if(item==8)assert(bottom>.204&&bottom<.31);
            else assert(std::abs(bottom)<.01);
            assert(top>2.57&&top<5.72);
            vertices+=mesh.size();
        }
    }
    assert(!railshow::draw(mesh,99,1,0.,0));
    assert(!railshow::draw(mesh,1,1,NAN,0));
    std::printf("Checked %llu vehicles, 49152 crank and slider positions, %llu vertices\n",carsSeen,vertices);
}
