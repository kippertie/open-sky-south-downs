#pragma once
#include "Surface.h"
#include <numeric>
namespace treelab {
constexpr int levels=4, cells=585, firstLeaf=73, atlasSize=1024, crownSize=256;
constexpr int firstCell[]={0,1,9,73};
constexpr int headingCount=10, directions=headingCount*2+1;
constexpr int grids=4;
constexpr int columns[]={4,4,8,16}, rows[]={2,1,1,1};
constexpr float tolerance=.76f;
struct Bounds {V c;float radius;};
struct Cell {
    Bounds box;
    F tile; // centre in texels, half-width and projected residual in metres
    uint32_t first,count;
    float energy=0,weight=0;
};
struct BaseVertex {
    F p,n; // position / u and normal / v
    F st;  // material UV, flex, surface index
};
// A shared, nested set of 3D primitives. Every element has a stable
// parent surface and a 512-cell address for the handoff to curved grids.
struct Facet {
    F centre,axis,side,light,info;
};
// The shared Metal buffer becomes the CPU's read-only organ table after
// upload. The owning Specimen holds the buffer for the template's life.
struct OrganTable {
    std::vector<Organ> staging;
    const Organ* shared=nullptr;
    size_t count=0;
    void push_back(const Organ& organ){staging.push_back(organ);count++;}
    size_t size()const{return count;}
    const Organ& operator[](size_t i)const{return shared?shared[i]:staging[i];}
    void bind(const Organ* data){
        shared=data;
        if(data)std::vector<Organ>().swap(staging);
    }
};
struct Template {
    std::vector<Facet> blades,stems;
    std::vector<uint> primary;
    std::vector<uint8_t> structural;
    float maxError=0,maxRadius=0,primaryError=0;
    int observations=0;
    static constexpr float knots[]={.006f,.025f,.1f,.4f,1.f};
    static constexpr int fits=int(sizeof(knots)/sizeof(float));
    float correction[fits]={1,1,1,1,1};
    float sampleArea()const{return projectedArea*isolation/(4.6f*max(1,leaves));}
    static constexpr float exponent=1.175f;
    float fraction(float density)const{
        return powf(min(1.f,density*density*sampleArea()),exponent);
    }
    float densityAt(float q)const{return sqrtf(powf(q,1/exponent)/sampleArea());}
    float bladeWidth(float q)const{
        float fit=correction[0];
        for(int k=1;k<fits;k++){
            float t=smooth((q-knots[k-1])/(knots[k]-knots[k-1]));
            fit+=(correction[k]-fit)*t;
        }
        return fit*(thinWidth+(1.007f-thinWidth)*smooth(sqrtf(q)*1.4f))/sqrtf(max(q,1e-6f));
    }
    float leafArea=0,projectedArea=0,twigThreshold=0,crownError=0,isolation=1,thinWidth=1;
    std::vector<float> radii,ranks;
    std::vector<uint> primaryIndices;
    OrganTable organs;
    std::vector<Bounds> bounds;
    std::vector<uint32_t> begin,owners;
    std::vector<BaseVertex> verts;
    std::vector<uint32_t> indices,order;
    Cell tree[cells]{};
    int leaves=0;
    F integral={};
    void add(Organ s,V c,float radius){
        int id=int(organs.size());
        bounds.push_back({c,radius});organs.push_back(s);
        begin.push_back(uint32_t(verts.size()));
        int kind=s.shape.x,n=columns[kind],m=rows[kind];
        uint start=uint(verts.size());
        for(int j=0;j<=m;j++)for(int i=0;i<=n;i++){
            float u=float(i)/n,v=float(j)/m;
            Point q=evaluate(s,u,v);
            verts.push_back({vec(q.p,u),vec(q.n,v),{q.uv.x,q.uv.y,q.flex,float(id)}});
            if(!i||!j)continue;
            uint k=start+j*(n+1)+i;
            indices.insert(indices.end(),{k-n-2,k-n-1,k,k-n-2,k,k-1});
        }
    }
    void build(const Model& m){
        *this=Template{};
        // Order identifies the primary axes. Also keep unusually thick
        // descendants joined, regardless of how deep the generator put them.
        for(auto& b:m.limbs){
            bool connected=b.order<=1;
            for(auto& p:b.nodes)connected|=p.r>.115f;
            V x=unit(simd_cross(b.tangent(0),V{.33f,.92f,.07f})),y{};
            float len=0;int kind=b.order==0?3:b.order<=2?2:1;
            float average=0;
            for(size_t j=1;j<b.nodes.size();j++)average+=simd_length(b.nodes[j].p-b.nodes[j-1].p);
            average/=b.nodes.size()-1;
            // All segments sharing a ring also share its error sequence.
            float perimeter=max(.006f,b.nodes.front().r*tau);
            float chord=b.nodes.front().r*(1-cosf(tau/(2*columns[kind])));
            float error=max(.0035f*average,(kind==1?.24f:.42f)*chord+.0018f*average);
            for(int j=0;j<int(b.nodes.size());j++){
                V tangent=b.tangent(float(j)/(b.nodes.size()-1));
                V prevX=x,prevY=y;
                y=unit(simd_cross(tangent,x));x=simd_cross(y,tangent);
                if(j==0)continue;
                auto a=b.nodes[j-1],e=b.nodes[j];
                float span=simd_length(e.p-a.p);V c=(a.p+e.p)*.5f;
                Organ s{vec(a.p,a.r),vec(e.p,e.r),vec(prevX,span),vec(prevY),vec(x),vec(y),
                    m.light.illumination(c,b.tone,b.phase),{float(kind),error,perimeter,len}};
                if(connected)primary.push_back(uint(organs.size()));
                add(s,c,span*.5f+max(a.r,e.r)*1.12f);len+=span;
            }
        }
        leaves=int(m.leaves.size());
        for(auto& l:m.leaves){
            V n=unit(simd_cross(l.side,l.axis));if(n.z<0)n=-n;
            float len=simd_length(l.axis);
            V c=l.root+l.axis*.5f-up*(.074f*len);
            // A smooth grass blade has no serrations. The largest residual
            // of its four longitudinal segments comes from the curved midrib.
            bool blade=m.r.habit==4;
            float error=blade?.0044f*len+.014f*simd_length(l.side):.014f*len;
            Organ s{vec(l.root),vec(n),vec(l.axis),vec(l.side),{0,0,0,float(blade)},{},
                m.light.illumination(c,l.tone,l.phase),{0,error,len,0}};
            add(s,c,len*.81f);
        }
        structural.resize(organs.size(),0);
        for(uint id:primary){
            structural[id]=1;
            auto& o=organs[id];
            primaryError=max(primaryError,o.shape.y);
            uint n=columns[int(o.shape.x)];
            for(uint k=begin[id];k<begin[id]+n;k++)
                primaryIndices.insert(primaryIndices.end(),{k,k+1,k+n+2,k,k+n+2,k+n+1});
        }
        order.resize(organs.size());std::iota(order.begin(),order.end(),0);
        owners.resize(organs.size());
        partition(0,uint(order.size()),0,0);
        scaffold();
    }
    // Continue the longest-axis split within the leaves. Emit samples
    // from both halves alternately, down to single leaves. Any prefix of
    // the resulting order is spatially stratified, including at a fork.
    void stratify(std::vector<uint>& ids,std::vector<uint>& temp,std::vector<float>& light,int l,int r,bool grouped=false){
        // One extra colour per spatial neighbourhood, folded into the
        // spare lane of each blade. Average in the shader's lighting space.
        if(!grouped&&r-l<=32){
            grouped=true;
            V mean={};
            for(int i=l;i<r;i++){
                auto v=organs[ids[i]].light;
                mean+=V{sqrtf(v.x),v.y,v.z};
            }
            mean/=r-l;
            auto byte=[](float v){return uint(sat(v)*255+.5f);};
            uint packed=byte(mean.x*mean.x)|(byte(mean.y)<<8)|(byte(mean.z)<<16);
            for(int i=l;i<r;i++)light[ids[i]]=float(packed);
        }
        if(r-l<=1)return;
        V lo={1e6,1e6,1e6},hi=-lo;
        for(int j=l;j<r;j++){
            V p=bounds[ids[j]].c;
            lo=simd_min(lo,p);hi=simd_max(hi,p);
        }
        V extent=hi-lo;int d=extent.x>extent.y?0:1;
        if(extent.z>extent[d])d=2;
        int m=(l+r+1)/2;
        std::nth_element(ids.begin()+l,ids.begin()+m,ids.begin()+r,[&](uint a,uint b){
            float x=bounds[a].c[d],y=bounds[b].c[d];
            return x==y?a<b:x<y;
        });
        stratify(ids,temp,light,l,m,grouped);stratify(ids,temp,light,m,r,grouped);
        int flip=hash(l*31u+r)&1;
        for(int i=0;i<(r-m);i++){
            temp[l+2*i+flip]=ids[l+i];temp[l+2*i+1-flip]=ids[m+i];
        }
        if((r-l)&1)temp[r-1]=ids[m-1];
        std::copy(temp.begin()+l,temp.begin()+r,ids.begin()+l);
    }
    void scaffold(){
        std::vector<uint> ids;
        for(uint id=0;id<organs.size();id++){
            if(structural[id])continue;
            auto& o=organs[id];
            if(!o.shape.x){ids.push_back(id);continue;}
            // Size the ribbon from the same tapered centreline as the
            // transported rings. Thin shoots fade before thicker branches.
            float r=max(o.origin.w,o.end.w);
            auto& cell=tree[firstLeaf+owners[id]];
            float weight=(o.origin.w+o.end.w)*o.east.w;
            float error=max(o.shape.y,.15f*r);
            cell.energy+=weight*error*error;cell.weight+=weight;
            stems.push_back({o.origin,o.end,vec(xyz(o.east),r),o.light,
                {float(id),float(owners[id]),o.shape.x,o.shape.w}});
        }
        std::sort(stems.begin(),stems.end(),[](const Facet& a,const Facet& b){return a.side.w>b.side.w;});
        for(auto& stem:stems)radii.push_back(stem.side.w);
        std::vector<uint> temp(ids.size());
        std::vector<float> light(organs.size());
        if(!ids.empty())stratify(ids,temp,light,0,int(ids.size()));
        for(uint j=0;j<ids.size();j++){
            uint id=ids[j];auto& o=organs[id];
            const auto* v=&verts[begin[id]];
            // Preserve the midrib endpoints and central fold in 3D.
            V a=xyz(v[5].p),b=xyz(v[9].p),c=xyz(v[2].p),d=xyz(v[12].p);
            V centre=(a+b)*.5f;
            // Fit the diamond area to the blade and measure the residual
            // at its four missing margin samples. Works for narrow, large,
            // sparse and drooping blades without knowing the species.
            float area=0;
            for(int y=0;y<2;y++)for(int x=0;x<4;x++){
                int k=y*5+x;
                V diagonal=xyz(v[k+6].p)-xyz(v[k].p);
                area+=.5f*simd_length(simd_cross(diagonal,xyz(v[k+1].p)-xyz(v[k+5].p)));
            }
            float diamond=.5f*simd_length(simd_cross(b-a,d-c));
            float fit=clamp(area/max(1e-9f,diamond),.85f,1.55f);
            float dev=0;
            for(int i:{1,3,11,13}){
                V tip=i%5==1?a:b;
                V margin=(c+d)*.5f+(i<5?c-d:d-c)*(.5f*fit);
                dev+=simd_length_squared(xyz(v[i].p)-(tip+margin)*.5f);
            }
            auto& cell=tree[firstLeaf+owners[id]];
            float squareError=max(o.shape.y*o.shape.y,.0625f*dev);
            cell.energy+=area*squareError;cell.weight+=area;
            leafArea+=area;
            float rank=(j+.5f)/ids.size();
            // Exposed blades represent more of the outline. Bias their
            // inclusion odds, retaining every blade at unit density.
            float odds=.51f+1.28f*o.light.y+.38f*o.light.x;
            float entry=rank/(odds+(1-odds)*rank);
            blades.push_back({vec(centre,entry),vec((b-a)*.5f,odds),vec((d-c)*.5f,fit),o.light,
                {float(id),float(owners[id]),simd_dot((c+d)*.5f-centre,xyz(o.end)),light[id]}});
        }
        std::sort(blades.begin(),blades.end(),[](const Facet& a,const Facet& b){return a.centre.w<b.centre.w;});
        for(auto& blade:blades)ranks.push_back(blade.centre.w);
    }
    void partition(uint l,uint r,int depth,int slot){
        V hi={-1e6,-1e6,-1e6},lo=-hi;
        for(uint i=l;i<r;i++){
            auto& b=bounds[order[i]];
            lo=simd_min(lo,b.c-b.radius);hi=simd_max(hi,b.c+b.radius);
        }
        if(depth%3==0){
            int level=depth/3,id=firstCell[level]+slot;
            V c=(lo+hi)*.5f;
            float radius=0;
            for(uint i=l;i<r;i++){
                auto& b=bounds[order[i]];
                radius=max(radius,simd_length(b.c-c)+b.radius);
                if(depth==9)owners[order[i]]=slot;
            }
            F tile;
            switch(level){
                case 0:tile={128,128,128,0};break;
                case 1:tile={float(320+128*(slot%6)),float(64+128*(slot/6)),64,0};break;
                case 2:tile=slot<16?F{float(544+64*(slot%8)),float(160+64*(slot/8)),32,0}:
                                   F{float(32+64*(slot%16)),float(288+64*((slot-16)/16)),32,0};break;
                default:tile={float(16+32*(slot%32)),float(464+32*(slot/32)),16,0};
            }
            tile.w=0;
            tree[id]={{c,radius*1.12f},tile,l,r-l};
        }
        if(depth==9)return;
        V extent=hi-lo;
        int d=extent.x>extent.y?0:1;
        if(extent.z>extent[d])d=2;
        uint mid=(l+r)/2;
        std::nth_element(order.begin()+l,order.begin()+mid,order.begin()+r,[&](uint i,uint j){
            float x=bounds[i].c[d],y=bounds[j].c[d];
            return x==y?i<j:x<y;
        });
        partition(l,mid,depth+1,slot*2);
        partition(mid,r,depth+1,slot*2+1);
    }
    // Use local 2x2 Haar detail of the actual baked colours and alpha.
    void measure(const std::vector<uint8_t>& rgba){
        maxError=maxRadius=0;
        for(int id=0;id<cells;id++){
            auto& c=tree[id];
            int s=c.tile.z;
            float sum=0,area=0;V rgb={};
            for(int y=-s;y<s;y+=2)for(int x=-s;x<s;x+=2){
                float v[4],mean=0;
                for(int i=0;i<4;i++){
                    auto p=&rgba[4*((int(c.tile.y)+y+i/2)*atlasSize+int(c.tile.x)+x+i%2)];
                    v[i]=(.21f*p[2]+.72f*p[1]+.07f*p[0]-.86f*p[3])/255;
                    if(!id)rgb+=V{float(p[2]),float(p[1]),float(p[0])}/255;
                    area+=p[3]/255.f;mean+=v[i]*.25f;
                }
                for(float a:v)sum+=(a-mean)*(a-mean);
            }
            if(!id){
                auto mean=vec(rgb/max(1.f,area),area*powf(c.box.radius/(12*s),2));
                integral+=(mean-integral)/float(observations+1);
            }
            float contrast=sqrtf(sum/max(1.f,area));
            float size=c.box.radius/(s*.068f);
            float rms=sqrtf(c.energy/max(1e-12f,c.weight));
            float value=rms*clamp(.43f+2.18f*contrast+.24f*size,.65f,1.48f);
            c.tile.w+=(value-c.tile.w)/(observations+1);
            if(id>=firstLeaf){
                maxError=max(maxError,c.tile.w);
                maxRadius=max(maxRadius,c.box.radius);
            }
        }
        observations++;
        projectedArea=max(.001f,integral.w*144.f);
        // A nearly bare scaffold needs finer shoots than one buried in
        // overlapping blades. Fade continuously as foliage is lost.
        float cover=leafArea/projectedArea;
        twigThreshold=.012f+.224f*smooth(cover/9);
        // Preserve more isolated blades. Control apparent area inflation
        // when one blade represents a dense clump of overlapping foliage.
        isolation=1+2.8f*(1-smooth(cover/7));
        thinWidth=.995f-.106f*smooth(cover/8);
        // Parallax scales with actual depth support. Cap the effect of a
        // single outlying tip on the whole placement.
        crownError=clamp(tree[0].box.radius*.014f,.108f,.17f);
    }
};
} // namespace treelab
