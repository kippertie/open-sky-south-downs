// Inside Roof::draw(), for the near mesh only. Lift the ironwork and slim
// reveals slightly above their backing walls at large world coordinates.
#include "AtlasBusiness.hpp"
#include "AtlasRanges.hpp"
const bool dressed=h.fit&&domestic&&surround&&!gable;
const Vec3 facing=surround==1?Vec3{144,90,71}:
                   surround==2?Vec3{85,72,58}:Vec3{190,181,158};
if(dressed&&extent>1.45f&&!(side==0&&crossWing)){
    float out=middle+normal*(half+.05f);
    auto place=[&](float a,float b){return pt(-normal*a,out,b);};
    auto strip=[&](float l,float r,float bottom,float top,Vec3 colour){
        if(top-bottom<.03f)return;
        quad(m,place(l,bottom),place(r,bottom),place(r,top),place(l,top),colour,.91f);
    };
    if(surround==2){
        // Half-timbering. Main posts fall on the piers between the
        // openings, including the step at the end of a terrace.
        for(int j=0;j<=bays;++j){
            float u=(2.f*j/bays-1.f)*(extent-.106f);
            strip(u-.096f,u+.096f,lowest-.64f,eave-.08f,facing);
        }
        for(int j=1;j<levels;++j){
            float band=eave-j*pitch;
            strip(-extent,extent,band-.105f,band+.105f,facing);
        }
        strip(-extent,extent,eave-.245f,eave,scaled(facing,.87f));
        // Short diagonal braces in the corner panels, below the jetty.
        if(height>4.89f&&pitch>2.27f&&2.f*extent/bays>2.5f){
            float v=eave-pitch;
            for(float d:{-1.f,1.f}){
                float i=d*(extent-.127f),j=i-d*.52f;
                auto a=place(i,v+.08f),b=place(j,v+.63f);
                auto c=place(j,v+.78f),p=place(i,v+.23f);
                if(d>0){std::swap(a,b);std::swap(c,p);}
                quad(m,a,b,c,p,scaled(facing,.94f));
            }
        }
    }else{
        // Brick quoins on flint or pale stone returns on darker masonry.
        // Party walls are hidden, so only expose the two outside corners.
        size_t start=m.size();
        for(float d:{-1.f,1.f}){
            if(h.party(-normal*d))continue;
            float l=d<0?-extent:extent-.267f;
            strip(l,l+.267f,lowest-.4f,eave-.11f,facing);
        }
        if(surround==1&&height>=5.f&&grain(key+858)>.52f){
            float band=eave-pitch;
            strip(-extent+.265f,extent-.265f,band-.108f,band+.075f,facing);
        }
        material(start,surround==1?Brick:Flint,cover);
    }
}
