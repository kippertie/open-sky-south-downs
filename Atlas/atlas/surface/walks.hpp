#pragma once
// Analytic antialiasing at 1, 2 and 3 m. These values are local to the
// renderer. The finished scenery stores a common path or ground code.
namespace fields {
struct Walk{float x,y,u,v,kind,style,size,seed;};
static_assert(sizeof(Walk)==32);
extern "C" void walks(int n,int step,const Walk* ways,int count,I* out){
    float m=float(step);
    for(int t=0;t<count;t++){
        const Walk &r=ways[t];
        int k=int(r.kind),style=int(r.style),mat=style&15;
        if((k<11||k>16)&&(k<21||k>25||k==24))continue;
        float dx=r.u-r.x,dy=r.v-r.y;
        float ll=dx*dx+dy*dy;if(ll<.0001f)continue;
        bool trail=k>=21,track=k==23,hard=mat==1||mat==12;
        bool gravel=mat==2||mat==7||mat==6,light=(style&64)!=0;
        float width=r.size>=6?std::clamp(r.size*.1f,.76f,4.f):track?3.12f:k==22?2.18f:1.37f;
        bool ruts=track&&!hard&&width>=1.8f&&((style&16)==0||mat==11);
        int cls=!trail?k-10:k==25?12:ruts?9:hard?10:gravel?11:k==22?8:7;
        // Fine fences contribute a narrow strip of slightly darker
        // growth. A masonry boundary has a pale cap and darker sides.
        float radius=trail?.5f*width*(hard||ruts?1.f:light?.69f:.871f):k>=14?.435f:.39f;
        float fade=.57f*m+(trail?.172f:.09f);
        float extent=trail?std::max(2.2f,radius+fade+.75f):radius+fade;
        int i0=std::max(0,int(std::floor((std::min(r.x,r.u)-extent)/m)));
        int i1=std::min(n-1,int((std::max(r.x,r.u)+extent)/m));
        int j0=std::max(0,int(std::floor((std::min(r.y,r.v)-extent)/m)));
        int j1=std::min(n-1,int((std::max(r.y,r.v)+extent)/m));
        float strength=trail?(light&&!hard?.72f:1.f):k==11?.64f:1.f;
        for(int j=j0;j<=j1;j++){
            float b=(j+.5f)*m-r.y;
            for(int i=i0;i<=i1;i++){
                float a=(i+.5f)*m-r.x;
                float along=sat((a*dx+b*dy)/ll);
                float ax=a-dx*along,ay=b-dy*along;
                float d=std::sqrt(ax*ax+ay*ay);
                if(d>extent)continue;
                I &slot=out[j*n+i];
                if(trail)slot|=0x8000;
                // Integrated width allows a wire fence or a worn trail
                // to disappear gradually into the 3 m ground layer.
                float fill=sat((radius+fade-d)/(.001f+2*fade))-sat((fade-radius-d)/(.001f+2*fade));
                if(ruts)fill*=1.f-(1.f-smooth(.02f,.238f*width,d))*.74f*sat(2.f-m*.84f);
                int alpha=int(fill*strength*255+.5f);
                if(!alpha)continue;
                I mark=I((trail?0x2000:0)+16*alpha+cls);
                slot=I((slot&0x8000)|std::max(int(slot&0x7fff),int(mark)));
            }
        }
    }
}
inline RGB travel(RGB c,int mat,float a,float light,float dry,float f,float t,float s,U& tag){
    float variety=5.81f*f+5.12f*t+4.34f*s;
    if(mat<7){
        if(mat<=3){
            auto base=mix({66,89,48},{124,121,78},sat(.52f+.74f*t-.32f*s));
            c=mix(c,base+variety,.28f*a)+a*(-6.f+3.5f*s);
        }else{
            auto cap=mat==4?RGB{163,157,133}:mat==5?RGB{137,95,73}:RGB{101,98,74};
            c=mix(c,cap+variety,.61f*a)-RGB{7,7,7}*a;
        }
        if(a>.305f)tag=13;
        return c;
    }
    bool hard=mat==10||mat==12,gravel=mat==11;
    float wear=sat(.44f+.27f*dry+.56f*s+.36f*t+.24f*f);
    auto soil=mix({108,99,73},{176,158,114},wear);
    auto hue=hard?RGB{111,109,104}:gravel?RGB{162,148,122}:soil;
    float strength=hard?.83f:gravel?.72f:mat==9?.735f:.55f+.22f*wear;
    if(a>.22f)tag=14;
    // Pressed grain can be either paler than damp pasture or darker than
    // straw. Keep this polarity across the field instead of a white stripe.
    float exposure=std::clamp((light-129.f)*.19f,-12.f,9.f);
    return mix(c,hue+exposure+variety,a*strength);
}
}
