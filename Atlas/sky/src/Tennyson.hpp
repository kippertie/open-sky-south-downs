#pragma once
// Included after XCGardens in ReachBuild. National Trust MNA154704 gives
// SZ 32490 85324. Notes and Queries, 4 Nov 1911, gives about 38 feet and
// the east-facing dedication. Original mesh, with proportions estimated
// from views along the ridge. The east and west benches are illustrative.
namespace tennyson {
inline constexpr float x=432490.f-502000.f, y=85324.f-108000.f;

inline void draw(Mesh& dst,const reach::Page& t,const Land& land,bool detail=false){
    if(x<t.x || x>=t.x+600 || y<t.y || y>=t.y+600)return;
    if(detail){
        // The mapped fence and benches otherwise acquire generic timber
        // models across the real enclosure. Keep the northern sign and
        // ground-level paths. Close the gap in whole triangles.
        size_t out=0;
        for(size_t k=0;k<dst.size();k+=3){
            const auto& a=dst[k];
            bool replace=(a.kind==1.f||a.kind==1.125f);
            for(int j=0;j<3&&replace;++j){
                auto p=dst[k+j].p;
                replace=p.x>=x-6.f&&p.x<=x+7.f&&p.y>=y-4.5f&&p.y<=y+5.5f;
            }
            if(replace&&a.kind==1.f&&a.p.y>y+4.25f&&std::abs(a.p.x-x)<1.f)replace=false;
            if(replace)continue;
            for(int j=0;j<3;++j)dst[out++]=dst[k+j];
        }
        dst.resize(out);
        return;
    }
    using ridge::quad;
    using ridge::triangle;
    const auto ground=[&](float e,float n){return xcgardens::groundAt(t,land,{x+e,y+n});};
    const float z=ground(0,0);
    const auto pt=[&](float e,float n,float h){return Vec3{x+e,y+n,z+h};};
    const Vec3 granite{208,204,197}, returnStone{184,181,173}, dark{139,135,126};
    // A single stepped shell avoids doubled faces between the mouldings.
    struct Course {float h,e,n;Vec3 colour;};
    auto stone=[&](float e,float n,float base,float de,float dn,std::initializer_list<Course> courses){
        auto ring=[&](float u,float v,float h){
            return std::array<Vec3,4>{pt(e-u,n-v,h),pt(e+u,n-v,h),pt(e+u,n+v,h),pt(e-u,n+v,h)};
        };
        auto a=ring(de,dn,base);
        Vec3 tint{};
        for(auto s:courses){
            auto b=ring(s.e,s.n,s.h);
            for(int i=0;i<4;++i){
                int j=(i+1)%4;
                quad(dst,a[i],a[j],b[j],b[i],s.colour,s.h>3.f?.95f:.81f);
            }
            a=b;tint=s.colour;
        }
        quad(dst,a[0],a[1],a[2],a[3],tint);
    };
    stone(0,0,-.55f,2.88f,2.88f,{
        {.10f,2.88f,2.88f,dark},{.10f,1.74f,1.74f,returnStone},
        {1.26f,1.74f,1.74f,returnStone},{1.37f,1.57f,1.57f,granite},
        {1.48f,1.51f,1.51f,granite},{1.48f,1.35f,1.35f,dark},
        {2.20f,1.15f,1.15f,granite},{2.20f,1.00f,1.00f,returnStone},
        {2.42f,.99f,.99f,granite},{2.48f,.94f,.94f,returnStone},
        {2.48f,.81f,.81f,granite},{2.66f,.81f,.81f,granite},
        {2.72f,.75f,.75f,returnStone}
    });
    // Long taper, pierced wheel, flared terminals and a round central boss.
    // Local u runs north along the arms. Positive depth looks east.
    constexpr float hub=10.17f;
    auto head=[&](float u,float h,float depth){return pt(depth,u,hub+h);};
    constexpr int slices=40;
    for(int i=0;i<slices;++i){
        auto circle=[&](int j,float r,float depth){
            float a=float(j)*6.283185307f/slices;
            return head(r*std::cos(a),r*std::sin(a),depth);
        };
        auto band=[&](float r,float d,float s,float e,Vec3 c){
            quad(dst,circle(i,r,d),circle(i+1,r,d),circle(i+1,s,e),circle(i,s,e),c);
        };
        band(.94f,-.21f,.94f,.21f,granite);
        band(.73f,.21f,.73f,-.21f,returnStone);
        band(.94f,.21f,.73f,.21f,granite);
        band(.73f,-.21f,.94f,-.21f,granite);
        for(float sign:{1.f,-1.f}){
            int a=sign>0?i:i+1,b=sign>0?i+1:i;
            quad(dst,circle(a,.165f,sign*.33f),circle(b,.165f,sign*.33f),
                 circle(b,.119f,sign*.43f),circle(a,.119f,sign*.43f),returnStone);
            triangle(dst,circle(a,.119f,sign*.43f),circle(b,.119f,sign*.43f),
                     head(0,0,sign*.475f),granite);
        }
    }
    // Extrude the four arms from a square centre. The widening foot of
    // the lower arm forms the full shaft.
    constexpr float half=.28f;
    for(int axis=0;axis<4;++axis){
        bool shaft=axis==3;
        float length=shaft?hub-2.715f:axis==1?1.41f:1.135f;
        float tip=shaft?.545f:.326f;
        auto p=[&](float u,float v,float d){
            if(axis==0)return head(u,v,d);
            if(axis==1)return head(-v,u,d);
            if(axis==2)return head(-u,-v,d);
            return head(v,-u,d);
        };
        for(float sign:{-1.f,1.f}){
            float w=sign*half,q=sign*tip;
            auto a=p(half,-w,sign*.33f),b=p(length,-q,sign*.33f);
            auto c=p(length,q,sign*.33f),d=p(half,w,sign*.33f);
            quad(dst,a,b,c,d,granite);
            triangle(dst,head(0,0,sign*.33f),a,d,granite);
            quad(dst,d,c,p(length,q,-sign*.33f),p(half,w,-sign*.33f),returnStone);
            if(shaft){
                // Flush inscription panels with no fabricated lettering.
                float u=sign*.39f,face=sign*.345f;
                quad(dst,p(4.75f,-u,face),p(6.87f,-u,face),p(6.87f,u,face),p(4.75f,u,face),returnStone);
            }
        }
        if(!shaft)quad(dst,p(length,-tip,.33f),p(length,-tip,-.33f),p(length,tip,-.33f),p(length,tip,.33f),granite);
    }
    // Iron enclosure on the outer kerb. Compact triangular pickets stay
    // legible from above while keeping each rail a continuous member.
    const Vec3 iron{54,53,49},wood{146,128,103},edge{105,91,75};
    auto block=[&](float u,float v,float w,float d,float lo,float hi,Vec3 c){
        stone(u,v,lo,w,d,{{hi,w,d,c}});
        auto a=pt(u-w,v-d,lo),b=pt(u+w,v-d,lo),c0=pt(u+w,v+d,lo),d0=pt(u-w,v+d,lo);
        quad(dst,a,d0,c0,b,c);
    };
    constexpr float span=2.79f;
    for(float side:{-1.f,1.f}){
        float s=span*side;
        block(s,s,.051f,.051f,.08f,1.70f,iron);
        block(-s,s,.051f,.051f,.08f,1.70f,iron);
        for(float h:{.19f,1.40f}){
            block(s,0,.027f,span,h,h+.045f,iron);
            block(0,s,span,.027f,h,h+.045f,iron);
        }
        for(int i=1;i<32;++i){
            float v=span*(i/16.f-1.f);
            for(int a=0;a<2;++a){
                float e=a?s:v,n=a?v:s;
                Vec3 base[3],top[3];
                for(int k=0;k<3;++k){
                    float dx=k==0?.018f:-.012f,dy=(k==0?0:k==1?.018f:-.018f);
                    base[k]=pt(e+dx,n+dy,.085f);
                    top[k]=pt(e+dx,n+dy,1.50f);
                }
                for(int k=0;k<3;++k){
                    int j=(k+1)%3;
                    quad(dst,base[k],base[j],top[j],top[k],iron);
                    triangle(dst,top[k],top[j],pt(e,n,1.61f),iron);
                }
            }
        }
        for(float v:{-1.45f,1.45f}){
            float e=side*3.15f,h=ground(e,v)-z;
            for(float n:{v-.83f,v+.83f}){
                block(e+.17f*side,n,.048f,.055f,h-.22f,h+.43f,edge);
                block(e-.17f*side,n,.048f,.055f,h-.22f,h+.91f,edge);
            }
            block(e,v,.245f,1.065f,h+.4f,h+.465f,wood);
            for(float t:{.59f,.79f})
                block(e-.198f*side,v,.033f,1.065f,h+t,h+t+.15f,wood);
        }
    }
    // The squat stone direction finder stands on the landward side.
    const float h=ground(2.27f,3.89f)-z;
    stone(2.27f,3.89f,h-.25f,.58f,.58f,{
        {h+.18f,.58f,.58f,dark},{h+1.19f,.43f,.43f,returnStone},
        {h+1.24f,.46f,.46f,iron}
    });
}
}
