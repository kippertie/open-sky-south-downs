#pragma once
#include "Renderer.hpp"
namespace treelab {
// TreeLab's briar sprays, without the separate ground or crop generators.
struct Hedgerow {
    size_t submitted=0,batches=0;
    struct Tuft {F root,info;};
    // A reusable shell of fine, arching bramble shoots lives around the
    // chunkier shrub skeleton. Only the instance record moves with wind.
    Buffer briar;
    Pipeline twigs;
    std::vector<Tuft> thorns;
    int briarSize=0;
    void hedgerow(Renderer& gpu){
        Random rng{749109u};
        std::vector<F> shape;
        auto leaf=[&](V p,V axis,V side,float tone){
            V a=p+axis*.39f,b=a-side,c=a+side,d=p+axis;
            shape.insert(shape.end(),{vec(p,.79f*tone),vec(b,.93f*tone),vec(c,tone),
                                       vec(d,1.19f*tone),vec(c,tone),vec(b,.93f*tone)});
        };
        for(int s=0;s<112;s++){
            float az=2.39996f*s,extent=sqrtf(rng(.03f,1.f));
            V base=polar(az,.10f,.04f);
            V apex=polar(az,.52f*extent,.94f-.51f*extent*extent+rng(-.12f,.13f));
            V prev=base;
            for(int j=0;j<8;j++){
                float t=(j+1)*.125f;
                V p=base+t*(apex-base)+up*(.75f*extent*t*(1-t));
                V side=polar(az+pi*.5f,.003f);
                leaf(prev,p-prev,side,.17f);
                float angle=az+rng(-1.17f,1.17f);
                V tip=polar(angle,rng(.068f,.162f),rng(-.034f,.16f));
                float intensity=rng(.58f,1.07f);
                for(int l=0;l<7;l++){
                    float a=angle+2.41f*l;
                    V q=p+tip*((l+.5f)/7);
                    float len=rng(.022f,.048f);
                    float colour=intensity*rng(.59f,1.31f);
                    if(l==6&&rng()<.092f)colour=3;
                    leaf(q,polar(a,len,len*rng(-.7f,.94f)),polar(a+pi*.5f,.43f*len,len*.21f),colour);
                    if(colour>2)for(int k=0;k<6;k++){
                        float phi=a+k*tau/6;
                        V core=q+polar(a,len*.41f,.013f);
                        leaf(core,polar(phi,len*.51f,.006f),polar(phi+pi*.5f,.18f*len),3);
                    }
                }
                prev=p;
            }
        }
        // Tangled grass and drying seed panicles spill out at the foot.
        // Plant in fans with gaps. They belong to the shrub so the 5 m
        // exclusion raster can still keep field crops clear of the hedge.
        for(int fan=0;fan<83;fan++){
            float a=fan*2.39996f;
            V base=polar(a,rng(.36f,.725f),-.039f);
            float size=rng(.145f,.343f);
            float dryness=rng(.15f,.67f);
            for(int k=0;k<14;k++){
                float angle=a+rng(-1.85f,1.85f);
                V start=base+polar(angle,rng(.002f,.071f));
                V direction=polar(angle,rng(.011f,.123f),rng(.52f,1.13f)*size);
                V side=polar(angle+.5f*pi,rng(.0017f,.0042f));
                V elbow=start+direction*.58f+up*.035f;
                float tone=dryness*rng(.42f,1.1f);
                leaf(start,elbow-start,side,-tone*.68f);
                leaf(elbow,start+direction-elbow,side*.91f,-tone);
                if(k==0&&dryness>.31f){
                    V q=start+direction;
                    for(int t=0;t<7;t++){
                        V b=q+direction*(t*.032f);
                        float az=angle+2.41f*t;
                        leaf(b,polar(az,rng(.008f,.025f),.021f),polar(az+.5f*pi,.0029f),-.93f);
                    }
                }
            }
        }
        briarSize=int(shape.size());briar=gpu.upload(shape);
        twigs=gpu.pipeline(@"hedgeLeaf",@"fieldTip",Renderer::Pass::coverage);
    }
    void drawPlants(Renderer& gpu,id<MTLRenderCommandEncoder> e){
        if(!thorns.empty()){
            [e setRenderPipelineState:twigs];
            [e setVertexBuffer:briar offset:0 atIndex:1];
            gpu.stream(thorns).bind(e,2);
            [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:briarSize instanceCount:thorns.size()];
            submitted+=int(thorns.size())*(briarSize/3);batches++;
        }
    }
};
}
