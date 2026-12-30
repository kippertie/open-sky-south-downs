#pragma once
// Included in ridge. The building mesh defines the actual openings and
// projections. The lot planner knows the adjoining pavement and footprints.
// Work against both, with metre clearances on the finished outer face.
struct WallFace {
    XY centre,normal;
    float span;
    XY at(float u,float d=0.f)const{return centre+normal.left()*u+normal*d;}
};
struct FootFurniture {
    Mesh& m;

    // Three projections of one low plant, with a denser crown seen from
    // above. These stay in the close patch. They share the woodland atlas
    // but never enter the tree population or its canopy shadow map.
    void tuft(XY p,XY n,float z,float h,float w,uint32_t key,bool grass=false)const{
        float turn=grain(key+31)*.96f-.48f;
        XY a=n.left()-n*turn,b=n+n.left()*turn;
        a=a*(.5f*w);b=b*(.5f*std::min(w,.82f*h+.17f));
        int tile=grass?60:48+4*int(grain(key+28)*3.f);
        Vec3 tint=tile==48?Vec3{.82f,.96f,1.072f}:
                  tile==56?Vec3{1.16f,1.032f,.917f}:
                  grass?Vec3{1.11f,1.04f,.90f}:Vec3{.99f,1.01f,.92f};
        tint=scaled(tint,.886f+grain(key+349)*.31f);
        auto section=[&](int j,XY x,XY y,float lo,float hi){
            auto point=[&](XY d,float height){
                return Vec3{p.x+d.x,p.y+d.y,z+height*h};
            };
            Vec3 ll=point(x,lo),lr=point(y,lo);
            XY lean=j==2?b*2.f:grass?n*(.27f*h):n*(.055f*h);
            Vec3 ul=point(x+lean,hi),ur=point(y+lean,hi);
            float face=grove::packedNormal(ll,ur,ul);
            int index=tile+j;
            auto vertex=[&](Vec3 v,float u,float t,float light){
                Vec3 uv{float((index%8)+u)*.125f,float((index/8)+t)*.125f,face};
                return Vertex{v,uv,scaled(tint,light),crownTag(v.z-z)};
            };
            Vertex A=vertex(ll,.057f,.943f,j==2?.84f:.52f);
            Vertex B=vertex(lr,.943f,.943f,j==2?.87f:.58f);
            Vertex C=vertex(ur,.943f,.057f,1.096f),D=vertex(ul,.057f,.057f,.991f);
            m.insert(m.end(),{A,C,D,C,A,B});
        };
        section(0,a*(-1.f),a,0.f,1.f);
        if(!grass)section(1,b*(-1.f),b,0.f,.974f);
        section(2,(a+b)*(-1.f),a-b,grass?.16f:.47f,grass?.48f:.61f);
    }

    // Deep taper, contrasting soil and a pale worn rim. Keep the plant
    // rooted inside the pot, including where the ground slopes away.
    void pot(XY p,XY n,float z,float r,uint32_t key)const{
        float high=r*(1.53f+.48f*grain(key+442));
        float colour=grain(key+687);
        Vec3 clay=colour<.51f?Vec3{178,98,69}:colour<.68f?Vec3{102,118,113}:
                  colour<.82f?Vec3{67,75,86}:Vec3{180,159,127};
        constexpr XY unit[]={{1,0},{.5f,.8660254f},{-.5f,.8660254f},
                             {-1,0},{-.5f,-.8660254f},{.5f,-.8660254f}};
        auto ring=[&](int i,float scale,float t){
            XY v=unit[i%6];
            XY q=p+(n*v.x+n.left()*v.y)*(scale*r);
            return Vec3{q.x,q.y,z+t};
        };
        for(int i=0;i<6;++i){
            Vec3 a=ring(i,1,high),b=ring(i+1,1,high);
            auto side=[&](int j){return ring(j,.953f,high-.061f);};
            quad(m,ring(i,.69f,-.063f),ring(i+1,.69f,-.063f),side(i+1),side(i),clay,.52f);
            quad(m,side(i),side(i+1),b,a,scaled(clay,1.172f),.88f);
            if(i>0&&i<5)triangle(m,ring(0,1,high),a,b,{65,51,39});
        }
        tuft(p,n,z+high-.035f,r*(1.37f+grain(key+902)*1.11f),r*2.56f,key);
    }

