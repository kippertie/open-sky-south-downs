#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <type_traits>
namespace fields {
using U=uint8_t;
using I=uint16_t;
struct RGB{
    float r,g,b;
    RGB operator+(float k)const{return {r+k,g+k,b+k};}
    RGB operator*(float k)const{return {r*k,g*k,b*k};}
    RGB operator+(RGB q)const{return {r+q.r,g+q.g,b+q.b};}
    RGB operator-(RGB q)const{return {r-q.r,g-q.g,b-q.b};}
    float lum()const{return r*.28f+g*.59f+b*.13f;}
};
inline RGB pixel(const U* data,int i){return {float(data[i*3]),float(data[i*3+1]),float(data[i*3+2])};}
inline float sat(float f){return std::clamp(f,.0f,1.f);}
inline float mix(float a,float b,float k){return (b-a)*k+a;}
inline RGB mix(RGB a,RGB b,float k){return a+(b-a)*k;}
inline float smooth(float v){v=sat(v);return v*v*(3.f-2.f*v);}
inline float smooth(float l,float h,float v){return smooth((v-l)/(h-l));}
inline float cycle(float v){return v-std::floor(v);}
inline float nearest(float f,float step){return std::abs(cycle(f/step+.5f)-.5f)*step;}
inline float random(uint32_t x){
    x^=x>>16;x*=0x7feb352dU;x^=x>>15;x*=0x846ca68bU;x^=x>>16;
    return float(x>>8)*(1.f/16777216.f);
}
inline float noise(float x,float y,float scale){
    float a=x/scale,b=y/scale,lo=std::floor(a),bot=std::floor(b);
    uint32_t i=uint32_t(int32_t(lo))*593117u+uint32_t(int32_t(bot))*307919u;
    a=smooth(a-lo);b=smooth(b-bot);
    return mix(mix(random(i),random(i+593117u),a),mix(random(i+307919u),random(i+901036u),a),b)-.5f;
}
inline U channel(float c){return U(std::clamp(c+.5f,0.f,255.f));}
#include "drill.hpp"
struct Plot{float c,s,typ,crop,key;};
struct Roof{
    float x,y,c,s,l,w,use,plate,rise,colour,family,kind,fit,style;
    // The first three survey floats initially carry packed RGB/flags/
    // dimensions, unpacked in dress() before this structure is painted.
    float pa,pb,pc,ps,pl,pw;
    RGB pigment;
};
static_assert(sizeof(Plot)==20&&sizeof(Roof)==92);
struct Source{
    int n,step,e,b,dx,dy;
    const U *photo,*height,*median,*survey,*steep,*use,*aero,*road;
    const I *fields;const Plot *crop;
    const I *roof;const Roof *plan;
    const I *gardens;
    const U *margin;
    const I *walks,*registered;
    float fineWeight()const{return step==1?1.f:step==2?.62f:.41f;}
    inline RGB seasonal(int i,RGB rgb)const{
        // Bring back the colour of a field on the inside of its edge.
        // A 10 m mixed pixel at a wood, road or hedge has both colours.
        // Sample towards the interior only if still in the same plot.
        float d=margin[i]*.2f;
        if(d>14||fields[i]==0)return rgb;
        int sx=margin[i+1]-margin[i-1],sy=margin[i+n]-margin[i-n];
        if(!sx&&!sy)return rgb;
        float advance=std::max(2.f,14.5f-d)/step;
        float scale=advance/std::sqrt(float(sx*sx+sy*sy));
        int a=i+int(std::round(sx*scale))+n*int(std::round(sy*scale));
        if(fields[a]!=fields[i]||margin[a]<margin[i]+10||height[a]>18)return rgb;
        RGB inner=pixel(photo,a);
        float edge=smooth(14.f,1.f,d);
        // Do not lay the dark footprint of a tree on both sides of
        // an opening. Allow colour changes within the field to survive.
        float correction=.66f+.22f*smooth(12.f,48.f,inner.lum()-rgb.lum());
        return mix(rgb,inner,correction*edge);
    }
    inline RGB furrows(int i,float x,float y,RGB c,float f,float t,float brow,U &mask)const{
        const Plot &p=crop[fields[i]-1];
        uint32_t id=uint32_t(p.key);int k=int(p.typ),tag=int(p.crop);
        float across=p.c*y-p.s*x,along=p.c*x+p.s*y;
        float q=random(id+59),s=random(id+123),v=random(id+211);
        float d=margin[i]*.2f,grain=t*.46f+f*.34f;
        float land=c.lum(),gold=smooth(-12,21,c.r-c.g);
        float dry=smooth(72.f,154.f,land);
        float bed=0.f;
        // At the edge of the survey, keep the inferred plot bearing
        // only if there is no conflicting land classification. This
        // leaves the measured grassy sections of a field unstriped.
        int code=registered[i],type=(code&255)>>5;
        if((k==3||k==4)&&tag!=14&&tag!=15&&tag!=17&&(!type||type==3||type==4)){
            const Drill &r=Drill::table()[type?code:(k*32+(int(std::round(std::atan2(p.s,p.c)*10.185916f))&31))];
            float belt=r.centre(x,y);
            float along=r.c*(x-502000.f)+r.s*(y-108000.f);
            float unit=r.width;
            float pitch=unit*(v<.27f?.5f:v<.69f?.3333333f:.25f);
            float pass=std::floor(belt/pitch);
            float stripe=random(id+uint32_t(int32_t(pass))*73841u)-.5f;
            float parallel=nearest(belt,unit);
            float drill=cycle(belt/pitch)-.5f;
            float wide=noise(.221f*along,belt,9.3f);
            float lean=noise(.165f*along,belt,2.88f);
            float line=std::sin(belt*(6.28318531f/unit)+.42f*wide);
            float leaf=smooth(-.39f,.32f,wide+.49f*brow+.25f*lean);
            float activity=(.54f+.46f*sat(.29f+q+.46f*brow))*(type?1.f:.46f);
            float fall=smooth(.34f,.66f,wide+.49f*t+.24f*brow)*smooth(.3f,.88f,s);
            float cropShade=(.82f+.47f*dry)*(.97f-.21f*gold);
            // Wheel imprints become paired at low altitude. As the
            // pairs fall below a pixel the compacted bed remains.
            float draft=1.46f*t+1.59f*f+line*2.58f+lean*6.4f+wide*5.8f;
            float trough=(r.pair(parallel,float(step))*(7.85f+6.7f*s)
                          +smooth(2.61f,0.f,parallel)*(3.6f+3.85f*leaf))*cropShade;
            float head=r.head+.77f*t+.38f*brow;
            float field=smooth(head-.45f,head+5.9f,d+1.28f*t);
            bed=field*activity*(stripe*10.35f+drill*4.8f+draft-trough);
            if(tag==5||tag==9)bed+=field*(cycle(belt/4.2f)-.5f)*8.f*fineWeight();
            if(tag==3)c=c+RGB{6,4,-2}*(.22f+.78f*gold);
            if(k==4&&gold>.43f){
                // Cut grain dries unevenly at the end of the rake.
                float swath=nearest(belt+.54f*t,pitch);
                float show=smooth(.27f,.81f,q+.37f*wide+.14f*lean);
                bed+=field*show*(9.2f*smooth(1.59f,.14f,swath)-2.03f);
            }else{
                c=mix(c,{165,151,91},field*fall*.24f);
                bed+=field*fall*(4.f+11.f*lean);
            }
            if(d<23.f){
                // A perimeter pass turns inside a supported bank. Drift
                // in drying and wear breaks the line in damp corners.
                float rim=std::abs(d-head);
                float wheel=r.pair(rim,float(step));
                float compact=smooth(2.68f,.33f,rim);
                float fold=smooth(head+9.f,head+1.f,d)*smooth(1.35f,head-1.f,d);
                float show=activity*(.63f+.54f*leaf);
                bed-=show*(wheel*7.2f+compact*4.6f);
                bed+=fold*(wide*7.1f+3.34f*std::cos((d-head)*1.16f+.68f*t));
                c=mix(c,{103,119,63},smooth(head+8.f,1.5f,d)*(.035f+.086f*leaf));
            }
        }else if(k==5){
            float row=across+.72f*std::sin(.046f*along)+.35f*t;
            float rake=nearest(row-3.3f,13.2f);
            float windrow=smooth(1.64f,.17f,rake)*smooth(3.8f,11.8f,d);
            float hay=smooth(-.33f,.17f,brow+.75f*t+.37f*s);
            bed=grain*6.f+windrow*(7.f+7.f*hay)*fineWeight();
            c=mix(c,{167,152,94},windrow*(.09f+.13f*hay));
        }else if(k==6){
            float vine=nearest(across,3.25f);
            float show=smooth(1.45f,.38f,vine)*smooth(1.7f,6.3f,d);
            c=mix(c,{69,91,49},show*.46f*fineWeight());
            bed=grain*5.f;
        }else if(k==7){
            float r=nearest(across+q*20.f,4.73f+q*1.5f);
            float fruit=smooth(2.28f,.61f,r+.33f*t)*smooth(.06f,.22f,cycle((along+v*9)*.103f));
            c=mix(c,{59,82,43},.55f*fruit*fineWeight());
            bed=4.f*grain;
        }else{
            float stroke=nearest(across+q*50.f,22.f*q+10.f);
            float rub=(stroke/(22.f*q+10.f)-.25f)*14.f;
            float tufts=noise(x-.27f*y,.45f*y+.31f*x,5.7f);
            bed=(s>.67f?rub:1.65f*t)+2.5f*grain+tufts*(5.9f+q*5.1f);
            if(tag==11||tag==12)c=c+RGB{0,1,0};
        }
        float tufty=smooth(.07f,.81f,s+.56f*brow+.31f*t);
        float edge=1.23f+1.83f*q+1.32f*brow+.86f*t+1.87f*tufty;
        if(d<9){
            float band=smooth(edge+1.57f,edge-.45f,d+grain);
            // A grazed bank, bare verge or damp headland follows a real
            // boundary. Never infer a second raised hedge from the edge.
            if(band>.35f)mask=13;
            RGB verge=mix({69,91,49},{157,143,91},sat(.09f+.49f*s+.65f*brow+.28f*t));
            float stubble=smooth(.28f,.60f,brow+.47f*t+.36f*q)*gold;
            verge=mix(verge,{161,141,94},stubble*.48f);
            c=mix(c,verge,(.21f+.37f*v+.083f*tufty)*band);
            bed-=band*(6.6f-8.34f*t+2.45f*brow-6.1f*stubble-3.5f*f);
        }
        return c+(bed+1.7f*(v-.5f));
    }
    inline RGB top(int i,float x,float y,float t,float s,float& z)const{
        if(!roof[i]){
            z=std::clamp(.2f*(height[i]-1),3.15f,28.f);
            RGB a=pixel(photo,i);
            return mix(a,{115,106,99},.61f)+6.f*s;
        }
        const Roof &h=plan[roof[i]-1];
        float px=x-e+dx-h.x,py=y-b+dy-h.y;
        float a=h.c*px+h.s*py,v=h.c*py-h.s*px;
        float lanes=std::max(1.f,h.style);
        float strip=std::clamp((.5f+v/h.w)*lanes,.0f,lanes-.00001f);
        float local=2.f*cycle(strip)-1.f,g=std::abs(local);
        float l=random(uint32_t(int32_t(h.x+e-dx))*3737u+uint32_t(int32_t(h.y+b-dy))*6529u);
        float rise=h.rise;
        z=h.plate+(1.f-g)*rise;
        float sign=local>=0?1.f:-1.f;
        RGB c=h.pigment*(1.f+h.colour*sign);
        if(h.kind>.5f){
            float pitch=h.l/h.kind;
            float gleam=smooth(1.2f,.21f,nearest(a+.5f*(h.l-pitch),pitch));
            gleam*=smooth(.91f,.64f,g)*smooth(.05f,.26f,g);
            c=mix(c,{164,171,165},gleam*.83f*fineWeight());
        }
        if(lanes>1.f)c=c*(1.f-smooth(.76f,1.f,g)*.12f);
        if(h.pl>0.f&&h.pw>0.f){
            float du=a-h.pa,dv=v-h.pb;
            float i=std::abs(du*h.pc+dv*h.ps)-h.pl*.5f;
            float j=std::abs(dv*h.pc-du*h.ps)-h.pw*.5f;
            float strength=sat(.5f-i/step)*sat(.5f-j/step)*std::min(1.f,h.pw/step);
            c=mix(c,{45,57,71},.93f*strength);
        }
        float pitch=std::min(.21f,rise*1.02f*lanes/h.w);
        return c*(.992f+.067f*(l-.5f)+sign*(-.36f*h.s-.87f*h.c)*pitch)+s*5.2f+t*3.f;
    }
};
}
