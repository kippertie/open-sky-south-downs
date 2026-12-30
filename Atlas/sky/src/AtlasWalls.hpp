#pragma once
// Garden hedges where the open-country pass deliberately stops. Its
// decimetre stations include holes at mapped footpaths and field gates.
inline void Designer::lines(){
    auto map=entry.wild.data;
    if(!map||entry.wild.size<4||map[0]!='W'||(map[1]!='1'&&map[1]!='2'))return;
    unsigned start=4+map[2]+256u*map[3];
    if(start>=entry.wild.size||(entry.wild.size-start)%4)return;
    int n=int(entry.wild.size-start)/4;
    int extra=plantLimit/3;
    for(int i=0;i<n&&extra>0&&dst.size()+36<limit;++i){
        uint16_t record[2];std::memcpy(record,map+start+4*i,4);
        int a=record[0]&8191,b=record[1]&8191;
        if(a>=6000||b>=6000)continue;
        XY p{t.x+a*.1f,t.y+b*.1f};
        int k=t.cell(p.x,p.y);
        if(airside(p)||t.built[k].surface<=128||!inside(p,1.3f)||!free(p,true)||cover(p)>5)continue;
        if(xcfootways::near(t,entry,p,.45f))continue;
        float yaw=((record[0]>>13)+8*(record[1]>>13))*.049087385f;
        XY tangent{std::cos(yaw),std::sin(yaw)};
        auto side=tangent.left()*.44f;
        if(!free(p+side)||!free(p-side))continue;
        auto key=grove::hashAt(t.x*10+a,t.y*10+b);
        int h=t.native?t.native->blocker(int(p.x-t.x-.5f),int(p.y-t.y-.5f)):-1;
        float top=h>=4?std::clamp(h*.126f,.81f,1.9f):1.19f+.28f*grain(key+3);
        if(planted.empty())planted.resize(600*600/64);
        int bit=600*int(p.y-t.y)+int(p.x-t.x);
        planted[bit/64]|=uint64_t{1}<<(bit%64);
        shrub(p,top,key);
        reserve(p-tangent*.72f,tangent,.371f,1.44f);
        ++count.greenEnds;++count.plants;--extra;
    }
}

