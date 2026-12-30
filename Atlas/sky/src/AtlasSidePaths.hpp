#pragma once
// Side returns break up the stretches of plain grass between new houses.
// Allow one narrow passage on an exposed end. The same footprint query
// used by the entrance and the marked public paths protect access.
inline void Designer::alley(const Lot& lot){
    if(!lot.active||lot.width<3.7f||lot.width>18.5f||lot.depth<4.75f||
       lot.depth>21.f||dst.size()+360>=limit||airside(lot.centre))return;
    auto roll=[&](uint32_t s){return grain(lot.seed+1171u*s);};
    if(roll(85)>.78f)return;
    XY f=lot.u.left()*-1.f;
    XY front=lot.centre+f*(.5f*lot.depth);
    const float first=roll(84)<.5f?1.f:-1.f;
    auto safe=[&](XY p){
        return inside(p,1.65f)&&!airside(p)&&free(p,true)&&cover(p)<6&&
               !xcfootways::near(t,entry,p,.53f)&&!xcfootways::pathNear(t,entry,p,.54f);
    };
    for(float sign:{first,-first}){
        auto out=lot.u*sign;
        XY base=front+out*(.5f*lot.width);
        if(!inside(base,3.f))continue;
        auto place=[&](float u,float v){return base+out*u-f*v;};
        float slot=.485f+.145f*roll(81);
        float centre=slot+.574f;
        XY a=place(centre,0.f);
        if(!safe(a))continue;
        if(t.fronts.inWall(lot.centre.x-t.x,lot.centre.y-t.y,a.x-t.x-f.x*lot.depth*.5f,a.y-t.y-f.y*lot.depth*.5f,.45f))continue;
        // The first two metres beside the front wall must be free on
        // both sides. Do not draw a path through an annex or shrub.
        float extent=0;
        float target=lot.depth+std::min(1.53f,lot.depth*.128f);
        float last=ground(a);
        for(float d=0;d<=target+.6f;d+=.63f){
            float t0=std::min(d,target);
            XY p=a-f*t0;
            if(!safe(p)||!safe(p+out*(slot-.095f))||!safe(p-out*(slot-.095f)))break;
            float z=ground(p);
            if(std::abs(z-last)>.185f)break;
            extent=t0;last=z;
        }
        if(extent<3.12f||extent<.64f*lot.depth)continue;
        // Only continue to a real street or mapped access. A short return
        // can also finish on the same slab as the front of the house.
        float reach=approach(t,a,f);
        bool direct=reach<11.8f&&reach>=2.5f;
        float start=0.f;
        float wanted=direct?reach-1.27f:1.07f;
        for(float d=.31f;d<=wanted+.53f;d+=.54f){
            float t0=std::min(wanted,d);
            XY p=a+f*t0;
            if(!safe(p)||!safe(p+out*slot)||!safe(p-out*slot))break;
            if(std::abs(ground(p)-ground(a))>.23f+.118f*t0)break;
            start=t0;
        }
        if(direct&&start>wanted-.25f)start=reach-.18f;
        if(start<.22f&&extent<.89f*lot.depth)continue;
        float gate=std::min(2.52f,1.41f+.165f*extent);
        XY p=place(centre,gate);
        bool barrier=roll(89)<.59f&&!xcfootways::pathNear(t,entry,p,1.14f);
        Vec3 timber=roll(94)<.34f?Vec3{113,107,82}:roll(94)<.62f?Vec3{136,110,87}:Vec3{109,89,71};
        float end=1.69f;
        if(barrier){
            float g=ground(p);
            for(float x=.344f;x<=1.92f;x+=.201f){
                auto q=place(x,gate);
                if(!inside(q,1.46f)||airside(q)||road(t,q)>14||(!safe(q)&&x>.64f)||
                    xcfootways::pathNear(t,entry,q,.54f)||std::abs(ground(q)-g)>.245f||
                    t.fronts.inWall(-900.f,-900.f,q.x-t.x,q.y-t.y,.102f)){
                    barrier=false;break;
                }
            }
        }
        Vec3 paving=roll(62)<.33f?Vec3{.494f,.412f,.354f}:Vec3{.511f,.494f,.454f};
        strip(dst,t,land,a+f*start,f*-1.f,slot,extent+start,roll(212)<.57f?9:10,
              ridge::scaled(paving,.86f+.243f*roll(159)),.04f);
        if(barrier){
            float z=ground(p)+.065f;
            float high=1.23f+.412f*roll(32);
            // Closed timber side gate recessed from the front wall.
            auto l=place(.097f,gate),r=place(end,gate);
            xcfootways::beam(dst,l,r,z,z,.089f,high,timber,true,ridge::Boards);
            xcfootways::beam(dst,l,r,z+high,z+high,.123f,.059f,ridge::scaled(timber,1.19f));
            for(auto q:{l,r})xcfootways::post(dst,q,f,ground(q),.175f+high,.078f,ridge::scaled(timber,.81f));
            ++count.sideGates;
            if(roll(63)<.353f){
                // A closed household bin inside the gate. Leave the
                // pavement, drive, hedge and the road entirely clear.
                auto pos=place(.813f,gate+.65f);
                if(safe(pos)&&safe(pos-f*.39f)&&safe(pos+out*.33f)){
                    float low=ground(pos);
                    Vec3 body=roll(66)<.42f?Vec3{52,70,61}:Vec3{62,64,64};
                    Vec3 lid=roll(98)<.36f?Vec3{55,84,87}:ridge::scaled(body,.81f);
                    xcfootways::beam(dst,pos-out*.252f,pos+out*.252f,low+.033f,low+.033f,.59f,.859f,body);
                    xcfootways::beam(dst,pos-out*.286f,pos+out*.286f,low+.89f,low+.89f,.655f,.084f,lid);
                }
            }
        }
        if(roll(183)<.63f){
            for(float d=extent-.41f;d>gate&&count.plants<plantLimit;d-=1.25f){
                XY q=place(centre+slot+.79f,d);
                if(!safe(q)||!safe(q+out*.51f))break;
                plant(q,.875f+.56f*roll(199+int(d)),lot.seed+int(881*d));
            }
        }
        reserve(a+f*start,f*-1.f,slot,extent+start,true);
        ++count.alleys;
        return;
    }
}
