#pragma once
// Estimate the rear of a plot before drawing any of its neighbours. The
// tested garden surface can still be shortened later by the exact plan.
// This gives houses which back onto one another a common meeting line.
inline float Designer::rearLimit(const Lot& lot)const{
    auto u=lot.u,f=u.left();
    XY wall=lot.centre+f*(.5f*lot.depth);
    if(!inside(wall,1.6f))return 0.f;
    float w=std::min(lot.width*.5f-.46f,5.3f);
    auto roll=[&](uint32_t n){return grain(lot.seed+2111u*n);};
    float target=8.7f+roll(13)*8.3f;
    if(lot.width>9.f)target+=2.8f*roll(44);
    int groundUse=t.plotKind(t.cell(wall.x,wall.y));
    if(groundUse==0)target=std::min(target,13.7f);
    float distance=42.f;
    for(float d=2.19f;d<39.f;d+=1.04f){
        XY p=wall+f*d;
        if(!inside(p,1.f)||t.pitches.occupied(p.x,p.y,w*.773f)){distance=d-.746f;break;}
        int k=t.cell(p.x,p.y);
        int road=t.source[reach::texels+k];
        if(t.source[k]<143||road>19||t.source[2*reach::texels+k]||(t.pasture[k]&255)||t.plotKind(k)>=3){
            distance=d-.56f;break;
        }
        if(!reserved.empty()){
            int bit=600*int(p.y-t.y)+int(p.x-t.x);
            if(reserved[bit/64]&(uint64_t{1}<<(bit%64))){
                // The centre of a drive or a return at the kitchen wall
                // is a stop. Only bisect the gap to a second deep plan.
                bool next=false;
                if(d>7.f&&!atDrive(p)&&inside(p+f*3.93f,1.f)){
                    XY q=p+f*3.93f;
                    int bit2=600*int(q.y-t.y)+int(q.x-t.x);
                    next=reserved[bit2/64]&(uint64_t{1}<<(bit2%64));
                }
                distance=next?.5f*d:d-.38f;
                if(d<2.45f&&lot.width>4.9f&&!atDrive(p)){
                    // A short return may cover just the centre line.
                    // Only allow an offset run proven clear at its full width.
                    float half=std::min(5.2f,lot.width*.5f-.4f);
                    for(float sign:{-1.f,1.f}){
                        auto q=wall+u*(sign*half*.42f);
                        distance=std::max(distance,clear(q,f,half*.58f,std::min(target,10.f),false));
                    }
                }
                break;
            }
        }
    }
    float cap=std::min(23.f,distance+1.8f);
    float length=distance<target*1.22f?distance:target;
    if(!t.native||cap<4.f)return length;
    // A transverse run of first returns can place the rear division more
    // accurately than a standard depth, including on an irregular plot.
    float best=.36f;
    int n=std::clamp(int(w*1.84f),4,10);
    for(float d=4.25f;d<cap;d+=.91f){
        int on=0,low=0;
        auto centre=wall+f*d;
        if(!inside(centre,1.57f))break;
        auto trace=[&](XY a){
            if(!inside(a,1.55f))return -1;
            return t.native->blocker(int(a.x-t.x-.5f),int(a.y-t.y-.5f));
        };
        for(int j=0;j<n;++j){
            auto p=centre+u*(w*((j+.5f)*2.f/n-1.f));
            int h=trace(p);
            if(h<5||h>25)continue;
            ++on;
            if(trace(p-f*1.97f)<=3)++low;
        }
        if(on<n/2||low<2)continue;
        float score=(.59f*on+.41f*low)/n-.027f*std::abs(d-length);
        if(score>best){length=d;best=score;}
    }
    return length;
}

