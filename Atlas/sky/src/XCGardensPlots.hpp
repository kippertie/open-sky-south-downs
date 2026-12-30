#pragma once
// Included in xcgardens. Each timber or masonry detail belongs to one
// plot. Continuous fences and mapped street walls are a separate layer.
inline void Designer::shrub(XY p,float h,uint32_t key){
    // The dense, short clipped hedges keep all three woodland atlas
    // projections. A single aerial card is enough below shoulder height.
    // TreeLab receives the same root, size, variation and plant type.
    float z=ground(p)-.12f;
    h+=.12f;
    int type=12+int(grain(key+7)*3.f);
    float width=h*(1.31f+.27f*grain(key+11));
    float heading=-1.337f+.85f*(grain(key+17)-.5f);
    XY a{std::cos(heading),std::sin(heading)},b=a.left();
    float tag=pilotveg::Capture::add(dst,key,{p.x,p.y,z},h,width,type);
    auto section=[&](int id,XY l,XY r,float low,float high,float exposure){
        float light=exposure*(.85f+.22f*grain(key+87));
        auto point=[&](XY offset,float h0){return Vec3{p.x+offset.x,p.y+offset.y,z+h0};};
        Vec3 ll=point(l,low),lr=point(r,low);
        if(id==2){l=l+b*width;r=r+b*width;}
        Vec3 ul=point(l,high),ur=point(r,high);
        float n=grove::packedNormal(ll,ur,ul);
        int tile=4*type+id;
        constexpr float pitch=1.f/grove::tiles,bleed=float(grove::gutter)/(grove::tile*grove::tiles);
        float u=(tile%grove::tiles)*pitch,v=(tile/grove::tiles)*pitch;
        auto corner=[&](Vec3 r,bool right,bool top){
            float intensity=light*(top?1.02f:id==2?.92f:.76f);
            return Vertex{r,{u+(right?pitch-bleed:bleed),v+(top?bleed:pitch-bleed),n},
                          {intensity,intensity,intensity*.945f},crownTag(r.z-z)+tag};
        };
        auto A=corner(ll,false,false),B=corner(lr,true,false),C=corner(ur,true,true),D=corner(ul,false,true);
        dst.insert(dst.end(),{A,C,D,C,A,B});
    };
    float d=width*.5f;
    section(0,a*(-d),a*d,0.f,.974f*h,1.f);
    section(1,b*(-d),b*d,0.f,.974f*h,1.f);
    section(2,a*(-d)-b*d,a*d-b*d,.52f*h,.58f*h,1.04f);
}

inline void Designer::posts(XY p,XY f,float half,uint32_t key){
    XY side=f.left();
    if(!inside(p,half+1.2f)||xcfootways::near(t,entry,p,half+1.37f))return;
    float z=ground(p);
    for(float sign:{-1.f,1.f}){
        XY q=p+side*(sign*(half+.56f));
        if(!free(q,true)||cover(q)>2||std::abs(ground(q)-z)>.21f)return;
    }
    // Paired low capped brick piers. A drive stays open between them.
    Vec3 brick=grain(key)<.42f?Vec3{137,125,108}:Vec3{127,89,73};
    float high=.67f+.28f*grain(key+1);
    for(float sign:{-1.f,1.f}){
        XY q=p+side*(sign*(half+.56f));
        float base=ground(q);
        auto block=[&](float r,float low,float top,Vec3 colour,bool cap){
            XY offsets[]={f*r+side*r,side*r-f*r,f*(-r)-side*r,f*r-side*r};
            auto at=[&](int i,float h){
                XY v=q+offsets[i%4];
                return Vec3{v.x,v.y,base+h};
            };
            for(int i=0;i<4;++i)
                ridge::quad(dst,at(i,low),at(i+1,low),at(i+1,top),at(i,top),colour,cap?.84f:.67f);
            if(cap)ridge::quad(dst,at(0,top),at(1,top),at(2,top),at(3,top),colour);
        };
        block(.164f,-.14f,high,brick,false);
        block(.201f,high,high+.089f,{169,159,136},true);
        reserve(q-f*.27f,f,.27f,.54f);
    }
    ++count.gates;
}

