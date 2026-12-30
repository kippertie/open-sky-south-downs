#pragma once
// Street access where the traced drive cannot run straight out from a
// door. Look for a real side passage, path, track or road within this plot.
// Keep a clear first step, avoid public paths under objects and never carry
// the inferred path onto a field, airstrip or a neighbouring building.
inline bool Designer::turn(Lot& plot,XY wall,XY door,XY f,float& depth){
    if(airside(door)||!inside(door,2.14f)||dst.size()+219>=limit)return false;
    auto gate=[&](XY a){
        int k=road(t,a);
        return k==52||k==64||k==74||k==155||k==206||k==246||atDrive(a);
    };
    if(gate(door+f*.85f)||!free(door+f*1.22f,true))return false;
    XY u=f.left();
    float half=.5f*plot.width;
    float first=1.24f+.33f*grain(plot.seed+509);
    constexpr float hw=.524f;
    if(clear(door,f,hw,first,true)<first)return false;
    XY bend=door+f*first;
    float best=1.e5f,run=0.f;bool join=false;
    XY axis{},end{};
    for(float shift:{0.f,.39f,-.39f,.75f,-.75f,.949f,-.949f,1.f,-1.f}){
        XY dir=f*std::sqrt(1.f-shift*shift)+u*shift;
        float len=std::abs(shift)<.41f?17.5f:12.5f;
        for(float d=1.06f;d<len&&d<best;d+=.89f){
            XY p=bend+dir*d;
            if(!inside(p,1.49f)||std::abs(u.dot(p-wall))>half+2.25f)break;
            if(gate(p)){
                int k=road(t,p);
                float stop=d;
                while(stop>.54f&&gate(bend+dir*(stop-.274f)))stop-=.274f;
                if(stop<.72f)break;
                float charge=d+std::abs(shift)*1.52f+((k==52||k==64||k==74)?.28f:0.f);
                if(charge>=best)break;
                float needed=std::max(.6f,stop-.59f);
                if(clear(bend,dir,hw,needed,true)<needed)break;
                best=charge;axis=dir;run=stop;end=bend+dir*run;join=atDrive(p);
                break;
            }
            if(!free(p,true)||cover(p)>=6)break;
        }
    }
    if(!run)return false;
    Vec3 gravel=grain(plot.seed+409)<.65f?Vec3{.481f,.451f,.386f}:Vec3{.451f,.427f,.398f};
    Vec3 color=ridge::scaled(gravel,.89f+.18f*grain(plot.seed+1701));
    float turn=std::abs(axis.dot(u));
    if(turn<.02f){
        strip(dst,t,land,door,f,hw,first+run,9,color,.038f);
        reserve(door,f,hw,first+run);
    }else{
        // Trim the inner mitre and cover the outside of the bend.
        float joint=hw*turn/(1.f+axis.dot(f));
        strip(dst,t,land,door,f,hw,first+joint,9,color,.038f);
        strip(dst,t,land,bend-axis*joint,axis,hw,run+joint,9,color,.046f);
        reserve(door,f,hw,first+joint);
        reserve(bend-axis*joint,axis,hw,run+joint);
    }
    depth=f.dot(end-wall);
    plot.radius=-hw;plot.offset=u.dot(end-wall);plot.corner=turn;
    if(join)++count.joins;
    ++count.paths;
    return true;
}

inline void Designer::threshold(const Lot& lot,XY door,XY f,bool connected){
    // Where access evidence runs out, a small threshold or planters
    // still belong to the house. Do not continue a path across the lawn.
    if(airside(door)||!inside(door,2.32f)||dst.size()+108>=limit)return;
    if(!connected&&free(door+f*.96f,true)&&cover(door+f*.96f)<4){
        float hw=.83f;
        float d=1.11f+.74f*grain(lot.seed+1881);
        if(clear(door,f,hw,d,true)>=d){
            Vec3 c=grain(lot.seed+362)<.38f?Vec3{.469f,.349f,.285f}:Vec3{.497f,.476f,.432f};
            strip(dst,t,land,door,f,hw,d,10,c,.032f);
            if(grain(lot.seed+1883)<.66f)doorstep(door,f,lot.seed+848);
            reserve(door,f,hw,d);
        }
    }
    // A low planted border next to the front wall, biased away from
    // porches. Preserve each door, parked car, pavement and nearby hedge.
    if(lot.width<4.17f||grain(lot.seed+2925)>.53f)return;
    float sign=lot.door<0.f?1.f:-1.f;
    float span=.5f*lot.width+std::abs(lot.door);
    int n=std::clamp(int((span-1.3f)/1.18f),0,4);
    for(int j=0;j<n&&count.plants<plantLimit;j++){
        auto key=lot.seed+254u+73u*j;
        float along=span-.88f-1.14f*j;
        if(along<1.35f)break;
        auto p=door+f.left()*(sign*along)+f*(1.29f+.41f*grain(key+145));
        if(!free(p+f*.43f)||!free(p-f*.435f))continue;
        plant(p,.60f+.59f*grain(key+6),key);
    }
}
