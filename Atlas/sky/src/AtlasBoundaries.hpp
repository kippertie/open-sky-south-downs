#pragma once
// Included inside xcgardens. Modest property boundaries in the gaps
// between measured structures. Avoid putting anything across a path.
inline float Designer::partition(XY start,XY f,float length,float width,uint32_t key){
    if(airside(start)||length<2.93f||width<2.25f||dst.size()+120>=limit)return 0.f;
    auto roll=[&](uint32_t s){return grain(key+s);};
    XY v=f.left();
    // Choose just one side of a plot. Reserved neighbouring yards,
    // hedges and gates still own their own ground.
    XY p=start-v*(.5f*width-.19f);
    float first=.63f+roll(21)*.56f;
    float run=length-first-.22f;
    if(run<1.67f)return 0.f;
    int sections=std::clamp(int(run/1.91f+.48f),1,7);
    float za=ground(p+f*first);
    float last=first,base=za;
    float h=.93f+roll(27)*.67f;
    bool wall=roll(45)<.25f;
    if(wall)h*=.81f;
    Vec3 face=wall?(roll(77)<.34f?Vec3{147,144,126}:Vec3{133,102,92}):
                       roll(9)<.27f?Vec3{106,109,89}:roll(9)<.68f?Vec3{130,111,89}:Vec3{144,135,116};
    int n=0;
    auto position=[&](float d,float o,float z){
        XY q=p+f*d+v*o;return Vec3{q.x,q.y,z};
    };
    for(int i=0;i<sections&&dst.size()+42<limit;i++){
        float end=first+(i+1)*run/sections;
        XY q=p+f*end;
        if(!inside(q,1.2f))break;
        float b=ground(q);
        if(std::abs(b-base)>.53f)break;
        bool ok=true;
        for(int j=0;j<5;j++){
            float t0=.25f*j;
            XY a=p+f*(last+t0*(end-last));
            if(!free(a,true)||cover(a)>5||xcfootways::near(t,entry,a,1.08f)
               ||std::abs(ground(a)-base-(b-base)*t0)>.2f){ok=false;break;}
        }
        if(!ok)break;
        float w=wall?.114f:.043f;
        float z0=base+h,z1=b+h;
        if(!wall&&std::abs(base-b)>.077f)z0=z1=.5f*(base+b)+h;
        Vec3 colour=ridge::scaled(face,.922f+.124f*roll(32+i));
        auto A=position(last,-w,z0),B=position(end,-w,z1),C=position(end,w,z1),D=position(last,w,z0);
        auto sides=dst.size();
        ridge::quad(dst,position(last,-w,base-.22f),position(end,-w,b-.22f),B,A,colour,.58f);
        ridge::quad(dst,position(end,w,b-.22f),position(last,w,base-.22f),D,C,colour,.58f);
        finishSides(sides,p,f,za,wall?(roll(77)<.34f?ridge::Flint:ridge::Brick):ridge::Boards,key);
        ridge::quad(dst,A,B,C,D,ridge::scaled(face,1.14f));
        if(!wall){
            auto post=ridge::scaled(face,.74f);
            for(float side:{-1.f,1.f}){
                float l=end+.049f*side,r=end-.049f*side,o=.072f*side;
                ridge::quad(dst,position(l,o,b-.12f),position(r,o,b-.12f),position(r,o,z1+.069f),position(l,o,z1+.069f),post,.64f);
            }
        }
        last=end;base=b;++n;
    }
    if(n)++count.divisions;
    return n?last:0.f;
}

// Preserve plot separations where a full garden would overflow a busy
// page. Use the wall material already used for the furnished gardens.
inline void Designer::finalBoundary(const Lot& lot){
    if(lot.width<3.19f||lot.width>18.5f||airside(lot.centre))return;
    auto f=lot.u.left(),u=lot.u;
    XY wall=lot.centre+f*(.5f*lot.depth);
    auto roll=[&](uint32_t n){return grain(lot.seed+4733u*n);};
    auto a=wall+u*(.5f*lot.width-.56f)+f*(.83f+.28f*roll(1));
    auto valid=[&](XY p){
        return inside(p,1.34f)&&free(p,true)&&free(p+u*.27f)&&free(p-u*.27f)&&
               cover(p)<6&&!xcfootways::near(t,entry,p,1.f);
    };
    if(!valid(a))return;
    bool brick=roll(2)<.21f;
    float z=ground(a),h=(brick?.87f:1.07f)+roll(3)*.48f;
    float radius=brick?.11f:.045f;
    Vec3 tint=brick?Vec3{129,91,79}:(roll(4)<.53f?Vec3{125,104,80}:Vec3{132,124,109});
    float distance=std::min(12.64f,lot.rear-1.39f);
    float len=0;
    // Three short runs at most. Each stops at the first obstruction or
    // step. Test both shoulders before accepting a segment.
    int n=std::clamp(int(std::ceil(distance*.24f)),1,3);
    for(int i=0;i<n;++i){
        float d=distance*(i+1)/n;
        auto b=a+f*d;
        if(!valid(b))break;
        float next=ground(b);
        if(std::abs(next-z)>.61f)break;
        bool ok=true;
        for(float m=.5f;m<d-len;m+=.5f){
            auto p=a+f*(len+m);
            if(!valid(p)||std::abs(ground(p)-z-m*(next-z)/(d-len))>.171f){ok=false;break;}
        }
        if(!ok)break;
        auto point=[&](float y,float side,float height){
            auto p=a+f*y+u*(side*radius);return Vec3{p.x,p.y,height};
        };
        auto A=point(len,-1,z+h),B=point(d,-1,next+h),C=point(d,1,next+h),D=point(len,1,z+h);
        auto s=dst.size();auto shade=ridge::scaled(tint,.94f+.11f*roll(6+i));
        ridge::quad(dst,point(len,-1,z-.2f),point(d,-1,next-.2f),B,A,shade,.59f);
        ridge::quad(dst,point(d,1,next-.2f),point(len,1,z-.2f),D,C,shade,.59f);
        finishSides(s,a,f,ground(a),brick?ridge::Brick:ridge::Boards,lot.seed);
        ridge::quad(dst,A,B,C,D,ridge::scaled(shade,1.17f));
        len=d;z=next;
    }
    if(len>0){
        reserve(a,f,radius,len);
        ++count.extraDivisions;++count.divisions;
    }
}
