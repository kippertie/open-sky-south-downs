#pragma once
#include "../src/NimbusFormat.hpp"
#include <vector>
#include <algorithm>
#include <cmath>
#include <cassert>
#include <simd/simd.h>

namespace artist {
using namespace nimbus;
using F3=simd_float3;
using I3=simd_int3;
using F4=simd_float4;
inline float cut(float x){return std::clamp(x,0.f,1.f);}
inline float ease(float u){u=cut(u);return u*u*(3.f-2.f*u);}
inline float smooth(float lo,float hi,float x){return ease((x-lo)/(hi-lo));}
inline float sq(float x){return x*x;}
template<typename T> inline T mix(T x,T y,float f){return x+(y-x)*f;}
inline float merge(float a,float b,float k){
    float h=std::max(k-std::abs(b-a),0.f);
    return std::max(a,b)+(.25f/k)*h*h;
}
struct Rng {
    uint32_t state;
    float operator()(float a=0.f,float b=1.f){state+=0x9e3779b9;return mix(a,b,unif(state));}
    F3 point(){return F3{(*this)(-1,1),(*this)(-1,1),(*this)(-1,1)};}
};
struct Lattice {
    static constexpr int n=64;
    std::vector<F4> bank;
    Lattice(uint32_t seed):bank(n*n*n){
        Rng r{seed};
        for(auto& q:bank)q={r(-1.f,1.f),r(-1.f,1.f),r(-1.f,1.f),r(-1.f,1.f)};
    }
    // Four uncorrelated, continuous periodic fields, evaluated in a
    // rotated basis so the small folds don't follow the voxel grid.
    F4 operator()(F3 p)const{
        F3 b{floorf(p.x),floorf(p.y),floorf(p.z)},f=p-b;f=f*f*(3.f-2.f*f);
        I3 a=simd_make_int3(int(b.x),int(b.y),int(b.z))&(n-1),c=(a+1)&(n-1);
        auto row=[&](int y,int z){int k=n*y+n*n*z;return mix(bank[k+a.x],bank[k+c.x],f.x);};
        auto layer=[&](int z){return mix(row(a.y,z),row(c.y,z),f.y);};
        return mix(layer(a.z),layer(c.z),f.z);
    }
};
inline F3 turn(F3 v){return F3{.36f*v.x-.48f*v.y+.8f*v.z,.8f*v.x+.6f*v.y,-.48f*v.x+.64f*v.y+.6f*v.z};}
struct Grid {
    int n,h,plane;
    F3 delta,low;
    std::vector<float> v;
    Grid(const Header& data,float value):n(data.side),h(data.rows),plane(n*n),
      delta{sideExtent/n,sideExtent/n,thick/h},low(F3{-.5f*sideExtent,-.5f*sideExtent,bottom}+.5f*delta),
      v(data.size(),value){}
    int index(int i,int j,int k)const{return i+j*n+k*plane;}
    F3 point(int i,int j,int k)const{return low+delta*F3{float(i),float(j),float(k)};}
    float sample(F3 p)const{
        F3 a=(p-low)/delta;
        if(a.x<0||a.y<0||a.z<0||a.x>=n-1||a.y>=n-1||a.z>=h-1)return -.35f;
        int x=int(a.x),y=int(a.y),z=int(a.z);
        F3 f=a-F3{float(x),float(y),float(z)};
        auto t=v.data()+index(x,y,z);
        auto row=[&](const float *r){return mix(r[0],r[1],f.x);};
        auto layer=[&](const float *r){return mix(row(r),row(r+n),f.y);};
        return mix(layer(t),layer(t+plane),f.z);
    }
    // Smooth union of lobes with an outward-positive interior distance.
    // Only touch the neighbourhood of the active lobe.
    void add(F3 centre,F3 radii,float softness){
        const float r=simd_reduce_min(radii);
        const F3 iv=1.f/radii,d=radii*(1.f+std::min(.15f,1.1f*r)/r);
        F3 mn=(centre-d-low)/delta,mx=(centre+d-low)/delta;
        int x0=std::max(1,int(mn.x)),x1=std::min(n-2,int(mx.x)+1);
        int y0=std::max(1,int(mn.y)),y1=std::min(n-2,int(mx.y)+1);
        int z0=std::max(1,int(mn.z)),z1=std::min(h-2,int(mx.z)+1);
        for(int k=z0;k<=z1;++k)for(int j=y0;j<=y1;++j){
            F3 u=(point(x0,j,k)-centre)*iv;
            float a=u.y*u.y+u.z*u.z;
            if(a>4.45f)continue;
            float sx=delta.x*iv.x;
            for(int i=x0;i<=x1;++i){
                auto& value=v[index(i,j,k)];
                float phi=r*(1.f-std::sqrt(sq(u.x+(i-x0)*sx)+a));
                value=merge(value,phi,softness);
            }
        }
    }
};
struct Sculpt {
    int id;
    Family type;
    Grid form,density;
    Rng rand;
    const Lattice& noise;
    F3 phase;
    float mixAir,wrinkle,baseLevel,edge,thinning;
    Sculpt(const Header& meta,int key,const Lattice& field):
        id(key),type(family(key)),form(meta,-.45f),density(meta,0.f),
        rand{hash(meta.seed+key*39817u)},noise(field){
        phase=rand.point()*25.f;
        mixAir=rand(.75,1.24);wrinkle=rand(.73,1.22);
        baseLevel=rand(.005,.034);edge=rand(.64,.83);thinning=rand(-.2,.25);
        if(type==Cumulus||type==Storm||type==Scud)cluster();
        build();
    }
    // A buoyant head exposes a few rising turrets and sheds much smaller
    // fragments sideways. Offsetting their heights avoids a ring of pearls.
    void head(F3 p,F3 rad,int level,float lean,bool root=false){
        float r=simd_reduce_min(rad);
        form.add(p,rad,.30f*r);
        if(!level||r<.041f)return;
        int count=root?int(rand(6,13)):int(rand(3,8));
        float start=rand(0.f,6.28f);
        for(int j=0;j<count;++j){
            float z=rand(root?-.56f:-.37f,.95f);
            float a=start+2.39996f*j+rand(-.6,.6);
            float c=sqrtf(1-z*z);
            F3 dir{cosf(a)*c,sinf(a)*c,z};
            float width=r*rand(.255,.544);
            F3 q=p+dir*rad*rand(.80f,1.11f);
            q.x+=lean*z*width;
            q.z=std::min(q.z,1.049f-.91f*width);
            if(q.z<.01f||q.x*q.x+q.y*q.y>1.02f)continue;
            F3 shape=width*F3{rand(.8,1.2),rand(.82,1.25),rand(.77,1.20)};
            head(q,shape,level-1,lean);
        }
    }
    // A column entrains the cloudy air around its stem. Develop irregular,
    // uneven shoulders that join it back to the shared field. Use a separate
    // stream so this work leaves the large-scale disposition alone.
    void shoulders(int j,F3 cap,float z,F3 radii,float lean) {
        Rng extra{hash(9703u*id+j*341u+450681u)};
        float r=radii.x;
        float width=std::max(0.f,z-1.46f*r);
        float uplift=smooth(.278f,.86f,z);
        float stem=(type==Storm?1.19f:.58f+.51f*smooth(.28f,.18f,r))*extra(.86f,1.11f);
        float span=(r*.68f+.155f*width)*stem;
        float root=.33f*z;
        F3 trunk=F3{cap.x-lean*.56f*z,cap.y,root};
        form.add(trunk,{1.58f*span,1.43f*span,.43f*z},.079f);
        int count=(j==0?5:3);
        float start=extra(0.f,6.28f);
        for(int i=0;i<count;++i) {
            float a=start+2.39996f*i+extra(-.32f,.32f);
            float wx=cosf(a),wy=sinf(a);
            float distance=extra(.57f,1.36f)*r;
            float height=(i==0?extra(.85f,.99f):extra(.49f,.91f))*z;
            float radius=std::min(height*.49f,extra(.60f,.92f)*span);
            float x=cap.x+distance*wx+lean*(height-z);
            float y=cap.y+distance*wy;
            if(x*x+y*y>sq(1.03f-.70f*radius))continue;
            float lip=radius*extra(.83f,1.24f);
            float top=height-lip;
            float collar=.46f*height;
            F3 q{x,y,top};
            F3 shape{radius,radius*extra(.81f,1.23f),lip};
            form.add({x-.31f*lean*height,y,.43f*height},
                     {radius*.92f,radius*.97f,collar},.078f);
            form.add(q,shape,.34f*radius);
            // Irregular crowns on the top and outside of each shoulder.
            for(int k=0;k<7;++k) {
                float ang=a+extra(-1.66f,1.66f);
                float v=extra(-.61f,1.f),s=sqrtf(1.f-v*v);
                F3 d{s*cosf(ang),s*sinf(ang),v};
                float rad=radius*extra(.24f,.47f);
                F3 nub=q+shape*d*extra(.84f,1.06f);
                nub.z=std::min(nub.z,1.023f-rad);
                form.add(nub,{rad*extra(.81f,1.24f),rad,rad*extra(.80f,1.30f)},.42f*rad);
            }
        }
        if(j==0&&uplift>.10f) {
            float sweep=extra(.67f,1.22f)*r;
            float heading=start+extra(-.34f,.34f);
            float arc=extra(.73f,2.07f);
            for(int i=0;i<11;++i){
                float a=heading+arc*i*.1f;
                float h=extra(.27f,.67f);
                float s=sqrtf(1.f-h*h);
                float radius=extra(.037f,.100f)*stem;
                F3 p=cap+F3{s*cosf(a),s*sinf(a),h}*sweep;
                p.z=std::min(p.z+extra(-.042f,.056f),1.065f-radius);
                form.add(p,{radius,radius*.96f,radius*1.17f},radius*.39f);
            }
        }
    }
    void cluster(){
        const bool storm=type==Storm;
        const bool loose=type==Scud;
        const float lean=rand(-.21,.21);
        const float axis=rand(-.15,.15),offset=rand(-.24,.24);
        const int mains=loose?int(rand(6,11)):int(rand(3,8));
        const float H=loose?rand(.50,.75):rand(.781,.94);
        const float scale=storm?1.17f:1.f;
        // Low shared root. Unequal support and gaps below younger shoulders.
        if(!loose)form.add({axis,0,.105f},{rand(.40,.59),rand(.38,.50),rand(.122,.201)},.08f);
        if(type==Cumulus){
            Rng dust{hash(9686u*id+87769u)};
            form.add({axis,0.f,.031f},{0.550f,dust(0.404f,0.550f),dust(.118f,.163f)},.063f);
        }
        float first=rand(0.f,6.28f);
        for(int j=0;j<mains;++j){
            float a=first+j*2.39996f+rand(-.50,.50);
            float reach=j==0?0.f:rand(.29f,.71f);
            float x=cosf(a)*reach+axis+.17f*reach*offset;
            float y=sinf(a)*reach+offset*(1.f-reach);
            float z=j==0?H:(j==1?H*rand(.7f,.97f):H*rand(.44f,.94f)-reach*.16f);
            if(storm&&j>1)z=std::max(.26f,z+.13f);
            float r=(j==0?rand(.211,.306):rand(.134,.27))*scale;
            r=std::min(.72f*z+ .045f,r);
            float base=loose?rand(.02f,.28f):rand(-.16f,.085f);
            float drift=lean+rand(-.155,.155);
            const float w=rand(.82,1.15);
            if(!loose){
                F3 foot{x,y,.12f};
                if(type==Cumulus){
                    float rim=r*1.560f;
                    form.add({x*.91f,y*.91f,.038f},{rim,rim*w,.152f},.077f);
                }
                form.add(foot,F3{r*(1.16f+rand(0.f,.42f)),r*w*1.04f,rand(.122f,.213f)},.06f);
                float dz=(z-base)*.42f;
                form.add({x+.5f*drift*z,y,base+dz},{r*.97f,r*w*.934f,dz},r*.44f);
                // Residual older head in the column.
                if(z>.39f){
                    F3 p{x+drift*.4f*z+rand(-.13f,.13f),y+rand(-.16f,.16f),.37f*z};
                    head(p,F3{r*.9f,r,r*.82f},2,drift);
                }
            }
            float vertical=std::min(r*rand(.81f,1.21f),z*.56f);
            F3 p{x+drift*z,y+rand(-.07f,.07f),std::max(base+.04f,z-vertical)};
            head(p,{r,r*w,vertical},3,drift,true);
            if(!loose&&z>.23f)shoulders(j,p,z,{r,r*w,vertical},drift);
        }
        // The wind pushes the head aside. Build a broad, contiguous
        // core with asymmetric turrets reaching into the upper outflow.
        if(storm){
            Rng front{hash(id*474u+8241u)};
            form.add({axis,0,.35f},{.51f,.49f,.51f},.14f);
            form.add({axis+.02f,0,.71f},{.47f,.49f,.226f},.1f);
            for(int j=0;j<24;++j){
                float az=j*2.4f+front(-.6,.6);
                float reach=front(.27,.71);
                float top=front(.66f,1.056f)-.34f*sq(reach);
                float r=front(.135f,.27f);
                float x=axis+reach*cosf(az),y=reach*sinf(az);
                float z=front(.28,.58);
                form.add({x*.93f,y*.93f,.5f*z},{r*1.28f,r*1.19f,z*.88f},r*.35f);
                head({x,y,top-r},{r,r*1.05f,r},2,.07f,true);
            }
        }
        // Low drifting fragments in broken arcs with space between clusters.
        for(int j=0;j<(loose?30:15);++j){
            float angle=rand(0.f,6.28f),radius=rand(.43f,.935f);
            float r=rand(.035f,.137f)*(loose?1.f:1.05f);
            F3 p{cosf(angle)*radius,sinf(angle)*radius,rand(.021f,loose?.49f:.23f)};
            head(p,{r*1.34f,r*.99f,r*rand(.64f,1.07f)},1,lean);
        }
    }
    float liquid(F3 p,float r2)const{
        bool loose=type==Scud;
        F3 u=turn(F3{p.x,p.y,(type==Storm?1.56f:1.f)*p.z}*2.75f)+phase;
        F4 a=noise(u);
        F4 b=noise(turn(u)*2.21f+a.xyz*.45f);
        F4 c=noise(u.zxy*5.33f+b.xyz*.64f);
        F4 d=noise(turn(u.yzx)*11.71f+c.xyz*.45f);
        F4 e=noise(u*22.4f+d.xyz*.43f);
        float head=smooth(.03f,.62f,p.z);
        float weave=(1.f-.47f*head)+.33f*smooth(.29f,.83f,r2);
        F3 delta=wrinkle*weave*(a.xyz*.083f+b.xyz*.052f+c.xyz*.028f+d.xyz*.015f+e.xyz*.009f);
        delta.z*=type==Storm?.71f:1.f;
        if(type==Cumulus)delta.z*=mix(0.500f,1.f,smooth(.043f,.413f,p.z));
        F3 q=p+delta;
        float phi=form.sample(q);
        if(phi<-.162f)return 0.f;
        // Sharper condensation in the exposed crown. A few warmer, eroded
        // tongues further down. Cooler, shared cloud base near z = 0.
        float boil=.046f*(.34f-std::abs(b.w))+.035f*(.35f-std::abs(c.w))+.020f*(.40f-std::abs(d.w));
        float w=.045f*a.w+.035f*b.w+.029f*c.w+.018f*d.w+.012f*e.w;
        float rag=.21f+smooth(.12f,.85f,r2)*(.86f-.58f*head);
        float erosion=(.79f+rag)*mixAir*(1.f-.58f*head);
        phi+=w*erosion+boil*(1.14f-.45f*head)-.017f*rag-(loose?.038f:.0f);
        float margin=.024f+.021f*(1.f-head)+.014f*rag;
        float surface=smooth(-margin,margin*.82f,phi);
        float base=baseLevel+.020f*a.x+.018f*b.z+.011f*c.y+.007f*d.y;
        base+=smooth(.20f,.90f,r2)*(.038f+.112f*a.w+.06f*b.x+.046f*c.y+.022f*d.z);
        if(type==Cumulus){
            float damp=mix(0.670f,1.f,smooth(.51f,.98f,r2));
            base=mix(.021f,base,damp);
        }
        if(loose)base+=.049f+.038f*c.z;
        float floor=smooth(base-.026f,base+.05f+rag*.03f,p.z);
        if(type==Cumulus)floor=smooth(base-.019f,base+.039f+rag*.024f,p.z);
        float peak=1.049f-.073f*r2+.028f*a.y+.028f*b.z+.021f*c.x+.012f*d.w;
        float cap=1.f-smooth(peak-.031f,peak+.008f,p.z);
        float m=(.77f+.133f*head+.17f*a.w+.132f*b.z+.13f*c.y+.082f*d.w+.071f*e.z);
        float cloudy=surface*floor*cap*cut(m);
        float broken=smooth(.16f,.74f,r2)*smooth(.44f,.04f,p.z);
        cloudy*=mix(1.f,smooth(-.32f,.46f,.19f+.39f*b.x+.43f*c.y+.38f*d.z+.21f*e.w),broken);
        if(loose)cloudy*=smooth(-.25f,.51f,b.x+.74f*c.y+.46f*d.z+.31f*e.x+.19f);
        return cloudy;
    }
    float layer(F3 p,float r2)const{
        float z=p.z;
        F3 a=p+phase;
        float stretch=type==Feather?1.72f:type==Anvil?1.37f:1.f;
        F4 low=noise(F3{a.x*1.76f,a.y*2.83f,a.z*.84f});
        F3 uv=F3{a.x*4.78f/stretch,a.y*5.41f*stretch,a.z*1.27f}+low.xyz*.95f;
        F4 mid=noise(uv);
        F4 detail=noise(uv.zxy*2.77f+mid.xyz*.74f);
        F4 fine=noise(uv.yzx*5.61f+detail.xyz*.72f);
        auto edge=smooth(1.14f,.50f,r2-.24f*low.w-.15f*mid.z-.09f*detail.y);
        float irregular=.51f*low.x+.31f*mid.w+.25f*detail.x+.17f*fine.y;
        if(type==Feather){
            // A few long ice veils follow a bent stream line. The
            // strands share curvature but have unequal head and tail.
            float x=p.x,y=p.y+.21f*sq(p.x)+.13f*low.z+.056f*mid.y;
            float height=z-(.43f+.21f*x+.16f*low.y+.07f*mid.w);
            F3 q=phase+F3{1.42f*x,5.2f*y,.83f*z};
            F4 sweep=noise(q);
            F4 silk=noise(q*F3{1.99f,3.6f,1.4f}+sweep.xyz*.57f);
            F4 mist=noise(q*F3{3.2f,6.5f,2.6f}+silk.xyz*.48f);
            float light=.51f*sweep.x+.23f*silk.y+.17f*mist.z+.28f*low.y;
            float veil=smooth(.35f,.03f,std::abs(height+.06f*silk.w));
            return edge*veil*smooth(-.24f,.47f,light+.08f-.22f*r2)*(.38f+.12f*mid.w);
        }
        if(type==Anvil){
            // Irregular ice spreading downwind from the crown. Let the
            // root descend into the parent, keeping the far lip thin.
            float r=sq(p.x+.16f)+1.22f*sq(p.y);
            float lip=smooth(.025f,.83f,r+.15f*p.x);
            float top=.764f+.12f*low.x+.101f*mid.z+.063f*detail.w+.032f*fine.y-.06f*lip;
            float foot=.024f+lip*.52f+.16f*low.y+.129f*mid.x+.077f*detail.z+.046f*fine.y;
            float plume=smooth(-.36f,.54f,.51f-r2-.16f*p.y*p.y+.53f*p.x+irregular);
            float body=smooth(foot-.17f,foot+.13f,z)*smooth(top+.11f,top-.076f,z);
            return edge*plume*body*(.79f-.50f*lip+.16f*low.z);
        }
        float puffs=.55f*(.4f-std::abs(mid.y))+.42f*(.31f-std::abs(detail.z))+.31f*(.4f-std::abs(fine.x));
        float top=.64f+.32f*irregular+.22f*puffs+.15f*mid.x+.094f*detail.z+.042f*fine.x;
        if(type==Deck)top+=.19f*(.31f-std::abs(mid.z))+.10f*(.38f-std::abs(detail.x));
        float base=.18f+.11f*r2-.23f*irregular+.09f*mid.z+.063f*detail.w+.032f*fine.y;
        float holes=irregular+.2f*detail.y+.13f*fine.w+(type==Tufts?.14f:.45f)-.34f*r2+thinning;
        float volume=smooth(base-.11f,base+.15f,z)*smooth(top+.129f,top-.078f,z)*edge;
        return volume*smooth(-.18f,.32f,holes)*cut(.60f+.35f*irregular+.16f*puffs+.115f*fine.x);
    }
    void build(){
        for(int k=1;k<density.h-1;++k)for(int j=1;j<density.n-1;++j)
        for(int i=1;i<density.n-1;++i){
            F3 p=density.point(i,j,k);
            float r2=p.x*p.x+p.y*p.y;
            if(r2>=1.265f||p.z<-.064f||p.z>1.088f)continue;
            float f=(type==Cumulus||type==Storm||type==Scud)?liquid(p,r2):layer(p,r2);
            f*=smooth(1.265f,1.f,r2)*smooth(-.064f,-.016f,p.z)*smooth(1.088f,1.01f,p.z);
            density.v[density.index(i,j,k)]=cut(f);
        }
    }
};
}