// Modest front boundaries follow the plot edge toward the kerb. Test
// several nearby alignments against the 1 m returns, where available.
// A driveway or pedestrian approach is never closed by this infill.
inline void Designer::divide(const Lot& lot){
    if(airside(lot.centre)||lot.width<3.91f||lot.width>21.f||lot.depth<3.f||dst.size()+195>=limit)return;
    XY u=lot.u,f=u.left()*(-1.f);
    auto roll=[&](int n){return grain(lot.seed+uint32_t(n)*4217u);};
    XY wall=lot.centre+f*(.5f*lot.depth);
    // Choose the edge farther from the access cut. Gap beside the
    // wall accommodates a door interrupting a shallow frontage.
    float x=lot.radius?lot.offset:lot.door;
    float sign=x<0.f?1.f:-1.f;
    float half=.5f*lot.width;
    float fwd=lot.edge;
    if(fwd>24.5f)fwd=approach(t,wall+u*(sign*(half-.44f)),f);
    if(fwd<5.23f||fwd>23.f)return;
    float best=-20.f,span=0.f,height=0.f;
    bool observed=false;
    XY a{};
    float d=.91f+.51f*roll(82);
    for(float inset:{.46f,.02f,-.62f,-1.31f}){
        // Do not claim an end beyond a neighbouring terrace wall.
        if(inset<0.f&&lot.width<6.45f)continue;
        float offset=sign*(half-inset);
        if(std::abs(offset-x)<std::abs(lot.radius)+.79f)continue;
        XY base=wall+u*offset;
        float edge=approach(t,base,f);
        float run=std::min(std::min(edge,fwd)-d-2.11f,12.75f);
        if(run<1.78f)continue;
        auto p=base+f*d;
        int samples=std::max(3,int(run*1.39f));
        float length=0,scalar=0,prev=0;int measured=0,passed=0;
        bool stopped=false;
        for(int j=0;j<=samples;++j){
            float dist=run*j/samples;
            XY q=p+f*dist;
            if(!inside(q,1.45f)||!free(q,true)||!free(q+u*.36f,true)||!free(q-u*.36f,true)||
               cover(q)>6||xcfootways::near(t,entry,q,.82f)){stopped=true;break;}
            float z=ground(q);
            if(j&&std::abs(z-prev)>.27f){stopped=true;break;}
            int r=t.native?t.native->blocker(int(q.x-t.x-.5f),int(q.y-t.y-.5f)):-1;
            if(r>=4&&r<=20){
                ++measured;scalar+=r*.125f;
            }
            ++passed;length=dist;prev=z;
        }
        if(length<1.79f||length<(stopped?.68f:.52f)*run)continue;
        float support=float(measured)/passed;
        bool trace=support>=.52f&&measured>=3;
        if(inset<0.f&&!trace)continue;
        // When no survey trace exists, keep the division close to its
        // own dwelling. Avoid two parallel fences in a paired garden.
        float score=.055f*length+support*2.12f-.073f*std::abs(inset-.45f);
        if(score<=best)continue;
        best=score;span=length;observed=trace;a=p;
        height=trace?scalar/measured:0.f;
    }
    if(span<1.76f||(!observed&&roll(21)>(lot.width<7.4f?.61f:.52f)))return;
    if(!observed&&t.plotKind(t.cell(a.x,a.y))==0&&roll(81)>.56f)return;
    frontage(lot.seed,a,f,span,observed,height);
}
inline void Designer::frontage(uint32_t seed,XY a,XY f,float span,bool observed,float height){
    auto roll=[&](int n){return grain(seed+uint32_t(n)*4217u);};
    auto u=f.left();
    bool hedge=(observed?height>.92f&&roll(55)<.77f:roll(55)<.46f);
    float rise=observed?std::clamp(height,.66f,1.63f):.57f+.51f*roll(12);
    if(hedge&&count.plants+6<plantLimit){
        // A connected row of clipped leaves with occasional taller ends.
        rise=std::max(rise,.913f);
        int n=std::clamp(int(span/(1.02f*rise)+.54f),2,12);
        for(int i=0;i<n;++i){
            XY p=a+f*((i+.53f)*span/n)+u*(.123f*(roll(54+i)-.5f));
            uint32_t k=seed+277u*i;
            shrub(p,rise*(.89f+.183f*grain(k+81)),k);
            ++count.plants;
        }
    }else{
        bool timber=roll(5)<.35f;
        float r=timber?.047f:.123f;
        float top=timber?rise:rise*.815f;
        Vec3 colour=timber?Vec3{120,103,86}:roll(6)<.63f?Vec3{135,93,77}:Vec3{146,135,115};
        auto cap=ridge::scaled(colour,timber?1.14f:1.29f);
        int n=std::clamp(int(span*(timber?.469f:.28f)+.73f),1,7);
        for(int i=0;i<n;++i){
            XY p=a+f*(span*i/n),q=a+f*(span*(i+1)/n);
            float zp=ground(p),zq=ground(q);
            auto point=[&](XY v,float s,float h){return Vec3{v.x+s*u.x,v.y+s*u.y,h};};
            auto A=point(p,-r,zp+top),B=point(q,-r,zq+top);
            auto C=point(q,r,zq+top),D=point(p,r,zp+top);
            auto tone=ridge::scaled(colour,.923f+.13f*roll(211+i));
            auto sides=dst.size();
            ridge::quad(dst,point(p,-r,zp-.146f),point(q,-r,zq-.146f),B,A,tone,.62f);
            ridge::quad(dst,point(q,r,zq-.146f),point(p,r,zp-.146f),D,C,tone,.62f);
            finishSides(sides,a,f,ground(a),timber?ridge::Boards:roll(6)<.63f?ridge::Brick:ridge::Flint,seed);
            ridge::quad(dst,A,B,C,D,cap);
            if(i==0)ridge::quad(dst,point(p,r,zp-.146f),point(p,-r,zp-.146f),A,D,tone,.63f);
            if(i+1==n)ridge::quad(dst,point(q,-r,zq-.146f),point(q,r,zq-.146f),C,B,tone,.63f);
            if(timber){
                float low=zq-.109f,hi=zq+top+.12f;
                XY l=q-f*.061f,r=q+f*.061f;
                for(float side:{-.081f,.081f})ridge::quad(dst,point(l,side,low),point(r,side,low),
                    point(r,side,hi),point(l,side,hi),ridge::scaled(tone,.78f));
            }
        }
    }
    reserve(a,f,hedge?.38f:.144f,span);
    ++count.dividers;
    if(observed)++count.measuredEnds;
}
