#include "Scene.hpp"
#include "Airframe.hpp"
#include "CockpitAsset.hpp"
#include "GrobCockpit.hpp"
#include <cstring>
#include <map>

namespace {
// Each rigid cluster is bounded in joint coordinates. Moving the planes
// into those coordinates keeps the test conservative at any head angle.
struct Cluster {
    Vec3 centre,half;
    size_t first,end;
};
struct PartPlan {
    std::vector<Cluster> clusters;
    std::vector<size_t> cloth;
    explicit PartPlan(const cockpit::Part& part){
        const auto& mesh=part.mesh;
        if(cockpit::isDenim(part.joint)){
            // All copies of a sewn vertex share one deformation and shadow.
            // Compare the whole vertex so UV seams retain both coordinates.
            std::map<std::array<unsigned char,sizeof(Vertex)>,size_t> first;
            for(const auto& v:mesh){
                std::array<unsigned char,sizeof(Vertex)> key;
                std::memcpy(key.data(),&v,sizeof(v));
                cloth.push_back(first.emplace(key,cloth.size()).first->second);
            }
            return;
        }
        constexpr size_t batch=32*3;
        for(size_t i=0;i<mesh.size();i+=batch){
            size_t end=std::min(mesh.size(),i+batch);
            Vec3 lo=mesh[i].p,hi=lo;
            for(size_t j=i+1;j<end;++j){
                Vec3 p=mesh[j].p;
                lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
                hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
            }
            clusters.push_back({{(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f},
                                {(hi.x-lo.x)*.5f,(hi.y-lo.y)*.5f,(hi.z-lo.z)*.5f},i,end});
        }
    }
};
struct Plane {
    Vec3 n;
    float offset;
    static float dot(Vec3 a,Vec3 b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    Plane(const ViewCam& view,Vec3 axis,float tangent,Vec3 a,Vec3 b,Vec3 c,Vec3 d){
        auto f=view.front;
        Vec3 q{f.x*tangent+axis.x,f.y*tangent+axis.y,f.z*tangent+axis.z};
        n={dot(q,a),dot(q,b),dot(q,c)};
        offset=dot(q,d)+.004f;
    }
    bool outside(const Cluster& box)const{
        auto h=box.half;
        return dot(n,box.centre)+offset+std::abs(n.x)*h.x+std::abs(n.y)*h.y+std::abs(n.z)*h.z<0;
    }
};
// Build one transform per joint, keeping all positions eye-relative for
// sub-millimetre detail, including during head motion and inverted flight.
struct Model {
    Mesh& out;
    cockpit::Rigid world;
    const PilotMotion& pilotState;
    soaring::Sun key;
    const ViewCam* view;
    double aspect;
    void draw(const cockpit::Part& p,const cockpit::Linkage& controls,const PartPlan* plan=nullptr)const{
        using namespace cockpit;
        bool skin=isDenim(p.joint);
        // Profile names belong to the fixed rig. Keep dynamic skin,
        // yarn, painted needles and all labels independent of the finish.
        const auto& parts=asset().parts;
        bool fairing=&p==&parts[0],equipment=&p==&parts[1];
        bool handgrip=p.joint==towKnob||p.joint==stick||p.joint==gear||p.joint==flap||p.joint==airbrake;
        bool painted=(p.joint==fixed&&p.name&&std::strcmp(p.name,"Yaw string")&&std::strcmp(p.name,"Pilot arms and hands"))||handgrip;
        bool rail=p.joint==fixed&&std::strstr(p.name,"rim");
        auto height=[&](Axis axis){return float(key.z>0?key.x*axis.x+key.y*axis.y+key.z*axis.z:0.f);};
        float sunAcross=height(world.x),sunAbove=std::max(0.f,height(world.z));
        auto legs=skin?legPose(legSide(p.joint),controls.rudder,controls.kneeShift(legSide(p.joint))):LegPose{};
        auto t=skin?Rigid{}:pose(p,controls);
        Vec3 a=packed(world.vector(t.x)),b=packed(world.vector(t.y)),c=packed(world.vector(t.z));
        Vec3 d=packed(world.pointAt(t.offset));
        auto transform=[&](Vec3 v){
            return Vec3{a.x*v.x+b.x*v.y+c.x*v.z,a.y*v.x+b.y*v.y+c.y*v.z,a.z*v.x+b.z*v.y+c.z*v.z};
        };
        if(skin){
            pilot::Contact arm(controls,pilotState,int(legSide(p.joint)));
            size_t start=out.size();
            for(size_t i=0;i<p.mesh.size();++i){
                if(plan && plan->cloth[i]!=i){
                    out.push_back(out[start+plan->cloth[i]]);
                    continue;
                }
                auto v=p.mesh[i];
                P loc=arm.press(legs.cloth(point(v.p)));
                if(v.kind==3){
                    auto n=legs.normal(pilot::readNormal(v.n.z),v.p.y);
                    v.kind=3.25f;
                    v.n.z=pilot::storeNormal(world.vector(n));
                }
                float shade=arm.shade(loc);
                // The top of the thigh catches a broad patch of skylight
                // through the open part of the hood. Move it with bank.
                float open=std::clamp(float((loc.z+.455)*6.3+(loc.y-.28)*1.8+.79*sunAcross*loc.x),0.f,1.f);
                shade*=.84f+open*(.28f+.22f*sunAbove);
                v.c={v.c.x*shade,v.c.y*shade,v.c.z*shade};
                v.p=packed(world.pointAt(loc));
                out.push_back(v);
            }
            return;
        }
        auto emit=[&](Vertex v){
            Vec3 local=v.p;
            auto q=transform(v.p);
            v.p={q.x+d.x,q.y+d.y,q.z+d.z};
            if(v.kind>=4.f)v.n=transform(v.n);
            if(v.kind==2){
                Vec3 n=transform(v.n);
                v.n=n;
                // Protect actual instrument needles independently of
                // their colour. White wing paint must still fall in shade.
                if(p.joint>=asiHand&&p.joint<=loadHand)v.kind=2.03125f;
                float light=key.z>0?key.x*n.x+key.y*n.y+key.z*n.z:0.f;
                float sun=std::max(0.f,light);
                float shade=.924f+.06f*n.z+.205f*sun;
                v.c={v.c.x*(shade+.026f*sun),v.c.y*shade,v.c.z*(shade+.016f-.035f*sun)};
                if(painted||rail||fairing||equipment){
                    // Local UVs precede linkage and eye transforms. The same
                    // scuff follows the handle through the entire throw.
                    float u=local.x-.23f*local.z,w=local.z+.31f*local.y;
                    if(fairing){u=local.x+.2f*local.z;w=local.y+.35f*local.z;}
                    if(rail){u=local.y;w=local.x+.67f*local.z;}
                    float sheen=0;
                    auto edge=[](float x){float t=std::clamp(x,0.f,1.f);return t*t*(3.f-2.f*t);};
                    if(fairing){
                        float top=edge((local.z+.154f)*26.f),side=local.x*sunAcross;
                        float cast=edge((std::abs(local.x+.047f*sunAcross)-.012f)*17.f);
                        sheen=top*(.100f+.22f*sunAbove+.32f*side)*(.31f+.69f*cast);
                    }else if(handgrip)sheen=.023f+.041f*sun;
                    else if(rail)sheen=.022f+.082f*sun;
                    else if(equipment)sheen=.013f*std::max(0.f,1.f+local.x*4.f);
                    v.c={v.c.x+sheen,v.c.y+.967f*sheen,v.c.z+.878f*sheen};
                    v.kind=handgrip?2.375f:rail?2.25f:2.125f;
                    v.n={u*8.3f,w*8.3f,0};
                }
            }else if(v.kind==3&&equipment){
                // Subtle oblique reflection on optical glass only.
                float x=local.x,z=local.z;
                if(std::abs(x)>.061f&&z>-.268f&&z<-.13f){
                    float glint=std::clamp((z+.212f-.17f*x+.023f*sunAcross)*13.f,0.f,1.f);
                    v.c={v.c.x*(.89f+.16f*glint),v.c.y*(.91f+.18f*glint),v.c.z*(.93f+.21f*glint)};
                }
            }
            out.push_back(v);
        };
        if(!view||!plan||aspect<.25){
            for(auto v:p.mesh)emit(v);
            return;
        }
        auto neg=[](Vec3 v){return Vec3{-v.x,-v.y,-v.z};};
        float h=view->tanH*1.02f,k=float(h/aspect);
        Plane planes[]={{*view,view->right,h,a,b,c,d},{*view,neg(view->right),h,a,b,c,d},
                        {*view,view->up,k,a,b,c,d},{*view,neg(view->up),k,a,b,c,d}};
        for(const auto& cluster:plan->clusters){
            bool hidden=false;
            for(auto& plane:planes)if(plane.outside(cluster)){hidden=true;break;}
            if(!hidden)for(size_t i=cluster.first;i<cluster.end;++i)emit(p.mesh[i]);
        }
    }
};
}
std::vector<uint16_t> cockpit::handIndices(){
    using namespace pilot::scan;
    static_assert(count<=65536,"Hand indices must fit uint16_t");
    std::vector<uint16_t> result;
    result.reserve(6*faces);
    for(bool mirror:{false,true})for(const auto& face:model().face){
        result.push_back(face[0]);
        result.push_back(face[mirror?2:1]);
        result.push_back(face[mirror?1:2]);
    }
    return result;
}

void scoopSurface(Vec3& pivot,Vec3& axis,float& angle){
    pivot=cockpit::packed(cockpit::intakePivot());
    axis=cockpit::packed(cockpit::intakeAxis());
    angle=float(cockpit::intakeAngle);
}
void drawCockpitSection(Mesh& m,const Flight& f,const Controls& c,Axis head,bool cutaway,soaring::Sun sun,const ViewCam* view,double aspect,int section,ArmCache* hands,cockpit::HandRanges* ranges){
    if(f.isGrob()){grob::cabin::draw(m,f,c,head,sun,section);return;}
    using namespace cockpit;
    const auto& rig=asset();
    static const auto plans=[]{
        std::vector<PartPlan> result;
        for(const auto& part:asset().parts)result.emplace_back(part);
        return result;
    }();
    // The column tracks the pilot directly. Slower mechanical linkages and
    // coordinated pedals track the actual simulated deflections, including
    // in replay. A stationary preflight pose uses the requested controls.
    Linkage link{c.stick,c.pull,c.trim,c.brake,double(c.flap),c.rudder,c.gear};
    link.instruments(f);
    if(f.time>0){
        link.brake=f.surfaces.brake;
        link.gear=f.surfaces.gear;
        link.flap=f.surfaces.flap/ship::flapAngle(1);
        link.rudder=f.surfaces.rudder/ship::rudder(1.);
    }
    link.pilotPose(f.pilot);
    P key{sun.x,sun.y,sun.z};
    pilot::Lighting lighting{{key.dot(f.right),key.dot(f.forward),key.dot(f.up)},{f.right,f.forward,f.up,{}}};
    Model model{m,{f.right,f.forward,f.up,{}},f.pilot,sun,view,aspect};
    model.world.offset=model.world.vector(head)*-1;
    // Fixed fittings, deforming clothing, then animated hands and glass.
    // Section -1 is the single-threaded reference for stills and tests.
    static const size_t clothing=std::find_if(rig.parts.begin(),rig.parts.end(),
        [](const Part& p){return isDenim(p.joint);})-rig.parts.begin();
    static const size_t acrylic=std::find_if(rig.parts.begin(),rig.parts.end(),
        [](const Part& p){return p.joint==glazing;})-rig.parts.begin();
    const size_t edges[]={0,clothing,acrylic,rig.parts.size()};
    size_t begin=section<0?0:edges[section],end=section<0?rig.parts.size():edges[section+1];
    if(cutaway)begin=std::max(begin,rig.fasciaEnd);
    const auto handCount=ranges?2*pilot::scan::count:6*pilot::scan::faces;
    size_t required=m.size()+((begin<=acrylic&&acrylic<end)?handCount+9000:0);
    for(size_t i=begin;i<end;++i)required+=rig.parts[i].mesh.size();
    if(m.capacity()<required)m.reserve(required+4096);
    for(size_t i=begin;i<end;++i){
        const auto& part=rig.parts[i];
        if(part.joint==glazing){
            thread_local Part tuft{"Yaw string",fixed,{},{}};
            tuft.mesh.clear();yarn(tuft,f);
            if(hands&&!*hands)*hands=std::make_shared<pilot::Scratch>();
            unsigned first=ranges?ranges->used:0;
            const auto& arms=occupant(link,f.pilot,&lighting,hands?**hands:pilot::standaloneScratch(),ranges);
            if(ranges)for(unsigned n=first;n<ranges->used;n++)ranges->spans[n].first+=m.size();
            model.draw(arms,link);model.draw(tuft,link);
        }
        model.draw(part,link,&plans[i]);
    }
}

void drawCockpit(Mesh& m,const Flight& f,const Controls& c,Axis head,bool cutaway,soaring::Sun sun,const ViewCam* view,double aspect){
    drawCockpitSection(m,f,c,head,cutaway,sun,view,aspect,-1);
}

void drawCockpit(Mesh& m,const Flight& f,const Controls& c,Axis head,bool cutaway,soaring::Sun sun){
    drawCockpit(m,f,c,head,cutaway,sun,nullptr,0);
}
