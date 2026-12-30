#pragma once
// Inside xcgardens. Only the burial-ground polygons are observed. The
// stones and untagged walls are scenery, with no personal inscriptions.
namespace parish {
using ridge::quad;
using ridge::triangle;
using ridge::scaled;
inline Vec3 at(XY q,float z){return {q.x,q.y,z};}

struct Pad {
    Mesh& dst;XY c,u,v;float z;
    Pad(Mesh& m,XY p,XY axis,float h):dst(m),c(p),u(axis),v(axis.left()),z(h){}
    Vec3 point(float x,float y,float h)const{return at(c+u*x+v*y,z+h);}
    void block(float x,float y,float dx,float dy,float base,float high,Vec3 colour,Vec3 cap){
        auto A=point(x-dx,y-dy,base),B=point(x+dx,y-dy,base),C=point(x+dx,y+dy,base),D=point(x-dx,y+dy,base);
        auto E=point(x-dx,y-dy,high),F=point(x+dx,y-dy,high),G=point(x+dx,y+dy,high),H=point(x-dx,y+dy,high);
        quad(dst,A,B,F,E,colour,.61f);quad(dst,B,C,G,F,colour,.61f);
        quad(dst,C,D,H,G,colour,.61f);quad(dst,D,A,E,H,colour,.61f);quad(dst,E,F,G,H,cap);
    }
    void drum(float r,float d,float lo,float hi,Vec3 tone,Vec3 cap,int n,bool close=true)const{
        auto p=[&](int i,float r,float h){float a=i*6.28318531f/n;return point(r*cosf(a),r*sinf(a),h);};
        auto c=point(0,0,hi);
        for(int j=0;j<n;++j){
            auto a=p(j,r,lo),b=p(j+1,r,lo),e=p(j+1,d,hi),f=p(j,d,hi);
            quad(dst,a,b,e,f,tone,.69f);
            if(close)triangle(dst,c,f,e,cap);
        }
    }
    void memorial(float h,int kind,uint32_t seed)const{
        Vec3 shade[]={ {159,151,127},{142,143,134},{97,102,98},{171,165,142},{127,124,108} };
        auto stone=scaled(shade[kind%5],.86f+.259f*grain(seed+53));
        float half=std::clamp(h*.357f,.196f,.392f);
        float thick=.067f+.041f*grain(seed+6);
        if(grain(seed)<.061f){
            auto cap=scaled(stone,1.17f);
            Pad p=*this;
            p.block(0,0,.099f,.087f,-.12f,h*1.36f,stone,cap);
            p.block(0,0,half*.91f,.078f,h*.87f,h*1.04f,stone,cap);
            return;
        }
        float slope=grain(seed+44)<.46f?.052f:.008f;
        auto A=point(-half,-thick,-.114f),B=point(half,-thick,-.114f);
        auto C=point(half,thick,-.114f),D=point(-half,thick,-.114f);
        auto E=point(-half,-thick+slope,h),F=point(half,-thick+slope,h);
        auto G=point(half,thick+slope,h),H=point(-half,thick+slope,h);
        quad(dst,A,B,F,E,stone,.57f);quad(dst,C,D,H,G,stone,.57f);
        quad(dst,B,C,G,F,stone,.57f);quad(dst,D,A,E,H,stone,.57f);
        if(h>.68f&&grain(seed+71)<.42f){
            auto I=point(0,-thick+slope,h+.116f),J=point(0,thick+slope,h+.116f);
            triangle(dst,E,F,I,stone);triangle(dst,G,H,J,stone);
            quad(dst,E,I,J,H,scaled(stone,1.04f));quad(dst,I,F,G,J,scaled(stone,1.04f));
        }else quad(dst,E,F,G,H,scaled(stone,1.11f));
    }
    void fixture(bool kiosk,int model,int shade){
        Vec3 swatches[]={{163,32,28},{213,210,192},{44,44,40},{190,144,62},
                         {39,68,104},{47,87,63},{199,187,153},{207,166,48}};
        Vec3 paint=swatches[shade&7],cap=scaled(paint,1.14f),dark{39,39,37},pale{219,210,179};
        if(!kiosk){
            bool pillar=model==1;
            if(pillar){
                drum(.283f,.283f,-.11f,.307f,dark,dark,10);
                drum(.248f,.253f,.279f,1.326f,paint,paint,10,false);
                drum(.303f,.274f,1.32f,1.459f,paint,cap,10);
            }else{
                block(0,0,.063f,.071f,-.09f,1.09f,dark,dark);
                block(0,0,.183f,.152f,.872f,1.48f,paint,cap);
            }
            float y=pillar?-.268f:-.164f;
            auto face=[&](float l,float r,float b,float h,Vec3 c){
                quad(dst,point(l,y,b),point(r,y,b),point(r,y,h),point(l,y,h),c);
            };
            face(-.165f,.165f,1.17f,1.245f,dark);
            face(-.082f,.082f,.89f,1.084f,pale);
            return;
        }
        float w=model==2?.474f:.439f,top=model==2?2.56f:2.31f;
        block(0,0,w+.061f,w+.061f,-.125f,.103f,{96,90,82},{120,115,98});
        block(0,0,w,w,.098f,top,paint,cap);
        Vec3 glass{70,89,91};
        for(int i=0;i<4;i++){
            XY a=i==0?u:i==1?v:i==2?u*(-1):v*(-1);
            XY f=a.left()*(-1.f);
            auto spot=[&](float x,float h,float d){return at(c+a*x+f*(w+d),z+h);};
            auto panel=[&](float l,float r,float b,float h,float d,Vec3 col){
                quad(dst,spot(l,b,d),spot(r,b,d),spot(r,h,d),spot(l,h,d),col,.81f);
            };
            float q=w-.094f;
            panel(-q,q,.325f,top-.36f,.036f,glass);
            panel(-q,q,top-.307f,top-.124f,.046f,pale);
            if(model!=8){
                // The two narrow outer panes flank a wider central pane.
                for(float d:{-.176f,.176f})panel(d-.021f,d+.021f,.32f,top-.34f,.069f,cap);
                for(int j=1;j<8;++j){
                    float z0=.325f+(top-.685f)*j*.125f;
                    panel(-q,q,z0-.018f,z0+.018f,.077f,paint);
                }
            }
            if(!i)panel(-q-.063f,-q+.004f,.963f,1.248f,.09f,{171,152,95});
            auto A=spot(-w,top,0.f),B=spot(w,top,0.f);
            auto C=spot(w*.57f,top+.129f,-.43f*w),D=spot(-w*.57f,top+.129f,-.43f*w);
            quad(dst,A,B,C,D,cap);
            triangle(dst,D,C,point(0,0,top+.169f),cap);
        }
    }
};
} // namespace parish

