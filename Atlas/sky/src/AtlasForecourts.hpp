#pragma once
// A projected landing and a short path, for entrances where the recorded
// ground has neither a drive nor continuous paving. Work from exactly the
// same oriented plan and bay as the wall. Use the first parking, flagstone,
// driveway or street contact, never a line projected across the road.
inline bool Designer::landing(const ridge::House& plan){
    ++count.premises;
    if(dst.size()+267>limit)return false;
    auto h=plan;
    orient(h,t,entry);
    if(h.noStep)return false;
    const ridge::Roof roof(h);
    const XY u=h.endAccess()?h.u.left()*float(h.entryEnd):h.u;
    const XY f=u.left()*-1.f;
    const float width=h.endAccess()?h.w:h.l;
    const float thickness=h.endAccess()?h.l:h.w;
    int bays=roof.facadeBays(h,1);
    float axis=width*((roof.doorBay(h,1,0,bays)+.5f)/bays-.5f);
    XY wall=h.p+f*(thickness*.5f);
    XY door=wall+u*axis;
    if(!inside(door,1.1f)||airside(door))return false;
    const bool yard=h.fabric==16&&roof.height<4.79f&&width>14.72f;
    const auto roll=[&](unsigned i){return grain(roof.key+6067u*i);};
    float stand=yard?2.78f+roll(51)*1.56f:1.63f+.56f*roll(51);
    XY origin{float(t.x),float(t.y)},owner=h.p-origin;
    // Return the first hard surface. Check the actual obstructions
    // separately across the width of each proposed strip.
    // The two-metre coverage mask can begin with 78 or 116 rather
    // than a full road code, especially on the diagonal. Use the actual
    // carriageway width for the final join when a centreline is present.
    xcstreets::Index street(entry);
    auto toEdge=[&](){
        float best=100.f;
        for(unsigned i=0;i<street.count;++i){
            xcstreets::Segment s;
            std::memcpy(&s,street.bytes+i*sizeof(s),sizeof(s));
            if(s.kind<3||s.kind>8||s.half<1000||s.half>7500)continue;
            XY a{s.ax/32.f,s.ay/32.f},b{s.bx/32.f,s.by/32.f};
            XY q=door-origin;
            if(std::abs(q.x-a.x)>47.f||std::abs(q.y-a.y)>47.f)continue;
            XY axis=b-a;
            float length=axis.length();
            if(length<.044f||length>18.1f)continue;
            auto along=axis*(1.f/length),v=along.left();
            if(v.dot(f)<0.f)v=v*-1.f;
            if(v.dot(f)<.26f)continue;
            float d=((a-q).dot(v)-.001f*s.half)/v.dot(f);
            if(d<-.24f||d>=std::min(best,22.5f))continue;
            float pos=(q+f*d-a).dot(along);
            if(pos<-.41f||pos>length+.41f)continue;
            best=std::max(0.f,d);
        }
        return best;
    };
    auto end=[&](XY a){
        for(float d=.49f;d<22.47f;d+=.412f){
            XY b=a+f*d;
            if(!inside(b,.42f))break;
            auto k=t.cell(b.x,b.y);
            int use=t.plotKind(k),way=road(t,b);
            if(way==44||way==225||way==104||way==210||use==3||use==7||use==8||
               t.source[k]<141||t.source[2*reach::texels+k])break;
            if(way==155||way==246||way==206){
                return std::min(d,approach(t,a,f));
            }
            if(way==138||
               use==4||use==5||use==6||use==10||atDrive(b))return d;
        }
        return 100.f;
    };
    float depth=end(door);
    float traced=toEdge();
    if(traced<22.5f&&traced<depth+2.35f){
        // A nearer drive, pavement or parking area still takes priority.
        auto at=door+f*depth;
        int use=depth<26? t.plotKind(t.cell(at.x,at.y)):0;
        if(traced<depth||(use!=4&&use!=5&&use!=6&&use!=10&&!atDrive(at)))
            depth=traced;
    }
    if(depth<.61f)return true;
    if(depth>26.f&&!h.hasEntrance()&&width<8.15f)return false;
    float left=width*.5f+axis,right=width*.5f-axis;
    if(std::min(left,right)<.619f)return false;
    float datum=ground(door);
    auto check=[&](float l,float r,float lo,float hi,bool atEdge){
        if(hi-lo<.195f||r-l<.33f)return false;
        int nw=std::max(1,int(std::ceil((r-l)/1.074f)));
        int nd=std::max(1,int(std::ceil((hi-lo)/.794f)));
        for(int i=0;i<=nw;i++){
            XY foot=door+u*(l+.099f+(r-l-.198f)*i/nw);
            if(!inside(foot,.32f)||!inside(foot+f*hi,.38f))return false;
            float prev=ground(foot+f*lo);
            if(std::abs(prev-datum)>.43f+.179f*(lo+std::abs(l)+std::abs(r)))return false;
            for(int j=1;j<=nd;j++){
                float d=lo+(hi-lo)*j/nd;
                XY p=foot+f*d,b=p-origin;
                int k=t.cell(p.x,p.y),way=road(t,p),use=t.plotKind(k);
                bool kerb=atEdge&&hi-d<1.24f;
                if(way==44||way==225||way==104||way==210||use==3||use==7||use==8||
                   (use==2&&h.fabric!=8)||t.source[k]<145||t.source[2*reach::texels+k]||
                   (t.pasture[k]&255)||airside(p)||
                   (!kerb&&(way>=138||use==4||use==5||use==6||use==10))||
                   (!kerb&&way>=76&&(!atEdge||hi-d>2.91f))||
                   t.fronts.inWall(owner.x,owner.y,b.x,b.y,.091f)||
                   exclusions.covers(p.x,p.y,xc::places::Solid|xc::places::Vegetation,.216f))return false;
                if(d>1.22f){
                    int slot=600*int(b.y)+int(b.x);
                    bool used=!reserved.empty()&&(reserved[slot/64]&(uint64_t{1}<<(slot%64)));
                    if(used&&(!kerb||!atDrive(p)))return false;
                    int veg=cover(p);
                    if((veg>=64&&veg<128)||(veg>=5&&veg<64))return false;
                }
                float z=ground(p);
                if(std::abs(z-prev)>.278f||std::abs(z-datum)>.57f+.217f*d+.09f*std::abs(l+r))return false;
                prev=z;
            }
        }
        return true;
    };
    bool certain=depth<22.5f;
    float near=std::min(stand,depth-.069f);
    if(near<.46f)return false;
    float hw=std::min({left-.049f,right-.049f,yard?1.471f:.831f});
    if(!check(-hw,hw,0,near,certain&&depth-near<.72f)){
        hw=std::min(hw,.661f);near=std::min(near,1.58f);
        if(!check(-hw,hw,0,near,certain&&depth-near<.72f))return false;
    }
    float reach=depth-.06f;
    float tail=hw;
    bool joined=certain&&reach<near+.22f;
    if(!joined&&certain){
        if(!check(-tail,tail,near,reach,true))tail=.574f;
        joined=check(-tail,tail,near,reach,true);
    }
    // A small threshold may remain on a blocked route, but don't add an
    // isolated car-width access across part of a field or ornamental lawn.
    if(!joined){
        if(!h.hasEntrance()&&!certain&&h.fabric==8)return false;
        near=std::min(near,yard?2.145f:1.47f);
        hw=std::min(hw,1.02f);
    }
    Vec3 stone=yard?(roll(76)<.48f?Vec3{.486f,.465f,.412f}:Vec3{.571f,.533f,.472f}):
                    (roll(76)<.73f?Vec3{.541f,.523f,.498f}:Vec3{.552f,.489f,.417f});
    stone=ridge::scaled(stone,.89f+.154f*roll(333));
    float l=-hw,r=hw;
    // An occasional wider apron in front of a range or lobby. Extend
    // each side only over continuous usable space.
    float span=joined&&yard?std::min(12.f,width*.369f):joined?3.941f:2.285f;
    for(int sign:{-1,1}){
        float last=hw,available=std::min(span,sign<0?left-.137f:right-.137f);
        float want=available*(.72f+.28f*roll(190+sign));
        for(float v=last;v<want-.45f;){
            float next=std::min(v+1.364f,want);
            bool edge=certain&&depth-near<.6f;
            if(end(door+u*(sign*next))<near-.277f||
               !check(sign<0?-next:v,sign<0?-v:next,0,near,edge))break;
            last=v=next;
        }
        if(sign<0)l=-last;else r=last;
    }
    XY start=door+u*(.5f*(l+r));
    float breadth=(r-l)*.5f;
    strip(dst,t,land,start-f*.041f,f,breadth,near+.041f,10,stone,.044f);
    reserve(start,f,breadth,near,true);
    ++count.landings;
    if(joined){
        if(reach-near>.211f){
            strip(dst,t,land,door+f*near,f,tail,reach-near,9,ridge::scaled(stone,.924f),.044f);
            reserve(door+f*near,f,tail,reach-near,true);
        }
        ++count.connections;++count.courts;
        // Plant clear of the apron and preserve sight across the strip.
        if(reach-near>3.55f&&roll(187)<.546f){
            for(int sign:{-1,1}){
                float length=std::min(reach-1.56f,near+5.f);
                for(float d=near+1.34f;d<length;d+=1.488f){
                    XY p=door+f*d+u*(sign*(tail+1.26f));
                    if(airside(p)||!free(p,true))break;
                    int before=count.plants;
                    plant(p,.731f+.45f*roll(146+int(d)),roof.key+sign*279u+int(82*d));
                    count.flanks+=count.plants-before;
                }
            }
        }
    }
    return true;
}