inline void Designer::doorstep(XY p,XY f,uint32_t key){
    XY u=f.left()*.565f;
    if(!inside(p,1.5f)||t.pitches.crosses(p.x+.2325f*f.x,p.y+.2325f*f.y,
                                         f.x,f.y,.565f,.2325f))return;
    XY edge=p+f*.465f;
    float z=ground(p);
    if(std::abs(ground(edge-u)-z)>.083f||std::abs(ground(edge+u)-z)>.083f)return;
    auto corner=[&](XY pos,float dz){return Vec3{pos.x,pos.y,z+dz};};
    Vec3 colour=ridge::scaled({156,148,131},.82f+.24f*grain(key));
    auto side=ridge::scaled(colour,.81f);
    auto a=corner(p-u,.139f),b=corner(edge-u,.139f),c=corner(edge+u,.139f),d=corner(p+u,.139f);
    ridge::quad(dst,a,b,c,d,colour);
    ridge::quad(dst,corner(p-u,-.12f),corner(edge-u,-.12f),b,a,side,.68f);
    ridge::quad(dst,corner(edge-u,-.12f),corner(edge+u,-.12f),c,b,side,.68f);
    ridge::quad(dst,corner(edge+u,-.12f),corner(p+u,-.12f),d,c,side,.68f);
}

inline void Designer::court(const ridge::House& h){
    // Use only the shorter, road-facing walk into a shop or farm court.
    // A central axis with a blocked approach never opens a second gate.
    if(h.l>113.f||h.w>46.f||!inside(h.p)||dst.size()>=limit)return;
    if(h.use==3&&h.fit&&!(h.fit&4)&&h.w>=4.1f&&h.l>=5.85f&&
       (h.fabric==8||h.fabric==16||h.fabric==17)&&!h.survey.trade()&&landing(h))return;
    if(h.w<7.5f)return;
    if(h.survey.units()){
        auto trial=h;
        orient(trial,t,entry);
        auto f=trial.u.left()*-1.f;
        uint32_t key=ridge::Roof(trial).key;
        int served=0;
        for(int k=0;k<16;k++){
            if(!(trial.survey.units()&(1u<<k))||dst.size()>=limit)continue;
            float x=trial.l*((k+.5f)/16.f-.5f);
            XY mouth=trial.p+trial.u*x+f*(trial.w*.5f);
            if(!inside(mouth,3.51f))continue;
            float road=approach(t,mouth,f);
            float depth=std::min(road-.63f,road<20.f?15.5f:2.15f+.86f*grain(key+961+k));
            if(depth<1.74f)continue;
            float hw=1.63f+.61f*grain(key+k*118);
            float d=clear(mouth,f,hw,depth,true);
            if(d<1.89f)continue;
            Vec3 base=h.fabric==15?Vec3{.575f,.559f,.533f}:Vec3{.643f,.606f,.53f};
            strip(dst,t,land,mouth,f,hw,d,10,ridge::scaled(base,.92f+.12f*grain(key+k+701)),.032f);
            reserve(mouth,f,hw,d,true);
            ++served;
        }
        if(served){count.courts+=served;return;}
    }
    XY axis{},entrance{};
    float d=19.5f;
    for(float side:{-1.f,1.f})for(int k=0;k<2;++k){
        auto f=(k?h.u:h.u.left())*side;
        auto p=h.p+f*(.5f*(k?h.l:h.w));
        if(!inside(p,3.6f))continue;
        auto depth=approach(t,p,f);
        if(depth>4.3f&&depth<d){d=depth;axis=f;entrance=p;}
    }
    if(d>=19.5f||!inside(entrance+axis*d,3.7f))return;
    uint32_t key=ridge::Roof(h).key;
    float hw=1.96f+.81f*grain(key+164);
    float last=d-1.6f;
    if(clear(entrance,axis,hw,last,true)<last)return;
    auto tone=h.use==1?Vec3{.515f,.461f,.376f}:Vec3{.468f,.453f,.408f};
    tone=ridge::scaled(tone,.91f+.18f*grain(key+183));
    // A wider apron only where a van can actually turn in from the lane.
    float len=std::min(last-.58f,3.9f+2.3f*grain(key+124));
    float wide=hw+1.7f;
    if(len>3.15f&&clear(entrance,axis,wide,len,true)>=len){
        strip(dst,t,land,entrance,axis,wide,len,10,tone,.029f);
        reserve(entrance,axis,wide,len);
    }else len=0;
    strip(dst,t,land,entrance+axis*len,axis,hw,last-len,9,ridge::scaled(tone,.96f),.03f);
    reserve(entrance,axis,hw,last);
    ++count.courts;
}

