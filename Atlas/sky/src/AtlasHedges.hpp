#pragma once
// Between the ten-metre leaders. Use the full one-metre survey when it
// actually contains a thin strip of low growth. A cadastral line by itself
// is never enough, and a gap in the observations stays a gap in the mesh.
// Included from XCWild.hpp after its terrain and protection samplers.
namespace xcwild {
namespace hedges {
struct Line { XY mid,axis;float a,b,h,r; };
inline bool fit(const uint8_t* height,int i,int j,Line& out){
    // i,j are the SW corner of a 5 m owner square. No neighbour page
    // needs to be resident. Favour low growth underneath occasional trees.
    int count=0,peak=0,dense=0;
    for(int y=j;y<j+5;y++){
        const uint8_t *q=height+600*y+i;
        for(int x=0;x<5;x++){
            int w=q[x];if(w<10)continue;
            if(w>44){dense++;continue;}
            count++;peak=std::max(peak,w);
        }
    }
    if(count<3||dense>8||peak<12)return false;
    int m=i+2,n=j+2;
    int lo=std::max(0,m-7),hi=std::min(599,m+7);
    int bot=std::max(0,n-7),top=std::min(599,n+7);
    int sx=0,sy=0,sxx=0,syy=0,sxy=0,N=0,tall=0;
    for(int v=bot;v<=top;v++){
        const uint8_t *q=height+600*v;
        for(int u=lo;u<=hi;u++){
            int w=q[u];if(w<10)continue;
            if(w>44){++tall;continue;}
            int a=u-m,b=v-n;
            ++N;sx+=a;sy+=b;sxx+=a*a;syy+=b*b;sxy+=a*b;
        }
    }
    if(N<10||N>108||tall>50)return false;
    float xx=sxx-sx*sx/float(N),yy=syy-sy*sy/float(N),xy=sxy-sx*sy/float(N);
    float trace=xx+yy,spread=(xx-yy)*(xx-yy)+4*xy*xy;
    if(trace<6.f*N||spread<.166f*trace*trace)return false;
    float disc=std::sqrt(spread);
    float minor=(trace-disc)*.5f/N;
    if(minor>7.03f)return false;
    XY axis=xx>=yy?XY{disc+xx-yy,2*xy}:XY{2*xy,disc+yy-xx};
    float L=axis.length();if(L<1.e-3f)return false;
    axis=axis*(1.f/L);
    XY normal=axis.left();
    float shift=(normal.x*sx+normal.y*sy)/N;
    if(minor>1.06f){
        // The two sides of a green lane can both return a near-continuous
        // trimmed hedge. Their mean position is the open track between
        // them. Select the local crest and refit its own returns only.
        int bins[25]{};
        for(int v=bot;v<=top;v++)for(int u=lo;u<=hi;u++){
            int w=height[600*v+u];if(w<10||w>44)continue;
            float s=normal.x*(u-m)+normal.y*(v-n);
            int k=int(std::round(s*2.f));
            if(k>=-12&&k<=12)bins[12+k]++;
        }
        int winner=0,best=0;
        for(int z=-7;z<=7;z++){
            int k=12+z;
            int weight=4*bins[k]+3*(bins[k-1]+bins[k+1])+bins[k-2]+bins[k+2];
            int merit=weight*(21-2*std::abs(z));
            if(merit>best){best=merit;winner=z;}
        }
        if(!best)return false;
        int sx2=0,sy2=0,xx2=0,xy2=0,yy2=0,num=0;
        for(int v=bot;v<=top;v++)for(int u=lo;u<=hi;u++){
            int w=height[600*v+u];if(w<10||w>44)continue;
            int x=u-m,y=v-n;
            if(std::abs(normal.x*x+normal.y*y-.5f*winner)>1.51f)continue;
            ++num;sx2+=x;sy2+=y;xx2+=x*x;xy2+=x*y;yy2+=y*y;
        }
        if(num<9)return false;
        float vx=xx2-sx2*sx2/float(num),vy=yy2-sy2*sy2/float(num);
        float cov=xy2-sx2*sy2/float(num);
        float spread2=std::sqrt((vx-vy)*(vx-vy)+4*cov*cov);
        if(vx+vy<num*7.f||spread2<.68f*(vx+vy))return false;
        auto direction=vx>=vy?XY{spread2+vx-vy,2*cov}:XY{2*cov,spread2+vy-vx};
        float d=direction.length();if(d<.001f)return false;
        axis=direction*(1.f/d);normal=axis.left();
        shift=(normal.x*sx2+normal.y*sy2)/num;
        minor=(vx+vy-spread2)*.5f/num;
    }
    if(std::abs(shift)>3.64f)return false;
    // Intersect the estimated centreline with this cell to avoid parallel
    // copies through the cells along a diagonal and preserve the bend.
    XY mid=normal*shift;
    float a=-4.f,b=4.f;
    auto clip=[&](float offset,float c){
        if(std::abs(c)<.0001f)return std::abs(offset)<2.5f;
        float one=(-2.5f-offset)/c,two=(2.5f-offset)/c;
        a=std::max(a,std::min(one,two));b=std::min(b,std::max(one,two));return a<b;
    };
    if(!clip(mid.x,axis.x)||!clip(mid.y,axis.y)||b-a<1.31f)return false;
    int seen=0,total=0,maxHeight=0;
    float left=8.f,right=-8.f;
    unsigned occupied=0;
    for(int v=bot;v<=top;v++){
        const uint8_t *q=height+600*v;
        for(int u=lo;u<=hi;u++){
            int w=q[u];if(w<10||w>44)continue;
            XY delta{float(u-m)-mid.x,float(v-n)-mid.y};
            if(std::abs(delta.dot(normal))>1.9f)continue;
            float f=axis.dot(delta);
            if(f>=-7.5f&&f<7.5f)occupied|=1u<<int(f+7.5f);
            if(f<a-.29f||f>b+.29f)continue;
            left=std::min(left,f);right=std::max(right,f);
            ++seen;total+=w-1;maxHeight=std::max(maxHeight,w-1);
        }
    }
    if(seen<3||__builtin_popcount(occupied)<8)return false;
    a=std::max(a,left-.61f);b=std::min(b,right+.61f);
    if(b-a<1.18f)return false;
    float h=(.57f*maxHeight+.43f*float(total)/seen)*.125f;
    float width=std::clamp(.63f+.72f*std::sqrt(std::max(0.f,minor)),.68f,1.64f);
    out={XY{m+.5f,n+.5f}+mid,axis,a,b,h,width};
    return true;
}
inline int capacity(int tier){return 130+123*tier;}
// Mark a station only if it can be tied back to a low measured crown.
// Reject even a short piece when the mapped road, path or gate crosses it.
template<class Clear>
inline int growth(reach::Page& t,const Land& land,const reach::Entry& e,Mesh& dst,Clear clear){
    if(t.core||!t.native||e.tier<1||e.tier>3)return 0;
    Survey survey;if(!survey.load(e))return 0;
    const auto* height=t.native->vegetation;
    const auto* low=t.source.data()+reach::texels*3;
    const bool strip=airdrome::tile(t.x,t.y);
    const XY origin{float(t.x),float(t.y)};
    int covered=0;
    // Do the expensive geometric path test only within a few metres of
    // a real route. Include both clipped endpoints and a full cell halo.
    std::array<uint8_t,pitch*pitch> trails{};
    if(xcfootways::readable(t,e)){
        using Record=xcfootways::Record;
        for(unsigned pos=0;pos<e.footways.size;pos+=sizeof(Record)){
            Record r;std::memcpy(&r,e.footways.data+pos,sizeof r);
            if(r.kind<xcfootways::Foot)continue;
            int a=1+std::min(r.x,r.u)/500,b=std::min(pitch-1,3+std::max(r.x,r.u)/500);
            int c=1+std::min(r.y,r.v)/500,d=std::min(pitch-1,3+std::max(r.y,r.v)/500);
            for(int j=c;j<=d;j++)if(a<=b)std::fill(trails.begin()+j*pitch+a,trails.begin()+j*pitch+b+1,uint8_t(1));
        }
    }
    auto eligible=[&](XY p,XY normal,float r){
        int x=int(p.x),y=int(p.y);
        if(p.x<.08f||p.y<.08f||p.x>=599.92f||p.y>=599.92f)return false;
        auto at=2+x/5+pitch*(2+y/5);
        if((survey.mask[at]&(Keep|Managed|Wood))||low[at]>=64)return false;
        auto valid=[&](int a,int b){
            if(a<0||b<0||a>=600||b>=600)return false;
            int h=height[600*b+a];return h>=10&&h<=44;
        };
        if(!valid(x,y)&&!valid(int(p.x+normal.x*.76f),int(p.y+normal.y*.76f))&&
                         !valid(int(p.x-normal.x*.76f),int(p.y-normal.y*.76f)))return false;
        p=p+origin;
        auto m=t.at(p.x,p.y);
        if((m&255)<162||(m&0xe000ff00u))return false;
        if(strip&&airdrome::keepClear(p.x,p.y))return false;
        if(!clear(p.x,p.y,std::max(1.01f,r),true))return false;
        if(!t.built.empty()&&t.built[t.cell(p.x,p.y)].surface!=128)return false;
        return !trails[at]||!xcfootways::pathNear(t,e,p,r+.31f);
    };
    // Spread any truncation over the page, independent of camera order.
    int k=int(grove::hashAt(t.x,t.y)%14400u);
    for(int scan=0;scan<14400&&covered<capacity(e.tier);scan++,k=(k+2191)%14400){
        int i=k%120,j=k/120,at=(i+2)+(j+2)*pitch;
        if(low[at]>13||(survey.mask[at]&(Keep|Managed|Wood)))continue;
        if(!low[at]&&!survey.low(at)&&!(survey.mask[at]&Rim))continue;
        int evidence=0;
        for(int v=-1;v<=1;v++)evidence|=survey.mask[at+v*pitch-1]|
                survey.mask[at+v*pitch]|survey.mask[at+v*pitch+1];
        if(!(evidence&(Field|Meadow|Rim)))continue;
        Line ln;if(!fit(height,i*5,j*5,ln))continue;
        auto normal=ln.axis.left();
        unsigned seed=grove::hashAt(t.x/5+i,t.y/5+j)^0x748ffc33u;
        int parts=std::clamp(int((ln.b-ln.a)*.38f+.73f),1,3);
        float segment=(ln.b-ln.a)/parts;
        bool used=false;
        for(int piece=0;piece<parts;piece++){
            unsigned key=seed+3203u*piece;
            auto noise=[&](unsigned a){return grain(key+1789u*a);};
            XY mid=ln.mid+ln.axis*(ln.a+segment*(piece+.5f));
            float w=ln.r*(.87f+.24f*noise(1));
            if(!eligible(mid,normal,w))continue;
            if(segment>1.5f&&(!eligible(mid-ln.axis*(.32f*segment),normal,w*.73f)||
                              !eligible(mid+ln.axis*(.32f*segment),normal,w*.73f)))continue;
            mid=origin+mid+normal*(.37f*(noise(2)-.5f));
            auto f=ground(t,land,mid);if(f.grade()>.65f)continue;
            float l=(.726f+.106f*noise(3))*segment;
            float h=ln.h*(.92f+.115f*noise(4)),lean=.14f*(noise(5)-.5f);
            XY along=ln.axis+normal*(.39f*(noise(7)-.5f));
            auto point=[&](float a,float b,float c){
                XY offset=along*(l*a)+normal*(w*(b+c*lean));
                return Vec3{mid.x+offset.x,mid.y+offset.y,f.z+offset.x*f.dx+offset.y*f.dy+c*h};
            };
            int species=12+int(key%3u);
            float tone=.79f+.20f*noise(8),leaf=.5f*patch(mid,.025f)+.5f*noise(9);
            auto face=[&](int view,Vec3 a,Vec3 b,Vec3 c,Vec3 d){
                int tile=species*4+view;
                float packed=grove::packedNormal(a,c,d);
                auto at=[&](Vec3 q,float u,float v,float rise,float exposure){
                    float z=tone*exposure;
                    return Vertex{q,{.125f*((tile%8)+u),.125f*((tile/8)+v),packed},
                        {z*(.855f+.23f*leaf),z*(.955f+.14f*leaf),z*(1.09f-.24f*leaf)},crownTag(rise*h)};
                };
                bool top=view==2;
                auto A=at(a,.066f,.946f,top?.56f:0.f,top?.93f:.62f);
                auto B=at(b,.934f,.946f,top?.55f:0.f,top?.94f:.66f);
                auto C=at(c,.934f,.054f,.87f,1.03f),D=at(d,.066f,.054f,.89f,1.02f);
                dst.insert(dst.end(),{A,C,D,C,A,B});
            };
            float sign=noise(11)>.5f?1.f:-1.f;
            float a=.92f+.15f*noise(12),b=.90f+.16f*noise(13);
            face(piece%2,point(-.92f,.39f*sign,-.11f),point(.97f,.22f*sign,-.12f),
                 point(1.09f,-.15f*sign,b),point(-1.01f,-.25f*sign,a));
            // From above, a sloping shoulder on each side of the crown.
            // Their offsets follow different branches and expose short
            // glimpses into the shaded interior under a banked turn.
            float drop=.19f+.21f*noise(14),tip=.23f+.28f*noise(15);
            face(2,point(-.87f,-1.2f,drop),point(1.f,-1.06f,tip),
                 point(.97f,.37f,b*.94f),point(-1.07f,.15f,a));
            face(2,point(1.05f,1.03f,.41f),point(-.95f,1.14f,.31f),
                 point(-.86f,-.31f,a*.91f),point(1.05f,-.22f,b*.86f));
            used=true;
        }
        covered+=used;
    }
    return covered;
}
} // hedges
} // xcwild
