#pragma once
// A swept coat over the wall plate of a surveyed thatched building.
// Only use the covering tag. Neither age nor a village name creates a
// thatched roof. Profile and dormer details are decorative reconstructions.
struct ReedRoof {
    const House& h;
    Mesh& mesh;
    float x,y,plate,rise,hip,over;
    Vec3 straw,wall;
    uint32_t key;
    Vec3 at(float u,float v,float z)const{
        XY p=h.p+h.u*u+h.u.left()*v;
        return {p.x,p.y,z};
    }
    float edge(float t)const{
        return x+(hip>0.f?(t-1.f)*hip:h.row()?.01f:over*.83f);
    }
    int windows()const{
        if(rise<1.94f||x<2.81f||y<2.19f||grain(key+8351)<.16f)return 0;
        if(h.plate&&.1f*(h.plate+h.crown)-rise>4.36f)return 0;
        return std::clamp(int(.356f*(x-std::min(1.19f,hip))+.29f),1,3);
    }
    float centre(int i,int n)const{
        float offset=(grain(key+3941+i)-.5f)*std::min(.154f*x,.94f);
        return x*(2.f*(float(i)+.5f)/n-1.f)+offset;
    }
    float eyebrow(float a,int n,float side)const{
        if(!n)return 0.f;
        int j=std::clamp(int((a/x+1.f)*.5f*n),0,n-1);
        float r=std::min(1.f,std::abs(a-centre(j,n))/std::min(2.04f,.89f*x/n));
        float bell=(1.f-r*r);
        return (side<0?1.174f:1.154f)*(.92f+.17f*grain(key+411+j))*bell*bell;
    }
    float level(float a,float side,float t,int n)const{
        float rw=.029f*std::sin(1.53f*a+side*std::min(1.f,t*3.f))+.032f*std::sin(.82f*a+2.f*t);
        float crown=std::max(0.f,1.f-std::abs(t)*y*1.62f);
        float coat=.104f+.111f*crown+.131f*std::sin(t*3.14159f);
        float riseWindow=elements::ease((t-.29f)*1.41f);
        float lift=eyebrow(a,n,side)*riseWindow*elements::ease((edge(t)-std::abs(a))*.94f);
        return plate+rise*(1.f-t)+coat+rw+lift;
    }
    // UVs are the distance along the straw coat in metres. The index
    // 130 falls back to ordinary render on the software display path.
    struct V {Vec3 p;float u,v;};
    void patch(V a,V b,V c,V d,Vec3 col)const{
        auto facet=[&](V a,V b,V c){
            size_t i=mesh.size();
            triangle(mesh,a.p,b.p,c.p,col);
            for(const V &v:{a,b,c}){
                auto &k=mesh[i++];k.kind=1.5f;k.n={v.u,v.v,130.f};
            }
        };
        facet(a,b,c);facet(a,c,d);
    }
    void shell()const{
        float end=1.f+over/y;
        float scale=std::hypot(y,rise),loom=grain(key+1003)*3.7f;
        int intervals=std::clamp(int(x*5.15f),18,76);
        float line[]={0.f,.073f,.236f,.42f,.61f,.775f,.919f,1.f,1.f+.72f*over/y,end};
        for(float side:{-1.f,1.f}){
            int n=side<0||grain(key+757)<.40f?windows():0;
            auto position=[&](int i,float t){
                float k=-side*(2.f*i/intervals-1.f);
                float a=k*edge(t);
                // Dress the overhang back over the glass. Otherwise the
                // eaves can hide a complete upper window from above.
                float clip=std::max(0.f,t-1.f)*eyebrow(a,n,side)*.39f;
                float z=level(a,side,t-clip,n);
                return V{at(a,side*y*(t-clip),z),loom+a,(t-clip)*scale};
            };
            for(int i=0;i<intervals;i++){
                auto a=position(i,0),b=position(i+1,0);
                for(int j=1;j<int(std::size(line));j++){
                    auto l=position(i,line[j]),r=position(i+1,line[j]);
                    patch(l,r,b,a,straw);
                    a=l;b=r;
                }
                V low=a,right=b;
                low.p.z-=.315f-.067f*eyebrow(a.u-loom,n,side);
                right.p.z-=.315f-.067f*eyebrow(b.u-loom,n,side);
                low.v+=.32f;right.v+=.32f;
                patch(low,right,b,a,scaled(straw,.741f));
                V base=position(i,1.f),last=position(i+1,1.f);
                V u=base,v=last;u.p.z=v.p.z=plate-.27f;
                // Fill the gable under each curved eyebrow. With no
                // dormer this is just the narrow band above the fascia.
                if(base.p.z>plate+.16f||last.p.z>plate+.16f){
                    u.p.z=v.p.z=plate-.02f;
                    quad(mesh,u.p,v.p,last.p,base.p,scaled(wall,.91f));
                }
                quad(mesh,right.p,low.p,u.p,v.p,scaled(straw,.51f));
            }
            // Each edge of an unhipped end has a hanging verge.
            if(hip==0.f)for(int endIndex:{0,intervals}){
                for(int j=1;j<int(std::size(line));j++){
                    V a=position(endIndex,line[j-1]),b=position(endIndex,line[j]);
                    if(endIndex==intervals)std::swap(a,b);
                    V c=a,d=b;c.p.z-=.322f;d.p.z-=.322f;
                    c.u+=.328f;d.u+=.328f;
                    patch(c,d,b,a,scaled(straw,.74f));
                }
            }
        }
        if(hip>0.f)for(float side:{-1.f,1.f}){
            auto pos=[&](float k,float t){
                // Match the corner heights to the broad faces exactly.
                float a=side*edge(t),b=k*side*y*t;
                float level0=level(a,b<0?-1.f:1.f,t,0);
                return V{at(a,b,level0),b+loom,t*std::hypot(hip,rise)};
            };
            V a=pos(-1,0),b=pos(1,0);
            for(int j=1;j<int(std::size(line));++j){
                V l=pos(-1,line[j]),r=pos(1,line[j]);
                if(j==1){
                    triangle(mesh,l.p,r.p,a.p,straw);
                    size_t k=mesh.size()-3;
                    for(const auto v:{l,r,a}){
                        auto& q=mesh[k++];q.kind=1.5f;q.n={v.u,v.v,130.f};
                    }
                }else patch(l,r,b,a,straw);
                a=l;b=r;
            }
            V c=a,d=b;c.p.z-=.315f;d.p.z-=.315f;c.v+=.32f;d.v+=.32f;
            patch(c,d,b,a,scaled(straw,.66f));
            auto u=pos(-1,1.f).p,v=pos(1,1.f).p;
            u.z=v.z=plate-.27f;
            quad(mesh,d.p,c.p,u,v,scaled(straw,.5f));
        }
    }
    void lights()const{
        for(float side:{-1.f,1.f}){
            int n=side<0||grain(key+757)<.4f?windows():0;
            for(int i=0;i<n;i++){
                float a=centre(i,n),lo=plate-.257f,hi=plate+.572f;
                auto pt=[&](float u,float z){return at(a-side*u,side*(y+.113f),z);};
                quad(mesh,pt(-.544f,lo),pt(.544f,lo),pt(.544f,hi),pt(-.544f,hi),{145,148,141});
                opening(mesh,Casement|2048|(3<<7));
                quad(mesh,pt(-.568f,lo-.082f),pt(.568f,lo-.082f),
                         pt(.568f,lo),pt(-.568f,lo),{156,141,111});
            }
        }
    }
};