    // Wheelie bin against a return wall. Narrower foot, overhanging
    // hinged lid and a recessed axle keep the silhouette off the ground.
    void bin(XY p,XY n,float z,uint32_t key)const{
        float roll=grain(key+741);
        Vec3 body=roll<.59f?Vec3{55,63,64}:roll<.87f?Vec3{61,87,72}:Vec3{72,86,105};
        Vec3 lid=grain(key+72)<.51f?scaled(body,1.21f):
                 roll<.36f?Vec3{66,104,73}:roll<.70f?Vec3{72,102,125}:Vec3{115,87,66};
        XY t=n.left();
        auto shell=[&](float w,float d,float a,float b,float taper,Vec3 tint,bool cap,XY shift){
            XY u=n*d,v=t*w,corner[]={u-v,u+v,v-u,(u+v)*(-1.f)};
            auto at=[&](int i,bool up){
                XY q=p+shift+corner[i%4]*(up?1.f:taper);
                return Vec3{q.x,q.y,z+(up?b:a)};
            };
            for(int j=0;j<4;j++)quad(m,at(j,false),at(j+1,false),at(j+1,true),at(j,true),tint,.635f);
            if(cap)quad(m,at(0,true),at(1,true),at(2,true),at(3,true),scaled(tint,1.105f));
        };
        shell(.273f,.267f,-.065f,.146f,.91f,{44,45,43},false,n*(-.083f));
        shell(.295f,.333f,.083f,.988f,.77f,body,false,{});
        shell(.317f,.363f,.978f,1.071f,1.f,lid,true,{});
    }
};

