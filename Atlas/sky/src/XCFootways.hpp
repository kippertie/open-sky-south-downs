#pragma once
// Included outside namespace reach after reach::forHouses.
#include "XCFootwayClearance.hpp"
namespace xcfootways {
// Orient a beam along two actual points. Separate base heights keep both
// ends of each rail in its own post on slopes. All colours are sRGB bytes.
inline void beam(Mesh& mesh,XY a,XY b,float za,float zb,float width,float high,Vec3 c,
                 bool ends=true,int texture=-1){
    XY delta=b-a;
    float length=delta.length();
    if(length<.014f)return;
    XY u=delta*(1.f/length),side=u.left()*(.5f*width);
    auto v=[](XY p,float z){return Vec3{p.x,p.y,z};};
    Vec3 A=v(a-side,za),B=v(b-side,zb),C=v(b+side,zb),D=v(a+side,za);
    Vec3 E=v(a-side,za+high),F=v(b-side,zb+high),G=v(b+side,zb+high),H=v(a+side,za+high);
    size_t first=mesh.size();
    float shade=high>.36f?.65f:.86f;
    quad(mesh,A,B,F,E,c,shade);
    quad(mesh,C,D,H,G,c,shade);
    if(ends){
        quad(mesh,B,C,G,F,c,shade);
        quad(mesh,D,A,E,H,c,shade);
    }
    if(texture>=0){
        for(size_t i=first;i<mesh.size();++i){
            auto& q=mesh[i];
            XY d{q.p.x-a.x,q.p.y-a.y};
            auto mat=skylight::masonryTag(texture,q.n.x,q.n.y,q.p.z-std::min(za,zb),true);
            q.n={(i<first+12?d.dot(u):d.dot(u.left()))*.254f,-q.p.z*.254f,float(mat)};
            q.kind=1.5f;
        }
    }
    quad(mesh,E,F,G,H,scaled(c,1.04f));
}
inline void post(Mesh& dst,XY p,XY side,float z,float h,float r,Vec3 colour){
    beam(dst,p-side*r,p+side*r,z-.16f,z-.16f,2*r,h+.16f,colour);
}
// The same camera-facing, antialiased filament as power lines. A wire
// stays visible from overhead without enlarging it into an opaque rail.
inline void strand(Mesh& dst,XY a,XY b,float z,float h,float radius,Vec3 c){
    xc::structures::Painter{dst}.line({a.x,a.y,z},{b.x,b.y,h},radius,c);
}
inline int barrierLimit(int tier){return tier==3?6152:tier==2?4152:2488;}
inline int pathLimit(int tier){return tier==3?8192:tier==2?6480:4872;}

template<class Emit>
struct Builder {
    Surface ground;
    Mesh* dst;
    Emit emit;
    int budget;
    void solid(XY a,XY b,float width,float lo,float hi){
        if(dst)return;
        XY d=b-a,m=(a+b)*.5f;
        float l=d.length();if(l<.014f)return;
        emit(m.x,m.y,d.x/l,d.y/l,l*.5f,width*.5f,lo,hi);
    }
    // Local contact darkening independent of the direction of daylight.
    // The terrain shader supplies the grass and grain through the soft edge.
    void shade(XY p,XY axis,float along,float across,float strength=.51f,
               Vec3 colour={.162f,.153f,.098f},float lift=.052f){
        if(!dst)return;
        auto v=[&](XY q,float edge){
            return Vertex{{q.x,q.y,ground.z(q)+lift},{edge,0.f,14.f},colour,1.75f};
        };
        auto centre=v(p,strength);
        XY a=axis*along,b=axis.left()*across;
        auto last=v(p+a,1.14f);
        for(XY d:{(a+b)*.7071f,b,(b-a)*.7071f,a*(-1.f),(a+b)*(-.7071f),
                  b*(-1.f),(a-b)*.7071f,a}){
            auto next=v(p+d,1.14f);
            dst->push_back(centre);dst->push_back(last);dst->push_back(next);last=next;
        }
    }
    void item(const Record& r,XY p){
        bool access=r.kind==Gate||r.kind==Grid;
        if(!ground.free(p,access))return;
        float phi=r.u*.00009587379924f;
        XY f{std::cos(phi),std::sin(phi)},s{f.y,-f.x};
        auto at=[&](float x,float y){return p+s*x+f*y;};
        float base=ground.z(p);
        Vec3 wood=scaled({134,112,84},.84f+.27f*grain(r.seed+91));
        Vec3 board=scaled({177,151,108},.87f+.24f*grain(r.seed+159));
        constexpr Vec3 zinc{147,151,146},dark{72,77,72},white{220,208,181};
        auto upright=[&](float x,float y,float h,float radius,Vec3 colour){
            XY a=at(x,y);
            float z=ground.z(a);
            if(dst)post(*dst,a,s,z,h,radius,colour);
            shade(a,s,radius+.186f,radius+.186f);
            solid(a-s*radius,a+s*radius,2*radius,z-.13f,z+h);
        };
        auto bar=[&](float x,float y,float u,float v,float h,float w,float thick,Vec3 c,float rise=0.f){
            if(dst)beam(*dst,at(x,y),at(u,v),base+h,base+h+rise,w,thick,c);
        };
        // Repeated footfall at a latch leaves two areas of flattened
        // turf on either side. Small separate pads follow bank creases.
        auto wear=[&](float x,float spread){
            if(!dst)return;
            Vec3 soil=scaled({.538f,.433f,.304f},.97f+.19f*grain(r.seed+93));
            for(float sign:{-1.f,1.f}){
                XY centre=at(x,sign*.49f);
                if(ground.free(centre))
                    shade(centre,f,.91f,spread,.36f,soil,.047f);
            }
        };
        float half=.5f*std::clamp(r.v*.01f,1.26f,4.35f);
        if(r.kind==Finger||r.kind==Marker){
            bool finger=r.kind==Finger;
            float h=finger?2.37f:1.16f;
            upright(0,0,h,.074f,wood);
            Vec3 roundel=r.style?Vec3{59,114,166}:Vec3{227,186,57};
            if(finger){
                auto arm=[&](XY axis,float z,Vec3 paint){
                    XY off=axis.left()*.041f;
                    XY neck=p+axis*.043f,end=p+axis*.79f,tip=p+axis*.943f;
                    solid(neck,tip,.091f,z,z+.19f);
                    if(!dst)return;
                    beam(*dst,neck,end,z,z,.081f,.19f,board);
                    auto v=[](XY p,float z){return Vec3{p.x,p.y,z};};
                    auto a=v(end+off,z),b=v(end-off,z);
                    auto c=v(end+off,z+.19f),d=v(end-off,z+.19f);
                    auto e=v(tip+off,z+.095f),g=v(tip-off,z+.095f);
                    ridge::triangle(*dst,b,g,d,board);
                    ridge::triangle(*dst,a,c,e,board);
                    quad(*dst,c,d,g,e,board);
                    quad(*dst,a,e,g,b,scaled(board,.72f));
                    beam(*dst,p+axis*.56f,p+axis*.69f,z+.036f,z+.036f,.092f,.114f,paint);
                    beam(*dst,p+axis*.115f,p+axis*.154f,z+.075f,z+.075f,.098f,.04f,dark);
                };
                arm(f,base+h-.36f,roundel);
                arm(f*(-1.f),base+h-.61f,roundel);
                if(r.start){
                    float bend=phi+r.start*.02454369261f;
                    arm({std::cos(bend),std::sin(bend)},base+h-.87f,
                        r.end?Vec3{59,114,166}:Vec3{227,186,57});
                }
                bar(0,-.087f,0,.087f,h-.013f,.174f,.042f,scaled(wood,.82f));
            }else{
                bar(0,-.081f,0,.081f,.90f,.17f,.14f,roundel);
                bar(0,-.081f,0,.081f,1.07f,.17f,.065f,white);
            }
        }else if(r.kind==Board){
            for(float i:{-.69f,.69f})upright(0,i,1.87f,.064f,wood);
            bar(0,-.68f,0,.68f,.83f,.105f,.93f,{61,83,64});
            bar(-.064f,-.57f,-.064f,.57f,.92f,.036f,.73f,{190,190,149});
            bar(-.091f,-.53f,-.091f,.53f,1.49f,.03f,.098f,{76,111,86});
            bar(-.091f,-.49f,-.091f,.13f,.97f,.03f,.46f,{133,154,111});
            bar(0,-.84f,0,.84f,1.83f,.28f,.085f,wood);
            solid(at(0,-.76f),at(0,.76f),.17f,base+.80f,base+1.92f);
        }else if(r.kind==Bench||r.kind==Table){
            bool bench=r.kind==Bench,back=bench&&!r.style;
            shade(p,f,1.08f,bench?.46f:.90f,.59f);
            for(float y:{-.63f,.63f}){
                for(float sign:{-1.f,1.f}){
                    float x=sign*(bench?.18f:.26f);
                    upright(x,y,bench?(back&&x>0?.91f:.46f):.72f,.06f,wood);
                }
                float a=bench?.26f:.76f;
                bar(-a,y,a,y,.34f,.118f,.093f,wood);
            }
            if(bench){
                for(float x:{-.21f,-.05f,.11f})bar(x,-.91f,x,.91f,.435f,.147f,.062f,board);
                if(back)for(float h:{.59f,.766f})bar(.123f,-.91f,.123f,.91f,h,.062f,.145f,board);
                if(back){
                    for(float y:{-.625f,.625f}){
                        bar(.081f,y,.185f,y,.788f,.043f,.04f,dark);
                        bar(-.13f,y,.12f,y,.325f,.089f,.061f,wood,-.156f);
                    }
                    bar(-.18f,-.63f,-.18f,.63f,.204f,.073f,.078f,wood);
                }
                solid(at(-.02f,-.91f),at(-.02f,.91f),.53f,base-.1f,base+.49f);
                if(back)solid(at(.14f,-.91f),at(.14f,.91f),.10f,base+.49f,base+.91f);
            }else{
                for(float x:{-.30f,-.10f,.10f,.30f})bar(x,-.98f,x,.98f,.72f,.185f,.064f,board);
                for(float x:{-.67f,.67f}){
                    for(float dx:{-.079f,.079f})bar(x+dx,-.98f,x+dx,.98f,.44f,.142f,.065f,board);
                    solid(at(x,-.98f),at(x,.98f),.29f,base+.33f,base+.51f);
                }
                solid(at(0,-.98f),at(0,.98f),.79f,base+.69f,base+.79f);
            }
        }else if(r.kind==Grid){
            if(!dst)return;
            half=std::max(1.32f,half);
            for(int i=0;i<13;++i){
                float y=.17f*(i-6);
                auto a=at(-half,y),b=at(half,y);
                beam(*dst,a,b,ground.z(a)+.009f,ground.z(b)+.009f,.104f,.035f,i%2?dark:zinc);
            }
        }else if(r.kind==Chicane){
            for(float sign:{-1.f,1.f}){
                float y=sign*.56f,x=sign*half,m=sign*.13f;
                upright(x,y,1.03f,.052f,zinc);upright(m,y,1.03f,.052f,zinc);
                for(float h:{.33f,.94f})bar(x,y,m,y,h,.068f,.073f,zinc);
                solid(at(x,y),at(m,y),.076f,base+.32f,base+1.03f);
            }
        }else if(r.kind==Stile){
            wear(0,.82f);
            upright(-.75f,0,1.45f,.075f,wood);upright(.75f,0,1.08f,.075f,wood);
            for(float h:{.33f,.65f,.97f})bar(-.72f,0,.72f,0,h,.086f,.091f,wood);
            for(float sign:{-1.f,1.f}){
                float y=sign*.39f;
                upright(0,y,.37f,.069f,wood);
                bar(-.47f,y,.47f,y,.35f,.25f,.079f,board);
                if(dst){
                    shade(at(0,y),s,.59f,.21f,.62f);
                    // Galvanised grip strips across the scuffed tread.
                    for(float edge:{-.073f,.073f})
                        bar(-.415f,y+edge,.415f,y+edge,.429f,.029f,.009f,dark);
                }
                bar(-.07f,y,.27f,y,.092f,.067f,.069f,wood,.225f);
                bar(.07f,y,-.27f,y,.092f,.067f,.069f,wood,.225f);
                solid(at(-.47f,y),at(.47f,y),.25f,base+.35f,base+.43f);
            }
            bar(-.75f,-.079f,-.75f,.079f,1.21f,.165f,.111f,{215,178,59});
            if(dst){
                bar(-.75f,0,-.55f,0,1.39f,.066f,.063f,wood);
                bar(-.55f,-.034f,-.55f,.034f,1.02f,.064f,.427f,board);
            }
            solid(at(-.72f,0),at(.72f,0),.09f,base+.32f,base+1.065f);
        }else if(r.kind==Gate||r.kind==Kissing){
            // Fold leaves onto the verge, preserving the live trail centre.
            float len=1.87f*half,x=r.seed&1?half:-half;
            if(!ground.free(at(x,len),access))f=f*(-1.f);
            float start=ground.z(at(x,0)),end=ground.z(at(x,len));
            float raised=std::max(0.f,end-start-.35f);
            float hinge=start+raised-base,rise=std::clamp(end-start,-.35f,.35f);
            if(std::abs(end-start)>.93f||!ground.free(at(x,len),access))return;
            if(!(r.style&2))wear(-.47f*x,std::min(.98f,half*.81f));
            for(float edge:{-half,half})upright(edge,0,1.34f+raised,.091f,wood);
            if(r.style&2){
                // Open farm boom. A shorter projection avoids a false
                // obstruction across a service road used by moving traffic.
                bar(x,0,x,1.1f,hinge+.79f,.11f,.118f,white,1.45f);
                bar(x,.77f,x,.90f,hinge+1.80f,.125f,.12f,{174,70,45},.17f);
                solid(at(x,0),at(x,1.1f),.118f,start+.79f,start+2.36f);
                return;
            }
            Vec3 leaf=(r.style&1)?zinc:board;
            // A return spring and a narrow hand loop sit at the latch
            // on the open leaf. Vary the stock gate bracing with span.
            if(dst){
                float z=base+hinge+rise+.94f;
                float side=x>0?-.139f:.139f;
                for(float d:{.081f,.211f})
                    strand(*dst,at(x,len-d),at(x+side,len-d),z,z+.025f,.023f,zinc);
                strand(*dst,at(x+side,len-.081f),at(x+side,len-.211f),z+.025f,z+.025f,.023f,zinc);
                strand(*dst,at(x,len-.205f),at(x,len-.46f),z-.01f,z+.15f-.46f*rise/len,.014f,dark);
                if((r.style&1)&&len>2.2f)
                    bar(x-.044f,.083f,x-.044f,len-.08f,hinge+1.076f,.048f,.072f,leaf,rise-.89f);
            }
            for(float h:{.18f,.475f,.77f,1.065f})
                bar(x,0,x,len,hinge+h,.076f,.078f,leaf,rise);
            bar(x-.056f,len,x+.056f,len,hinge+rise+.128f,.109f,1.08f,leaf);
            bar(x+.041f,.083f,x+.041f,len-.08f,hinge+.17f,.048f,.089f,leaf,.91f+rise);
            bar(x-.055f,len,x+.055f,len,hinge+rise+.88f,.119f,.11f,dark);
            for(float y:{.135f,.95f})bar(x-.1f,0,x+.1f,0,hinge+y,.207f,.069f,dark);
            // Zinc hinge straps, a projecting latch tongue and the
            // matching catch on the other post at its own terrain height.
            for(float y:{.185f,1.076f})
                bar(x,0,x,std::min(.57f,.27f*len),hinge+y,.089f,.046f,dark,
                    rise*std::min(.57f/len,.27f));
            bar(x,len-.239f,x,len+.159f,hinge+rise+.914f,.061f,.038f,zinc);
            float catchHeight=ground.z(at(-x,0))-base;
            bar(-x,-.109f,-x,.109f,catchHeight+.892f,.214f,.093f,dark);
            if(len>2.25f){
                float mid=hinge+rise*.5f;
                bar(x-.045f,len*.5f,x+.045f,len*.5f,mid+.156f,.068f,.992f,leaf);
            }
            solid(at(x,0),at(x,len),.12f,base+hinge+.12f+std::min(0.f,rise),
                  base+hinge+1.21f+std::max(0.f,rise));
            if(r.kind==Kissing){
                for(float edge:{-half,half}){
                    upright(edge,-.95f,1.23f,.07f,wood);
                    for(float h:{.43f,.91f})bar(edge,-.95f,edge,0,h,.08f,.10f,wood);
                    solid(at(edge,-.95f),at(edge,0),.08f,base+.43f,base+1.02f);
                }
                for(float h:{.43f,.91f})bar(-x,-.95f,0,-.95f,h,.08f,.10f,wood);
                solid(at(-x,-.95f),at(0,-.95f),.08f,base+.43f,base+1.02f);
            }
        }
    }
    void barrier(const Record& r,XY p,XY q){
        bool wall=r.kind==Stone||r.kind==Brick, screen=r.kind==Screen;
        bool wire=r.kind==Wire;
        float height=r.size?std::clamp(r.size*.01f,.48f,2.45f):
                     (wall?1.32f:screen?1.68f:r.kind==Metal?1.35f:1.13f);
        XY d=q-p;
        float length=d.length();
        float pitch=wall?5.3f:wire?4.37f:3.28f;
        int n=std::max(1,int(length/(pitch*(.96f+.08f*grain(r.seed+3)))+.5f));
        XY u=d*(1.f/length);
        float width=wall?.43f:screen?.139f:.142f;
        Vec3 oak=scaled({131,111,84},.80f+.40f*grain(r.seed+61));
        Vec3 zinc{107,111,106};
        Vec3 c=r.kind==Metal?zinc:oak;
        XY a=p;
        bool previous=false;
        for(int i=0;i<n;++i){
            if(budget<56)return;
            XY b=p+d*(float(i+1)/n);
            if(!ground.free((a+b)*.5f)||!ground.free(a)||!ground.free(b)){
                previous=false;a=b;continue;
            }
            float low=ground.z(a),high=ground.z(b);
            if(std::abs(high-low)>.5f*(b-a).length()){
                previous=false;a=b;continue;
            }
            solid(a,b,width,std::min(low,high)-.16f,std::max(low,high)+height);
            if(wall||screen){
                bool coping=wall&&r.kind==Stone&&r.style;
                budget-=coping?28:wall?16:10;
                if(dst){
                    float cap=wall?.124f:0.f;
                    int tile=screen?ridge::Boards:r.kind==Brick?ridge::Brick:ridge::Flint;
                    Vec3 tint=screen?oak:r.kind==Brick?Vec3{156,99,75}:
                                      r.style?Vec3{171,164,143}:Vec3{153,150,139};
                    tint=scaled(tint,.93f+.14f*grain(r.seed+31*i));
                    beam(*dst,a,b,low-.22f,high-.22f,width,height+.22f-cap,tint,true,tile);
                    if(coping){
                        for(int slab=0;slab<3;++slab){
                            float t=slab/3.f,r=(slab+1)/3.f;
                            float base=low+height-cap;
                            float rise=.93f+.21f*grain(i*79+slab*101);
                            beam(*dst,a+(b-a)*t,a+(b-a)*r,base+(high-low)*t,base+(high-low)*r,
                                 width+.072f*rise,cap*rise,scaled(tint,.10f+rise),false,tile);
                        }
                    }else if(wall)beam(*dst,a,b,low+height-cap,high+height-cap,
                                       width+.076f,cap,scaled(tint,1.08f),false);
                }
            }else{
                // Short compression struts at the outside of long runs
                // and at some corner strainers. Keep the gate swing clear.
                bool timber=r.kind==Timber;
                bool brace=wire&&n>=3&&((i==0&&r.start!=127)||(i+1==n&&r.end!=127));
                bool middle=timber&&height>1.06f;
                budget-=(previous?10:20)+(wire?6:middle?18:12)+(brace?6:0);
                if(dst){
                    // Code 127 joins the rail to a gatepost or stile.
                    if(!previous&&(i||r.start!=127))post(*dst,a,u,low,height,brace?.090f:.072f,c);
                    if(i+1<n||r.end!=127){
                        Vec3 postColour=scaled(c,.87f+.25f*grain(r.seed+31*i));
                        post(*dst,b,u,high,height*(.977f+.042f*grain(r.seed+61*i)),
                             brace&&i+1==n?.09f:.069f,postColour);
                    }
                    if(wire){
                        XY offset=u.left()*.064f;
                        for(float fraction:{.27f,.56f,.878f}){
                            float h=height*fraction;
                            strand(*dst,a+offset,b+offset,low+h,high+h,
                                fraction>.8f?.012f:.008f,{119,116,106});
                        }
                        if(brace){
                            float part=std::min(.45f,1.29f/(b-a).length());
                            XY foot=i?b+(a-b)*part:a+(b-a)*part;
                            beam(*dst,foot,i?b:a,ground.z(foot)-.074f,(i?high:low)+height*.69f,
                                 .091f,.113f,scaled(oak,.92f),false);
                        }
                    }else for(float frac:{.31f,.568f,.832f}){
                        if(!middle&&frac==.568f)continue;
                        float h=height*frac;
                        XY off=u.left()*(timber?.066f:0.f);
                        beam(*dst,a+off,b+off,low+h,high+h,timber?.063f:.058f,
                             timber?.106f:.074f,scaled(c,.94f+.12f*frac),false,
                             timber?int(ridge::Boards):-1);
                    }
                }
            }
            previous=true;a=b;
        }
    }
    // Exactly one branch of a mapped junction owns its patch. A dirt
    // approach flares where people and wheels cut across the inside turn.
    void aprons(const reach::Entry& e){
        const auto bytes=e.footways;
        auto& t=ground.t;
        int left=5+4*e.tier;
        for(unsigned i=0;i<bytes.size&&left;i+=sizeof(Record)){
            Record r;std::memcpy(&r,bytes.data+i,sizeof r);
            if(r.kind<Foot||r.kind>Track||(r.start!=120&&r.end!=120))continue;
            if(r.x>60000||r.y>60000||r.u>60000||r.v>60000)continue;
            unsigned mat=r.style&15;
            if(mat==1||mat==12)continue;
            XY a{t.x+r.x*.01f,t.y+r.y*.01f},b{t.x+r.u*.01f,t.y+r.v*.01f};
            if((b-a).length()<.2f)continue;
            auto patch=[&](XY p,XY d){
                float w=.52f*width(r);
                auto i=t.cell(p.x,p.y);
                if(!left||!ground.free(p)||near(t,e,p,.41f)||
                   (!t.built.empty()&&t.built[i].surface!=128))return;
                XY u=d*(1.f/d.length()),v=u.left();
                if(!ground.free(p+v*w)||!ground.free(p-v*w)||!ground.free(p+u*w))return;
                float f=.87f+.24f*grain(r.seed+53);
                Vec3 soil=scaled(mat==3?Vec3{.47f,.46f,.27f}:Vec3{.594f,.515f,.396f},f);
                shade(p+u*(.16f*w),u,w*1.55f,w*1.35f,.25f,soil,.044f);
                --left;
            };
            if(r.start==120)patch(a,b-a);
            if(r.end==120)patch(b,a-b);
        }
    }
    void objects(const reach::Entry& e){
        const auto bytes=e.footways;
        int furniture=22;
        for(unsigned i=0;i<bytes.size;i+=sizeof(Record)){
            Record r;std::memcpy(&r,bytes.data+i,sizeof r);
            if(r.kind>=Foot)break;
            if(r.x>60000||r.y>60000||!r.kind)continue;
            XY p{ground.t.x+r.x*.01f,ground.t.y+r.y*.01f};
            if(r.kind<=Chicane){
                if(r.v>=80&&r.v<=500&&furniture-- > 0)item(r,p);
            }else if(r.kind<=Screen&&r.u<=60000&&r.v<=60000){
                XY q{ground.t.x+r.u*.01f,ground.t.y+r.v*.01f};
                if((q-p).dot(q-p)>.04f)barrier(r,p,q);
            }
        }
    }
};

// Grazing animals and boots leave a short, ragged fringe. Use two
// differently angled views of the South Downs seed-head atlas. Root
// every leaf fan at its own terrain height, including across a crease.
struct Verge {
    Surface ground;
    Mesh& dst;
    const reach::Entry& e;
    int left;
    float thinning;
    bool clear(XY p,bool post=false)const{
        auto& t=ground.t;
        if(p.x<t.x+1.5f||p.y<t.y+1.5f||p.x>t.x+598.5f||p.y>t.y+598.5f)return false;
        int i=t.cell(p.x,p.y);
        auto m=t.map[i];
        auto field=t.pasture[i];
        return (m&255)>168&&((m>>16)&255)<8&&((field>>5)&7)<6&&
            (t.built.empty()||(!t.built[i].roof&&t.built[i].surface==128))&&
            ground.free(p)&&(post||!near(t,e,p,.37f));
    }
    void sedge(XY p,XY axis,XY side,float h,float dryness,unsigned key){
        float z=ground.z(p);
        XY lean=(side*.37f+axis*(grain(key+7)-.48f))*h;
        float radius=h*(.81f+.57f*grain(key+11));
        float light=1.06f+.18f*grain(key+4);
        Vec3 tint=scaled({.84f+.24f*dryness,1.08f-.113f*dryness,.93f+.096f*dryness},light);
        auto fan=[&](int tile,XY span,XY bow,float low,float high){
            auto point=[&](XY v,float level){
                return Vec3{v.x,v.y,level+(level>0.f?z:ground.z(v))};
            };
            Vec3 a=point(p-span,-.041f),b=point(p+span,-.045f),
                c=point(p+span+bow,high*h),d=point(p-span+bow,low*h);
            float n=grove::packedNormal(a,c,d);
            auto vertex=[&](Vec3 q,float x,float y,float value,float arm){
                return Vertex{q,{.125f*((tile%8)+x),.125f*((tile/8)+y),n},
                                    scaled(tint,value),crownTag(arm)};
            };
            auto A=vertex(a,.061f,.94f,.64f,0.f),B=vertex(b,.94f,.94f,.57f,0.f);
            auto C=vertex(c,.94f,.054f,1.16f,h*high),D=vertex(d,.061f,.054f,1.07f,h*low);
            dst.insert(dst.end(),{A,C,D,C,A,B});
        };
        fan(60,(axis+side*(grain(key+1)-.48f))*radius,lean,1.f,.73f+grain(key+2)*.28f);
        if(grain(key+101)<.52f){
            // Low oblique seed heads remain readable on steep banks.
            XY span=(axis-side*.21f)*radius;
            float n=grove::packedNormal({p.x,p.y,z},{p.x+span.x,p.y+span.y,z+.13f*h},
                                      {p.x+side.x,p.y+side.y,z+.48f*h});
            auto tip=[&](float a,float b,float height,float x,float y){
                XY q=p+span*a+side*(b*h)+lean*(height*.72f);
                Vec3 uv{(6.f+x)*.125f,(7.f+y)*.125f,n};
                return Vertex{{q.x,q.y,ground.z(q)+h*height},uv,scaled(tint,.76f+height*.71f),crownTag(h*height)};
            };
            auto A=tip(-.94f,-.63f,.21f,.065f,.94f),B=tip(.86f,-.58f,.24f,.94f,.94f);
            auto C=tip(.94f,.68f,.53f,.94f,.057f),D=tip(-1.1f,.71f,.65f,.065f,.057f);
            dst.insert(dst.end(),{A,C,D,C,A,B});
        }else fan(61,(axis*(grain(key+12)-.51f)+side*.68f)*radius,
            axis*(.55f*h)+lean*.26f,.58f,.8f);
        --left;
    }
    // Mowers leave small islands on the outboard side of gateposts.
    // Keep away from the hinge, tread, cattle grids and carriageways.
    void post(const Record& r,XY p){
        if(r.style&2)return;
        float phi=r.u*.00009587379924f;
        XY f{std::cos(phi),std::sin(phi)},s{f.y,-f.x};
        float half=r.kind==Stile?.75f:.5f*std::clamp(r.v*.01f,1.26f,4.35f);
        unsigned key=r.seed*18433u+27;
        for(float side:{-1.f,1.f}){
            key+=241;
            if(grain(key)>.79f)continue;
            for(int i=0;i<3&&left>0;i++){
                unsigned v=key+i*71+17;
                XY q=p+f*((grain(v+2)-.5f)*.91f)+s*(side*(half+.21f+.48f*grain(v+1)));
                if(!clear(q,true)||pathNear(ground.t,e,q,.06f))continue;
                sedge(q,f,s*side,.19f+.21f*grain(v+3),grain(key+5),v+19);
            }
        }
    }
    // Uneven beds of seed heads, low at wheel level, taller behind.
    // On grazed fields leave the centre alone, with a few rank tufts
    // along surveyed fence bottoms where stock cannot graze as closely.
    void bank(const Record& r,XY a,XY b){
        float span=(b-a).length();
        if(span<4.1f||left<=0||r.kind==Steps)return;
        int mat=r.style&15;
        bool fence=r.kind<Foot,paved=!fence&&(mat==1||mat==12);
        XY u=(b-a)*(1.f/span);
        unsigned seed=grove::hashAt(int(std::floor(a.x)),int(std::floor(a.y)))+r.seed*373u;
        float stride=thinning*(e.tier==3?13.f:e.tier==2?24.f:44.f)*(paved?1.7f:fence?1.36f:1.f);
        float rim=fence?(r.kind>=Stone?.33f:.12f):width(r)*(paved?.58f:.5f);
        for(float s=1.34f+grain(seed)*stride;s<span-1.2f&&left>0;
            s+=stride*(.68f+.73f*grain(seed+43)),seed+=8129u){
            XY centre=a+u*s,side=u.left()*(grain(seed+1)<.5f?-1.f:1.f);
            float dryness=grain(grove::hashAt(int(std::floor(centre.x*.04f)),int(std::floor(centre.y*.04f))));
            float h=.312f+.36f*grain(seed+2);
            int count=fence?4:4+int(grain(seed+3)*6.97f);
            float gap=.31f+.43f*grain(seed+5);
            for(int j=0;j<count&&left>0;++j){
                unsigned v=seed+j*137+17;
                float distance=(float(j)-.46f*count+grain(v)-.5f)*gap;
                if(s+distance<.68f||span-s-distance<.68f)continue;
                float level=grain(v+1);
                XY bank=side*((!fence&&j%3==1&&grain(seed+91)>.53f)?-1.f:1.f);
                XY p=centre+u*distance+bank*(rim+.047f+level*(fence?.39f:.838f));
                if(!clear(p,fence)||pathNear(ground.t,e,p,.045f))continue;
                float amount=fence?.89f-.27f*level:.51f+.39f*level;
                auto plot=ground.t.pasture[ground.t.cell(p.x,p.y)];
                unsigned kind=(plot>>5)&7;
                float scale=kind==4?.43f:kind==5?.65f:kind==3?.88f:1.f;
                float heat=kind==4?.72f+dryness*.27f:dryness;
                sedge(p,u,bank,h*amount*scale*(.86f+.38f*grain(v+2)),heat,v+13);
            }
        }
    }
};
// Short, crushed cereal along a bootprint or tyre. A narrow band of
// warm husks lies against cooler living stems. Cut ground also shows
// an irregular broken lip of earth. Keep the crop inside each parcel.
struct Damage {
    Surface ground;
    Mesh& dst;
    const reach::Entry& e;
    int left;
    void facet(Vec3 a,Vec3 b,Vec3 c,Vec3 tint,float amount=.86f){
        Vec3 n{0,0,amount};
        float tag=elements::stalkTag();
        dst.insert(dst.end(),{{a,n,scaled(tint,.71f),tag},{b,n,scaled(tint,.87f),tag},
                              {c,n,scaled(tint,1.14f),tag}});
        --left;
    }
    void bed(XY p,XY u,XY side,int field,unsigned key){
        auto& t=ground.t;
        int k=t.cell(p.x,p.y);
        unsigned tag=t.pasture[k]&255;
        float angle=(tag&31)*.09817477f;
        XY row{cosf(angle),sinf(angle)};
        if(row.dot(u)<0)row=row*(-1.f);
        auto random=[&](unsigned n){return grain(key+n);};
        float strength=.71f+.34f*random(61);
        Vec3 chaff=field==3?Vec3{.675f,.61f,.323f}:Vec3{.743f,.601f,.349f};
        Vec3 culm=field==3?Vec3{.41f,.47f,.198f}:Vec3{.587f,.464f,.224f};
        Vec3 soil=scaled({.485f,.384f,.267f},.82f+.33f*random(32));
        auto lift=[&](XY q,float z){return Vec3{q.x,q.y,ground.z(q)+z};};
        int n=4+int(random(57)*4.99f);
        float run=.69f+random(34)*.88f;
        for(int i=0;i<n&&left>=5;++i){
            unsigned h=i*91u+100u;
            XY root=p+u*((random(h)-.5f)*run)+side*(.41f*random(h+1)-.09f);
            auto at=t.cell(root.x,root.y);
            if((t.pasture[at]&255)!=tag||!ground.free(root))continue;
            float base=.021f+.017f*random(h+6);
            if((field==4&&random(h+2)<.38f)||(field==3&&random(h+2)<.11f)){
                // Small soil fragments have a fractured, shaded face.
                float r=.052f+.099f*random(h+9);
                Vec3 top=lift(root,.047f+r*(.27f+.31f*random(h+3)));
                auto A=lift(root-u*r,-.012f),B=lift(root-side*(r*.64f),-.017f);
                auto C=lift(root+u*(r*1.23f),-.011f),D=lift(root+side*(r*.69f),-.016f);
                facet(A,B,top,soil);facet(B,C,top,scaled(soil,1.14f));
                facet(C,D,top,soil);facet(D,A,top,scaled(soil,.81f));
                continue;
            }
            float height=(field==3?.092f:field==5?.053f:.044f)*(.69f+1.48f*random(h+2));
            bool bruised=field==3&&(t.pasture[at]>>8)>=7&&random(h+12)>.57f;
            if(bruised)height=.17f+.219f*random(h+15);
            float reach=(.135f+.319f*random(h+3))*(field==3?1.18f:.87f);
            XY dir=(u*(.42f+random(h+5)*.56f)+row*.26f+side*((random(h+4)-.54f)*.79f))*reach;
            float r=.012f+.018f*random(h+7);
            auto sw=lift(root-side*r,-.014f),se=lift(root+side*r,-.01f);
            auto mid=lift(root+dir*.39f,base+height);
            auto alt=lift(root+dir*.39f-side*r,base+height*.81f);
            auto tip=lift(root+dir,.045f+height*((bruised?.52f:.18f)+.54f*random(h+8)));
            Vec3 blade=scaled(random(h+13)<.54f?culm:chaff,strength);
            facet(sw,se,mid,blade);facet(mid,alt,sw,blade);facet(mid,alt,tip,blade);
            if(bruised)facet(mid,alt,lift(root+dir*.17f+side*.157f,height*.67f),scaled(culm,.85f));
            if(field==3&&random(h+11)>.43f){
                auto ear=lift(root+dir*1.27f,tip.z-ground.z(root+dir)+.021f);
                auto base=lift(root+dir+side*(r*1.62f),tip.z-ground.z(root+dir)-.005f);
                facet(base,tip,ear,scaled(chaff,strength));
            }
        }
    }
    void along(const Record& r,XY a,XY b){
        auto& t=ground.t;
        float len=(b-a).length();
        if(len<2.1f||(r.style&15)==1||(r.style&15)==12)return;
        XY u=(b-a)*(1.f/len);
        unsigned seed=grove::hashAt(int(std::floor(a.x)),int(std::floor(a.y)))+r.seed*9629u;
        float spacing=e.tier==3?3.83f:e.tier==2?6.41f:10.25f;
        float taper=tipRun(r,len,.76f*width(r));
        float begin=r.start==126?taper:.97f,end=r.end==126?taper:.97f;
        for(float run=begin+grain(seed)*spacing;run<len-end&&left>=5;
            run+=spacing*(.53f+.94f*grain(seed+67)),seed+=179u){
            XY side=u.left()*(grain(seed+1)<.5f?1.f:-1.f);
            XY p=a+u*run+side*(tread(r)+.013f+.119f*grain(seed+9));
            if(p.x<t.x+2||p.x>t.x+598||p.y<t.y+2||p.y>t.y+598)continue;
            int i=t.cell(p.x,p.y);
            auto tag=t.pasture[i];
            int field=(tag>>5)&7;
            if(field<3||field>5||(tag>>8)<2||((t.map[i]>>16)&255)>6||
               (!t.built.empty()&&(t.built[i].roof||t.built[i].surface!=128))||
               !ground.free(p)||near(t,e,p,1.09f))continue;
            if(std::abs(ground.z(p+u)-ground.z(p-u))>.91f)continue;
            bed(p,u,side,field,seed);
        }
    }
    void scatter(){
        auto& t=ground.t;
        if(t.pasture.size()!=reach::texels)return;
        auto bytes=e.footways;
        for(unsigned i=0;i<bytes.size&&left>=5;i+=sizeof(Record)){
            Record r;std::memcpy(&r,bytes.data+i,sizeof r);
            if(r.kind<Foot||r.kind>Track||r.x>60000||r.y>60000||r.u>60000||r.v>60000)continue;
            along(r,{t.x+r.x*.01f,t.y+r.y*.01f},{t.x+r.u*.01f,t.y+r.v*.01f});
        }
    }
};
inline int damageLimit(int tier){return tier==3?1944:tier==2?1008:528;}

// Clip the full trail including both wheel ruts to reach::surface. Work
// in cell-local metres to keep centimetre marks stable far from home.
struct Trails {
    Surface ground;
    Mesh& dst;
    size_t limit;
    const reach::Entry* entry=nullptr;
    int approaches=0;
    float approachLength=0;
    bool approach(XY& p,XY u,float length){
        float gap=extend(ground,entry,p,u,length);
        if(gap<=0)return false;
        ++approaches;approachLength+=gap;
        return true;
    }
    // A continuous weight over the 2 m parcel atlas keeps the change
    // between an uncut crop, a headland and a worked field gradual.
    float plot(XY p)const{
        auto& t=ground.t;
        if(t.pasture.size()!=reach::texels)return 0.f;
        auto coord=[](float v){return std::clamp(.5f*v+3.5f,0.f,reach::side-1.01f);};
        float x=coord(p.x-t.x),y=coord(p.y-t.y);
        int k=int(y)*reach::side+int(x);
        float ax=x-int(x),ay=y-int(y);
        auto sample=[&](int i){
            unsigned tag=t.pasture[i],field=(tag>>5)&7;
            if(field<3||field>5)return 0.f;
            float dry=field==3?1.f:field==4?-1.f:-.6f;
            float variation=t.cultivation.size()!=reach::texels?1.f:
                std::clamp(.949f+(float(t.cultivation[i])-128.f)*.002f,.69f,1.f);
            return dry*variation*std::min(1.f,.465f+.082f*float(tag>>8));
        };
        auto row=[&](int i){return sample(i)*(1.f-ax)+sample(i+1)*ax;};
        return row(k)*(1.f-ay)+row(k+reach::side)*ay;
    }
    void strip(XY a,XY b,XY na,XY nb,float material,float ra,float rb,Vec3 colour,float lift,bool faint=false){
        auto& t=ground.t;
        XY shape[]={a-na*ra,b-nb*rb,b+nb*rb,a+na*ra};
        float length=(b-a).length();
        if(length<.055f)return;
        XY axis=(b-a)*(1.f/length),normal=axis.left();
        auto albedo=scaled(colour,1.f/255.f);
        XY lo=a,hi=a;
        for(auto v:shape){
            lo.x=std::min(lo.x,v.x);lo.y=std::min(lo.y,v.y);
            hi.x=std::max(hi.x,v.x);hi.y=std::max(hi.y,v.y);
        }
        float step=t.pitch();
        float d=float(step);
        int il=std::max(0,int((lo.x-t.x)/d)),ir=std::min(int(600/step)-1,int((hi.x-t.x)/d));
        int jl=std::max(0,int((lo.y-t.y)/d)),jr=std::min(int(600/step)-1,int((hi.y-t.y)/d));
        for(int j=jl;j<=jr;++j)for(int i=il;i<=ir;++i){
            XY origin{float(t.x+i*step),float(t.y+j*step)};
            ridge::Clip c;
            for(auto q:shape)c.p[c.n++]=q-origin;
            c=c.cut({1,0},0).cut({0,1},0).cut({-1,0},-d).cut({0,-1},-d);
            if(c.n<3)continue;
            XY mid{};
            for(int k=0;k<c.n;++k)mid=mid+c.p[k];
            mid=origin+mid*(1.f/c.n);
            // Let service drives cover the last few inches of a path.
            // Their own surfaces sit above the trail on the same facets.
            bool blocked=!ground.free(mid,true);
            float h=ground.z(origin),x=ground.z(origin+XY{d,0}),
                  y=ground.z(origin+XY{0,d}),xy=ground.z(origin+XY{d,d});
            auto facet=[&](ridge::Clip poly,float low,float sx,float sy){
                auto vertex=[&](XY q){
                    // A clipped value a few ulps below zero would select
                    // the outer terrain sampler at a page on either axis.
                    q.x=std::clamp(q.x,0.f,d);q.y=std::clamp(q.y,0.f,d);
                    XY v=(origin-a)+q;
                    float run=axis.dot(v);
                    float radius=ra+(rb-ra)*std::clamp(run/length,0.f,1.f);
                    Vec3 pos{origin.x+q.x,origin.y+q.y,low+q.x*sx+q.y*sy+lift};
                    Vec3 tint=albedo;
                    float local=0.f;
                    if(material>=16.f&&material<19.f){
                        local=plot({pos.x,pos.y});
                        float dry=std::max(0.f,-local);
                        float weight=std::abs(local)*(material==18.f?.23f:material==16.f?.28f:faint?.79f:.47f);
                        // Rubbed soil on a cut crop, cooler compressed
                        // grass on a standing field. Keep mapped stone.
                        tint.x+=(.548f+.078f*dry-tint.x)*weight;
                        tint.y+=(.487f+.014f*dry-tint.y)*weight;
                        tint.z+=(.321f+.021f*dry-tint.z)*weight;
                    }
                    return Vertex{pos,{normal.dot(v)/radius,local+(faint?3.f:0.f),material},tint,1.75f};
                };
                for(int k=2;k<poly.n&&dst.size()<limit;++k){
                    auto a=vertex(poly.p[0]),b=vertex(poly.p[k-1]),c=vertex(poly.p[k]);
                    if((b.p.x-a.p.x)*(c.p.y-a.p.y)-(c.p.x-a.p.x)*(b.p.y-a.p.y)<.00028f)continue;
                    dst.push_back(a);dst.push_back(b);dst.push_back(c);
                }
            };
            auto surface=[&](const ridge::Clip& shape){
                facet(shape.cut({-1,-1},-d),h,(x-h)/d,(y-h)/d);
                facet(shape.cut({1,1},d),x+y-xy,(xy-y)/d,(xy-x)/d);
            };
            if(!blocked){surface(c);continue;}
            // A blocked centroid can represent 10 m of partly dry
            // ground. Recover only cells passing the native 2 m mask.
            for(float v=-std::fmod(j*step,2.f);v<step;v+=2)for(float u=-std::fmod(i*step,2.f);u<step;u+=2){
                XY centre=origin+XY{u+1.f,v+1.f};
                if(centre.x+1.f<lo.x||centre.x-1.f>hi.x||
                   centre.y+1.f<lo.y||centre.y-1.f>hi.y||!ground.free(centre,true))continue;
                auto patch=c.cut({1,0},float(u)).cut({0,1},float(v))
                            .cut({-1,0},-u-2.f).cut({0,-1},-v-2.f);
                if(patch.n>=3)surface(patch);
            }
        }
    }
    void way(const Record& r,XY p,XY q){
        XY d=q-p;
        float length=d.length();if(length<.21f)return;
        XY u=d*(1.f/length),n=u.left();
        bool track=r.kind==Track,stairs=r.kind==Steps;
        float span=width(r);
        bool start=r.start==126,end=r.end==126;
        bool screened=(r.style&192)==192;
        if(screened&&(start||end)){
            if(start&&approach(p,u*(-1.f),length))start=false;
            if(end&&approach(q,u,length))end=false;
        }
        unsigned mat=r.style&15u;
        bool paved=mat==1||mat==12, gravel=mat==2||mat==7||mat==6;
        bool ruts=track&&!paved&&span>=1.8f&&((r.style&16)==0||mat==11);
        float material=stairs?14.f:ruts?16.f:paved?19.f:gravel?18.f:17.f;
        float rad=ruts?std::clamp(.539f*span,1.26f,1.83f):
            span*(stairs?.48f:paved?.69f:gravel?.656f:mat==3?.548f:.622f);
        if(!ruts&&!paved&&(r.style&64))rad=std::max(.427f,rad*.855f);
        if(!paved&&!stairs)rad*=1.33f; // shoulder and edge, tread unchanged
        float t=std::clamp(.46f*length/rad,.08f,1.21f);
        XY na=r.start>=120?n:n+u*std::clamp(r.start/96.f,-t,t);
        XY nb=r.end>=120?n:n-u*std::clamp(r.end/96.f,-t,t);
        // Reconstruct the missing outer corners at oblique page crossings.
        // Only the part intersecting this page's terrain can generate faces.
        auto extension=[&](uint16_t x,uint16_t y){
            float f=1.f;
            if(x==0||x==60000)f=std::min(f,std::abs(u.x));
            if(y==0||y==60000)f=std::min(f,std::abs(u.y));
            return f==1.f?0.f:std::min(16.f,rad/std::max(.06f,f));
        };
        p=p-u*extension(r.x,r.y);
        q=q+u*extension(r.u,r.v);
        d=q-p;length=d.length();
        constexpr Vec3 palette[]={
            {168,152,112},{132,127,116},{176,165,143},{140,146,96},
            {157,136,102},{132,111,83},{204,191,157},{176,158,127},
            {126,105,79},{189,162,115},{136,113,78},{173,166,149},
            {161,144,123}};
        Vec3 colour=palette[mat<13?mat:0];
        float hue=.94f+.124f*grain(r.seed);
        // Fade an uncertain tip gradually into the underlying sward.
        float taper=tipRun(r,length,rad);
        int steps=std::max(1,int(std::ceil(length/(stairs?12.f:22.f))));
        float body=length-taper*(start+end);
        auto wear=[&](XY p){
            float delta=grain(grove::hashAt(int(std::floor(p.x)),int(std::floor(p.y))))-.5f;
            return 1.f+(ruts?.072f:paved?.021f:.237f)*delta;
        };
        XY a=p;
        float ra=start?.12f*rad:rad*wear(a);
        for(int i=-int(start);i<steps+int(end)&&dst.size()<limit;i++){
            XY b=i>=steps?q:p+u*((start?taper:0)+body*(float(i+1)/steps));
            float rb=i>=steps?.12f*rad:rad*wear(b);
            auto shade=scaled(colour,hue*(.966f+.069f*grain(31*i+r.seed)));
            auto left=i?n:na,right=i+1<steps||end?n:nb;
            strip(a,b,left,right,material,ra,rb,shade,stairs?.046f:.035f,screened&&!paved&&!stairs);
            if(stairs){
                int count=std::clamp(int((b-a).length()/.39f),1,32);
                for(int k=0;k<count&&dst.size()<limit;++k){
                    auto m=a+(b-a)*((k+.5f)/count);
                    strip(m-u*.046f,m+u*.046f,n,n,14.f,rad,rad,scaled(shade,.65f),.066f);
                }
            }
            a=b;ra=rb;
        }
    }
    void paths(const reach::Entry& e){
        const auto bytes=e.footways;
        auto& t=ground.t;
        for(unsigned i=0;i<bytes.size&&dst.size()<limit;i+=sizeof(Record)){
            Record r;std::memcpy(&r,bytes.data+i,sizeof r);
            if(r.kind<Foot||r.kind>Steps||r.kind==24||r.x>60000||r.y>60000||r.u>60000||r.v>60000)continue;
            way(r,{t.x+r.x*.01f,t.y+r.y*.01f},{t.x+r.u*.01f,t.y+r.v*.01f});
        }
    }
    void margins(const reach::Entry& e){
        const auto bytes=e.footways;
        auto& t=ground.t;
        if(t.pasture.empty())return;
        // Spread the verge budget along the network instead of spending
        // every blade on the first long fence in a densely mapped page.
        float demand=0.f;
        for(unsigned i=0;i<bytes.size;i+=sizeof(Record)){
            Record r;std::memcpy(&r,bytes.data+i,sizeof r);
            if(r.kind<Wire||r.kind>Track)continue;
            XY d{float(r.u-r.x),float(r.v-r.y)};
            demand+=d.length()*(r.kind<Foot?.0042f:.01f);
        }
        float thin=std::clamp(demand/(e.tier==3?1010.f:e.tier==2?1080.f:1250.f),1.f,3.17f);
        Verge v{ground,dst,e,e.tier==3?297:e.tier==2?137:69,thin};
        for(unsigned i=0;i<bytes.size&&v.left;i+=sizeof(Record)){
            Record r;std::memcpy(&r,bytes.data+i,sizeof r);
            if(r.x>60000||r.y>60000)continue;
            if(r.kind>=Gate&&r.kind<=Kissing){
                v.post(r,{t.x+r.x*.01f,t.y+r.y*.01f});
                continue;
            }
            if(r.kind<Wire||r.kind>Track||r.u>60000||r.v>60000)continue;
            v.bank(r,{t.x+r.x*.01f,t.y+r.y*.01f},{t.x+r.u*.01f,t.y+r.v*.01f});
        }
    }
};

inline void draw(reach::Page& t,const Land& land,const reach::Entry& e,bool detail,Mesh& dst){
    if(!detail||!readable(t,e))return;
    Surface ground{t,land,airdrome::tile(t.x,t.y)};
    auto ignore=[](float,float,float,float,float,float,float,float){};
    Builder<decltype(ignore)> b{ground,&dst,ignore,barrierLimit(e.tier)};
    b.objects(e);
    b.aprons(e);
    Trails paths{ground,dst,dst.size()+size_t(3*pathLimit(e.tier)),&e};
    paths.paths(e);
    paths.margins(e);
    Damage{ground,dst,e,damageLimit(e.tier)}.scatter();
}

template<class Emit>
inline void contacts(reach::Page& t,const Land& land,const reach::Entry& e,Emit emit){
    if(!readable(t,e))return;
    Surface ground{t,land,airdrome::tile(t.x,t.y)};
    Builder<Emit>{ground,nullptr,emit,barrierLimit(e.tier)}.objects(e);
}
} // namespace xcfootways
