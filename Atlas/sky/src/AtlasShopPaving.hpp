#pragma once
// Included inside xcgardens. Resolve the edge of the carriageway from
// the same surveyed centreline and half-width as the rendered street.
// A shallow paved apron continues beneath any raised pavement fragments.
inline void Designer::flags(const ridge::House& h,const xcstreets::Index& streets){
    if(dst.size()+240>=limit||h.l>62.f||h.w>40.f)return;
    XY u=h.endAccess()?h.u.left()*float(h.entryEnd):h.u;
    XY f=u.left()*-1.f;
    float width=h.endAccess()?h.w:h.l,thick=h.endAccess()?h.l:h.w;
    XY front=h.p+f*(.5f*thick);
    if(!inside(front,.6f)||width<2.86f)return;
    XY origin{float(t.x),float(t.y)},owner=h.p-origin;
    ridge::Roof roof(h);
    int bays=roof.facadeBays(h,1);
    int bay=roof.doorBay(h,1,0,bays);
    float door=((bay+.5f)/bays-.5f)*width;
    int trades=h.survey.trade();
    bool lounge=trades==ridge::Survey::Pub||trades==ridge::Survey::Hotel;
    // Bound cost in a busy town. Reject the far side of junctions and
    // railway lines. A petrol forecourt or hotel yard needs its own map.
    struct Edge { XY a,d,normal;float len,r; };
    std::vector<Edge> edges;
    XY mid=front-origin;
    for(unsigned i=0;i<streets.count;++i){
        xcstreets::Segment s;
        std::memcpy(&s,streets.bytes+i*sizeof(s),sizeof(s));
        if(s.kind<3||s.kind>8||s.half<1000||s.half>7500)continue;
        XY a{s.ax/32.f,s.ay/32.f},b{s.bx/32.f,s.by/32.f};
        XY k=(a+b)*.5f-mid;
        if(std::abs(k.dot(u))>.51f*width+13.f||k.dot(f)<-10.f||k.dot(f)>26.f)continue;
        float span=(b-a).length();
        if(span<.045f||span>18.1f)continue;
        XY d=(b-a)*(1.f/span);
        auto m=d.left();
        if(m.dot(f)<0)m=m*-1.f;
        if(m.dot(f)<.278f)continue;
        edges.push_back({a,d,m,span,s.half*.001f});
    }
    auto toKerb=[&](float shift){
        XY p=mid+u*shift;
        float best=100.f;
        for(auto& e:edges){
            float dist=((e.a-p).dot(e.normal)-e.r)/f.dot(e.normal);
            if(dist>=best||dist<-.7f)continue;
            float run=(p+f*dist-e.a).dot(e.d);
            if(run<-.65f||run>e.len+.65f)continue;
            best=std::max(0.f,dist);
        }
        if(best>22.f)best=approach(t,p+origin,f);
        return best;
    };
    bool placed=false,joined=false;
    float margin=std::min(.5f*width-.03f,15.6f);
    int strips=std::clamp(int(std::ceil(margin*.73f)),1,13);
    float dx=margin/strips;
    auto seed=roof.key;
    float hue=grain(seed+621);
    Vec3 stone=hue<.28f?Vec3{.486f,.468f,.417f}:hue<.67f?
                Vec3{.495f,.479f,.449f}:Vec3{.533f,.503f,.442f};
    for(int i=0;i<strips&&dst.size()+234<limit;i++){
        float pos=(2*i+1-strips)*dx;
        bool lintel=std::abs(pos-door)<=dx+.44f;
        float reach=toKerb(pos);
        if(reach<.29f)continue;
        bool through=reach<(lounge?5.4f:6.59f);
        if(!through&&!lintel&&reach>8.f)continue;
        auto distance=[&](float x){
            if(!through)return std::min(1.93f,reach-.22f);
            float contact=std::clamp(toKerb(x),reach-2*dx,reach+2*dx);
            return std::clamp(contact-.07f,.18f,7.67f);
        };
        float left=distance(pos-dx),right=distance(pos+dx);
        XY p=front+u*pos;
        float stretch=std::max(left,right);
        bool ok=true;
        for(float side:{-1.f,0.f,1.f}){
            auto start=p+u*(side*std::max(0.f,dx-.24f));
            float end=.5f*((1.f-side)*left+(1.f+side)*right);
            if(!inside(start,.1f)||!inside(start+f*end,.1f)){ok=false;break;}
            float z=ground(start);
            int n=int(std::ceil(end/.71f));
            for(int j=1;j<=n;++j){
                float d=end*j/n;
                XY q=start+f*d,b=q-origin;
                auto k=t.cell(q.x,q.y);
                int way=road(t,q);
                int use=t.plotKind(k);
                if(t.source[k]<142||t.source[2*reach::texels+k]||way==104||way==225||
                   way==210||way==44||airside(q)||use==3||use==7||use==8||
                   t.fronts.inWall(owner.x,owner.y,b.x,b.y,.036f)||
                   exclusions.covers(q.x,q.y,xc::places::Solid,.09f)||
                   std::abs(ground(q)-z)>.25f+.23f*d){ok=false;break;}
            }
            if(!ok)break;
        }
        if(!ok)continue;
        strip(dst,t,land,p-f*.04f,f,dx+.004f,.5f*(left+right)+.04f,10,stone,
              .026f+.003f*grain(seed+112),.5f*(right-left));
        reserve(p,f,dx,stretch);
        placed=true;
        joined|=through&&lintel;
    }
    if(placed)++count.pavedShops;
    if(joined)++count.highStreet;
}


