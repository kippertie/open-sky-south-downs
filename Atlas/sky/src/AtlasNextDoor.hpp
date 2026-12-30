#pragma once
// Individual garden choices can leave the long side between two doors
// undecided. Follow the shared wall forward when two adjacent houses
// imply the same narrow boundary. Keep mapped and surveyed openings.
inline void Designer::lineOfFronts(const std::vector<Lot>& lots){
    if(lots.size()<2||field)return;
    struct Tip {XY p;const Lot* home;};
    std::vector<Tip> side;
    side.reserve(lots.size());
    auto eligible=[&](const Lot& p){
        return p.active&&p.width>=3.78f&&p.width<14.85f&&p.depth>3.41f&&
               p.edge>4.7f&&p.edge<21.f;
    };
    auto wall=[](const Lot& p){return p.centre-p.u.left()*(.5f*p.depth);};
    for(auto& p:lots)if(eligible(p))
        side.push_back({wall(p)-p.u*(.5f*p.width),&p});
    if(side.empty())return;
    std::sort(side.begin(),side.end(),[](const Tip& a,const Tip& b){
        if(a.p.x!=b.p.x)return a.p.x<b.p.x;
        if(a.p.y!=b.p.y)return a.p.y<b.p.y;
        return a.home->seed<b.home->seed;
    });
    size_t first=dst.size(),prior=limit;
    size_t cap=3*std::min<size_t>(lots.size()*12u,entry.tier==3?4550u:entry.tier==2?2830u:1510u);
    limit=first+cap;
    for(auto& a:lots){
        if(dst.size()+255>=limit)break;
        if(!eligible(a))continue;
        XY start=wall(a)+a.u*(.5f*a.width);
        auto it=std::lower_bound(side.begin(),side.end(),start.x-3.7f,[](const Tip& t,float v){return t.p.x<v;});
        auto best=side.end();float dist=12.87f;
        for(;it!=side.end()&&it->p.x<start.x+3.7f;++it){
            auto& b=*it->home;
            if(&b==&a||a.u.dot(b.u)<.981f)continue;
            auto delta=it->p-start;
            float d=delta.dot(delta);
            if(d>dist||std::abs(delta.dot(a.u.left()))>2.8f)continue;
            float gap=delta.dot((a.u+b.u)*.5f);
            if(gap<-.48f||gap>2.84f)continue;
            best=it;dist=d;
        }
        if(best==side.end())continue;
        auto& b=*best->home;
        XY u=a.u+b.u;u=u*(1.f/u.length());
        XY f=u.left()*-1.f;
        float advance=(best->p-start).dot(f);
        float gap=(best->p-start).dot(u);
        uint32_t seed=(a.seed*1217u)^(b.seed*997u);
        float front=1.17f+.30f*grain(seed+21);
        float length=std::min({a.edge,b.edge+advance,15.4f})-std::max(advance,0.f)-front-1.99f;
        if(length<1.66f)continue;
        XY base=(start+best->p)*.5f+f*(front+.5f*std::abs(advance));
        // Require room for the approach to each of the two independent doors.
        auto clearDoor=[&](const Lot& p){
            float x=p.radius?p.offset:p.door;
            float d=std::abs((base-wall(p)).dot(p.u)-x);
            return d>std::max(.58f,std::abs(p.radius))+.49f;
        };
        if(!inside(base,1.66f)||!clearDoor(a)||!clearDoor(b))continue;
        int n=std::max(4,int(std::ceil(length/.56f)));
        int evidence=0,passed=0;
        float sum=0.f,reach=0.f,last=ground(base);
        for(int i=0;i<=n;++i){
            float d=length*i/n;
            XY p=base+f*d;
            if(!inside(p,1.66f)||!free(p,true)||!free(p-u*.45f,true)||!free(p+u*.45f,true)||
               cover(p)>5||xcfootways::near(t,entry,p,.91f)||xcfootways::pathNear(t,entry,p,.52f))break;
            float z=ground(p);
            if(std::abs(z-last)>.223f)break;
            int k=t.native?t.native->blocker(int(p.x-t.x-.5f),int(p.y-t.y-.5f)):-1;
            if(k>=4&&k<=18){sum+=k*.125f;++evidence;}
            ++passed;reach=d;last=z;
        }
        if(reach<1.55f||reach<length*.74f)continue;
        bool observed=evidence>=3&&evidence*2>=passed;
        // Only infer an unobserved edge at a party wall. Preserve open
        // estates and shared front gardens. Wider gaps need height evidence.
        if(!observed&&(gap>.81f||std::abs(advance)>1.76f||grain(seed+121)>.73f))continue;
        frontage(seed,base,f,reach,observed,observed?sum/evidence:0.f);
#ifdef ATLAS_TRACE_NEIGHBOURS
        std::fprintf(stderr,"Adjacent %.2f %.2f %.5f %.5f %.2f %.2f %d %u\n",
                     base.x+502000.f,base.y+108000.f,f.x,f.y,reach,gap,int(observed),seed);
#endif
        ++count.sharedFronts;
        if(observed)++count.sharedMeasured;
    }
    limit=prior+dst.size()-first;
}
