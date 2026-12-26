#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace treelab {
namespace downs_detail {

// Texel space. Horizontal and vertical distances both use 128 samples/m.
// Draw unwrapped strokes, wrapping writes only, so the ends join exactly.
constexpr int side=512,count=side*side;
inline int at(int x,int y){return ((y&511)<<9)+(x&511);}
constexpr float circle=6.283185307f;

struct Random {
    uint32_t state;
    float operator()(float lo=0,float hi=1){
        uint32_t v=(state+=0x9e3779b9u);
        v=(v^(v>>16))*0x7feb352du;
        v=(v^(v>>15))*0x846ca68bu;
        return lo+(hi-lo)*float((v^(v>>16))>>8)*(1.f/16777216);
    }
};

// A periodic lattice with an independent phase per octave. Fractional
// coordinates refer to the centre of a texel, including the drill rows.
inline std::vector<float> noise(Random& rng,int nx,int ny){
    std::vector<float> lattice(nx*ny),field(count);
    for(auto& v:lattice)v=rng(-1,1);
    struct Span {int i,j;float f;};
    auto axis=[](Span* spans,int n,float shift){
        for(int i=0;i<side;i++){
            float x=(i+.5f)*(n/float(side))+shift;
            int base=int(x);float t=x-base;
            spans[i]={base%n,(base+1)%n,t*t*(3-2*t)};
        }
    };
    Span u[side],v[side];
    axis(u,nx,rng());axis(v,ny,rng());
    for(int y=0;y<side;y++){
        auto a=lattice.data()+nx*v[y].i,b=lattice.data()+nx*v[y].j;
        for(int x=0;x<side;x++){
            auto s=u[x];float p=a[s.i]+s.f*(a[s.j]-a[s.i]),q=b[s.i]+s.f*(b[s.j]-b[s.i]);
            field[y*side+x]=p+v[y].f*(q-p);
        }
    }
    return field;
}

struct Texel {
    float ground,top,tone;
    float h()const{return ground+top;}
    void paint(float alpha,float relief,float light){
        top+=alpha*(relief-top);
        tone+=alpha*(light-tone);
    }
};

struct Plot {
    Random rng;
    std::vector<Texel> tex;
    explicit Plot(uint32_t seed):rng{seed},tex(count){}

    // Curve a narrow strap along its longer axis and integrate the width
    // across adjacent texels. The fold and the lit edge travel with the leaf.
    void stroke(float x,float y,float dx,float dy,float radius,float bow,float lift,float light){
        bool steep=std::abs(dy)>std::abs(dx);
        if(steep){std::swap(x,y);std::swap(dx,dy);}
        if(std::abs(dx)<.15f)return;
        float inv=1.f/dx;
        float r=radius*std::sqrt(1+dy*dy*inv*inv);
        int a=int(std::ceil(std::min(x,x+dx)-.5f)),b=int(std::ceil(std::max(x,x+dx)-.5f));
        for(int i=a;i<b;i++){
            float t=(i+.5f-x)*inv,arch=4*t*(1-t);
            float mid=y+t*dy+bow*arch;
            float w=r*(.68f*(1-t)+.78f*arch);
            int end=int(std::floor(mid+w));
            for(int j=int(std::floor(mid-w));j<=end;j++){
                float delta=j+.5f-mid;
                float alpha=std::min({1.f,2*w,w+.5f-std::abs(delta)});
                if(alpha<=0)continue;
                float across=delta/(w+.35f);
                float rib=1-std::abs(across);
                tex[steep?at(j,i):at(i,j)].paint(alpha,lift*(.34f+.35f*t+.25f*arch+.28f*rib),
                    light+17*t+20*across+12*rib-17);
            }
        }
    }

