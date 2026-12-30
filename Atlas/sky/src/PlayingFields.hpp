#pragma once
// Included inside reach. Retain only the fitted ground, across every
// intersected 600 m page. A game can cease, but a court cannot turn into
// a domestic plot or a shrub bed when the players go home.
struct PlayingField {
    int id;
    float x,y,c,s,w,d;
    bool round;
    bool covers(float px,float py,float margin)const{
        float dx=px-x,dy=py-y;
        float a=std::abs(c*dx-s*dy),b=std::abs(s*dx+c*dy);
        float l=w+margin,r=d+margin;
        if(a>=l||b>=r)return false;
        return !round||a*a/(l*l)+b*b/(r*r)<=1.f;
    }
};
struct PlayingFields {
    std::vector<PlayingField> entries;
    struct Block {
        const PlayingField* a=nullptr;
        size_t count=0;
        // A driveway may span an entire small court even when its end
        // probes clear both edges. Test its full oriented rectangle.
        bool crosses(float x,float y,float fx,float fy,float half,float r)const{
            for(size_t i=0;i<count;++i){
                auto& g=a[i];
                float u=g.c*fx-g.s*fy,v=g.s*fx+g.c*fy;
                float l=g.w+.064f,k=g.d+.064f;
                float p=(x-g.x)*g.c-(y-g.y)*g.s,q=(x-g.x)*g.s+(y-g.y)*g.c;
                float A=std::abs(u),B=std::abs(v);
                if(std::abs(p)>l+A*r+B*half||std::abs(q)>k+B*r+A*half||
                   std::abs(u*p+v*q)>r+A*l+B*k||std::abs(v*p-u*q)>half+B*l+A*k)continue;
                if(!g.round)return true;
                // For a cricket oval transform the two long edges and
                // two ends to the unit circle. Include the centre case.
                if(std::abs(u*p+v*q)<=r&&std::abs(v*p-u*q)<=half)return true;
                auto meets=[](float x,float y,float dx,float dy){
                    float t=std::clamp(-(x*dx+y*dy)/std::max(1.e-12f,dx*dx+dy*dy),-1.f,1.f);
                    x+=t*dx;y+=t*dy;
                    return x*x+y*y<=1.f;
                };
                for(float s:{-1.f,1.f})
                    if(meets((p-s*v*half)/l,(q+s*u*half)/k,u*r/l,v*r/k)||
                       meets((p+s*u*r)/l,(q+s*v*r)/k,-v*half/l,u*half/k))return true;
            }
            return false;
        }
        bool occupied(float x,float y,float margin=.33f)const{
            for(size_t i=0;i<count;++i)if(a[i].covers(x,y,margin))return true;
            return false;
        }
    };
    Block find(int id)const{
        auto i=std::lower_bound(entries.begin(),entries.end(),id,
            [](const PlayingField& a,int n){return a.id<n;});
        if(i==entries.end()||i->id!=id)return {};
        auto first=i;
        while(i!=entries.end()&&i->id==id)++i;
        return {&*first,size_t(i-first)};
    }
    bool occupied(float x,float y,float margin)const{
        if(!contains(x,y))return false;
        int id=int((x-west)/600)+int((y-south)/600)*columns;
        return find(id).occupied(x,y,margin);
    }
    void read(const std::string& root){
        std::vector<activity::places::Site> sites;
        std::vector<activity::places::Point> paths;
        entries.clear();
        if(!activity::places::loadSites(root,sites,paths))return;
        for(const auto& r:sites)if(activity::places::sport(r.kind)){
            float c=std::cos(r.bearing),s=std::sin(r.bearing);
            float a=r.width*.5f,b=r.length*.5f;
            // Include planting and parking probes just across a seam.
            float dx=std::abs(c)*a+std::abs(s)*b+5.f;
            float dy=std::abs(s)*a+std::abs(c)*b+5.f;
            int x0=int((r.x-west-dx)/600),x1=int((r.x-west+dx)/600);
            int y0=int((r.y-south-dy)/600),y1=int((r.y-south+dy)/600);
            for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i){
                if(i<0||j<0||i>=columns||j>=rows)continue;
                entries.push_back({i+j*columns,r.x,r.y,c,s,a,b,r.kind==activity::places::Cricket});
            }
        }
        std::stable_sort(entries.begin(),entries.end(),
                         [](const PlayingField& a,const PlayingField& b){return a.id<b.id;});
    }
};
