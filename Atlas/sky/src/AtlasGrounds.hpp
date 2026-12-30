#pragma once
// Included in xcgardens. The reserved plan and the terrain remain the
// authority where the driveway linework and the model disagree.
inline void Designer::grounds(){
    if(!t.plots||limit<=dst.size()+75)return;
    const auto& src=*t.plots;
    auto location=[&](reach::PlotInfo::Mark q){
        return XY{t.x+.1f*(int(q.x)-300),t.y+.1f*(int(q.y)-300)};
    };
    auto key=[&](XY p){
        return uint32_t(std::lround(p.x*9.f))*31657u+uint32_t(std::lround(p.y*11.f))*8971u;
    };
    auto terrain=[&](XY p){
        // The eventual triangles are clipped to this page at the seam.
        if(airside(p))return false;
        if(!inside(p,.1f))return true;
        int i=t.cell(p.x,p.y),k=t.source[reach::texels+i];
        if(k==104||k==138||k>155||t.source[i]<142||t.source[2*reach::texels+i]||
           (t.pasture[i]&255)||exclusions.covers(p.x,p.y,xc::places::Solid,.06f))return false;
        int bit=600*int(p.y-t.y)+int(p.x-t.x);
        if(!reserved.empty()&&(reserved[bit/64]&(uint64_t{1}<<(bit%64)))&&!atDrive(p))return false;
        if(!inside(p,4.f)&&!t.built.empty()&&t.built[i].roof>85)return false;
        return true;
    };
    // Doors and roads must stay clear even after the available triangle
    // allowance is spent. Preserve the whole usable driveway as an
    // exclusion. The existing road surface supplies the more distant part.
    size_t driveLimit=dst.size()+(limit-dst.size())*31/100;
    for(int i=0;i<src.drives;++i){
        auto v=src[i];auto p=location(v);
        float l=v.run(),h=v.half();
        XY f{std::cos(v.angleRad()),std::sin(v.angleRad())};
        auto side=f.left()*(h*.71f);
        float reach=std::max(h,.5f*l);
        if(!inside(p,-reach*1.45f))continue;
        auto cross=[&](XY a){return terrain(a)&&terrain(a-side)&&terrain(a+side);};
        if(!cross(p))continue;
        float a=.5f*l,b=a;
        while(a>.04f&&!cross(p-f*a))a-=.477f;
        while(b>.04f&&!cross(p+f*b))b-=.477f;
        a=std::max(0.f,a);b=std::max(0.f,b);
        if(a+b<.36f||!cross(p-f*(a*.53f))||!cross(p+f*(b*.53f)))continue;
        if(inside(p,.15f)&&!atDrive(p))++count.mappedDrives;
        float ext=std::min(.28f,.12f*(a+b));
        if(dst.size()+171<driveLimit){
            // Avoid overpainting a service road where the two sources
            // agree and the type of surfacing was never recorded.
            bool same=!v.material()&&inside(p,.1f)&&(road(t,p)==155||road(t,p)==64);
            if(!same){
                Vec3 surface=v.material()==1?Vec3{.433f,.413f,.386f}:
                             v.material()==2?Vec3{.558f,.514f,.437f}:
                             v.material()==3?Vec3{.439f,.368f,.283f}:Vec3{.492f,.459f,.399f};
                float factor=.95f+.061f*std::cos(p.x*.023f+p.y*.032f);
                strip(dst,t,land,p-f*(a+ext),f,h,a+b+2.f*ext,v.material()==1?10.f:9.f,
                      ridge::scaled(surface,factor),.041f+.006f*(i%2));
            }
        }
        reserve(p-f*(a+ext),f,h,a+b+2.f*ext,true);
    }
    int first=src.drives+src.doors;
    for(int k=0;k<src.gates;++k){
        auto p=location(src[first+k]);
        if(!inside(p,1.35f)||airside(p)||t.pitches.occupied(p.x,p.y,1.65f))continue;
        // Mark the ground opening even when the physical gate has
        // already been supplied by the path network.
        ++count.mappedGates;
        if(!atDrive(p)){
            reserve(p-XY{.69f,0},{1,0},.69f,1.38f);
            continue;
        }
        if(dst.size()+117>=driveLimit)continue;
        float distance=9.f;XY axis{};float width=0;
        src.within(0,src.drives,p.x-t.x,p.y-t.y,7.f,[&](reach::PlotInfo::Mark v){
            XY f{std::cos(v.angleRad()),std::sin(v.angleRad())};
            XY delta=p-location(v);
            float d=std::abs(delta.dot(f.left()))+.57f*std::max(0.f,std::abs(delta.dot(f))-.5f*v.run());
            if(d<distance){distance=d;axis=f;width=v.half();}
        });
        if(distance<.79f)posts(p,axis,width,key(p)+1388);
    }
    first+=src.gates;
    int trees=std::min(plantLimit/5,99);
    auto treeLimit=dst.size()+(limit-dst.size())/9;
    for(int k=0;k<src.trees&&count.mappedTrees<trees&&dst.size()<treeLimit;++k){
        auto p=location(src[first+k]);
        // Retain the existing canopy where measured trees already grow.
        // A tagged root on a bare patch can fill a missing garden crown.
        if(airside(p)||!free(p,true)||cover(p)>=3)continue;
        auto seed=key(p);
        float h=3.67f+4.14f*grain(seed+253);
        float radius=.37f*h;
        XY a{radius,0},b{0,radius};
        if(!free(p+a)||!free(p-a)||!free(p+b)||!free(p-b)||
           cover(p+a)>5||cover(p-a)>5||cover(p+b)>5||cover(p-b)>5)continue;
        int before=count.plants;
        plant(p,h,seed);
        if(count.plants>before){
            reserve(p-XY{.74f,0},{1,0},.74f,1.48f);
            ++count.mappedTrees;
        }
    }
}