inline void Designer::parishes(){
    if(!t.plots||!entry.tier)return;
    auto& list=*t.plots;
    int stones=list.stones,walls=list.walls,street=list.kiosks+list.boxes;
    if(!stones&&!walls&&!street)return;
    size_t mark=dst.size();
    int first=list.residential();
    int homes=first+stones+walls;
    auto place=[&](reach::PlotInfo::Mark v){return XY{t.x+.1f*(int(v.x)-300),t.y+.1f*(int(v.y)-300)};};
    auto direction=[&](reach::PlotInfo::Mark v){return XY{std::cos(v.angleRad()),std::sin(v.angleRad())};};
    auto clear=[&](XY p,float r){
        if(!inside(p,.74f+r)||airside(p))return false;
        int i=t.cell(p.x,p.y);
        if(t.source[i]<147||(t.pasture[i]&255)||t.source[2*reach::texels+i]||
           exclusions.covers(p.x,p.y,xc::places::Solid|xc::places::Roof,r))return false;
        int bit=600*int(p.y-t.y)+int(p.x-t.x);
        return reserved.empty()||!(reserved[bit/64]&(uint64_t{1}<<(bit%64)));
    };
    // Confirmed model families only. Align to the nearest street edge
    // unless the survey supplies the direction of the door or posting slot.
    for(int j=0;j<street;++j){
        auto v=list[homes+j];bool kiosk=j<list.kiosks;
        auto point=place(v);if(!inside(point,1.24f))continue;
        float radius=kiosk?.57f:.25f;
        float best=20.f;
        XY front{0,-1};
        if(v.surface&8)front=direction(v)*(v.surface&16?-1.f:1.f);
        else for(int k=0;k<16;++k){
            float a=.3926990817f*k;
            XY dir{std::cos(a),std::sin(a)};
            for(float step:{1.63f,2.71f,4.12f,5.9f}){
                if(!inside(point+dir*step))break;
                int code=road(t,point+dir*step);
                if(code==155||code==206||code==246){
                    if(step<best){best=step;front=dir;}
                    break;
                }
            }
        }
        auto safe=[&](XY q){
            if(!clear(q,radius)||cover(q)>9||road(t,q)>83||xcfootways::near(t,entry,q,radius*.64f))return false;
            if(!kiosk)return true;
            for(XY e:{front,front*(-1),front.left(),front.left()*(-1)})if(!clear(q+e*.47f,.195f))return false;
            return true;
        };
        if(!safe(point)){
            XY p=point;
            for(float offset:{.57f,1.08f,1.46f}){
                auto candidate=p-front*offset;
                if(safe(candidate)){point=candidate;break;}
            }
            if(point.x==p.x&&point.y==p.y)continue;
        }
        parish::Pad(dst,point,front.left(),ground(point)).fixture(kiosk,v.length,v.surface&7);
        reserve(point-front*(radius+.09f),front,radius+.09f,2*radius+.18f);
        if(kiosk)++count.kiosks;else ++count.postboxes;
    }
    bool detailed=entry.tier>1;
    int wallMax=detailed?210:106;
    for(int j=0;j<walls&&count.parishWalls<wallMax;++j){
        auto v=list[first+stones+j];auto p=place(v);
        if(!inside(p,3.54f))continue;
        bool nearChurch=v.surface&8,special=v.surface&16;
        if(!special&&!nearChurch&&(v.surface>>5)>2)continue;
        XY f=direction(v);float length=v.run();
        XY a=p-f*(length*.5f+.08f),b=p+f*(length*.5f+.08f);
        auto pass=[&](XY q){
            return clear(q,.27f)&&road(t,q)<=20&&!xcfootways::near(t,entry,q,.68f)&&
                   !xcfootways::pathNear(t,entry,q,.59f)&&!atDrive(q);
        };
        if(!pass(a)||!pass(p)||!pass(b)||!pass(p+f*(.244f*length))||!pass(p-f*(.244f*length)))continue;
        float z=ground(a),h=ground(b),middle=ground(p);
        if(std::abs(h-z)>.36f+.29f*length||std::abs(middle-(z+h)*.5f)>.43f)continue;
        int obs=t.native?t.native->blocker(int(p.x-t.x-.5f),int(p.y-t.y-.5f)):-1;
        if(!special&&obs>18)continue;
        if(!nearChurch&&!special&&obs<4)continue;
        float rise=obs>=5?std::clamp(obs*.118f,.758f,1.42f):.729f+.079f*(v.surface%4);
        auto u=f.left()*.167f;
        Vec3 swatches[]={{135,130,113},{155,148,129},{132,115,93},{146,137,120}};
        auto tone=swatches[v.surface%4];
        auto emit=[&](XY a,XY b,float z,float y){
            auto A=parish::at(a-u,z+rise),B=parish::at(b-u,y+rise),C=parish::at(b+u,y+rise),D=parish::at(a+u,z+rise);
            ridge::quad(dst,parish::at(a-u,z-.22f),parish::at(b-u,y-.22f),B,A,tone,.55f);
            ridge::quad(dst,parish::at(b+u,y-.22f),parish::at(a+u,z-.22f),D,C,tone,.55f);
            ridge::quad(dst,A,B,C,D,ridge::scaled(tone,1.144f));
        };
        if(std::abs(middle-(z+h)*.5f)>.119f){
            emit(a,p,z,middle);emit(p,b,middle,h);
        }else emit(a,b,z,h);
        reserve(a,f,.21f,length+.16f);++count.parishWalls;
    }
    int allowance=entry.tier==3?568:entry.tier==2?405:263;
    float pick=std::min(1.f,1.49f*allowance/std::max(1,stones));
    for(int j=0;j<stones&&count.markerStones<allowance;++j){
        auto v=list[first+j];
        XY p=place(v);
        if(!inside(p,1.52f))continue;
        uint32_t key=grove::hashAt(int(p.x*10),int(p.y*10));
        if(grain(key+73)>=pick)continue;
        int k=t.cell(p.x,p.y);
        if(t.plotKind(k)!=7||road(t,p)>12||cover(p)>7||!clear(p,.71f))continue;
        if((!t.built.empty()&&t.built[k].roof>38)||xcfootways::near(t,entry,p,.6f)||
           xcfootways::pathNear(t,entry,p,.41f))continue;
        auto f=direction(v);float rise=.01f*v.length;
        auto along=f*.56f;
        if(!clear(p+along,.39f)||!clear(p-along,.39f)||std::abs(ground(p-along)-ground(p+along))>.22f)continue;
        parish::Pad(dst,p,f,ground(p)).memorial(rise,((v.surface>>6)+int((v.surface&7)==0))%5,key);
        ++count.markerStones;
    }
    // The residential allocation must still cover the same houses when
    // a church or cemetery shares their 600 m block.
    limit+=dst.size()-mark;
}
