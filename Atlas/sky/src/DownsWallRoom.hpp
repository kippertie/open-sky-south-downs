#pragma once
// Inside ridge. The South Downs map is built as a single scene. Index its
// resolved houses and mapped lines just for the duration of the close pass.
struct DownsWallRoom {
    static constexpr int nx=400,ny=150;
    struct Obstacle { XY p,u; float half,depth; const House* owner; int next; };
    std::vector<int> first;
    std::vector<Obstacle> items;
    static int col(float x){return std::clamp(int(x/60.f),0,nx-1);}
    static int row(float y){return std::clamp(int(y/60.f),0,ny-1);}

    explicit DownsWallRoom(const Map& map):first(nx*ny,-1){
        auto add=[&](XY p,XY u,float a,float b,const House* h){
            float x=std::abs(u.x)*a+std::abs(u.y)*b+1.6f;
            float y=std::abs(u.y)*a+std::abs(u.x)*b+1.6f;
            for(int j=row(p.y-y);j<=row(p.y+y);++j)
                for(int i=col(p.x-x);i<=col(p.x+x);++i){
                    int& slot=first[j*nx+i];
                    items.push_back({p,u,a,b,h,slot});
                    slot=int(items.size())-1;
                }
        };
        for(auto& h:map.houses)add(h.p,h.u,h.l*.5f,h.w*.5f,&h);
        map.segments([&](const Way& way,XY a,XY b){
            auto delta=b-a;
            float length=delta.length();
            if(length<.11f)return;
            float half=.5f*way.width;
            if(way.kind==Hedge||way.kind==Fence)half=std::max(half,.18f);
            else half=std::max(half,.47f)+.154f;
            add((a+b)*.5f,delta*(1.f/length),.5f*length,half,nullptr);
        });
    }
    bool free(const House& h,XY p,float r)const{
        if(airdrome::keepClear(p.x,p.y)||airdrome::onStand(p.x,p.y))return false;
        for(int j=first[row(p.y)*nx+col(p.x)];j>=0;j=items[j].next){
            const Obstacle& a=items[j];
            if(a.owner==&h)continue;
            XY d=p-a.p;
            if(std::abs(d.dot(a.u))<a.half+r+.14f&&std::abs(d.dot(a.u.left()))<a.depth+r+.14f)
                return false;
        }
        return true;
    }
};
