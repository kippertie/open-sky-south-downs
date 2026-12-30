#pragma once
// Waterfront structures. The brewery and quays use map positions, with the
// silhouettes and materials interpreted from the visual survey.
namespace reach::quays {
using V=ridge::XY;using P=Vec3;
inline bool near(float x,float y,float a,float b){return std::abs(x-a)<1.6f&&std::abs(y-b)<1.6f;}
inline bool replace(float x,float y){
    return near(x,y,39898,2255)||near(x,y,39884,2201)||near(x,y,39975,2297)||
           near(x,y,39966,2320)||near(x,y,39932,2187)||near(x,y,39929,2206)||near(x,y,39940,2166);
}
struct Location{
    Mesh& m;const Page& t;const Land& land;bool detail;
    P brick{165,89,65},pale{213,205,184},tile{128,83,62},iron{54,58,58};
    static P xyz(V p,float z){return {p.x,p.y,z};}
    void face(P a,P b,P c,P d,P colour,float ao=.88f){
        ridge::quad(m,a,b,c,d,colour,ao);
    }
    void slab(V a,V b,float half,float low,float high,P colour){
        V n=(b-a).left()*(half/std::max(.001f,(b-a).length()));
        V p[]={a-n,b-n,b+n,a+n,a-n};
        for(int i=0;i<4;i++)face(xyz(p[i],low),xyz(p[i+1],low),xyz(p[i+1],high),xyz(p[i],high),colour,.71f);
        face(xyz(a-n,high),xyz(b-n,high),xyz(b+n,high),xyz(a+n,high),colour);
    }
    void house(V p,V u,float l,float w,float h,float r,P side,P roof,float hip=0){
        ridge::House q{p,u,l,w,7,0};
        ridge::Roof shell(q);shell.height=h;shell.rise=r;shell.hip=hip;
        shell.wall=side;shell.tile=roof;shell.finish=side.x>183?ridge::Render:ridge::Brick;
        shell.cover=roof.x<94?ridge::Slate:ridge::Clay;
        shell.draw(q,m,detail,[&](V v){return std::max(3.85f,t.height(v.x,v.y,land));});
    }
    void boundary(std::initializer_list<V> pts,float top,P col){
        auto a=*pts.begin();
        for(auto b:pts){
            if((b-a).length()<.1f)continue;
            if(!detail){
                slab(a,b,.49f,-.1f,1.41f,{103,100,76});
                slab(a,b,.39f,1.38f,top,col);
                slab(a,b,.435f,top,top+.16f,{165,154,135});
            }else{
                int count=std::max(1,int((b-a).length()/5.f));V u=(b-a)*(1.f/count);
                for(int j=0;j<count;j++){
                    V p=a+u*float(j);slab(p,p+u*.064f,.49f,1.5f,top+.27f,col);
                }
            }
            a=b;
        }
    }
    void lewes(){
        // Two banks, with distinct quay heights and a kink at the bridge itself.
        boundary({{39956,2157},{39944,2181},{39937,2199},{39934,2217},{39932,2226},{39930,2247},{39928,2282},{39928,2321},{39927,2351}},4.42f,{109,86,73});
        boundary({{39976,2160},{39963,2179},{39954,2198},{39951,2208},{39951,2228},{39945,2256},{39942,2276},{39943,2310},{39947,2326},{39948,2349}},4.85f,brick);
        const V along{.995f,.0998f},north{-.13954f,.99022f};
        // One irregular mapped block, articulated into the narrow street fronts,
        // rear wing and car park returns visible on the west bank.
        for(int i=0;i<7;i++){
            V p={39877.6f+8.31f*i,2239.6f+.62f*i};
            house(p,along,8.21f,18.75f,i==6?8.1f:6.66f+.62f*(i%3),2.7f+.25f*(i%2),
                i%3==0?pale:i%3==1?brick:P{149,123,102},i%3==0?P{68,69,74}:tile);
            p={39862.5f+7.63f*i,2206.7f+.34f*i};
            house(p,{.999f,.0447f},7.61f,17.f,i%4?7.6f:6.3f,2.45f,i%2?pale:brick,i%2?tile:P{84,83,87});
        }
        house({39876,2264},north,27,11,5.7f,3,{148,102,77},{91,77,71});
        house({39927.2f,2206.6f},north,17,11,8.2f,2.6f,brick,tile);
        house({39931.1f,2187.5f},{-.303f,.953f},19,13.5f,8.f,3.3f,pale,{81,79,75});
        house({39939,2166},{.863f,.505f},16.f,13.9f,8.f,3.2f,brick,tile);
        // Bridge Wharf. The high return in the surface survey is centred near
        // E541967 N110297. A four-storey tower rises clear of lower ranges.
        V tower{39967.8f,2297.6f};
        house({39973.8f,2284.1f},north,16.8f,13.4f,8.7f,4.62f,brick,tile);
        house({39985.6f,2294.5f},north,33.f,9.7f,6.15f,3.61f,{161,97,68},{134,80,53});
        house({39975.2f,2309.4f},north,13.1f,10.4f,6.6f,2.3f,brick,tile);
        house({39961.5f,2294.2f},north,6.1f,6.4f,10.5f,2.7f,brick,{79,65,58},2.7f);
        for(int j=0;j<2;j++)
            house({39965.f-j,2314.f+j*8.f},{.99022f,.13954f},19.f,7.84f,4.52f+.3f*j,2.73f,pale,{98,74,58});
        if(!detail){
            float base=std::max(3.85f,t.height(tower.x,tower.y,land));
            V a=north,b=a.left();
            auto ring=[&](V p,float r,float z,int k){
                return xyz(p+a*(k==1||k==2?r:-r)+b*(k>=2?r:-r),base+z);
            };
            for(int k=0;k<4;k++){
                int j=(k+1)%4;
                auto band=[&](float lo,float hi,float r,P col){
                    face(ring(tower,r,lo,k),ring(tower,r,lo,j),ring(tower,r,hi,j),ring(tower,r,hi,k),col);
                };
                band(-1,13.22f,4.76f,brick);band(10.7f,11.02f,4.94f,pale);
                band(13.22f,15.38f,4.93f,{58,67,60});band(15.38f,16.22f,4.92f,pale);
                band(16.20f,16.53f,5.24f,iron);
                ridge::triangle(m,ring(tower,5.29f,16.52f,k),ring(tower,5.29f,16.52f,j),xyz(tower,base+22.15f),{78,67,59});
                V dir=k==0?a:k==1?b:k==2?a*-1.f:b*-1.f;
                V centre=tower+dir.left()*-4.79f;
                for(int u=-1;u<=1;u++){
                    V win=centre+dir*(u*2.38f);
                    slab(win-dir*.55f,win+dir*.55f,.055f,base+11.29f,base+12.65f,iron);
                    slab(win-dir*.67f,win+dir*.67f,.084f,base+12.66f,base+12.82f,pale);
                }
                for(int u=-3;u<=3;u++){
                    V r=centre+dir*(u*1.28f)-dir.left()*.17f;
                    slab(r-dir*.070f,r+dir*.070f,.074f,base+15.35f,base+16.41f,iron);
                }
            }
            slab(tower,tower+V{.1f,0},.045f,base+22.06f,base+23.25f,iron);
            V stack{39976.3f,2316.8f};
            auto edge=[&](int k,float z,float r){
                float a=k*.78539816f;
                return xyz(stack+V{cosf(a),sinf(a)}*r,base+z);
            };
            for(int i=0;i<8;i++){
                auto step=[&](float za,float zb,float ra,float rb,P c){
                    face(edge(i,za,ra),edge(i+1,za,ra),edge(i+1,zb,rb),edge(i,zb,rb),c);
                };
                step(0,23.65f,1.39f,.81f,{136,73,53});step(23.65f,24.23f,.95f,.98f,{98,65,53});
                step(24.23f,24.6f,.83f,.83f,{128,79,60});
                ridge::triangle(m,xyz(stack,base+24.60f),edge(i,24.6f,.83f),edge(i+1,24.6f,.83f),{30,30,27});
            }
        }
    }
    void amberley(){
        boundary({{530,3837},{536,3867},{537,3898},{535,3917},{532,3944},{526,3965},{517,3984}},2.6f,{126,112,91});
        if(detail)return;
        V piers[]={{517,3984},{523,3974},{526,3966},{529,3957},{531,3943},{532,3931},{533,3918},{533,3908},{533,3898}};
        for(int j=0;j<9;j++){
            V p=piers[j];V a=j<4?V{.93f,.36756f}:V{.998f,.063f},b=a.left();
            slab(p-a*2.f,p+a*5.49f,.53f,1.24f,1.58f,{129,108,84});
            for(float z:{-1.6f,3.f})slab(p+a*z,p+a*(z+.25f),.14f,.4f,1.86f,iron);
            if(j==2||j==6)continue;
            bool canoe=j>=7;
            for(int k=0;k<(canoe?3:1);k++){
                V c=p-a*(canoe?2.f:4.1f)+b*(canoe?1.33f+k*.96f:2.45f);
                float len=canoe?2.16f:3.81f,half=canoe?.39f:1.08f;
                P hull=canoe?P{190,57,33}:j%3==0?P{56,85,99}:P{220,220,201};
                auto pt=[&](int i,float r,float h){
                    float angle=i*.3926991f;
                    return xyz(c+a*(len*r*cosf(angle))+b*(half*r*sinf(angle)),h+.13f*std::abs(cosf(angle)));
                };
                for(int i=0;i<16;i++){
                    face(pt(i,.74f,.53f),pt(i+1,.74f,.53f),pt(i+1,1,canoe?1.12f:1.47f),pt(i,1,canoe?1.12f:1.47f),hull);
                    ridge::triangle(m,xyz(c,canoe?1.06f:1.44f),pt(i,1,canoe?1.12f:1.47f),pt(i+1,1,canoe?1.12f:1.47f),canoe?P{93,49,39}:pale);
                }
                if(!canoe){
                    slab(c-a*1.4f,c+a*.81f,.79f,1.44f,2.27f,{66,76,76});
                    slab(c-a*1.49f,c+a*.96f,.86f,2.27f,2.43f,{236,231,211});
                }
            }
        }
    }
    void draw(){
        if(t.x==39600&&t.y==1800)lewes();
        if(t.x==0&&t.y==3600)amberley();
    }
};
}