template<class Ground,class Room> struct WallFoot {
    const House& h;
    Mesh& m;
    Ground ground;
    Room room;
    uint32_t key;
    int left;
    bool utility=false;
    int pots=0;
    bool residential()const{return h.use==0||h.use==7;}

    // Narrow drip line. Stop at wall junctions. The outer edge breaks up
    // in the fragment shader so a terrace never gets a straight outline.
    // Draping uses the finished ground mesh instead of the eave datum.
    void bed(WallFace face,float start,float end,uint32_t seed,bool hard)const{
        if(end-start<.51f)return;
        bool turf=!hard&&grain(seed+5)<.483f;
        bool shingle=!turf&&(hard||grain(seed+111)<.49f);
        float width=(hard?.181f:turf?.451f:.337f)+grain(seed+73)*(hard?.17f:.37f);
        float tag=turf?40.f:shingle?41.f:42.f;
        Vec3 colour=turf?Vec3{95,99,62}:shingle?Vec3{147,137,118}:Vec3{112,90,65};
        colour=scaled(colour,(.87f+grain(seed+82)*.24f)*(1.f/255.f));
        int count=std::clamp(int(std::ceil((end-start)/4.18f)),1,12);
        struct Pair {Vertex inner,outer;};
        auto at=[&](float u,float breadth){
            auto corner=[&](float v,float spread){
                XY p=face.at(u,spread);
                return Vertex{{p.x,p.y,ground(p)+.031f},{u,v,tag},colour,1.75f};
            };
            return Pair{corner(0.f,-.092f),corner(1.f,breadth)};
        };
        auto follows=[&](Vec3 p,Vec3 q,Vec3 r){
            XY xy{p.x+((q.x-p.x)+(r.x-p.x))/3,p.y+((q.y-p.y)+(r.y-p.y))/3};
            float clearance=p.z+((q.z-p.z)+(r.z-p.z))/3-ground(xy);
            return clearance>.005f&&clearance<.067f;
        };
        auto midFits=[&](Vec3 a,Vec3 b){
            float z=ground({(a.x+b.x)*.5f,(a.y+b.y)*.5f});
            float rise=.5f*(a.z+b.z)-z;
            return rise>-.001f&&rise<.078f;
        };
        // Retain long chords over level gardens. On a bank, split only a
        // chord that bridges a change of slope. Omit the last few cm when
        // the surveyed surface itself jumps (e.g. across a retaining wall).
        auto lay=[&](auto& self,const Pair& a,const Pair& b,float left,float right,int depth)->void{
            float length=b.inner.n.x-a.inner.n.x;
            bool fits=std::abs(b.outer.p.z-a.outer.p.z)<length*.47f&&
                      follows(a.inner.p,a.outer.p,b.outer.p)&&follows(a.inner.p,b.outer.p,b.inner.p)&&
                      midFits(a.outer.p,b.outer.p)&&midFits(a.inner.p,b.inner.p)&&
                      midFits(a.inner.p,b.outer.p);
            if(fits){
                m.insert(m.end(),{a.inner,a.outer,b.outer,a.inner,b.outer,b.inner});
            }else if(depth>0&&length>.68f){
                float w=.5f*(left+right);
                Pair mid=at(.5f*(a.inner.n.x+b.inner.n.x),w);
                self(self,a,mid,left,w,depth-1);
                self(self,mid,b,w,right,depth-1);
            }
        };
        auto spread=[&](int i){return width*(.76f+.44f*grain(seed+88+i));};
        float w=spread(0);
        auto line=at(start,w);
        for(int i=1;i<=count;i++){
            float v=spread(i);
            auto next=at(start+(end-start)*float(i)/count,v);
            lay(lay,line,next,w,v,3);
            line=next;w=v;
        }
    }

    // Called on an empty part of a ground-floor bay only, after access,
    // window boxes, projecting bays, hardstandings and party walls are
    // known. The chosen plant group is stable when a neighbour is culled.
    void patch(WallFace face,float mid,float free,float headroom,uint32_t seed,
               bool front,bool flank,bool service=false){
        if(left<=0||free<.362f||headroom<.205f)return;
        bool home=residential();
        float care=grain(key+89350);
        float roll=grain(seed+301);
        float density=front?.714f+.259f*care:flank?.373f:.559f;
        if(roll>(home?density:service?.48f:.391f))return;
        free=std::min(free,face.span-std::abs(mid)-.112f);
        if(free<.362f)return;
        float style=grain(seed+337);
        XY n=face.normal;
        auto valid=[&](XY p,float r){return room(p,r);};
        auto level=[&](XY p,float z,float r,float tolerance){
            return std::abs(ground(p+n*r)-z)<tolerance&&
                   std::abs(ground(p+n.left()*r)-z)<tolerance&&
                   std::abs(ground(p-n.left()*r)-z)<tolerance;
        };
        FootFurniture fit{m};
        if(!utility&&!front&&!h.noStep&&free>.681f&&(home||service)&&
           style<(flank?.201f:service?.175f:.112f)){
            float axis=mid+std::copysign(std::max(0.f,free-.56f),grain(seed+18)-.5f);
            XY p=face.at(axis,.504f);
            if(valid(p,.51f)){
                float z=ground(p);
                if(level(p,z,.34f,.099f)){
                    fit.bin(p,n,z,seed);
                    utility=true;left-=3;return;
                }
            }
        }
        bool pot=home&&!h.noStep&&pots<2&&headroom>.646f&&
                 style>(front?.72f:flank?.953f:.889f);
        if(pot){
            float r=.165f+grain(seed+404)*.084f;
            float u=mid+(grain(seed+90)-.5f)*(free-.35f)*1.71f;
            XY p=face.at(u,r+.196f);
            if(valid(p,r+.14f)){
                float z=ground(p);
                if(level(p,z,r,.061f)){
                    fit.pot(p,n,z,r,seed);
                    ++pots;left-=3;return;
                }
            }
        }
        bool straggly=(!home&&h.use!=4)||style<.153f||headroom<.37f;
        float space=std::min(free,1.96f);
        int count=std::min(left,1+int(std::min(2.997f,space*2.03f)*grain(seed+747)));
        if(front&&!straggly&&space>1.02f&&care>.381f)count=std::max(count,std::min(2,left));
        float spread=count==1?0.f:std::min(.809f,(space-.27f)*1.65f/(count-1));
        float offset=(grain(seed+118)-.5f)*std::max(0.f,space-.351f-spread*.53f*(count-1));
        for(int i=0;i<count;++i){
            uint32_t part=seed+6571u*i;
            float u=mid+offset+spread*(i-(count-1)*.5f);
            float height=std::min(headroom,straggly?.197f+.178f*grain(part+447):
                        (flank?.405f:.412f)+(.449f+care*.47f)*grain(part+89));
            float width=std::min({height*(straggly?2.85f:1.49f+.62f*grain(part+127)),
                             (free-std::abs(u-mid))*1.94f,1.413f});
            if(width<.325f)continue;
            float r=std::min(.56f,width*.437f);
            XY p=face.at(u,r*.76f+.114f+grain(part+411)*.164f);
            if(!valid(p,r))continue;
            float z=ground(p);
            float bury=straggly?.055f:.102f;
            fit.tuft(p,n,z-bury,height+bury,width,part,straggly);
            --left;
        }
    }
    // Gutters and growth occupy spare masonry beside an outer opening.
    // A downpipe is two slim planes, with light on the curved outside,
    // a short shoe and an offset running back to the eaves.
    void pier(const WallFace& f,float sign,float gap,float roof,float over,
              bool pipe,bool grow,uint32_t seed){
        float at=sign*(f.span-.224f);
        XY pos=f.at(at,.201f);
        if(gap<.424f||!room(pos,.138f))return;
        if(grow&&gap>.829f&&left>0){
            float span=std::clamp(gap-.21f,.532f,1.643f);
            float id=sign*(f.span-.5f*span-.079f);
            XY root=f.at(id,.183f);
            float z=ground(root),rise=std::min(roof-z-.35f,1.33f+1.96f*grain(seed+621));
            if(rise>1.12f&&room(root,span*.455f)){
                // Overlap lower, middle and leading shoots. They follow
                // the brickwork and stop short of the eave and window.
                for(int k=0;k<3;k++){
                    float v=k*.288f;
                    float width=span*(1.f-.101f*k);
                    float shift=span*.16f*(grain(seed+7322*k)-.5f);
                    XY p=f.at(id+shift,k==1?.264f:.19f);
                    int tile=(12+int(grain(seed+641u*k)*2.999f))*4;
                    auto point=[&](float u,float h){
                        XY q=p+f.normal.left()*(width*u)+f.normal*(h*.084f);
                        return Vec3{q.x,q.y,z-.09f+(v+.47f*h)*rise};
                    };
                    auto a=point(-.5f,0.f),b=point(.5f,0.f);
                    auto c=point(.43f,1.f),d=point(-.42f,1.f);
                    float normal=grove::packedNormal(a,c,d);
                    auto vertex=[&](Vec3 q,float x,float y,float t){
                        return Vertex{q,{(tile%8+x)*.125f,(tile/8+y)*.125f,normal},
                               {t*.88f,t*.98f,t*.898f},crownTag((1.f-y)*.188f)};
                    };
                    auto A=vertex(a,.061f,.94f,.58f),B=vertex(b,.94f,.94f,.64f);
                    auto C=vertex(c,.94f,.053f,1.07f),D=vertex(d,.061f,.053f,1.03f);
                    m.insert(m.end(),{A,C,D,C,A,B});
                }
                --left;
                return;
            }
        }
        if(!pipe)return;
        float z=ground(pos);
        if(roof-z<1.8f)return;
        float dye=grain(key+55671);
        Vec3 paint=dye<.51f?Vec3{70,71,66}:dye<.69f?Vec3{118,103,86}:Vec3{184,181,161};
        auto point=[&](float a,float d,float h){
            XY q=f.at(at+a,d);
            return Vec3{q.x,q.y,h};
        };
        float pr=.179f,lip=std::clamp(over,.19f,.473f);
        auto pipeRun=[&](float a,float da,float b,float db){
            quad(m,point(-.074f,da,a),point(.074f,da,a),point(.074f,db,b),point(-.074f,db,b),paint,.776f);
        };
        float high=roof-.293f;
        pipeRun(z+.045f,pr+.148f,z+.214f,pr);
        pipeRun(z+.214f,pr,high,pr);
        pipeRun(high,pr,roof-.061f,lip);
        // The visible return is just wide enough for far-north precision.
        float u=.074f*sign;
        quad(m,point(u,pr,z+.068f),point(u,.069f,z+.068f),
               point(u,.069f,high),point(u,pr,high),scaled(paint,.785f),.65f);
    }

    // Exposed elevations only, including the shorter actual front of an
    // L-shaped house. Never carry a bed across the return of a cross wing.
    void edge(float x,float half,float middle,float depth,float centre,float bay){
        bool service=h.use==1||h.use==8||h.fabric==15;
        bool hard=service||h.use==3||h.use==5||h.survey.trade();
        for(int side=0;side<4;++side){
            bool gable=side>=2;
            float sign=side%2?1.f:-1.f;
            if(gable&&h.party(sign))continue;
            int lodgeSide=side==0?0:side==1?2:side==2?3:1;
            if(h.use==6&&h.survey.obstructed(lodgeSide))continue;
            XY normal=(gable?h.u:h.u.left())*sign;
            WallFace face{h.p+h.u.left()*middle+normal*(gable?x:half),normal,gable?half:x};
            uint32_t seed=key+32783u+3467u*side;
            if(!side&&depth>0.f){
                bed(face,-x,centre-bay,seed,hard);
                bed(face,centre+bay,x,seed+737,hard);
                WallFace front{face.at(centre,depth),normal,bay};
                bed(front,-bay,bay,seed+31,hard);
                patch(front,bay*.44f,bay*.42f,.68f,seed+83,true,false);
            }else bed(face,-face.span,face.span,seed,hard);
            if(h.use==2||h.use==6||(h.use==5&&!h.garageLink()&&(side==1||side==3))){
                if(h.use==6&&lodgeSide==h.survey.openSide())continue;
                patch(face,0.f,face.span-.12f,.492f,seed,false,true);
            }
        }
    }
};