    // Rounded, chipped clods. Each one has its own profile and narrow
    // dark crevice, with occasional much smaller fragments of pale chalk.
    void stone(float x,float y,float rx,float ry,float lift,float light){
        float skew=rng(-.38f,.38f),chip=rng(-1,1);
        float stepX=1/rx,stepY=1/ry;
        for(int j=int(std::floor(y-ry));j<=int(y+ry);j++){
            float v=(j+.5f-y)*stepY,mid=x+skew*v*rx;
            for(int i=int(std::floor(mid-rx));i<=int(mid+rx);i++){
                float u=(i+.5f-mid)*stepX;
                float d=u*u+v*v+.38f*std::abs(u*v)+.25f*chip*u*v*v;
                if(d>=1)continue;
                float rim=std::min(1.f,(1-d)*rx);
                float shape=1-d*(.72f+.2f*u)+.08f*chip*v;
                tex[at(i,j)].paint(rim,lift*shape,light+38*shape-27);
            }
        }
    }
    // A flint is the intersection of several differently inclined faces.
    // Adjacent faces share an edge, with a dark contact rim under the chip.
    void flint(float x,float y,float r,float light){
        struct Face {float x,y,z;};
        Face face[6];
        float theta=rng(0,circle),aspect=rng(.48f,.94f);
        float c=std::cos(theta),s=std::sin(theta);
        for(int i=0;i<6;i++){
            float angle=(i+rng(-.29f,.29f))*(circle/6);
            float scale=rng(.65f,1.14f);
            face[i]={std::cos(angle)*scale,std::sin(angle)*scale,rng(-.22f,.18f)};
        }
        // Cut edges stand proud of the soil, but an individual flake has
        // a continuous face even when it spans two neighbouring clods.
        float lift=r*rng(.48f,.82f),tilt=rng(-.33f,.33f);
        auto& centre=tex[at(int(std::floor(x)),int(std::floor(y)))];
        float base=centre.ground+std::clamp(centre.top,-.3f,1.8f);
        float cortex=rng(.31f,.83f);
        for(int j=int(y-r*1.4f)-1;j<=int(y+r*1.4f);j++)
        for(int i=int(x-r*1.4f)-1;i<=int(x+r*1.4f);i++){
            float dx=i+.5f-x,dy=j+.5f-y;
            float u=(dx*c+dy*s)/r,v=(dy*c-dx*s)/(r*aspect);
            float d=.16f+.09f*u-.21f*v,tint=.10f;
            for(auto f:face){
                float plane=f.x*u+f.y*v+f.z;
                if(plane>d){d=plane;tint=f.z;}
            }
            // Chip the outline and allow a little of the broken pale rind
            // to persist at the edge of a dark flint core.
            float grit=rng(-.18f,.18f);
            float edge=(1-d)*r+.36f+grit;
            if(edge<-.85f)continue;
            auto& p=tex[at(i,j)];
            float a=std::clamp(edge,0.f,1.f);
            float shade=std::max(0.f,1-std::abs(edge+.12f));
            p.tone-=shade*38;
            float cap=1-std::max(0.f,d-.30f)+tilt*u;
            float h=base+lift*cap;
            // The uphill side can disappear into the soil.
            float buried=std::clamp((p.h()-h)*.48f,0.f,1.f);
            float rind=(light<50 && d+grit>cortex)?81.f:0.f;
            // Dust darkens the partly buried shoulders. Keep chalk
            // brighter than the smaller glints of the chipped cortex.
            float value=light+rind+96*tint-26*d+grit*71-buried*28;
            p.paint(a*(1-buried),h-p.ground,value);
        }
    }

