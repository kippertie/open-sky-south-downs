#pragma once
// Inside reach. Independent of the broad weather DEM. Camera and wheel
// contact pages decode the same native grid from the same 600 m record.
struct Native {
    static constexpr int side=601;
    uint16_t grid[side*side];
    uint8_t vegetation[600*600];
    // The nearest 2 x 2 m of returns. A measured clearing is distinct
    // from a missing source, and has priority over a coarse canopy.
    int blocker(int i,int j)const{
        int total=0,peak=0,count=0;
        const auto* t=vegetation+j*600+i;
        for(int d:{0,1,600,601})if(t[d]){
            total+=t[d]-1;peak=std::max(peak,t[d]-1);++count;
        }
        return count?((total*5/count+peak*3+4)/8):-1;
    }
    void refine(uint8_t* coarse)const{
        for(int j=0;j<120;++j)for(int i=0;i<120;++i){
            auto& old=coarse[124*(j+2)+i+2];
            if(old>=64)continue;
            int count=0,high=0,total=0;
            for(int v=0;v<5;++v){
                const auto* q=vegetation+(5*j+v)*600+5*i;
                for(int u=0;u<5;++u)if(q[u]){
                    total+=q[u]-1;high=std::max(high,int(q[u])-1);++count;
                }
            }
            if(count<10)continue;
            int h=(2*high+total/count+6)/12;
            old=(h<3||total<27)?0:std::min(63,h);
        }
    }
    void crown(int i,int j,float& x,float& y)const{
        int sx=0,sy=0,count=0;
        for(int b=0;b<5;b++){
            const auto* q=vegetation+(5*j+b)*600+i*5;
            for(int a=0;a<5;a++){
                int h=int(q[a]);if(h<10)continue;
                h*=h;sx+=a*h;sy+=b*h;count+=h;
            }
        }
        if(count){x=.5f+float(sx)/count;y=.5f+float(sy)/count;}
    }
    // A low crown may occupy one side of a five-metre sample. The centre
    // of two separated strips can be bare. Select an occupied square near
    // the weighted centre for small plants. Keep tall trees undisturbed.
    void lowCrown(int i,int j,float& x,float& y)const{
        crown(i,j,x,y);
        const auto* v=vegetation+(j*5)*600+i*5;
        float best=120.f,dx=x,dy=y;
        for(int b=0;b<5;b++)for(int a=0;a<5;a++){
            int h=v[600*b+a];if(h<10)continue;
            float u=x-(a+.5f),w=y-(b+.5f);
            float d=u*u+w*w-.034f*std::min(h,32);
            if(d<best){best=d;dx=a+.5f;dy=b+.5f;}
        }
        if(best<120.f){
            x=std::clamp(x,dx-.37f,dx+.37f);
            y=std::clamp(y,dy-.37f,dy+.37f);
        }
    }
    float elevation(float x,float y,float base,unsigned links)const{
        float rim=22.f;
        if((links&1)==0)rim=std::min(rim,x);
        if((links&2)==0)rim=std::min(rim,600.f-x);
        if((links&4)==0)rim=std::min(rim,y);
        if((links&8)==0)rim=std::min(rim,600.f-y);
        // At a re-entrant corner one of the four survey pages is absent.
        // Both pages on each remaining common edge must have exactly the
        // same taper to the coarse endpoint.
        if((links&16)==0)rim=std::min(rim,std::max(x,y));
        if((links&32)==0)rim=std::min(rim,std::max(600.f-x,y));
        if((links&64)==0)rim=std::min(rim,std::max(x,600.f-y));
        if((links&128)==0)rim=std::min(rim,std::max(600.f-x,600.f-y));
        if(rim<=0.f)return base;
        int i=std::min(599,int(x)),j=std::min(599,int(y));
        float a=x-i,b=y-j;
        const auto* q=grid+j*side+i;
        auto meter=[&](int k){return q[k]?q[k]*.025f-100.f:base;};
        float h=(1-b)*((1-a)*meter(0)+a*meter(1))+b*((1-a)*meter(side)+a*meter(side+1));
        if(rim>=22)return h;
        float w=rim/22.f;
        return base+(h-base)*(w*w*(3-2*w));
    }
};
static_assert(sizeof(Native)==2*601*601+600*600);
