#pragma once
// Included in ridge::streets. These are small silhouettes at flying height.
// L and I distinguish mapped lamps and inferred columns on lit roads.
struct Roadside {
    struct Item {char type;XY p,q;};
    std::vector<std::vector<Item>> cells=std::vector<std::vector<Item>>(cols*rows);
    bool load(const std::string& root){
        std::ifstream f(root+"/Roadside.txt");
        std::string magic;
        size_t n;
        if(!(f>>magic>>n)||magic!="G6"||n>100000)return false;
        auto inside=[](XY p){return p.x>=0&&p.x<=24000&&p.y>=0&&p.y<=9000;};
        for(size_t i=0;i<n;++i){
            Item r;
            if(!(f>>r.type>>r.p.x>>r.p.y>>r.q.x>>r.q.y)||!inside(r.p))return false;
            XY mid=r.p;
            if(r.type=='R'){
                float length=(r.p-r.q).length();
                if(!inside(r.q)||!(length>=.1f&&length<1000))return false;
                mid=(r.p+r.q)*.5f;
            }else if((r.type!='L'&&r.type!='I'&&r.type!='B'&&r.type!='S')||
                     !(std::abs(r.q.length()-1)<.001f))return false;
            cells[cellOf(mid)].push_back(r);
        }
        f>>std::ws;
        return f.eof();
    }
    void draw(Scene& s,int cell)const{
        auto& m=s.world;
        const Vec3 dark{69,74,73},metal{136,141,139},edge{167,166,155};
        for(auto r:cells[cell]){
            // For the point records, q is the tangent with its left
            // normal pointing away from the carriageway. R uses endpoints.
            bool guard=r.type=='R';
            XY p=r.p,f=guard?(r.q-p)*(1.f/(r.q-p).length()):r.q,n=f.left();
            auto point=[&](float d,float lateral,float h){
                XY q=p+f*d+n*lateral;
                return Vec3{q.x,q.y,h};
            };
            auto box=[&](float d,float lateral,float l,float w,float bottom,float top,Vec3 colour,bool cap=true){
                Vec3 a=point(d-l,lateral-w,bottom),b=point(d+l,lateral-w,bottom);
                Vec3 c=point(d+l,lateral+w,bottom),e=point(d-l,lateral+w,bottom);
                Vec3 a1=a,b1=b,c1=c,e1=e;
                a1.z=b1.z=c1.z=e1.z=top;
                quad(m,a,b,b1,a1,colour,.72f);quad(m,c,e,e1,c1,colour,.72f);
                quad(m,b,c,c1,b1,colour,.72f);quad(m,e,a,a1,e1,colour,.72f);
                if(cap)quad(m,a1,b1,c1,e1,colour);
            };
            float z=landZ(s.land,p);
            if(guard){
                // A folded strip with a bright upper lip and recessed web.
                // Keep the top continuous across mapped vertices and grades.
                float length=(r.q-p).length();
                int count=std::max(1,int(std::ceil(length/3.9f)));
                for(int j=1;j<=count;j++){
                    float a=length*(j-1)/count,b=length*j/count;
                    float h=landZ(s.land,p+f*b);
                    auto strip=[&](float x,float y,float low,float high,Vec3 colour){
                        quad(m,point(a,x,z+low),point(b,x,h+low),
                             point(b,y,h+high),point(a,y,z+high),colour);
                    };
                    strip(0,-.047f,.43f,.69f,metal);
                    strip(-.047f,.046f,.69f,.73f,edge);
                    box((a+b)*.5f,0,.067f,.055f,(z+h)*.5f-.14f,(z+h)*.5f+.52f,dark,false);
                    z=h;
                }
                continue;
            }
            bool lamp=r.type=='L'||r.type=='I',shelter=r.type=='S';
            float height=lamp?(r.type=='I'?6.6f:5.85f):2.79f;
            box(0,0,.057f,.057f,z-.18f,z+height,metal,false);
            if(lamp){
                box(0,0,.086f,.086f,z-.11f,z+.9f,dark);
                box(0,-.41f,.047f,.45f,z+height-.08f,z+height+.014f,metal);
                box(0,-1.06f,.173f,.35f,z+height-.12f,z+height+.086f,dark);
            }else{
                // A stop flag, timetable case and (only when tagged)
                // open-sided shelter. No invented operator or route text.
                box(0,.28f,.045f,.33f,z+2.17f,z+height,{203,198,173});
                box(0,.28f,.048f,.33f,z+2.6f,z+height+.03f,{77,97,89});
                box(0,-.066f,.162f,.053f,z+1.18f,z+1.75f,edge);
                if(shelter){
                    for(float i:{-1.31f,1.31f})for(float j:{.47f,1.56f})
                        box(i,j,.054f,.054f,z-.36f,z+2.22f,dark,false);
                    box(0,1.44f,1.34f,.096f,z+.40f,z+1.03f,{80,95,82});
                    box(0,1.21f,1.34f,.18f,z+.42f,z+.53f,{139,122,102});
                    box(0,1.01f,1.54f,.74f,z+2.21f,z+2.37f,dark);
                }
            }
            // Ground contact at the same baked sun angle as the houses.
            XY axis{-2.063f,1.269f},side{.043f,.07f},tip=p+axis*height;
            XY shade[]={p+side,tip+side,tip-side,p-side};
            traceStrip(s,shade,0,0,23700,8700,[&](XY q,float h,float,float){
                m.push_back({{q.x,q.y,h+.027f},{0,0,1},{.235f,.242f,.20f},1});
            });
        }
    }
};