    // Bent, snapped stalks and loose chaff. Shadow and sunlit side of a
    // strand share the same path. Keep their width subtexel on short turf.
    void litter(int n,float length,float width,float strength){
        for(int i=0;i<n;i++){
            float x=rng(0,512),y=rng(0,512),angle=rng(0,circle);
            float size=length*rng(.23f,1.18f),r=width*rng(.48f,1.f);
            float light=rng(31,85)*strength;
            if(rng()<.33f)light=-rng(28,69);
            int parts=1+int(rng(0,3));
            for(int j=0;j<parts;j++){
                float c=std::cos(angle),s=std::sin(angle);
                float dx=c*size,dy=s*size,bow=rng(-.18f,.18f)*size;
                float z=tex[at(int(std::floor(x)),int(std::floor(y)))].top;
                stroke(x+s*.7f,y-c*.7f,dx,dy,r*1.35f,bow,z*.65f,-49);
                stroke(x,y,dx,dy,r,bow,z+.76f,light);
                x+=dx;y+=dy;size*=.61f;angle+=rng(-.95f,.95f);
            }
        }
    }
    // Fractured loam. Adjacent fragments are separated by distance to
    // the next closest clod, with the contour disturbed by smaller grit.
    void loam(const std::vector<float>& grain,const std::vector<float>& crumb){
        constexpr int cols=39,rows=33;
        struct Clod {float x,y,height,tone,slope,weight;};
        std::vector<Clod> clods(cols*rows);
        for(auto& c:clods)c={rng(.05f,.95f),rng(.05f,.95f),rng(.95f,4.1f),rng(-21,19),rng(-1,1),rng(.43f,2.3f)};
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int k=at(x,y);
            float u=(x+.5f+2.f*crumb[k]+1.1f*grain[k])*(cols/512.f);
            float v=(y+.5f+1.8f*crumb[at(x+61,y)]+1.28f*grain[at(y,x)])*(rows/512.f);
            int ix=int(std::floor(u)),iy=int(std::floor(v));
            float first=100,next=100,tilt=0;
            const Clod* best=&clods[0];
            for(int j=iy-2;j<=iy+2;j++)for(int i=ix-2;i<=ix+2;i++){
                auto& c=clods[((j+rows)%rows)*cols+((i+cols)%cols)];
                float dx=u-i-c.x,dy=v-j-c.y;
                float d=(dx*dx+dy*dy)*c.weight;
                if(d<first){
                    next=first;first=d;best=&c;tilt=c.slope*(dx+.41f*dy);
                }else next=std::min(next,d);
            }
            float edge=std::sqrt(next)-std::sqrt(first);
            float face=std::min(1.f,edge*3.8f);
            float crack=std::max(0.f,1-edge*6.75f);
            // Friable patches lose the connected crack pattern and
            // break up into granular fill. Weight varies per clod.
            auto& p=tex[k];
            float firm=std::clamp(.94f+.46f*crumb[k]-.16f*best->weight,.2f,1.f);
            p.top=firm*best->height*(face*(.79f+.74f*tilt)-.29f*crack);
            p.tone+=best->tone+19*tilt+firm*(8*face-49*crack);
        }
        // Small rounded crumbs collect between larger, angular pieces.
        for(int i=0;i<7600;i++){
            float x=rng(0,512),y=rng(0,512),size=rng();
            float r=.76f+3.38f*size*size*size;
            float z=r*rng(.38f,1.12f),light=rng(-51,39),stretch=rng(.73f,1.44f);
            stone(x,y,r,r*stretch,z,light);
        }
        // Broken roots and straw run in short bundles. A few bents
        // bridge the cracks while the rest are buried under chips.
        litter(720,15,.73f,1.18f);
        for(int i=0;i<118;i++){
            float x=rng(0,512),y=rng(0,512),a=rng(0,circle);
            int n=int(rng(2,6));
            for(int j=0;j<n;j++){
                float angle=a+rng(-.61f,.61f),len=rng(5,28);
                float c=std::cos(angle),s=std::sin(angle);
                float bend=rng(-.19f,.19f)*len,r=rng(.36f,.79f);
                float tone=rng(38,83);
                stroke(x+s,y-c,len*c,len*s,r*1.28f,bend,.35f,-66);
                stroke(x,y,len*c,len*s,r,bend,2.2f,tone);
            }
        }
        // A distribution of thin splinters, larger chalky fragments
        // and dark flints. The smallest chips occur in clusters beside
        // a freshly exposed stone rather than on an even scatter grid.
        for(int i=0;i<1740;i++){
            float x=rng(0,512),y=rng(0,512),size=rng();
            float r=1.17f+3.78f*size*size*size*size;
            float light=rng()<.62f?rng(96,143):rng(-37,22);
            flint(x,y,r,light);
            if(r<2.5f)continue;
            int fragments=int(rng(1,6));
            for(int j=0;j<fragments;j++){
                float a=rng(0,circle),d=r*rng(1.2f,3.7f);
                float chip=rng(.72f,1.91f),value=rng(74,137);
                flint(x+std::cos(a)*d,y+std::sin(a)*d,chip,value);
            }
        }
    }
    // Alternating spikelets overlap the rachis. A lighter face on each
    // glume catches the light, while long awns lean towards the tip.
    void ear(float x,float y,float c,float s,float lift,float light){
        float len=rng(8,14),width=rng(.72f,1.1f),droop=rng(-1.2f,1.2f);
        int grains=int(rng(9,15));
        stroke(x,y,c*len,s*len,.72f,droop,lift,light-18);
        for(int j=0;j<grains;j++){
            float t=j/float(grains),arch=4*t*(1-t);
            float px=x+c*len*t-s*droop*arch,py=y+s*len*t+c*droop*arch;
            float off=(j&1?1:-1)*width*(1.14f+.55f*arch-.6f*t);
            float reach=rng(1.42f,2.43f);
            float ux=c*reach-s*off,uy=s*reach+c*off;
            float value=light+rng(-16,19);
            stroke(px-.34f*c,py-.34f*s,ux,uy,.88f,0,lift,value-28);
            stroke(px,py,ux,uy,.63f,.14f,lift+.68f,value+8);
            float awn=rng(2,7);
            stroke(px+ux,py+uy,c*awn+ux,s*awn+uy,.21f,.16f,lift,value+5);
        }
    }
    void cereal(const std::vector<float>& sway){
        for(int row=0;row<16;row++)for(int j=0;j<82;j++){
            float x=row*32+rng(-3.7f,3.7f),y=(j+rng())*(512.f/82);
            float lean=sway[at(int(std::floor(x)),int(std::floor(y)))];
            for(int leaf=0;leaf<15;leaf++){
                float angle=rng(0,circle),len=rng(8,30);
                float width=rng(.34f,.96f),bend=rng(-4,4),z=rng(.71f,3.6f),k=rng(-56,23);
                stroke(x,y,len*(.74f*std::cos(angle)+lean*.29f),len*std::sin(angle),width,bend,z,k);
            }
        }
        for(int row=0;row<16;row++)for(int j=0;j<132;j++){
            float x=row*32+rng(-7.6f,7.6f),y=(j+rng())*(512.f/132);
            float angle=1.34f+sway[at(int(std::floor(x)),int(std::floor(y)))]*1.26f+rng(-1.84f,1.84f);
            float c=std::cos(angle),s=std::sin(angle),len=rng(3,17);
            stroke(x,y,c*len,s*len,.45f,.32f,3.1f,28);
            float light=rng(5,66);
            ear(x+c*len,y+s*len,c,s,4.1f,light);
        }
    }
    void turf(const std::vector<float>& sway,bool wild){
        // Thin litter lies below the fans. Variable pitch and length keep
        // the thin blades visible where larger tufts have been grazed away.
        litter(wild?6600:11700,wild?12:7,.38f,.80f);
        int clumps=wild?1800:3180;
        for(int i=0;i<clumps;i++){
            float x=rng(0,512),y=rng(0,512);
            float run=sway[at(int(std::floor(x)),int(std::floor(y)))];
            float drift=run*3.4f+.6f, spread=rng(.76f,3.1f);
            float size=rng(.63f,1.44f)*(wild?1.60f:.93f),k=rng(-27,18);
            int n=int(rng(9,18));
            for(int j=0;j<n;j++){
                float angle=drift+rng(-spread,spread),len=size*rng(4,15);
                float r=rng(.21f,.58f),bow=len*rng(-.22f,.22f);
                float lift=rng(.53f,1.74f)*size,shade=k+rng(-39,47);
                float dx=len*std::cos(angle),dy=len*std::sin(angle);
                stroke(x-.51f,y+.67f,dx,dy,r*1.34f,bow,lift*.56f,-62);
                stroke(x,y,dx,dy,r,bow,lift,shade+11);
            }
        }
        // A few overlying dry blades weave across the fans. Short local
        // seed stalks make a drier meadow than a uniform floor of tufts.
        litter(wild?2350:3950,wild?16:9,.41f,1.29f);
        for(int i=0;i<(wild?1240:820);i++){
            float x=rng(0,512),y=rng(0,512),angle=rng(0,circle);
            float len=wild?rng(12,31):rng(7,14);
            float c=std::cos(angle),s=std::sin(angle),tone=rng(26,74);
            float z=wild?3.1f:1.96f;
            stroke(x,y,c*len,s*len,.26f,1,z,tone*.63f);
            for(int j=0;j<5;j++){
                float t=len+j*.77f,off=(j&1?1:-1)*rng(.26f,.85f);
                stroke(x+t*c,y+t*s,c*1.5f-off*s,s*1.5f+off*c,.39f,0,z,tone);
            }
        }
        if(!wild)return;
        for(int i=0;i<440;i++){
            float x=rng(0,512),y=rng(0,512),head=rng(0,circle);
            for(int j=0;j<6;j++){
                float a=head+j*2.4f,len=rng(4,12),r=rng(1.05f,2.24f),k=rng(-12,28);
                stroke(x,y,len*std::cos(a),len*std::sin(a),r,.65f,2.4f,k);
            }
            if(i%3==0){
                float a=head+1.2f;
                ear(x,y,std::cos(a),std::sin(a),3.9f,36);
            }
            if(i%7!=0)continue;
            for(int j=0;j<4;j++){
                float px=x+rng(-11,11),py=y+rng(-11,11),r=rng(.48f,1.1f);
                for(int petal=0;petal<5;petal++){
                    float a=head+petal*(circle/5);
                    stone(px+std::cos(a)*1.5f*r,py+std::sin(a)*1.5f*r,r,r,4.6f,68);
                }
                stone(px,py,.78f,.78f,4.3f,15);
            }
        }
    }
    // Apple clang 21 can fault in the optimised generator on M1 Ultra.
    // This one-time setup routine produces the same four RGBA layers with
    // optimisation disabled. Leave frame code and all Metal shaders alone.
#if defined(__apple_build_version__) && __clang_major__ == 21
    __attribute__((noinline,optnone))
#endif
    void build(int kind,uint32_t* dest){
        auto sway=noise(rng,9,11),crumb=noise(rng,39,47),grain=noise(rng,157,131);
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            int i=y*side+x;
            float curl=sway[i],clump=crumb[i],fine=grain[i];
            float grit=rng(-1,1);
            float ground=1.46f*curl+1.07f*clump+.61f*fine+.26f*grit;
            float tone=17*curl+24*clump+21*fine+14*grit;
            if(kind==1){
                // Eight crest lines, 50 cm spacing. A shallow secondary
                // shoulder and a broken trailing side suggest turned soil.
                float angle=(x+.5f+2.6f*curl+1.34f*clump+.6f*fine)*(circle/64);
                float crest=std::cos(angle),ridge=crest+.15f*std::sin(angle)*(1-crest);
                float rut=std::max(0.f,-ridge-.56f);
                ground=(3.2f+1.86f*curl)*ridge+1.28f*clump+.59f*fine+.32f*grit-1.68f*rut;
                tone=11*curl+14*clump+13*fine+10*grit+6*ridge-29*rut;
            }else if(kind==2){
                float ridge=std::cos((x+.5f+1.1f*curl)*(circle/32));
                ground+=1.31f*ridge+1.31f*curl;
                tone+=9*ridge;
            }
            tex[i]={ground,0,tone};
        }
        if(kind==1)loam(grain,crumb);
        else if(kind==2)cereal(sway);
        else turf(sway,kind==3);