// A shallow doorstep often falls inside the tolerance of the 2 m road
// raster. Intersect the actual road edge, then pave to the footway at
// street level. Never widen a tiny apron into a drive or front garden.
inline void Designer::shortWalk(Lot& plot,XY p,XY f,float& depth,bool measured,bool pavement){
    // A broad raster blocker at a front wall or a hedge near the
    // pavement can hide a genuine gap. For a final walking-width pass
    // use the actual road ribbon and the precise wall outlines instead.
    if(measured&&(!t.dwelling||t.fronts.forms.empty()||plot.width<3.22f||!inside(p,.66f)))return;
    if(dst.size()+96>limit||!inside(p,1.2f)||airside(p))return;
    xcstreets::Index idx(entry);
    if(!idx.count&&!pavement)return;
    float best=100.f,delta=0.f,cosine=1.f;
    int kind=0;
    XY base{float(t.x),float(t.y)},home=plot.centre-base;
    XY front=p-base;
    float half=std::clamp(.5f*plot.width-std::abs(plot.door)-.039f,.506f,.585f+.11f*grain(plot.seed+126));
    if(measured)half=.438f+.104f*grain(plot.seed+238);
    float ex=front.x*32.f,ny=front.y*32.f;
    const float radius=(measured?33.f:20.f)*32.f;
    if(pavement){
        // Work to the nearest explicitly surveyed pavement, including one
        // set back from the carriageway. End just inside its near edge.
        for(unsigned j=0;j<t.paving.n;++j){
            auto path=t.paving[j];
            if(path.use()!=1||std::abs(path.ax-front.x*50.f)>1360.f||
               std::abs(path.ay-front.y*50.f)>1360.f)continue;
            XY a{path.ax*.02f,path.ay*.02f},b{path.bx*.02f,path.by*.02f};
            float length=(b-a).length();
            if(length<.22f||length>8.01f)continue;
            auto d=(b-a)*(1.f/length),v=d.left();
            if(v.dot(f)<0)v=v*-1.f;
            float dot=f.dot(v);
            if(dot<.53f)continue;
            float along=(a-front).dot(v)/dot;
            float pos=(front+f*along-a).dot(d);
            if(pos<-.22f||pos>length+.22f)continue;
            float distance=along-std::max(0.f,path.half*.01f-.34f)/dot;
            if(distance<.65f||distance>18.33f||distance>=best||distance>depth+1.36f)continue;
            best=distance;cosine=dot;kind=7;delta=-half*plot.u.dot(v)/dot;
        }
        if(best>18.33f)return;
    }else for(unsigned j=0;j<idx.count;++j){
        xcstreets::Segment s;
        std::memcpy(&s,idx.bytes+j*sizeof(s),sizeof(s));
        if(s.kind<3||s.kind>8||s.half<1000||s.half>7500)continue;
        if(std::abs(.5f*(s.ax+s.bx)-ex)>radius||std::abs(.5f*(s.ay+s.by)-ny)>radius)continue;
        XY a{s.ax/32.f,s.ay/32.f},b{s.bx/32.f,s.by/32.f};
        float len=(b-a).length();
        if(len<.04f||len>18.1f)continue;
        XY d=(b-a)*(1.f/len),v=d.left();
        if(v.dot(f)<0)v=v*-1.f;
        if(v.dot(f)<.54f)continue;
        float reach=((a-front).dot(v)-s.half*.001f)/v.dot(f);
        if(reach<-.61f||reach>(measured?18.62f:5.44f)||reach>best)continue;
        float pos=(front+f*reach-a).dot(d);
        if(pos<-.58f||pos>len+.58f)continue;
        best=reach;delta=-half*plot.u.dot(v)/f.dot(v);kind=s.kind;cosine=f.dot(v);
    }
#ifdef ATLAS_TRACE_WALKS
    bool trace=measured&&std::getenv("ATLAS_WALK_TRACE");
    if(trace)std::fprintf(stderr,"Probe %.2f %.2f projected %.2f (mask %.2f), cosine %.2f road %d\n",p.x+502000.f,p.y+108000.f,best,depth,cosine,kind);
#endif
    if(best<.57f||best>(measured?18.36f:4.88f))return;
    if(measured&&!pavement&&best<=4.88f&&depth<4.58f)return;
    delta=std::clamp(delta,.22f-best,best-.22f);
    for(float sign:{-1.f,0.f,1.f}){
        auto start=p+plot.u*(sign*(half-.136f));
        float len=best+sign*delta;
        if(!inside(start,.25f)||!inside(start+f*len,.43f))return;
        float h=ground(start);
        int n=int(std::ceil(len/.614f));
        for(int j=1;j<=n;++j){
            float d=len*j/n;XY q=start+f*d;
            auto k=t.cell(q.x,q.y);
            int use=t.plotKind(k),lane=road(t,q);
            if(measured){
                if(!inside(q,.69f)||(t.pasture[k]&255)||t.source[k]<146)return;
                // Reject obstructions and access belonging to another
                // property. Ignore the launch wall's own one-metre mask
                // where an exact building plan has already been checked.
                int bit=600*int(q.y-t.y)+int(q.x-t.x);
                auto occupied=[&](const auto& mask){
                    return !mask.empty()&&(mask[bit/64]&(uint64_t{1}<<(bit%64)));
                };
                if(occupied(planted)||(d>1.16f&&occupied(reserved)))return;
                if(d>1.72f&&(cover(q)>=6||exclusions.covers(q.x,q.y,xc::places::Vegetation,.22f)))return;
                if(pavement&&(lane>=105||lane==64||lane==74))return;
                if(lane>12&&len-d>1.82f&&!xcstreets::footwayAtKerb(lane,len-d,cosine,kind)){
#ifdef ATLAS_TRACE_WALKS
                    if(trace)std::fprintf(stderr,"Blocked %.2f %.2f by mask %d, %.2f along, %.2f short\n",p.x+502000.f,p.y+108000.f,lane,d,len-d);
#endif
                    return;
                }
                if(use>=3&&len-d>2.1f)return;
            }
            if(t.source[k]<140||t.source[2*reach::texels+k]||lane==104||lane==225||lane==210||lane==44||
               (use!=0&&use!=1&&use!=2&&use!=4&&use!=5&&use!=6)||airside(q)||atDrive(q)||
               t.fronts.inWall(home.x,home.y,q.x-t.x,q.y-t.y,.09f)||
               exclusions.covers(q.x,q.y,xc::places::Solid,.13f)||
               std::abs(ground(q)-h)>.193f+d*.23f)return;
        }
    }
    auto tint=grain(plot.seed+764)<.275f?Vec3{.5f,.397f,.332f}:Vec3{.49f,.462f,.411f};
    strip(dst,t,land,p-f*.042f,f,half,best-.062f,10,ridge::scaled(tint,.92f+.19f*grain(plot.seed+71)),pavement?.018f:.022f,delta);
    reserve(p,f,half,best);
    plot.radius=half;plot.offset=plot.door;depth=best;
    ++count.paths;
    if(measured)++count.kerbPaths;
    else ++count.shortWalks;
}
