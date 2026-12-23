#pragma once
// Each span follows its survey polyline. The cross-section is swept with
// shared station normals, so a curved parapet has no gaps at the joins.
namespace reach::crossing {
using P=Vec3;using V=ridge::XY;
inline void build(const Span& s,Mesh& dst,const Land& land,const Page& tile,bool detail,RoadGrade* grade=nullptr,
                  std::vector<RoadGrade::Triangle>* rolling=nullptr){
    const int type=s.type;
    bool rail=s.kind==2,walk=s.kind==1&&type!=4,masonry=type==3||type==4||type==8;
    bool wood=type==5||(walk&&type!=9&&type!=11),flyover=type==13;
    std::vector<V> line;std::vector<float> chain;
    float length=0;
    for(auto v:s.points){
        V q{v.x,v.y};
        if(!line.empty()){float d=(q-line.back()).length();if(d<.05f)continue;length+=d;}
        chain.push_back(length);line.push_back(q);
    }
    if(length<1.f)return;
    auto centre=[&](float u)->V{
        int i=std::clamp(int(std::upper_bound(chain.begin(),chain.end(),u)-chain.begin()),1,int(line.size())-1);
        return line[i-1]+(line[i]-line[i-1])*((u-chain[i-1])/(chain[i]-chain[i-1]));
    };
    auto ground=[&](float u){
        auto a=centre(u);
        return tile.core?float(land.meshHeight(a.x,a.y)):tile.height(a.x,a.y,land);
    };
    float left=ground(-3),right=ground(length+3),mid=ground(.5f*length);
    const float half=.5f*s.width;
    float floorH=(left+right)*.5f;
    float minH=type==3?5.75f:type==4?5.85f:type==5?4.85f:type==6?4.35f:type==7?8.35f:
               type==8?5.2f:type==9?4.8f:type==10?4.55f:type==11?5.f:type==12?6.4f:flyover?10.4f:-1000.f;
    float high=std::max({minH,floorH+.36f,mid+.38f});
    if(length>22.f)high=std::max(high,mid+(rail?3.0f:walk?1.75f:2.15f));
    float axial=std::clamp((right-left)/length,-.045f,.045f);
    float rise=type==3?.3f:type==4?.54f:walk?.23f:rail?0.f:std::min(.49f,length*.004f);
    float l=std::clamp(4.f+4.f*std::max(0.f,high-left),4.f,23.f);
    float r=std::clamp(4.f+4.f*std::max(0.f,high-right),4.f,23.f);
    if(s.profiled){
        auto ramp=[&](float edge,float direction,float h){
            float length=6.f;
            for(int i=0;i<4;i++){
                float z=ground(edge+direction*length);
                length=std::max(length,std::min(40.f,4.2f+std::abs(z-h)*(rail?14.f:walk?6.5f:10.f)));
            }
            return length;
        };
        l=ramp(0.f,-1.f,s.points.front().z);r=ramp(length,1.f,s.points.back().z);
    }
    if(flyover){l=r=28.f;axial=std::clamp(axial,-.012f,.012f);}
    float z0=ground(-l)-.08f,z1=ground(length+r)-.08f;
    auto level=[&](float a){
        float t=std::clamp(a/length,0.f,1.f);
        float h=high+axial*(t-.5f)*length+4*t*(1-t)*rise;
        if(s.profiled){
            float u=std::clamp(a,0.f,length);
            int i=std::clamp(int(std::upper_bound(chain.begin(),chain.end(),u)-chain.begin()),1,int(chain.size())-1);
            float b=(u-chain[i-1])/(chain[i]-chain[i-1]);
            h=s.points[i-1].z*(1.f-b)+s.points[i].z*b;
        }
        if(a<0)h+=(z0-h)*(-a/l);if(a>length)h+=(z1-h)*((a-length)/r);
        if(s.profiled&&(a<0.f||a>length)){
            float t=a<0.f?-a/l:(a-length)/r;
            float lower=ground(a)+.053f-.133f*std::clamp(t*8.f-7.f,0.f,1.f);
            // Soften the join where the natural ground rises into the
            // deck. Keep the last station just under its approach.
            float d=h-lower;
            h=(h+lower+std::sqrt(d*d+.015f*std::max(0.f,1.f-t)))*.5f;
        }
        return h;
    };
    auto pt=[&](float u,float w,float dh){
        V c=centre(u),t=centre(u+.15f)-centre(u-.15f);
        c=c+t.left()*(w/std::max(.01f,t.length()));
        return P{c.x,c.y,level(u)+dh};
    };
    auto quad=[&](P a,P b,P c,P d,P col,float ao=1.f){ridge::quad(dst,a,b,c,d,col,ao);};
    auto pair=[&](float a,float b,float i,float j,float za,float zb,P col){
        P p=pt(a,i,za),q=pt(b,i,zb),u=pt(b,j,zb),v=pt(a,j,za);
        if(rolling&&!detail&&za==0.f&&zb==0.f&&i==-half&&j==half){
            rolling->push_back({p,q,u});rolling->push_back({p,u,v});
        }
        if(grade){grade->add(p,q,u);grade->add(p,u,v);}else quad(p,q,u,v,col);
    };
    auto band=[&](float a,float b,float i,float j,float h,P col){pair(a,b,i,j,h,h,col);};
    auto wall=[&](float a,float b,float w,float low,float top,P col){
        auto p=pt(a,w,low),q=pt(b,w,low),u=pt(b,w,top),v=pt(a,w,top);
        if(w<0)quad(p,q,u,v,col,.81f);else quad(q,p,v,u,col,.81f);
    };
    auto beam=[&](float a,float b,float w,float size,float low,float top,P c){
        wall(a,b,w-size,low,top,c);wall(a,b,w+size,low,top,c);
        band(a,b,w-size,w+size,top,c);
        for(int d:{-1,1}){
            float x=d<0?a:b;
            quad(pt(x,w-d*size,low),pt(x,w+d*size,low),pt(x,w+d*size,top),pt(x,w-d*size,top),c,.76f);
        }
    };
    const P iron=type==6||type==9?P{192,197,180}:type==4?P{58,65,59}:P{117,122,112};
    const P slab=type==3?P{148,139,120}:type==4||type==8?P{136,84,65}:wood?P{117,102,80}:rail?P{66,75,71}:P{138,137,126};
    const P kerb={184,177,161},paint={218,214,195};
    P bed=rail?P{84,77,68}:type==4?P{155,115,95}:wood?P{133,119,99}:P{113,115,113};
    float side=type==3?.35f:type==8?.29f:walk?.105f:rail?.12f:type==6?.62f:type==7?1.05f:.52f;
    float lane=half-side;
    float thick=wood?.28f:walk?.34f:masonry?.51f:rail?.87f:flyover?1.45f:.68f;
    int n=s.profiled?std::max(2,int(chain.size())-1):std::max(2,int(ceilf(length/4.f)));
    if(!detail){
        for(int j=0;j<n;j++){
            float a=j*length/n,b=(j+1)*length/n;
            band(a,b,-half,half,.0f,ridge::scaled(bed,.979f+.035f*ridge::grain(s.id+j)));
            if(grade)continue;
            for(float sign:{-1.f,1.f}){
                wall(a,b,half*sign,-thick,0,slab);
                if(!rail)band(a,b,sign>0?lane:-half,sign>0?half:-lane,.095f,kerb);
                if(rail||wood||flyover)beam(a,b,sign*half*.71f,.115f,-thick-.29f,-thick+.02f,slab);
                if(type==3||type==8)beam(a,b,sign*(half-.16f),.165f,0,.91f,slab);
                else beam(a,b,sign*(half-.075f),.064f,1.02f,1.13f,wood?slab:iron);
                if(rail)beam(a,b,sign*.7175f,.066f,.035f,.145f,{162,152,132});
            }
        }
        for(int d:{-1,1}){
            float start=d<0?-l:length,end=d<0?0:length+r;
            int sections=std::max(2,int(ceilf((end-start)/2)));
            for(int j=0;j<sections;j++){
                float a=start+(end-start)*j/sections,b=start+(end-start)*(j+1)/sections;
                P asphalt=type==4?P{157,118,100}:P{106,107,105};
                float amount=d<0?1.f+b/l:1.f-(a-length)/r;
                band(a,b,-half,half,0,rail||wood?bed:ridge::scaled(asphalt,.89f+.11f*amount));
                if(!grade)for(float sign:{-1.f,1.f})wall(a,b,sign*half,-5,0,{118,115,87});
            }
            if(!grade){
                float u=d<0?0:length;
                beam(u-.55f,u+.55f,0,half+.24f,s.profiled?-22.f:-11.f,-thick,slab);
            }
        }
        if(grade)return;
        if(type==3||type==4){
            auto arch=[&](float a,float b,float sag){
                // Elliptic intrados with a separate light stone ring in relief.
                auto face=[&](float angle,float w,float bev){
                    return pt((a+b)*.5f-((b-a)*.5f+bev)*std::cos(angle),w,-thick-sag+(sag-.13f+bev)*std::sin(angle));
                };
                for(int k=0;k<20;k++){
                    float t=k*.1570796327f,v=t+.1570796327f;
                    quad(face(t,-half,0),face(v,-half,0),face(v,half,0),face(t,half,0),{62,58,51});
                    for(float sign:{-1.f,1.f}){
                        float w=sign*half;
                        auto p=face(t,w,0),q=face(v,w,0),u=q,z=p;
                        u.z=level((a+b)*.5f)-.025f;z.z=u.z;
                        if(sign<0)quad(p,q,u,z,slab,.55f);else quad(q,p,z,u,slab,.55f);
                        P cut=ridge::scaled(kerb,.87f+.16f*ridge::grain(s.id+k));
                        w+=.037f*sign;
                        quad(face(t,w,0),face(v,w,0),face(v,w,.29f),face(t,w,.29f),cut);
                    }
                }
            };
            if(type==3){
                // West arm, four openings, island, one east opening.
                float start=length*.101f,end=length*.534f,bay=(end-start)/4;
                for(int j=0;j<4;j++){
                    float a=start+j*bay;
                    arch(a+.61f,a+bay-.61f,2.35f);
                    if(j)beam(a-.69f,a+.69f,0,half+.63f,-9,-.43f,slab);
                }
                arch(.667f*length,.93f*length,2.75f);
                for(auto pair:{V{0,start+.65f},V{end-.65f,.667f*length+.04f},V{.93f*length-.04f,length}})
                    beam(pair.x,pair.y,0,half+.02f,-9,-.4f,slab);
            }else arch(0,length,2.95f);
        }else{
            int bays=s.profiled?std::max(1,int(ceilf(length/(rail?39.f:walk?31.f:47.f)))):type==5?27:std::max(1,int(roundf(length/(rail?16.f:wood?6.f:walk?20.f:flyover?34.f:29.f))));
            for(int j=1;j<bays;j++){
                float u=j*length/bays;
                float support=s.profiled?-24.f:(wood||walk?-10.f:-14.f);
                if(wood||walk){
                    for(float sign:{-1.f,1.f})beam(u-.147f,u+.147f,half*.74f*sign,.158f,support,-thick,slab);
                    beam(u-.17f,u+.17f,0,half,-thick-.33f,-thick,slab);
                }else{
                    float w=flyover?.96f:rail?.53f:.68f;
                    beam(u-w,u+w,0,half*.76f,support,-thick,slab);
                    beam(u-w-.24f,u+w+.24f,0,half*.88f,-thick-.45f,-thick,slab);
                }
            }
        }
        return;
    }
    for(float sign:{-1.f,1.f}){
        float w=sign*(half-.085f);
        int posts=int(ceilf(length/(type==4?.65f:wood?1.73f:2.5f)));
        for(int j=0;j<posts;j++){
            float a=length*j/posts,b=length*(j+1)/posts;
            if(type==3||type==8){
                beam(a,b,sign*(half-.16f),.188f,.91f,.99f,kerb);
                if(type==3&&j%4==0)beam(a-.116f,a+.116f,sign*(half-.16f),.21f,.1f,1.11f,slab);
            }else{
                beam(a-.054f,a+.054f,w,.057f,0,1.12f,wood?slab:iron);
                for(float h:{.44f,.79f})wall(a,b,w,h,h+.047f,wood?slab:iron);
                if(wood)quad(pt(a,w,.28f),pt(a,w,.39f),pt(b,w,1),pt(b,w,.89f),slab);
            }
            if(!rail&&!walk&&type!=4&&type!=6){
                float k=(lane-.16f)*sign;
                band(a,b,k-.061f,k+.061f,.014f,paint);
            }
        }
    }
    if(type==4){
        for(float w:{-2.1f,2.1f})for(int i=0;i<n;i++)
            band(i*length/n,(i+1)*length/n,w-.094f,w+.094f,.026f,{182,159,139});
        for(float u=.04f;u<length;u+=.71f)band(u,u+.033f,-lane,lane,.024f,{123,92,75});
    }
    if(rail||wood){
        float gap=rail?.79f:.34f;
        for(float a=0;a<length-.2f;a+=gap)
            band(a,a+(rail?.21f:.018f),-lane,lane,.014f,rail?P{78,65,55}:P{83,68,57});
    }else if(!walk&&type!=4&&type!=6&&type!=8&&s.width>=5.9f){
        for(float a=.8f;a<length;a+=6.f)band(a,std::min(length,a+3.75f),-.073f,.073f,.018f,paint);
        if(type==7)for(float a=1.f;a+1.6f<length;a+=3.7f)
            quad(pt(a,-.53f,.022f),pt(a+.2f,-.53f,.022f),pt(a+1.4f,.53f,.022f),pt(a+1.2f,.53f,.022f),paint);
    }
}
}