        // Small contact shadows survive the normal map's low-pass
        // filter. Sample both tight crevices and broader gaps between
        // clods or tufts without baking a particular solar azimuth.
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            Texel& p=tex[at(x,y)];
            auto surround=[&](int step){
                return .25f*(tex[at(x+step,y)].h()+tex[at(x-step,y)].h()+
                    tex[at(x,y+step)].h()+tex[at(x,y-step)].h())-p.h();
            };
            float occlusion=surround(1)+.47f*surround(3)+.22f*surround(6);
            float blocked=std::clamp(occlusion,-.53f,1.6f);
            p.tone-=blocked*(kind==1?14.f:kind==2?12.f:19.f);
            // The finer strokes can cover the entire under-layer. Let
            // adjoining blades still share some of a patch's drying and
            // lodging, so mid-distance mips retain their broken outline.
            int i=at(x,y);
            float patch=.42f*sway[i]+.83f*crumb[i];
            if(kind==0||kind==3){
                p.tone+=(kind==0?24.f:19.f)*patch;
                p.tone+=9.f*grain[i];
            }else if(kind==2){
                p.tone+=18*patch;
            }
            p.tone+=rng(-12,12);
        }
        // Centre each layer independently to keep large mips neutral.
        double h=0,b=0;
        for(auto& t:tex){h+=t.h();b+=t.tone;}
        float meanH=float(h/count),meanB=float(b/count);
        constexpr float heightScale[]={31,11,12,24};
        auto pack=[](float v){return uint32_t(std::clamp(128.5f+v,0.f,255.f));};
        for(int y=0;y<side;y++)for(int x=0;x<side;x++){
            auto& p=tex[at(x,y)];
            // Pre-filter the steep side of individual stems, retaining
            // metric slopes at the scale of furrows and whole tufts.
            auto axis=[&](int a,int b){
                auto delta=[&](int offset,int step){
                    int u=x+b*offset,v=y+a*offset;
                    return tex[at(u+step*a,v+step*b)].h()-tex[at(u-step*a,v-step*b)].h();
                };
                float d=.5f*delta(0,1)+.15f*(delta(-1,1)+delta(1,1))+.1f*delta(0,2);
                float slope=.5f*d;
                // Roll off the slopes past 31 degrees instead of
                // flattening all steep glumes and clod edges to ±1.
                float excess=std::max(0.f,std::abs(slope)-.6f)*2.5f;
                float tail=.4f*excess*excess/(1+excess);
                return pack(127.f*(slope-std::copysign(tail,slope)));
            };
            uint32_t u=axis(1,0),v=axis(0,1);
            float light=p.tone-meanB;
            dest[at(x,y)]=u|(v<<8)|(pack(light)<<16)|(pack((p.h()-meanH)*heightScale[kind])<<24);
        }
    }
};
} // namespace downs_detail

// 4 m square repeat. R,G = 128 + 127 * (dh/dU,dh/dV) in metric units.
// B = brightness relative to 128. A = 128 + height in texels * heightScale.
// Use linear RGBA8Unorm, repeating UVs and linear mips, without sRGB conversion.
inline std::vector<uint32_t> downsDetail(){
    std::vector<uint32_t> pixels(4*downs_detail::count);
    for(int i=0;i<4;i++)
        downs_detail::Plot(847201u+uint32_t(i)*739u).build(i,pixels.data()+i*downs_detail::count);
    return pixels;
}

} // namespace treelab