// Short stretches of fieldstone or brick as on the core village streets.
// Leave the mapped fence network and both ends of a driveway clear.
inline bool Designer::masonry(XY p,XY f,float length,uint32_t key){
    XY v=f.left(),q=p+v*length;
    if(airside(p)||airside(q)||!inside(p,2.2f)||!inside(q,2.2f)||dst.size()>=limit)return false;
    int n=int(std::ceil(length/.57f));
    float za=ground(p),zb=ground(q);
    if(std::abs(za-zb)>.12f*length)return false;
    for(int i=0;i<=n;++i){
        float t0=float(i)/n;
        XY a=p+v*(length*t0);
        if(!free(a,true)||!free(a+f*.64f)||cover(a)>2||
           std::abs(ground(a)-(za+t0*(zb-za)))>.095f||
           xcfootways::near(t,entry,a,1.27f)||xcfootways::pathNear(t,entry,a,.49f))return false;
    }
    bool flint=grain(key)<.43f;
    Vec3 body=flint?Vec3{137,132,119}:Vec3{128,93,78};
    Vec3 coping=flint?Vec3{166,159,141}:Vec3{155,126,111};
    float h=.46f+.29f*grain(key+19);
    auto ring=[&](float offset,float lift){
        XY a=p+f*offset,b=q+f*offset;
        return std::array<Vec3,2>{{{a.x,a.y,za+lift},{b.x,b.y,zb+lift}}};
    };
    auto face=ring(.12f,h),back=ring(-.12f,h);
    auto lo=ring(.12f,-.15f),hi=ring(-.12f,-.15f);
    auto first=dst.size();
    ridge::quad(dst,lo[0],lo[1],face[1],face[0],body,.69f);
    ridge::quad(dst,hi[1],hi[0],back[0],back[1],body,.69f);
    ridge::quad(dst,hi[0],lo[0],face[0],back[0],body,.69f);
    ridge::quad(dst,lo[1],hi[1],back[1],face[1],body,.69f);
    finishSides(first,p,v,za,flint?ridge::Flint:ridge::Brick,key);
    ridge::quad(dst,face[0],face[1],back[1],back[0],coping);
    if(length>2.18f&&dst.size()+72<limit){
        for(auto tip:{p+v*.104f,q-v*.104f}){
            auto from=tip-v*.157f,to=tip+v*.157f;
            float z=ground(tip);
            xcfootways::beam(dst,from,to,z-.132f,z-.132f,.328f,h+.262f,body,true,flint?ridge::Flint:ridge::Brick);
            xcfootways::beam(dst,from-v*.04f,to+v*.04f,z+h+.118f,z+h+.118f,.38f,.078f,coping);
        }
    }
    if(planted.empty())planted.resize(600*600/64);
    for(int i=0;i<=n;++i){
        auto a=p+v*(length*i/n);
        int bit=600*int(a.y-t.y)+int(a.x-t.x);
        planted[bit/64]|=uint64_t{1}<<(bit%64);
    }
    ++count.walls;
    return true;
}

// Project individual stems onto the line behind the footway rather than
// assuming the road and wall run parallel. Short openings expose the
// lawn at one end. The two strips never meet across the entrance.
inline void Designer::verge(XY wall,XY f,float low,float high,float depth,uint32_t key){
    if(high-low<1.36f||depth<4.28f)return;
    if(high-low>2.07f&&depth>5.f&&grain(key+491)<.39f){
        float length=std::min(5.f,high-low-.61f);
        XY first=wall+f.left()*(.5f*(low+high-length));
        float d=std::min({depth,approach(t,first,f),approach(t,first+f.left()*length,f)});
        if(d>5.f&&masonry(first+f*(d-2.88f),f,length,key+368))return;
    }
    if(count.plants>=plantLimit)return;
    int n=std::clamp(int((high-low)/1.18f+.34f),1,9);
    float hedge=.79f+.73f*grain(key+13);
    float last=depth-2.93f;
    int placed=count.plants;
    for(int i=0;i<n;++i){
        auto seed=key+i*433u;
        XY start=wall+f.left()*(low+(high-low)*(i+.5f)/n);
        float lane=approach(t,start,f);
        if(lane<4.28f||std::abs(depth-lane)>3.5f)continue;
        float d=std::min(lane-2.55f,last+.52f);
        d=std::clamp(lane-2.91f+.19f*grain(seed+1),std::max(1.4f,d-.71f),d);
        last=d;
        XY p=start+f*d;
        if(!free(p+f*.59f)||!free(p-f*.56f))continue;
        bool tall=i==0&&n>=3&&lane>7.6f&&grain(seed+5)<.23f;
        plant(p,tall?2.72f+1.32f*grain(seed):hedge+.30f*grain(seed),seed);
    }
    if(count.plants-placed>=2)++count.frontages;
}