// Tiny mapped parking courts missed by the older 5 m occupancy raster.
// Occupy the short axis of elongated bays. Reject any suggestion which
// crosses a tagged driveway, occupied space, garden or public path.
inline void Designer::bays(){
    if(t.groundUse.empty()||count.cars>=carLimit||dst.size()>=limit)return;
    int n=entry.tier==3?13:entry.tier==2?9:4;
    if(std::find(t.groundUse.begin(),t.groundUse.end(),10)==t.groundUse.end())return;
    auto mark=[&](XY p){return t.plotKind(t.cell(p.x,p.y))==10;};
    // Use separate phases across the block, so the first large parking
    // area does not spend the whole budget for smaller streets beyond.
    for(int j=0;j<118&&count.stalls<n;++j){
        int row=(37*j+61)%118;
        for(int i=1;i<119&&count.stalls<n;++i){
            XY p{t.x+2.5f+5*i,t.y+7.5f+5*row};
            if(airside(p)||!mark(p)||cover(p)>=4||!free(p,true,true))continue;
            uint32_t key=grove::hashAt(int(p.x),int(p.y));
            if(grain(key+9)>.68f)continue;
            // An adjacent old stall is protected even if its parked
            // car happens to be absent this time.
            bool occupied=false;
            for(int b=-1;b<=1;++b)for(int a=-1;a<=1;++a){
                int k=t.source[3*reach::texels+124*(3+row+b)+i+a+2];
                if((k&192)==64)occupied=true;
            }
            if(occupied)continue;
            float x=0,y=0,xx=0,xy=0,yy=0,k=0;
            for(int b=-5;b<=5;++b)for(int a=-5;a<=5;++a){
                XY q=p+XY{a*2.f,b*2.f};
                if(!inside(q,.35f)||!mark(q))continue;
                x+=a;y+=b;xx+=a*a;xy+=a*b;yy+=b*b;++k;
            }
            if(k<3.f)continue;
            xx-=x*x/k;yy-=y*y/k;xy-=x*y/k;
            float angle=.5f*std::atan2(2.f*xy,xx-yy);
            XY along{std::cos(angle),std::sin(angle)};
            auto attempt=[&](XY f){
                if(!mark(p+f*2.33f)||!mark(p-f*2.33f))return false;
                int before=count.cars;
                park(p,f,key,true);
                return count.cars!=before;
            };
            if(!attempt(along.left()))attempt(along);
            if(count.cars>=carLimit||dst.size()>=limit)return;
        }
    }
}
