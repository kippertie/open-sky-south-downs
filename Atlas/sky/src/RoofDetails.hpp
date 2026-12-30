#pragma once
#include "AtlasEntries.hpp"
// Included inside namespace ridge. Everything is expressed in the building's
// own axes. Keep construction choices independent of the draw order.
struct Attic {
    const House& h;
    Mesh& mesh;
    float x,span,mid,hip,plate,rise;
    Vec3 tile,wall;
    uint32_t key;
    bool wing,stack;
    Vec3 point(float a,float b,float z)const{
        auto p=h.p+h.u*a+h.u.left()*b;return {p.x,p.y,z};
    }
    float roll(unsigned i)const{return grain(key+i);}
    float level(float y)const{return plate+rise*(1.f-std::abs(y-mid)/span);}
    // An insert in the roof plane, including flashings. The winding stays
    // upward on either pitch. Offsets are measured from the ridge.
    void insert(float l,float r,float a,float b,float height,Vec3 colour){
        if(a>b)std::swap(a,b);
        a+=mid;b+=mid;
        quad(mesh,point(l,a,level(a)+height),point(r,a,level(a)+height),
                  point(r,b,level(b)+height),point(l,b,level(b)+height),colour);
    }
    void dormer(float centre,float side,bool pitched){
        float w=std::min(.92f,.19f*span+.097f);
        float face=mid+side*.77f*span,base=level(face)-.062f;
        float e=base+std::min(rise*.44f,1.33f),top=e+(pitched?.37f:.075f);
        float back=mid+side*(plate+rise-e)*span/rise;
        float apex=mid+side*(plate+rise-top)*span/rise;
        auto p=[&](float i,float j,float k){return point(centre-i*side,j,k);};
        Vec3 trim=roll(223)<.4f?Vec3{91,95,99}:Vec3{210,204,191};
        Vec3 cheeks=roll(211)<.54f?scaled(tile,.86f):scaled(wall,.86f);
        // Cheeks penetrate the main slope and the two ridges meet at
        // equal elevation, so a low observer sees the roof in profile.
        auto a=p(-w,face,base),b=p(w,face,base),c=p(w,face,e),d=p(-w,face,e);
        auto u=p(-w,back,e),v=p(w,back,e),peak=p(0,face,top),valley=p(0,apex,top);
        triangle(mesh,a,d,u,cheeks,.58f,.9f,.70f);triangle(mesh,b,v,c,cheeks,.59f,.78f,.96f);
        quad(mesh,a,b,c,d,trim,.73f);triangle(mesh,d,c,peak,trim);
        quad(mesh,d,peak,valley,u,tile);quad(mesh,peak,c,v,valley,tile);
        float o=face+side*.048f,bottom=base+.146f;
        quad(mesh,p(-w*.81f,o,bottom),p(w*.81f,o,bottom),p(w*.81f,o,e-.12f),
                  p(-w*.81f,o,e-.12f),{119,136,145});
        opening(mesh,Casement);
        float y=face-mid;
        insert(centre-w-.083f,centre+w+.083f,y,y+side*.21f,.046f,{68,64,59});
    }
    void solar(float centre,float side,bool shed){
        float w=std::min(x-hip-.46f,shed?8.6f:2.9f);
        int columns=std::min(15,int(2*w/1.025f));
        int rows=std::min(shed?4:2,int((span-.61f)*std::hypot(1.f,rise/span)/1.62f));
        if(rows<1||columns<2)return;
        float step=1.61f/std::hypot(1.f,rise/span);
        float l=centre-.51f*columns,a=(span-rows*step)*.5f;
        insert(l-.08f,l+columns*1.02f+.08f,(a-.08f)*side,(a+rows*step+.08f)*side,.07f,{124,131,135});
        for(int j=0;j<rows;j++)for(int i=0;i<columns;i++){
            float t=l+i*1.02f,b=a+j*step;
            insert(t+.02f,t+1.f,(b+.02f)*side,(b+step-.02f)*side,.108f,
                   scaled({42,58,77},.87f+.28f*roll(301+j*19+i)));
        }
    }
    void draw(bool shed){
        if(span<1.95f||x<2.35f||x-hip<1.55f||h.use==4||h.use==2||h.use==5||h.use==6)return;
        float room=x-hip-.52f;
        float sunny=h.u.x<0?1.f:-1.f;
        if(h.survey.solar()){
            auto footprint=PanelFootprint::fit(h,rise,hip);
            if(!footprint.good()||rise<.9f)return;
            sunny=footprint.b<0?-1.f:1.f;
        }
        if(rise<.9f){
            if(rise==0&&!shed&&h.use==3&&x>7.f){
                // Low parapets, mechanical plant and light wells on flat
                // civic and commercial blocks.
                for(float sign:{-1.f,1.f}){
                    float a=x*sign,b=-a,y=mid+sign*span;
                    quad(mesh,point(a,y,plate-.12f),point(b,y,plate-.12f),
                              point(b,y,plate+.28f),point(a,y,plate+.28f),scaled(wall,.72f));
                    float k=mid-sign*span;
                    quad(mesh,point(a,k,plate-.12f),point(a,y,plate-.12f),
                              point(a,y,plate+.28f),point(a,k,plate+.28f),scaled(wall,.72f));
                }
                for(int j=0;j<2+int(roll(273)*3);j++){
                    float a=(j-1)*2.13f,b=mid+(roll(272)-.5f)*span;
                    auto p=point(a-.81f,b-.91f,plate+.64f),q=point(a+.81f,b-.91f,plate+.64f);
                    auto r=point(a+.81f,b+.91f,plate+.64f),s=point(a-.81f,b+.91f,plate+.64f);
                    Vec3 v[]={p,q,r,s};
                    for(int i=0;i<4;++i){
                        auto u=v[i],w=v[(i+1)%4];u.z-=.65f;w.z-=.65f;
                        quad(mesh,u,w,v[(i+1)%4],v[i],{108,113,106},.62f);
                    }
                    quad(mesh,p,q,r,s,{179,182,174});
                }
            }
            return;
        }
        if(shed){if(x>7&&roll(246)<.28f)solar(0,sunny,true);return;}
        bool panels=h.survey.solar()||(roll(247)<(h.fit?.023f:.12f)&&(!wing||sunny>0)&&span>2.32f&&room>1.95f);
        if(panels&&!h.survey.solar())solar(0,sunny,false);
        float side=wing?1.f:roll(242)<.52f?-1.f:1.f;
        if(panels&&side==sunny)side=-side;
        if(wing&&side<0)return;
        float choice=roll(245);
        if(rise>1.94f&&span>2.71f&&room>1.61f&&choice<(h.fit?.294f:.435f)){
            int n=room>3.65f&&roll(222)<.78f?std::clamp(int(room/2.f+1),2,5):1;
            for(int j=0;j<n;++j){
                float centre=room*(2.f*(j+.5f)/n-1.f);
                if(stack&&side>0&&std::abs(centre)>room-1.25f)continue;
                dormer(centre,side,rise>2.35f&&roll(226)<.72f);
            }
        }else if(choice<(h.fit?.52f:.68f)){
            int n=std::clamp(int(room/2.5f),1,4);
            for(int i=0;i<n;i++){
                float a=room*(2.f*(i+.5f)/n-1.f),p=side*.42f*span,q=p+side*1.14f;
                insert(a-.54f,a+.54f,p,q,.062f,{63,59,56});
                insert(a-.45f,a+.45f,p+side*.092f,q-side*.092f,.096f,{90,111,124});
            }
        }
    }
};
