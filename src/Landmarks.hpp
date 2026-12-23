#pragma once
#include "Margins.hpp"

namespace downs {
// Solid scenery is batched separately from the wind-driven scrub. Local
// colour values use the same baked sun direction as the original houses.
struct Model {
    Scene& s;
    ridge::Grid grid;
    const Site& f;
    float base;
    Vec3 at(float x,float y,float h)const{
        XY p=f.at(x,y);return {p.x,p.y,base+h};
    }
    Vec3 ground(float x,float y,float h)const{
        XY p=f.at(x,y);return {p.x,p.y,landZ(s.land,p)+h};
    }
    void shade(XY p,float h,float broad,float darkness){
        XY end=p+XY{-2.02f,1.24f}*h;
        grid.stroke(p,end,broad+1,[&](int i,float d){
            ridge::paint(s.ground.pixels[i],{39,44,39},darkness*ridge::sat(broad+1-d));
        });
    }
    // Endpoints carry the segment direction, radius and side. Both
    // renderers widen only the sample footprint of a fine line. The two
    // edges keep the intended projected area as the camera moves away.
    void rod(Vec3 a,Vec3 b,float radius,Vec3 colour){
        float x=b.x-a.x,y=b.y-a.y,z=b.z-a.z;
        float len=std::sqrt(x*x+y*y+z*z);
        if(len<.0001f)return;
        auto encode=[&](float v){return uint32_t(std::clamp(128.f+v*127.5f/len,0.f,255.f));};
        float n=float(encode(x)|(encode(y)<<8)|(encode(z)<<16));
        auto vertex=[&](Vec3 p,float side){
            return Vertex{p,{side,radius,n},ridge::scaled(colour,.84f/255.f),1.125f};
        };
        auto l=vertex(a,0),r=vertex(a,1),u=vertex(b,0),v=vertex(b,1);
        s.world.insert(s.world.end(),{l,u,v,l,v,r});
    }
    void band(float x,float y,float low,float high,float lower,float upper,int sides,Vec3 colour){
        auto p=[&](int i,float r,float h){
            float t=(i+.5f)*6.2831853f/sides;
            return at(x+r*std::cos(t),y+r*std::sin(t),h);
        };
        for(int i=0;i<sides;++i)
            ridge::quad(s.world,p(i,lower,low),p(i+1,lower,low),p(i+1,upper,high),p(i,upper,high),colour,.91f);
    }
    void mill(){
        // Rock Mill, Washington. The brick base joins the existing house.
        // The dark smock has a gallery and a pointed cap. No sails.
        Vec3 brick{217,210,188},board{54,51,46},rail{93,83,70};
        band(0,0,-1.2f,4.5f,4.64f,4.64f,16,brick);
        band(0,0,4.5f,4.88f,4.76f,3.65f,16,{89,78,68});
        band(0,0,4.82f,12.24f,3.76f,2.42f,8,board);
        band(0,0,12.12f,12.38f,3.39f,3.39f,8,rail);
        band(0,0,12.38f,12.41f,3.39f,2.30f,8,{101,91,76});
        band(0,0,12.36f,13.3f,2.30f,2.32f,8,{55,53,49});
        band(0,0,13.28f,15.9f,2.65f,.05f,8,{78,76,72});
        for(int j=0;j<8;++j){
            float a=6.2831853f*j/8;
            auto p=[&](float x,float y,float z){return at(x*std::cos(a)-y*std::sin(a),x*std::sin(a)+y*std::cos(a),z);};
            rod(p(3.06f,-1.27f,12.38f),p(3.06f,-1.27f,13.29f),.058f,rail);
            rod(p(3.06f,-1.27f,13.28f),p(3.06f,1.27f,13.28f),.055f,rail);
            rod(p(2.50f,0,10.83f),p(3.01f,0,12.16f),.083f,rail);
            for(float z:{1.52f,6.28f,9.30f}){
                if(z>8&&(j&1))continue;
                auto panel=[&](float y,float h,float bias){
                    float x=z<4?4.68f:.92388f*(3.76f-(z+h-4.82f)*.18f);
                    return p(x+bias,y,z+h);
                };
                auto window=[&](float y,float h,float d,Vec3 c){
                    ridge::quad(s.world,panel(-y,0,d),panel(y,0,d),panel(y,h,d),panel(-y,h,d),c);
                };
                window(.50f,1.33f,.05f,brick);window(.39f,1.21f,.085f,{57,66,69});
                rod(panel(0,0,.11f),panel(0,1.20f,.11f),.036f,brick);
            }
        }
        shade(f.p,12,2.4f,.46f);
    }
    void support(){
        bool mast=f.kind=='M'||f.kind=='A';
        bool steel=f.kind=='Y'||f.kind=='A';
        float height=mast?(f.l>0?f.l:(steel?47.f:24.f)):steel?31.f:9.1f;
        Vec3 zinc=steel?Vec3{145,149,146}:mast?Vec3{165,169,168}:Vec3{103,91,74};
        if(steel){
            float width=mast?2.34f:3.36f;
            auto node=[&](int i,int j){
                float z=j/8.f,r=width*(.15f+.85f*(1-z)*(1-z));
                return at((i&2)?r:-r,((i+1)&2)?r:-r,height*z-(j?0:1.64f));
            };
            for(int j=0;j<8;++j)for(int i=0;i<4;++i){
                rod(node(i,j),node(i,j+1),.124f-.006f*j,zinc);
                rod(node(i,j),node((i+1)%4,j),.065f,zinc);
                rod(node(i,j),node((i+1)%4,j+1),.062f,zinc);
                if(j<5)rod(node(i,j+1),node((i+1)%4,j),.062f,zinc);
            }
        }else rod(at(0,0,-.35f),at(0,0,height),mast?.18f:.138f,zinc);
        if(mast){
            rod(at(0,0,height-.9f),at(0,0,height+2),.075f,zinc);
            for(int k=0;k<(steel?3:1);++k){
                float z=height-2.f-4.f*k;
                float r=steel?1.42f:.85f;
                for(int j=0;j<3;++j){
                    float a=j*2.0944f+float(f.id%71)*.084f;
                    float x=std::cos(a)*r,y=std::sin(a)*r;
                    rod(at(0,0,z),at(x,y,z),.085f,zinc);
                    rod(at(x,y,z-.95f),at(x,y,z+1.06f),.21f,{197,195,181});
                }
            }
        }else{
            for(int j=0;j<(steel?3:1);++j){
                float span=steel?(j==1?5.6f:4.45f):1.22f,h=steel?19.f+4.5f*j:8.68f;
                rod(at(0,-span,h),at(0,span,h),steel?.165f:.094f,zinc);
                if(steel)for(float y:{-span,span}){
                    rod(at(0,0,h+2.2f),at(0,y,h),.122f,zinc);
                    rod(at(0,y,h),at(0,y,h-1.f),.105f,{72,79,79});
                }
            }
        }
        shade(f.p,height*.92f,steel?1.26f:.44f,steel?.39f:.19f);
        if(steel){
            XY cast{-2.02f,1.24f};
            auto mark=[&](XY a,XY b,float width){
                auto n=(b-a).left()*(width/(b-a).length());
                XY footprint[4]={a-n,b-n,b+n,a+n};
                ridge::traceStrip(s,footprint,0,0,23700,8700,[&](XY p,float z,float,float){
                    s.world.push_back({{p.x,p.y,z+.035f},{0,0,1},{.72f,.77f,.81f},0});
                });
            };
            for(float side:{-1.f,1.f})mark(f.p+XY{1.16f,1.89f}*side,f.p+cast*height,.31f);
            if(!mast)for(int j=0;j<3;++j){
                XY p=f.p+cast*(19+4.5f*j),v=f.u.left()*(j==1?5.6f:4.45f);
                mark(p-v,p+v,.44f);
            }
        }
    }
    void wires(const Survey& survey){
        bool large=f.kind=='H';
        // A bend in a line rotates its support. Snap both ends of the
        // span to those actual arms rather than to the straight chord.
        XY ends[2]={f.at(-f.l*.5f,0),f.at(f.l*.5f,0)};
        XY normals[2]{};int matches=0;
        for(auto& post:survey.sites)if(post.kind==(large?'Y':'U')){
            for(int i:{0,1}){
                XY delta=post.p-ends[i];
                if(delta.dot(delta)>.0025f)continue;
                auto arm=post.u.left();
                normals[i]=arm.dot(f.u.left())>0?arm:arm*(-1.f);
                ends[i]=post.p;++matches;
            }
        }
        if(matches!=2)return;
        int steps=large?12:6;
        for(int row=0;row<(large?3:1);++row){
            float h=large?18.f+4.5f*row:8.68f;
            float w=large?(row==1?5.6f:4.45f):1.16f;
            float sag=std::min(large?8.f:1.46f,f.l*.0175f);
            for(float sign:{-1.f,1.f}){
                auto tip=[&](int i){
                    auto xy=ends[i]+normals[i]*(w*sign);
                    return Vec3{xy.x,xy.y,landZ(s.land,ends[i])+h};
                };
                Vec3 a=tip(0),b=tip(1);
                auto pos=[&](float t){
                    return Vec3{a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,
                                a.z+(b.z-a.z)*t-4*t*(1-t)*sag};
                };
                auto prev=pos(0);
                for(int i=1;i<=steps;++i){
                    auto next=pos(float(i)/steps);
                    rod(prev,next,large?.042f:.024f,{113,119,119});prev=next;
                }
            }
        }
    }
    // Clip painted strips to each ground triangle. Keep the broad, soft
    // footprint in the base map even after the nearby detail has gone.
    void strip(XY a,XY b,float width,Vec3 colour,float lift=.035f){
        auto side=(b-a).left()*(width*.5f/std::max(.001f,(b-a).length()));
        XY rect[4]={a-side,b-side,b+side,a+side};
        ridge::traceStrip(s,rect,0,0,23700,8700,[&](XY p,float z,float,float){
            bool stone=f.kind=='G'||f.kind=='D';
            s.world.push_back({{p.x,p.y,z+lift},{0,0,stone?10.f:1.f},ridge::scaled(colour,1.f/255.f),stone?1.75f:1.f});
        });
    }
    // Small-scale geometry only inside the screened garden footprint.
    // A patch of ground, a pale threshold and clipped planting form a
    // coherent edge. No claim of a specific fence, outbuilding or tree.
    void garden(){
        unsigned seed=grove::hashAt(int(f.p.x*10),int(f.p.y*10));
        float side=grain(seed+1)<.5f?-1.f:1.f;
        float patio=grain(seed+2)<.71f?std::min(f.l*.32f,2.2f+grain(seed)*1.8f):0.f;
        float run=f.w*(.26f+.13f*grain(seed+4));
        float start=-f.l*.5f,end=f.l*.5f,edge=f.w*.5f;
        // Ground-colour modulation preserves the field grain and light.
        // Clip to the same triangles as the lawns so there is no floating
        // plate or coplanar surface changing with view direction.
        XY lawn[4]={f.at(start,-edge),f.at(end,-edge),f.at(end,edge),f.at(start,edge)};
        float k=.86f+.18f*grain(seed+51);
        ridge::traceStrip(s,lawn,0,0,23700,8700,[&](XY p,float z,float,float){
            float x=(p-f.p).dot(f.u),y=(p-f.p).dot(f.u.left());
            float shade=1.f-.28f*ridge::sat(1.2f-edge+y*side)-.16f*ridge::sat(start+1.7f-x);
            float level=k*shade;
            s.world.push_back({{p.x,p.y,z+.019f},{0,0,1},{.97f*level,1.042f*level,.93f*level},0});
        });
        if(patio>.1f){
            Vec3 stone=ridge::scaled({151,140,120},.79f+.19f*grain(seed+5));
            strip(f.at(start,0),f.at(start+patio,0),run*2,stone);
            if(grain(seed+6)<.56f){
                float y=-side*run*.74f;
                strip(f.at(start+patio,y),f.at(end*.81f,y),.61f,ridge::scaled(stone,.87f));
            }
        }
        if(grain(seed+71)<.19f)return;
        Vec3 colour=ridge::scaled({78+15*grain(seed+17),100,58},.73f+.39f*grain(seed+31));
        float high=.77f+grain(seed+27)*.99f;
        if(grain(seed+145)<.79f)high*=.81f;
        auto hedge=[&](XY a,XY b,float height){
            XY d=b-a;
            XY n=d.left()*(.35f/d.length());
            float za=landZ(s.land,a),zb=landZ(s.land,b);
            auto v=[&](XY p,float z,float off,float h){
                auto at=p+n*off;
                return Vec3{at.x,at.y,z+h};
            };
            Vec3 p[4]={v(a,za,-1,-.32f),v(b,zb,-1,-.32f),v(b,zb,1,-.32f),v(a,za,1,-.32f)};
            Vec3 q[4]={v(a,za,-.85f,height),v(b,zb,-.85f,height*.94f),
                        v(b,zb,.85f,height*.97f),v(a,za,.85f,height*1.04f)};
            auto first=s.world.size();
            for(int j=0;j<4;++j)ridge::quad(s.world,p[j],p[(j+1)%4],q[(j+1)%4],q[j],colour,.55f);
            ridge::quad(s.world,q[0],q[1],q[2],q[3],ridge::scaled(colour,1.08f));
            // These are existing clipped garden borders, separate from
            // TreeLab plants. Keep their coordinates and baked exposure.
            XY u=d*(1.f/std::max(.001f,d.length()));
            for(auto i=first;i<s.world.size();i++){
                auto& v=s.world[i];
                XY local{v.p.x-a.x,v.p.y-a.y};
                bool top=i-first>=24,endFace=((i-first)/6)%2;
                v.n={local.dot(endFace?u.left():u)+grain(seed)*4.f,
                     top?local.dot(u.left()):v.p.z-za,11.f};
                v.kind=1.75f;
            }
        };
        float y=side*(edge-.45f);
        hedge(f.at(start+.56f+patio*.42f,y),f.at(end-.44f,y),high);
        if(grain(seed+28)>.44f)hedge(f.at(end-.45f,y),f.at(end-.45f,-y*.82f),.83f*high);
    }
    void sport(){
        bool rugby=f.kind=='R',tennis=f.kind=='T';
        Vec3 paint{161,167,134},post{227,225,211};
        Vec3 turf=rugby?Vec3{103,131,68}:tennis?Vec3{76,106,83}:Vec3{73,135,145};
        grid.box(f.shape(),{},0,[&](int i,float edge,float){
            XY p{float(i%grid.w)*2+1,8999.f-float(i/grid.w)*2};
            float mowing=rugby?.973f+.033f*std::cos((p-f.p).dot(f.u)*.494f):1.f;
            ridge::paint(s.ground.pixels[i],ridge::scaled(turf,mowing),(.38f+.23f*ridge::sat(edge))*(rugby?1.f:1.38f));
        });
        float l=rugby?std::min(50.f,f.l*.399f):tennis?std::min(11.885f,.466f*f.l):f.l*.5f;
        float w=rugby?std::min(35.f,f.w*.45f):tennis?std::min(5.485f,.461f*f.w):f.w*.5f;
        auto line=[&](float x,float y,float a,float b){
            strip(f.at(x,y),f.at(a,b),rugby?.21f:tennis?.105f:.38f,paint);
        };
        if(!rugby&&!tennis){
            strip(f.at(-l,0),f.at(l,0),2*w,{75,135,145},.022f);
            strip(f.at(-l+.28f,0),f.at(l-.28f,0),2*w-.56f,{81,150,157},.027f);
        }
        for(float side:{-1.f,1.f}){
            float x=side*l,y=side*w;
            line(x,-w,x,w);line(-l,y,l,y);
            if(rugby){
                line(x*.56f,-w,x*.56f,w);
                auto goal=f.at(x,0);
                float bar=landZ(s.land,goal)+3.f;
                for(float lateral:{-2.8f,2.8f}){
                    auto p=ground(x,lateral,-.16f);
                    rod(p,{p.x,p.y,bar+7.15f},.096f,post);
                    rod(p,{p.x,p.y,p.z+1.64f},.205f,{53,68,90});
                    shade({p.x,p.y},10,.16f,.14f);
                }
                auto a=f.at(x,-2.8f),b=f.at(x,2.8f);
                rod({a.x,a.y,bar},{b.x,b.y,bar},.10f,post);
            }else if(tennis){
                line(-l,.75f*y,l,.75f*y);
                line(x*.54f,-w*.75f,x*.54f,w*.75f);
                rod(ground(0,y*1.09f,-.08f),ground(0,y*1.09f,1.09f),.058f,{54,63,53});
                rod(ground(0,0,.914f),ground(0,y*1.09f,1.07f),.043f,post);
            }
        }
        if(rugby)line(0,-w,0,w);
        if(tennis)line(-l*.54f,0,l*.54f,0);
    }
};
inline void landmarks(Scene& s,const Survey& survey){
    using Batch=std::vector<const Site*>;
    std::vector<std::array<Batch,3>> cells(ridge::cols*ridge::rows);
    for(auto &f:survey.sites){
        if(f.kind=='-')continue;
        int layer=std::strchr("WAMY",f.kind)?0:std::strchr("RH",f.kind)?1:2;
        cells[ridge::cellOf(f.p)][layer].push_back(&f);
    }
    ridge::Grid grid(s.ground.w,s.ground.h);
    for(int k=0;k<3;++k)for(size_t i=0;i<cells.size();++i){
        int first=int(s.world.size());
        for(auto f:cells[i][k]){
            Model model{s,grid,*f,landZ(s.land,f->p)};
            switch(f->kind){
            case 'G':case 'D':model.garden();break;
            case 'W':model.mill();break;
            case 'A':case 'M':case 'U':case 'Y':model.support();break;
            case 'H':case 'L':model.wires(survey);break;
            default:model.sport();break;
            }
        }
        ridge::finish(s,int(i),first,k==0?3900.f:k==1?1140.f:680.f,220);
    }
}
}
