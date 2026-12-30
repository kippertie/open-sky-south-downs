#include "AtlasDomesticWindows.hpp"
#include "AtlasBusinessWindows.hpp"
// A stairwell ties successive floors together. Changes of window width,
// curtains and a few short balconies occur by flat. Slab and eave remain
// continuous. All of these fittings are illustrative.
if(flats&&!gable&&levels>1&&pitch>=2.27f){
    Vec3 concrete=grain(key+1138)<.49f?Vec3{153,145,129}:Vec3{172,167,152};
    Vec3 rail=grain(key+1139)<.48f?Vec3{71,82,83}:Vec3{94,90,83};
    auto on=[&](float u,float out,float hgt){
        return pt(-u*normal,middle+(h.w*.5f+out)*normal,hgt);
    };
    auto band=[&](float l,float r,float out,float lo,float high,Vec3 c){
        quad(m,on(l,out,lo),on(r,out,lo),on(r,out,high),on(l,out,high),c);
    };
    if(stair){
        float hw=std::min(1.22f,extent/bays*.855f);
        if(!n){
            band(axis-hw,axis+hw,.034f,lowest-.4f,eave-.095f,scaled(wall,.76f));
            for(float s:{axis-hw,axis+hw-.122f})
                band(s,s+.122f,.116f,lowest-.4f,eave-.134f,concrete);
        }
        if(door){
            float canopy=std::min(top+.38f,eave-.074f);
            band(axis-hw,axis+hw,1.15f,canopy-.131f,canopy,concrete);
            quad(m,on(axis-hw,1.15f,canopy),on(axis+hw,1.15f,canopy),
                on(axis+hw,.044f,canopy),on(axis-hw,.044f,canopy),rail);
            for(float s:{axis-hw+.065f,axis+hw-.164f})
                band(s,s+.099f,.982f,bottom-.15f,canopy-.081f,rail);
        }else band(a-.07f,b+.07f,.107f,bottom-.118f,bottom,concrete);
    }else if(living&&n<levels-1&&rise<2.83f&&extent/bays>1.358f&&grain(key+1134)<.59f){
        float hw=std::min(1.54f,.88f*extent/bays);
        float floor=eave-pitch*(n+1)+.051f;
        float depth=grain(key+245)<.39f?.30f:1.028f;
        if(floor-baseAt(point(axis,0.f))>1.7f){
            band(axis-hw,axis+hw,depth,floor-.146f,floor,concrete);
            quad(m,on(axis-hw,depth,floor),on(axis+hw,depth,floor),
                 on(axis+hw,.041f,floor),on(axis-hw,.041f,floor),scaled(concrete,.82f));
            for(float s:{axis-hw,axis+hw}){
                float i=s>axis?depth:.051f,j=s>axis?.051f:depth;
                quad(m,on(s,i,floor-.14f),on(s,j,floor-.14f),on(s,j,floor),on(s,i,floor),concrete);
                quad(m,on(s,i,floor+.94f),on(s,j,floor+.94f),on(s,j,floor+1.017f),on(s,i,floor+1.017f),rail);
            }
            band(axis-hw,axis+hw,depth,floor+.94f,floor+1.017f,rail);
            band(axis-hw,axis+hw,depth,floor+.059f,floor+.194f,rail);
            for(int k=-4;k<=4;k++){
                float u=axis+k*(hw-.023f)*.25f;
                band(u-.023f,u+.023f,depth+.016f,floor,floor+1.f,rail);
            }
            if(grain(key+1193+paneNumber)<.245f){
                float u=axis+(grain(key+1194+paneNumber)-.5f)*hw;
                band(u-.385f,u+.385f,depth+.089f,floor+.714f,floor+.927f,{131,87,65});
                band(u-.286f,u+.286f,depth+.076f,floor+.91f,floor+1.084f,{80,98,55});
            }
        }
    }else if(grain(key+1403)<.671f)
        band(a-.071f,b+.071f,.096f,bottom-.105f,bottom,concrete);
}
