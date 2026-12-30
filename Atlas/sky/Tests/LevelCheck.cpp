// Compare production geometry with its own close model, in the same pose,
// at a fixed physical scale. No auto-framing or averaging of different seeds.
#include "Exhibit.hpp"
#include <cmath>
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <array>
#include <chrono>
using namespace exhibit;
namespace {
constexpr int N=168;
struct Plate{
    std::array<unsigned char,N*N> mark{};
    V x,y,centre;
    static double edge(V a,V b,V c){return (b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y);}
    void face(V p,V q,V r){
        double w=edge(p,q,r);
        if(std::abs(w)<1.e-7)return;
        if(w<0.)std::swap(q,r);
        int ymin=std::max(0,int(std::ceil(std::min({p.y,q.y,r.y}))));
        int ymax=std::min(N-1,int(std::floor(std::max({p.y,q.y,r.y}))));
        for(int j=ymin;j<=ymax;++j){
            double a=1e9,b=-1.e9;
            auto cross=[&](V u,V v){
                if((j>=u.y)==(j>=v.y))return;
                auto x=u.x+(v.x-u.x)*(j-u.y)/(v.y-u.y);
                a=std::min(a,x);b=std::max(b,x);
            };
            cross(p,q);cross(q,r);cross(r,p);
            int left=std::max(0,int(std::ceil(a))),right=std::min(N-1,int(std::floor(b)));
            if(left<=right)std::fill_n(mark.begin()+N*j+left,right-left+1,1);
        }
    }
    void paint(const Mesh& m,bool water){
        mark.fill(0);
        for(size_t i=0;i<m.size();i+=3){
            auto point=[&](int k){
                V p=vec(m[i+k].p);
                if(water)p.z=std::max(0.,p.z);
                p=p-centre;
                return V{p.dot(x)+.5*N,p.dot(y)+.5*N,0.};
            };
            if(water&&m[i].p.z<0&&m[i+1].p.z<0&&m[i+2].p.z<0)continue;
            face(point(0),point(1),point(2));
        }
    }
    double overlap(const Plate& other)const{
        int together=0,any=0;
        for(int i=0;i<N*N;i++){together+=mark[i]&other.mark[i];any+=mark[i]|other.mark[i];}
        return any?together/double(any):0.;
    }
};
}
int main(int argc,char**argv){
    if(argc!=3)return 1;
    std::ifstream poses(argv[1]);std::ofstream out(argv[2]);
    if(!out||!poses)return 2;
    out<<"view,triangles,degenerate,ms,length,width,height,minZ,maxZ,relativeSize,profile,front,oblique,above,mean,transition\n";
    std::array<Plate,4> reference,previous;
    std::string line,key;
    int total=0,subjects=0,largest=0;
    double full=0;
    Mesh m;
    while(std::getline(poses,line)){
        if(line.empty()||line.front()=='#')continue;
        Specimen s;
        if(!s.parse(line))return 3;
        auto prefix=s.id.substr(0,std::min(s.id.rfind("-L"),s.id.rfind("-distance-")));
        bool initial=prefix!=key;
        m.clear();
        auto time=std::chrono::steady_clock::now();
        if(!subject(s,m)||m.size()<3||m.size()%3){std::cerr<<s.id<<" empty mesh\n";return 4;}
        double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-time).count();
        Box box;
        int count=0;
        for(auto& v:m){
            if(!std::isfinite(v.p.x+v.p.y+v.p.z+v.c.x+v.c.y+v.c.z+v.n.x+v.n.y+v.n.z+v.kind))return 5;
            box.insert(v.p);
        }
        for(size_t i=0;i<m.size();i+=3){
            auto p=vec(m[i].p),u=vec(m[i+1].p)-p,v=vec(m[i+2].p)-p;
            if(u.cross(v).length()<1.e-10)++count;
        }
        auto size=box.extent();
        if(!(size.length()>.0&&size.length()<600.))return 6;
        if(initial){key=prefix;full=size.length();++subjects;}
        out<<s.id<<','<<m.size()/3<<','<<count<<','<<std::fixed<<std::setprecision(6)<<ms<<','<<size.x<<','<<size.y<<','<<size.z<<','<<box.lo.z<<','<<box.hi.z<<','<<size.length()/full;
        double mean=0,transition=0;
        for(int j=0;j<4;++j){
            Plate q;
            if(initial){
                const double az[]={90,0,33,71},alt[]={5,8,28,75};
                double a=az[j]*M_PI/180.,b=alt[j]*M_PI/180.;
                double scale=.90*N/full;
                V axis{std::cos(a),std::sin(a),0.};
                q.x=V{-axis.y,axis.x,0.}*scale;
                q.y=(V{0.,0.,std::cos(b)}-axis*std::sin(b))*scale;
                q.centre=vec(box.centre());
            }else{q.x=reference[j].x;q.y=reference[j].y;q.centre=reference[j].centre;}
            q.paint(m,s.stage==2||s.stage==5);
            if(initial)reference[j]=q;
            double overlap=q.overlap(reference[j]);mean+=overlap;
            transition+=initial?1.:q.overlap(previous[j]);
            out<<','<<overlap;
            previous[j]=q;
        }
        out<<','<<mean*.25<<','<<transition*.25<<'\n';
        largest=std::max(largest,int(m.size()/3));++total;
    }
    std::cout<<subjects<<" poses, "<<total<<" meshes, "<<largest<<" faces in largest\n";
    return total>0&&out?0:7;
}
