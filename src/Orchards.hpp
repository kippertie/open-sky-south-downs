#pragma once
// Mapped parcel outlines, procedurally inferred planting. Work in field
// coordinates so the lines survive a page seam, reversal or replay seek.
namespace harvest {
using ridge::XY;
inline void roll(Mesh& out,XY p,float floor,XY a,XY n,float size,float straw){
    const Vec3 gold{192.f*straw,161.f*straw,94.f*straw};
    auto at=[&](float along,float across,float up){
        XY q=p+(a*along+n*across)*size;
        return Vec3{q.x,q.y,floor+(up+.56f)*size};
    };
    auto ring=[&](float theta,float side,float r){
        return at(r*cosf(theta),side*.625f,r*sinf(theta));
    };
    for(int j=0;j<12;j++){
        float l=j*.52359878f,r=(j+1)*.52359878f;
        auto coat=ridge::scaled(gold,j%3==0?.936f:1.f);
        ridge::quad(out,ring(l,-1,.61),ring(l,1,.61),ring(r,1,.61),ring(r,-1,.61),coat);
        for(float side:{-1.f,1.f}){
            auto lo=[&](float r){return ring(side>0?l:((j+1)*.52359878f),side,r);};
            auto hi=[&](float r){return ring(side>0?((j+1)*.52359878f):l,side,r);};
            ridge::quad(out,hi(.61),lo(.61),lo(.49),hi(.49),ridge::scaled(coat,.81f),1.22f);
            ridge::triangle(out,hi(.49),lo(.49),at(.015f,side*.625f,-.022f),coat,.89f,.91f,.65f);
        }
    }
}
inline void rows(Page& t,const Land& land,Mesh& out){
    if(t.core||t.pasture.empty())return;
    struct Parcel {
        int x0=300,x1=-1,y0=300,y1=-1;
    } boxes[256];
    for(int j=0;j<300;j++)for(int i=0;i<300;i++){
        unsigned code=t.pasture[(j+4)*side+4+i]&255;
        if(code<128)continue;
        auto& box=boxes[code];
        box.x0=std::min(i,box.x0);box.x1=std::max(i,box.x1);
        box.y0=std::min(j,box.y0);box.y1=std::max(j,box.y1);
    }
    Mesh unused;
    for(int code=128;code<256;code++){
        auto& z=boxes[code];if(z.x1<0)continue;
        float a=(code&31)*.09817477f;
        XY run{cosf(a),sinf(a)},across=run.left();
        int type=code>>5;
        bool vine=type==6,orchard=type==7;
        float span=vine?8.f:orchard?6.4f:34.f;
        float spacing=vine?3.25f:orchard?6.4f:type==5?26.40f:36.f;
        float u0=1.e6f,v0=u0,u1=-u0,v1=u1;
        for(int x:{z.x0,z.x1+1})for(int y:{z.y0,z.y1+1}){
            XY p{float(t.x+2*x),float(t.y+2*y)};
            float u=p.dot(run)/span,v=p.dot(across)/spacing;
            u0=std::min(u0,u);u1=std::max(u1,u);v0=std::min(v0,v);v1=std::max(v1,v);
        }
        auto inside=[&](XY p){
            return p.x>=t.x&&p.x<t.x+600&&p.y>=t.y&&p.y<t.y+600;
        };
        auto clear=[&](XY p){
            int i=t.cell(p.x,p.y);unsigned plot=t.pasture[i],q=t.map[i];
            return (plot&255)==code&&(plot>>8)>6&&(q&255)>167&&!(q>>29)&&
                   ((q>>8)&255)<9&&((q>>16)&255)<(orchard?14:vine?10:4);
        };
        auto level=[&](XY p){return t.height(p.x,p.y,land);};
        for(int i=int(floorf(u0))-1;i<=int(ceilf(u1))+1;i++)
        for(int j=int(floorf(v0))-1;j<=int(ceilf(v1))+1;j++){
            auto id=grove::hashAt(i,j)^unsigned(code)*2246822519u;
            auto dice=[&](unsigned k){return ridge::grain(id+k);};
            XY p=run*(i*span)+across*(j*spacing);
            if(!vine&&!orchard){
                if(dice(4)>(type==4?.35f:.72f))continue;
                p=p+run*((dice(1)-.5f)*17.f)+across*(type==5?3.3f+1.9f*(dice(5)-.5f):9.f*(dice(5)-.5f));
            }
            if(!inside(p)||!clear(p))continue;
            if(orchard){
                if(dice(11)<.066f)continue;
                float h=2.83f+1.38f*dice(3);
                grove::plant(out,unused,id,{p.x,p.y,level(p)-.14f},h,1.41f,false,1.03f,.25f,0,0);
                continue;
            }
            if(!vine){
                if(std::abs(level(p+run*2.f)-level(p-run*2.f))>.52f||
                   std::abs(level(p+across*2.f)-level(p-across*2.f))>.52f)continue;
                roll(out,p,level(p),run,across,.94f+.18f*dice(3),.88f+.22f*dice(8));
                continue;
            }
            // End the strip at a track, a gap in a parcel, or a turn.
            XY l=p-run*(span*.5f),r=p+run*(span*.5f);
            if(!clear(l)||!clear(r)||!clear(p+run*2.f)||!clear(p-run*2.f))continue;
            auto clampToPage=[&](XY v){
                return XY{std::clamp(v.x,float(t.x),float(t.x+600)),
                          std::clamp(v.y,float(t.y),float(t.y+600))};
            };
            float L=level(clampToPage(l)),R=level(clampToPage(r));
            if(std::abs(L-R)>3.7f||std::abs(.5f*(L+R)-level(p))>.74f)continue;
            // Thin trellis with a porous leaf wall. Three overlapping
            // crowns per bay, draped to its fall. Their overhead and
            // upright projections use the existing shrub atlas and wind.
            auto tip=[&](float u,float v,float h){
                XY q=p+run*u+across*v;
                return Vec3{q.x,q.y,L+(R-L)*(.5f+u/span)+h};
            };
            float high=1.40f+.23f*dice(6);
            for(int m=0;m<3;m++){
                float centre=(m-1)*span/3.f+.18f*(dice(m+10)-.5f);
                float half=1.91f+.27f*dice(m+18),width=.48f+.21f*dice(m+22);
                float ht=high+.215f*dice(m+26);
                float lean=.38f*(dice(m+30)-.5f);
                int type=12+int(dice(m+34)*2.999f);
                auto layer=[&](int j,Vec3 a,Vec3 b,Vec3 c,Vec3 d){
                    int tile=type*4+j;
                    float n=grove::packedNormal(a,c,d);
                    float gain=1.14f+.16f*dice(40+m);
                    auto point=[&](Vec3 v,float x,float y,float lever,float light){
                        float k=light*gain;
                        float u=((tile%8)+x)*.125f,w=((tile/8)+y)*.125f;
                        return Vertex{v,{u,w,n},{k*.94f,k*1.04f,k*.74f},crownTag(lever)};
                    };
                    auto bl=point(a,.066f,.88f,j==2?.47f:0.f,j==2?1.f:.58f);
                    auto br=point(b,.934f,.88f,j==2?.47f:0.f,j==2?.94f:.66f);
                    auto tr=point(c,.934f,.056f,.87f,1.09f);
                    auto tl=point(d,.066f,.056f,.87f,1.04f);
                    out.insert(out.end(),{bl,tr,tl,tr,bl,br});
                };
                float l=centre-half,r=centre+half;
                layer(0,tip(l,-.07,.24),tip(r,.07,.26),tip(r,.27f+lean,ht+.14),tip(l,.31f+lean,ht+.09));
                layer(1,tip(l,.12,.27),tip(r,-.07,.25),tip(r,lean-.30f,ht+.11),tip(l,lean-.24f,ht+.26));
                layer(2,tip(l,-width,ht-.49),tip(r,-width,ht-.47),tip(r,width,ht-.16),tip(l,width,ht-.20));
                // A narrow cross-plane prevents the row from disappearing
                // when sighted straight down the wires.
                layer(1,tip(centre-.15f,-width,.16),tip(centre+.15f,width,.16),
                        tip(centre+.12f,width+.07f,ht),tip(centre-.07f,-width,ht+.11f));
            }
            auto post=[&](float u,float z){
                XY q=p+run*u-across*.345f;
                return Vec3{q.x,q.y,level(p)+z};
            };
            ridge::quad(out,post(-.052,-.14),post(.052,-.14),post(.052,high+.143),post(-.052,high+.143),{161,143,114},.59f);
        }
    }
}
}