inline void Designer::yard(XY p,XY f,float width,float length,bool rear,uint32_t key){
    if(width<1.95f||length<2.45f||dst.size()>=limit)return;
    float half=width*.5f;
    float tested=clear(p,f,half,length,false);
    if(rear&&width>3.13f&&tested<length*.72f&&!airside(p)){
        // Extensions, passages and plots meeting on a skew often leave a
        // wider space on one side. Try the usable rectangle within this
        // house's frontage. Recheck against every occupied cell and slope.
        float score=std::max(2.4f,tested)*width,depth=tested,shift=0,radius=half;
        auto tryFit=[&](float h,float offset){
            if(h<1.26f)return;
            auto start=p+f.left()*offset;
            float d=clear(start,f,h,length,false);
            if(d<2.43f)return;
            float q=2*h*d*(offset==0?.96f:.91f);
            if(q>score){score=q;depth=d;shift=offset;radius=h;}
        };
        float inset=std::min(.82f,width*.14f);
        if(tested<2.43f)score=0;
        tryFit(half-inset,0);
        for(float side:{-1.f,1.f}){
            tryFit(half-inset,side*inset);
            if(depth<length*.71f&&width>4.5f)tryFit(half*.58f,side*half*.42f);
        }
        if(depth>tested){
            ++count.recovered;p=p+f.left()*shift;half=radius;width=2*half;tested=depth;
        }
    }
    length=tested;
    if(length<2.43f)return;
    if(rear)++count.backGardens;
    auto roll=[&](uint32_t k){return grain(key+k);};
    XY v=f.left();
    // Keep the back garden and its smaller patio disjoint. Their point
    // of contact is the same path across the terrain, including crests.
    Vec3 lawn=ridge::scaled({.401f,.455f,.24f},.805f+.346f*roll(17));
    float patio=0;
    bool court=rear&&width<5.76f&&length<6.78f&&roll(34)<.68f;
    if(court){
        Vec3 paving=roll(43)<.65f?Vec3{.446f,.414f,.367f}:Vec3{.48f,.474f,.451f};
        patio=length;
        strip(dst,t,land,p,f,half,patio,10,ridge::scaled(paving,.91f+.17f*roll(38)),.029f);
        ++count.patios;
    }else if(rear&&width>3.14f&&length>3.5f&&roll(63)<.68f){
        patio=std::min(length*.60f,2.03f+1.67f*roll(64));
        auto colour=roll(71)<.48f?Vec3{.533f,.472f,.391f}:Vec3{.464f,.453f,.418f};
        float ph=half*(.60f+.34f*roll(69));
        XY pad=p+v*((half-ph)*(2*roll(65)-1));
        strip(dst,t,land,pad,f,ph,patio,10,ridge::scaled(colour,.89f+.19f*roll(95)),.029f);
        ++count.patios;
    }
    if(length-patio>1.3f){
        strip(dst,t,land,p+f*patio,f,half,length-patio,8,lawn,.017f+.004f*roll(41));
        ++count.lawn;
    }
    // A clipped mixed hedge tapers into the rear garden. Shrubs along
    // the front path end well short of the street and its dropped kerb.
    auto edge=p+v*((half-.59f)*(rear?-1.f:1.f));
    float span=length-1.26f;
    float sideLength=rear&&roll(77)<(width<5.8f?.87f:.61f)?partition(p,f,length,width,key+211):0.f;
    bool divided=sideLength>0;
    if(!divided&&span>2.2f&&roll(31)<(rear?.81f:.67f)){
        int before=count.plants;
        float h=(rear?.87f:.58f)+.71f*roll(32);
        for(int j=0;j<(rear?9:7);++j){
            float d=1.18f+1.21f*j;
            if(d>span)break;
            auto point=edge+f*d+v*((roll(50+j)-.5f)*.24f);
            plant(point,h+.38f*roll(39+j),key+117u*j);
        }
        if(count.plants-before>=2)++count.divisions;
    }
    if(width>3.25f&&length>3.65f&&roll(82)<.84f){
        auto b=p+f*(length-1.25f)+v*((half-1.08f)*(rear?1.f:-1.f));
        bool tree=rear&&width>5.9f&&length>6.5f&&roll(11)<.27f;
        plant(b,tree?2.79f+1.39f*roll(35):.75f+.89f*roll(36),key+338u);
    }
    if(rear){
        returnEdge(p,f,width,length,key+88347u,sideLength>=length-.48f);
        // Do not use the allowance for the next home's boundary.
        if(extraGarden>=168&&length-patio>3.95f&&width>=3.69f&&!airside(p)){
            size_t old=dst.size();
            finishGarden({p,f,half,length,patio,key});
            size_t used=dst.size()-old;
            limit+=used;
            extraGarden-=std::min(extraGarden,used);
        }
    }
    reserve(p,f,half,length);
}
inline void Designer::connect(Lot& plot){
    const XY u=plot.u,f=u.left()*(-1.f);
    float half=.5f*plot.width;
    auto roll=[&](uint32_t k){return grain(plot.seed+k);};
    XY wall=plot.centre+f*(.5f*plot.depth);
    // Long terraces use a separate door per dwelling. Keep paired paths
    // on their own side of the party boundary and leave a clear threshold.
    float x=plot.door;
    XY door=wall+u*x;
    float depth=approach(t,door,f);
    plot.active=true;
    if(depth>2.37f&&depth<21.5f&&inside(door)){
        float hw=.59f+.17f*roll(233);
        if(depth>=5.23f&&plot.width>=5.24f&&roll(12)<.91f)hw=1.31f+.22f*roll(217);
        x=std::clamp(x,-half+hw+.21f,half-hw-.21f);
        door=wall+u*x;
        float span=std::min(depth,approach(t,door,f));
        // Sample the pedestrian side as well, so oblique streets cannot
        // leave a wide overhang into the carriageway or a corner junction.
        span=std::min({span,approach(t,door+u*hw,f)+.32f,approach(t,door-u*hw,f)+.32f});
        float clearRun=span-1.44f;
        if(clearRun>1.06f&&inside(door+f*span,1.84f)){
            if(clear(door,f,hw,clearRun,true)<clearRun){
                hw=.61f;
                if(clear(door,f,hw,clearRun,true)<clearRun)hw=0.f;
            }
        }else hw=0;
        if(hw>0){
            plot.radius=hw;plot.offset=x;depth=span;
            auto paint=roll(9)<.28f?Vec3{.517f,.382f,.314f}:
                       roll(21)<.53f?Vec3{.432f,.417f,.391f}:Vec3{.599f,.552f,.467f};
            strip(dst,t,land,door,f,hw,span-.17f,9,ridge::scaled(paint,.87f+.21f*roll(73)),.034f);
            if(hw>1.1f)++count.drives;else ++count.paths;
            if(hw>=1.29f&&clearRun>5.45f&&roll(39)<.72f){
                float d=2.94f+.47f*(clearRun-5.55f);
                park(door+f*d,f,plot.seed+777);
            }
            reserve(door,f,hw,span);
        }
    }
    if(!plot.radius&&t.paving.n)shortWalk(plot,wall+u*plot.door,f,depth,true,true);
    if(!plot.radius&&depth<4.58f)shortWalk(plot,wall+u*plot.door,f,depth);
    if(!plot.radius&&depth>2.86f)turn(plot,wall,wall+u*plot.door,f,depth);
    if(!plot.radius&&depth>2.86f)shortWalk(plot,wall+u*plot.door,f,depth,true);
    plot.edge=depth;
#ifdef ATLAS_TRACE_ACCESS
    if(visit)visit(*this,plot);
#endif
}
inline void Designer::arrange(const Lot& plot){
    const XY u=plot.u,f=u.left()*(-1.f);
    auto roll=[&](uint32_t k){return grain(plot.seed+k);};
    XY wall=plot.centre+f*(.5f*plot.depth);
    XY gate=wall+u*plot.door;
    float half=.5f*plot.width;
    const bool access=plot.radius!=0;
    float span=plot.edge,depth=span;
    float x=access?plot.offset:plot.door,hw=plot.radius;
    if(hw>0){
        auto door=wall+u*x;
        float clearRun=span-1.44f;
        if(roll(77)<.85f)doorstep(gate,f,plot.seed+848);
        if(clearRun>3.58f&&half-std::abs(x)>hw+.72f&&roll(87)<.68f)
            posts(door+f*(clearRun-1.35f),f,hw,plot.seed+388);
        if(roll(151)<.84f){
            verge(wall,f,-half+.12f,x-hw-.27f,span,plot.seed+905);
            verge(wall,f,x+hw+.27f,half-.12f,span,plot.seed+1366);
        }
        // Main lawn on the more generous side of the drive.
        float side=x<0?1.f:-1.f;
        float width=half+std::abs(x)-hw-.93f;
        if(width>1.92f){
            XY p=wall+u*(side*(half-.3f-width*.5f));
            yard(p,f,width,std::min(14.f,span-1.57f),false,plot.seed+931);
        }
    }else if(hw<0){
        doorstep(gate,f,plot.seed+931);
        if(depth>4.65f&&plot.corner<.72f){
            verge(wall,f,-half+.14f,x-.9f,depth,plot.seed+191);
            verge(wall,f,x+.90f,half-.14f,depth,plot.seed+423);
        }
    }
    threshold(plot,gate,f,access);
    if(!access&&depth>4.78f&&depth<21.f&&roll(35)<.87f){
        // The foot of a tall hedge or a narrow side entrance can defeat
        // the car clearance check. Preserve the open line to the door.
        verge(wall,f,-half+.12f,x-.91f,depth,plot.seed+993);
        verge(wall,f,x+.91f,half-.12f,depth,plot.seed+1272);
        if(depth>5.8f)yard(wall,f,std::min(10.4f,plot.width-.63f),depth-1.93f,false,plot.seed+1656);
    }
}
inline void Designer::gather(std::vector<Lot>& lots,std::vector<ridge::House>& yards,
                             std::vector<ridge::House>& shops,std::vector<ridge::House>& links){
    reach::forHouses(t,land,[&](ridge::House h){
        reserve(h.p-h.u*(.5f*h.l),h.u,.5f*h.w,h.l);
        if(h.garageLink()&&inside(h.p)&&!airside(h.p)){
            orient(h,t,entry);links.push_back(h);return;
        }
        if(h.survey.trade()&&inside(h.p)&&!airside(h.p)){
            orient(h,t,entry);
            if(!h.noStep)shops.push_back(h);
            return;
        }
        if(!h.survey.trade()&&(h.use==1||h.use==3)&&!airside(h.p)&&yards.size()<28)yards.push_back(h);
        if(h.survey.trade()||!domestic(h)||!inside(h.p)||(h.style&7)>3||
           (field&&(airdrome::keepClear(h.p.x,h.p.y)||airdrome::onStand(h.p.x,h.p.y))))return;
        orient(h,t,entry);
        if(h.noStep)return;
        if(h.hasEntrance())++count.mappedDoors;
        auto roof=ridge::Roof(h);
        // Match Ridge.hpp's terrace subdivision, alternating door pairs
        // and the additional bay in the non-terraced front elevation.
        int units=!h.fit&&h.l>=14.f&&h.w<14.f&&roof.rise>.9f?
            std::clamp(int(h.l/(h.use==7?6.75f:8.25f)+.41f),2,12):1;
        int bays=roof.facadeBays(h,units);
        if(h.endAccess()){
            // Use the exact same front axis and opening as the facade.
            // Leave the fitted obstruction in its original world frame.
            float d=h.w*((roof.doorBay(h,1,0,bays)+.5f)/bays-.5f);
            lots.push_back({h.p,h.u.left()*float(h.entryEnd),h.w,h.l,d,roof.key});
            ++count.gableDoors;
            return;
        }
        float width=h.l/units;
        for(int i=0;i<units;++i){
            int j=roof.doorBay(h,units,i,bays);
            float door=width*((j+.5f)/bays-.5f);
            if(units==1&&h.entryBay<0&&!roof.reed&&!h.hasEntrance()&&!h.survey.solar()&&!h.row()&&!h.surveyedPitch()&&roof.rise>1.25f&&h.l>8.9f&&h.w>6.3f&&grain(roof.key+91)<.53f){
                // The projecting cross-wing carries its own entry on
                // the left of its window, at the outermost wall plate.
                float x=.5f*h.l,y=.5f*h.w;
                float projection=std::min(3.10f,y*(.41f+.34f*grain(roof.key+92)));
                float hip=std::min(roof.hip,.73f*(y-.5f*projection));
                float bay=std::min(3.05f,x*(.34f+.15f*grain(roof.key+93)));
                float centre=(grain(roof.key+94)<.5f?1.f:-1.f)*std::max(0.f,x-hip-bay-.12f);
                if(grain(roof.key+95)<.32f)centre*=.16f;
                door=centre-.44f*bay;
            }
            XY centre=h.p+h.u*(width*(i+.5f-.5f*units));
            lots.push_back({centre,h.u,width,h.w,door,roof.key+9719u*i});
        }
    });
}
inline void Designer::edgePaths(std::vector<Lot>& lots){
    for(const auto& path:t.paths){
        XY start{t.x+path.x,t.y+path.y},f{path.u,path.v};
        Vec3 colour=grain(path.seed+764)<.275f?Vec3{.5f,.397f,.332f}:Vec3{.49f,.462f,.411f};
        strip(dst,t,land,start,f,path.half,path.length,9,ridge::scaled(colour,.92f+.19f*grain(path.seed+71)),.031f,path.skew);
        reserve(start,f,path.half,path.length+std::abs(path.skew),true);
        for(auto& lot:lots){
            if(lot.seed!=path.seed)continue;
            auto p=lot.centre+lot.u*lot.door-lot.u.left()*(.5f*lot.depth);
            if((p-start).length()>.14f)continue;
            lot.active=true;lot.radius=-path.half;lot.edge=path.length;lot.offset=lot.door;
            ++count.paths;break;
        }
    }
}
inline void Designer::run(){
    if(!entry.tier||t.core||(t.source.size()<=reach::planOffset&&t.paths.empty()))return;
    std::vector<Lot> lots;
    std::vector<ridge::House> yards,shops,links;
    gather(lots,yards,shops,links);
    if(!t.paths.empty())edgePaths(lots);
    if(!lots.empty()){
        // Housing density varies from single farms to hundreds of houses
        // inside one page. Make space for the occupied garden fronts in
        // denser areas rather than leaving a whole row detached from its
        // paths once a fixed rural allowance is spent.
        size_t extra=std::min(lots.size()*64,size_t(entry.tier==3?23800:entry.tier==2?18400:9800));
        limit+=extra*3;
        plantLimit+=std::min(int(lots.size())*2,int(extra/32));
        carLimit+=std::min(int(lots.size()/21),17);
    }
    if(!shops.empty()){
        count.shops=int(shops.size());
        limit+=std::min<size_t>(shops.size()*396,21600);
        xcstreets::Index streets(entry);
        for(const auto& h:shops)flags(h,streets);
    }
    if(t.plots){grounds();parishes();}
    if(!t.built.empty())lines();
    pads();
    // Reserve low garage links before lawns. Extend the apron only when
    // both wheel lines have a clear route up to the near edge of a road.
    for(const auto& h:links){
        if(dst.size()+192>limit)break;
        auto f=h.u.left()*(-1.f);
        auto start=h.p+f*(.5f*h.w);
        float width=std::min(.5f*h.l-.24f,h.l>=5.13f?2.50f:1.37f);
        float reach=std::min({approach(t,start,f),approach(t,start+h.u*width,f)+.26f,
                             approach(t,start-h.u*width,f)+.26f});
        if(width<1.f||reach<2.63f||reach>21.f||!inside(start+f*reach,2.08f)||
           clear(start,f,width,reach-1.44f,true)<reach-1.44f)continue;
        auto key=ridge::Roof(h).key;
        Vec3 tint=grain(key+821)<.58f?Vec3{.475f,.463f,.44f}:Vec3{.482f,.37f,.317f};
        strip(dst,t,land,start,f,width,reach-.27f,9,ridge::scaled(tint,.91f+.16f*grain(key+461)),.037f);
        if(reach>7.46f&&grain(key+2441)<.47f)park(start+f*3.53f,f,key+633);
        reserve(start,f,width,reach,true);
        ++count.aprons;
    }
    limit+=3*std::min<size_t>(yards.size()*43,1170);
    for(const auto& h:yards)court(h);
    count.units=int(lots.size());
    if(lots.empty()||dst.size()>=limit)return;
    // Even selection across the page at high housing densities. The
    // threshold is deterministic, independent of thread and camera order.
    float target=entry.tier==3?850.f:entry.tier==2?560.f:350.f;
    float fraction=std::min(entry.tier==1?.96f:1.f,target/lots.size());
    if(lots.size()>40)std::sort(lots.begin(),lots.end(),[](const Lot& a,const Lot& b){
        // Distribute the finite number of cars and shrubs across the
        // whole neighbourhood, independent of building survey order.
        return grain(a.seed+221)<grain(b.seed+221);
    });
    // Connect entrances first. In dense residential pages early flower
    // beds should not consume the mesh budget needed by later paths.
    size_t frontLimit=limit-(limit-dst.size())*26/100;
    size_t pathLimit=limit-(limit-dst.size())*42/100;
    int rearPlants=plantLimit/5;
    plantLimit-=rearPlants;
    for(auto& lot:lots){
        if(dst.size()>=pathLimit)break;
        if(!lot.active&&grain(lot.seed+471)<fraction)connect(lot);
    }
    bays();
    // Budget this separately, preserving the previous share for lawn,
    // front boundaries and rear courtyards.
    size_t before=dst.size();
    size_t allowance=std::min(lots.size()*23u,size_t(entry.tier==3?8400:entry.tier==2?5800:2800))*3;
    limit+=allowance;
    for(const auto& lot:lots){
        if(dst.size()>=before+allowance)break;
        alley(lot);
    }
    const size_t spent=dst.size()-before;
    limit=limit-allowance+spent;
    frontLimit+=spent;
    size_t dividerLimit=dst.size()+(limit-dst.size())*24/100;
    for(const auto& lot:lots){
        if(dst.size()>=dividerLimit)break;
        if(lot.active)divide(lot);
    }
    size_t startFronts=dst.size();
    lineOfFronts(lots);
    frontLimit+=dst.size()-startFronts;
    for(const auto& lot:lots){
        if(dst.size()>=frontLimit)break;
        if(lot.active)arrange(lot);
    }
    // Keep access to the measured road ahead of optional rear patios.
    // Split opposing gardens at the first reserved square metre.
    plantLimit+=rearPlants;
    if(!field){
        size_t rearBudget=std::min(lots.size()*63,size_t(entry.tier==3?21700:entry.tier==2?16000:7600));
        limit+=rearBudget*3;
        plantLimit+=int(rearBudget/25);
    }
    extraGarden=3*std::min(lots.size()*18u,size_t(entry.tier==3?7100:entry.tier==2?4800:2100));
    for(auto& lot:lots)if(grain(lot.seed+31)<.94f*fraction){
        ++count.backEligible;
        lot.rear=airside(lot.centre)?6.6f+6.3f*grain(lot.seed+32):rearLimit(lot);
        if(lot.rear>=2.45f)++count.backSpace;
    }
    auto it=lots.begin();
    for(;it!=lots.end()&&dst.size()<limit;++it){
        auto& lot=*it;
        if(lot.rear<2.45f)continue;
        XY rear=lot.centre+lot.u.left()*(.5f*lot.depth);
        float width=std::min(10.4f,lot.width-(lot.width<6.f?.79f:.63f));
        float length=lot.rear;
        ++count.backTests;
        yard(rear,lot.u.left(),width,length,true,lot.seed+678);
    }
    // On the densest streets, continue the plot lines even after the
    // allowance for furnished gardens has been used up. A short timber
    // or brick boundary takes a fraction of the geometry of a patio.
    if(it==lots.end()||field)return;
    size_t end=dst.size()+3*std::min<size_t>((lots.end()-it)*13u,entry.tier==3?4400u:entry.tier==2?2670u:1350u);
    for(;it!=lots.end()&&dst.size()+51<end;++it)
        if(it->rear>=4.11f)finalBoundary(*it);
}
