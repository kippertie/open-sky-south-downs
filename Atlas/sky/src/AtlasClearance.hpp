#pragma once
// Included in reach. Exact door and threshold clearance against survey
// footprints. The 2 m texture smooths across narrow alleys and party walls.
// A small immutable index lets the house and garden passes ask the same
// question without rasterising any additional terrain channels.
struct FrontIndex {
    static constexpr int bins=20;
    struct Wall {float x,y,c,s,l,w;};
    struct Link {int next;uint16_t wall;};
    std::vector<Wall> forms;
    std::vector<Link> links;
    std::array<int,bins*bins> start{};
    void clear(){
        start.fill(-1);links.clear();forms.clear();
    }
    static int bin(float x){return std::clamp(int(x*(1.f/30.f)),0,bins-1);}
    void add(float x,float y,float c,float s,float l,float w,float hx,float hy){
        if(l<.28f||w<.34f)return;
        auto k=uint16_t(forms.size());
        forms.push_back({x,y,c,s,l,w});
        // Include diagonally rotated corners and a margin for short
        // vegetation, not just the centre of the wall.
        for(int j=bin(y-hy-2.81f);j<=bin(y+hy+2.81f);++j)
            for(int i=bin(x-hx-2.81f);i<=bin(x+hx+2.81f);++i){
                auto& a=start[j*bins+i];
                links.push_back({a,k});a=int(links.size())-1;
            }
    }
    bool foliage(float px,float py,float radius)const{
        if(links.empty())return true;
        for(int k=start[bin(py)*bins+bin(px)];k>=0;k=links[k].next){
            const auto& v=forms[links[k].wall];
            float dx=px-v.x,dy=py-v.y;
            float a=std::max(0.f,std::abs(dx*v.c+dy*v.s)-v.l);
            float b=std::max(0.f,std::abs(dy*v.c-dx*v.s)-v.w);
            if(a*a+b*b<radius*radius)return false;
        }
        return true;
    }
    bool inWall(float ownerX,float ownerY,float px,float py,float extra)const{
        if(links.empty())return false;
        for(int k=start[bin(py)*bins+bin(px)];k>=0;k=links[k].next){
            auto& v=forms[links[k].wall];
            float dx=px-v.x,dy=py-v.y;
            if(std::abs(dx*v.c+dy*v.s)<v.l+extra&&std::abs(dy*v.c-dx*v.s)<v.w+extra){
                if(std::abs(v.x-ownerX)>.091f||std::abs(v.y-ownerY)>.091f)return true;
            }
        }
        return false;
    }
};
