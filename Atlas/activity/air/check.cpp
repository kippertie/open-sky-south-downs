// Geometry in local metres, before any loss of precision from chart coordinates.
#include "AirExhibit.hpp"
#include <iostream>
using namespace airside;
size_t triangles=0,flat=0,bad=0;
static void check(const Mesh& m,int item,int tier){
    for(size_t i=0;i<m.size();i+=3){
        ++triangles;
        for(int j=0;j<3;++j){
            auto v=m[i+j];
            if(!std::isfinite(v.p.x+v.p.y+v.p.z+v.c.x+v.c.y+v.c.z+v.n.x+v.n.y+v.n.z+v.kind))++bad;
        }
        auto u=xyz(m[i].p),v=xyz(m[i+1].p),w=xyz(m[i+2].p);
        if((v-u).cross(w-u).length()<1.e-10&&++flat<=20){
            std::cout<<item<<" tier "<<tier<<" face "<<i/3;
            for(auto p:{u,v,w})std::cout<<"  "<<p.x<<" "<<p.y<<" "<<p.z;
            std::cout<<"\n";
        }
    }
}
int main(){
    Mesh m;
    for(int tier:{2,1,0})for(int k=0;k<18;k++){
        m.clear();
        if(!airshow::draw(m,k,k>=12?16493+(k-12)%3*761:7361+(k<8?k/2:k)*761,.206,tier))return 1;
        check(m,k,tier);
    }
    Mesh glass;
    size_t sweeps=0;
    using namespace commercial;
    for(int pose=0;pose<=24;pose++){
        // Sample the full extension, including both limits of travel.
        double phase=pose/24.;
        for(int tier:{2,1,0}){
            for(int family=0;family<Families;++family){
                m.clear();
                Shape model{m,Frame{{},.0}};
                model.enamel=true;
                auto d=plans[family];
                Geometry{model,{Family(family),phase,phase,phase*1.27,38560+unsigned(pose)},tier,red}.draw();
                check(m,100+family,tier);
                double bottom=100.,span=-1.;
                for(auto v:m){bottom=std::min(bottom,double(v.p.z));span=std::max(span,std::abs(double(v.p.x)));}
                if(phase==1.&&tier>0&&std::abs(bottom+d.datum)>.001){std::cerr<<family<<" wheel datum "<<bottom+d.datum<<"\n";++bad;}
                if(bottom<-d.datum-.01||span<d.span*.47||span>d.span*.53)++bad;
                sweeps++;
            }
            for(int item:{0,1,8,9,10,11}){
                m.clear();glass.clear();
                Shape shape{m,Frame{{},phase,.13*phase,.47*phase}};
                shape.enamel=true;
                shape.viewer={16.*cos(2*pi*phase),16.*sin(2*pi*phase),6.};
                if(tier==2)shape.glazing=&glass;
                if(item==0)tourer(shape,tier,red,phase*2*pi);
                else if(item==1)robin(shape,tier,red,phase*2*pi,.38*phase,.37*(phase-.5),true,.8*(phase-.5),true,2200.);
                else {
                    shape.parkedCanopy=tier==2&&item>=10;
                    sailplane(shape,tier,red,item>=10,item>8,item>=10,item==11);
                }
                check(m,item,tier);check(glass,item+200,tier);
                if(tier==2&&glass.empty())++bad;
                sweeps++;
            }
        }
    }
    // The wheel centres and the dropped tip must meet the supporting surface
    // independently of hillside, parked side and aircraft heading.
    double residual=0;
    for(bool trainer:{false,true})for(double s:{-1.,1.})for(int k=0;k<25;++k){
        auto terrain=[&](double x,double y){return .059*x-.036*y+.071*std::sin(x*.58);};
        auto f=standby::fit(Frame{{0.,0.,.608},k*.29},trainer,s,terrain);
        for(auto p:{standby::mainContact,standby::tailContact,standby::wingContact(trainer,s)}){
            auto q=f.at(p);
            residual=std::max(residual,std::abs(q.z-terrain(q.x,q.y)));
        }
    }
    std::cout<<sweeps<<" moving poses, maximum parked gap "<<residual*1.e3<<" mm\n";
    if(residual>.0001)++bad;
    std::cout<<triangles<<" triangles, "<<flat<<" collapsed, "<<bad<<" nonfinite\n";
    return flat||bad?2:0;
}