// Close the end of a garden. Where the trees, a path or another plot
// leave only a short opening, keep the unbroken length of the boundary.
inline void Designer::returnEdge(XY p,XY f,float width,float length,uint32_t key,bool side){
    if(airside(p)||width<2.84f||length<4.17f||dst.size()+200>=limit)return;
    XY u=f.left();
    auto roll=[&](unsigned n){return grain(key+7927u*n);};
    XY middle=p+f*(length-.38f);
    int use=t.plotKind(t.cell(middle.x,middle.y));
    if(use>2)return;
    float span=width-.74f;
    XY start=middle-u*(span*.5f);
    int n=std::clamp(int(span*1.84f)+2,5,23);
    int head=0,best=0,end=-1;
    auto trace=[&](XY q){
        return t.native&&inside(q,1.6f)?t.native->blocker(int(q.x-t.x-.5f),int(q.y-t.y-.5f)):-1;
    };
    for(int i=0;i<=n;++i){
        XY q=start+u*(span*i/n);
        if(!inside(q,1.44f)||!free(q,true)||!free(q+f*.26f)||cover(q)>6||xcfootways::near(t,entry,q,.89f)){
            head=i+1;continue;
        }
        if(i-head>best){best=i-head;end=i;}
    }
    if(best<3||span*best/n<1.94f)return;
    XY a=start+u*(span*(end-best)/n);
    float run=span*best/n;
    int found=0;float h=0;
    for(int i=0;i<=best;++i){
        auto q=a+u*(run*i/best);
        int r=trace(q);
        if(r>=5&&r<=25){++found;h+=r*.125f;}
    }
    bool seen=found>=3&&found*2>=best;
    if(!seen&&roll(7)>(use==2?.91f:use==1?.77f:.43f))return;
    // An isolated board in the middle of a lawn reads as a missing
    // garden. Only continue an unmeasured fence from a real side run.
    // If blocked at its junction use planting for the short open end.
    bool joined=side&&end==best;
    if(joined){
        a=a-u*.18f;
        run+=.18f;
    }
    if(!seen&&!joined&&run<.71f*span)return;
    bool shrubbery=seen?h/found>1.22f||roll(8)<.38f:!joined||roll(8)<.43f;
    float tall=seen?std::clamp(h/found,.99f,2.43f):1.16f+.64f*roll(9);
    if(shrubbery&&count.plants+8<plantLimit){
        int pieces=std::clamp(int(run/(tall*.78f)+.75f),2,9);
        for(int i=0;i<pieces;++i){
            XY q=a+u*(run*(i+.5f)/pieces)+f*(.14f*(roll(223+i)-.5f));
            float scale=(i==0||i+1==pieces)&&roll(423+i)<.29f?1.23f:1.f;
            shrub(q,tall*scale*(.93f+.21f*roll(63+i)),key+883u*(i+1));++count.plants;
        }
    }else{
        if(!seen&&!joined)return;
        // Solid painted or weathered timber panels with darker upright
        // posts, stepped where the garden falls away from the house.
        int pieces=std::clamp(int(run/1.92f+.5f),1,6);
        Vec3 panel=roll(11)<.23f?Vec3{94,98,82}:roll(11)<.73f?Vec3{137,116,91}:Vec3{149,137,118};
        auto cap=ridge::scaled(panel,1.19f),post=ridge::scaled(panel,.65f);
        tall=std::min(tall,1.89f);
        for(int i=0;i<pieces;++i){
            auto l=a+u*(run*i/pieces),r=a+u*(run*(i+1)/pieces);
            float z=ground(l),y=ground(r);
            auto point=[&](XY c,float d,float h){return Vec3{c.x+d*f.x,c.y+d*f.y,h};};
            float low=std::min(y,z)-.135f,top=.5f*(y+z)+tall;
            auto A=point(l,.057f,top),B=point(r,.057f,top),C=point(r,-.057f,top),D=point(l,-.057f,top);
            Vec3 colour=ridge::scaled(panel,.924f+.141f*roll(24+i));
            auto sides=dst.size();
            ridge::quad(dst,point(l,.057f,low),point(r,.057f,low),B,A,colour,.57f);
            ridge::quad(dst,point(r,-.057f,low),point(l,-.057f,low),D,C,colour,.57f);
            finishSides(sides,a,u,ground(a),ridge::Boards,key);
            ridge::quad(dst,A,B,C,D,cap);
            for(float sign:{-1.f,1.f}){
                auto o=r-u*(.062f*sign),e=r+u*(.062f*sign);
                float d=.083f*sign;
                ridge::quad(dst,point(o,d,low),point(e,d,low),point(e,d,top+.092f),point(o,d,top+.092f),post,.72f);
            }
        }
    }
    ++count.backEnds;
    if(seen)++count.tracedBacks;
    // The opposite boundary of a detached garden often carries a
    // short return. Keep space for a side path and any existing tree.
    if(side&&end==n&&length>7.11f&&roll(34)<.64f){
        XY c=start+u*span;
        float maxrun=std::min(length-3.11f,2.8f+roll(135)*5.32f);
        for(float d=1.22f;d<maxrun&&count.plants<plantLimit;d+=1.24f){
            XY q=c-f*d;
            if(!free(q,true)||cover(q)>3||xcfootways::near(t,entry,q,.93f))break;
            plant(q,1.22f+.57f*roll(45+int(d)),key+int(79*d));
        }
    }
}
