#pragma once
// Included inside xcstreets. A path can run well back from the kerb or
// turn into an estate. Keep its mapped line even where the road bends.
// © OpenStreetMap contributors under ODbL 1.0.
struct MappedWalks {
    struct Section {
        XY p,q,f;
        float length,half;
        reach::WalkLink source;
    };
    const reach::Page& t;
    const Land& land;
    static constexpr int cells=24;
    struct Ref {unsigned id;int next;};
    std::array<int,cells*cells> heads{};
    std::vector<Section> lines;
    std::vector<Ref> refs;
    XY origin;
    static int bin(float x){return std::clamp(int(x/25.f),0,cells-1);}
    MappedWalks(const reach::Page& page,const Land& surface):t(page),land(surface),origin{float(t.x),float(t.y)}{
        if(t.core||!t.paving.n)return;
        bool air=airdrome::tile(t.x,t.y);
        lines.reserve(t.paving.n);
        refs.reserve(3*t.paving.n);
        for(unsigned i=0;i<t.paving.n;++i){
            auto s=t.paving[i];
            XY a{s.ax*.02f,s.ay*.02f},b{s.bx*.02f,s.by*.02f};
            float d=(b-a).length(),w=.01f*s.half;
            if(d<.051f||d>8.01f||w<.47f||w>1.92f||!s.use()||
               std::min({a.x,a.y,b.x,b.y})< -12.f||std::max({a.x,a.y,b.x,b.y})>612.f||
               std::max(std::abs(s.start),std::abs(s.end))*w>.49f*d*100.f)continue;
            bool safe=true;
            for(float z:{.08f,.5f,.92f}){
                XY p=a+(b-a)*z,q=p+origin;
                if(air&&(airdrome::keepClear(q.x,q.y)||airdrome::onStand(q.x,q.y))){safe=false;break;}
                if(p.x<0||p.y<0||p.x>=600||p.y>=600)continue;
                auto cell=t.at(q.x,q.y);
                int road=(cell>>8)&255;
                if((cell&255)<133||(cell>>31)||road==104||road==225||road==210||
                   !t.fronts.foliage(p.x,p.y,.045f)){safe=false;break;}
            }
            if(!safe)continue;
            auto id=unsigned(lines.size());
            lines.push_back({a,b,(b-a)*(1.f/d),d,w,s});
            for(int y=bin(std::min(a.y,b.y)-6);y<=bin(std::max(a.y,b.y)+6);++y)
                for(int x=bin(std::min(a.x,b.x)-6);x<=bin(std::max(a.x,b.x)+6);++x){
                    auto& h=heads[y*cells+x];
                    refs.push_back({id,h});h=int(refs.size());
                }
        }
    }
    struct Edge { bool dropped=false,detached=false; };
    Edge edge(XY world,XY axis,XY out)const{
        Edge state;
        if(lines.empty())return state;
        XY p=world-origin;
        float near=5.25f;
        for(int k=heads[bin(p.y)*cells+bin(p.x)];k;k=refs[k-1].next){
            auto& s=lines[refs[k-1].id];
            XY shift=s.p-p;
            shift=shift+s.f*std::clamp(-shift.dot(s.f),0.f,s.length);
            if(s.source.use()==2){
                if(shift.dot(shift)<3.17f)state.dropped=true;
                continue;
            }
            float d=out.dot(shift);
            if(d<.12f||d>near||std::abs(s.f.dot(axis))<.71f||std::abs(shift.dot(axis))>1.45f)continue;
            near=d;
            // Let the mapped strip carry the whole pavement. Keeping
            // a second ribbon alongside it creates a squared-off tongue
            // of paving wherever the footway bends away from the kerb.
            state.detached=d>.18f;
        }
        return state;
    }
    size_t draw(Mesh& dst)const{
        size_t count=0;
        for(auto& s:lines){
            const auto& m=s.source;
            bool crossing=m.use()==2;
            auto kind=m.surface();
            XY a=origin+s.p;
            float tone=.895f+.14f*grain(m.seed+5831);
            Vec3 colour=kind==2?Vec3{.423f,.414f,.389f}:kind==3?Vec3{.537f,.476f,.414f}:
                   kind==1?Vec3{.566f,.546f,.505f}:Vec3{.505f,.492f,.466f};
            // Below the existing kerb, road and driveway. Only paths
            // explicitly marked as zebra crossings can paint road stripes.
            xcgardens::strip(dst,t,land,a,s.f,s.half,s.length,kind>=2?10.f:6.f,
                    ridge::scaled(colour,tone),.023f+.003f*grain(m.seed+28),
                    .01f*m.end*s.half,.01f*m.start*s.half,.01f*m.run);
            ++count;
            if(!crossing||!m.zebra())continue;
            for(float u=-std::fmod(.01f*m.run,1.08f);u<s.length;u+=1.08f){
                float begin=std::max(0.f,u),end=std::min(s.length,u+.49f);
                if(end-begin<.041f)continue;
                auto mid=a+s.f*((begin+end)*.5f);
                int road=(t.at(mid.x,mid.y)>>8)&255;
                if(road!=155&&road!=206&&road!=246)continue;
                xcgardens::strip(dst,t,land,a+s.f*begin,s.f,s.half,end-begin,10,{.836f,.82f,.756f},.082f);
            }
        }
        return count;
    }
};
