#pragma once
// Included inside reach. Surface height shared by rendering and the independently linked Life tests.
inline float PageSurvey::surveyHeight(float a,float b)const{
    float ix=.1f*a,iy=.1f*b;
    int u=std::min(59,int(ix)),v=std::min(59,int(iy));
    auto p=z+61*v+u;ix-=u;iy-=v;
    float h=(1.f-iy)*(p[0]+ix*(p[1]-p[0]))+iy*(p[61]+ix*(p[62]-p[61]));
    return native?native->elevation(a,b,h,links):h;
}
inline float PageSurvey::bedHeight(float a,float b)const{
    float h=surveyHeight(a,b);
    if(!formation)return h;
    float step=pitch();
    int size=int(600/step)+1;
    float x=a/step,y=b/step;
    int i=int(x),j=int(y);
    const auto* p=formation->data()+i+j*size;
    x-=i;y-=j;
    float dh=p[0];
    if(x>0.f)dh+=x*(p[1]-p[0]);
    if(y>0.f){
        float north=p[size];
        if(x>0.f)north+=x*(p[size+1]-p[size]);
        dh+=y*(north-dh);
    }
    return h+.001f*dh;
}
inline float Page::height(float a,float b,const Land& land)const{
    if(a<x||a>x+600||b<y||b>y+600)return float(land.height(a,b));
    float h=bedHeight(a-x,b-y);
    auto px=at(a,b);
    float shore=(float(px&255)-128.f)*.25f;
    // The original mesh hands off to the new relief over 40 m. Both use
    // the interior edge of the legacy triangulation at the exact boundary.
    float edge=std::max({-a,a-24000.f,-b,b-9000.f});
    if(edge<=40.f){
        float old=float(RoadGrade::ground(land,a,b));
        float mix=std::max(elements::ease(edge*.025f),(((px>>29)&3)==1?1.f:0.f)*elements::ease((14.f-shore)*.1f));
        h=old+mix*(h-old);
    }
    if(((px>>29)&3)==1&&shore<1.f)h=.76f;
    if(!inlets.empty())h+=(.04f-h)*elements::ease(inlet(a,b));
    return h;
}

// Edges between high-resolution cells share 5 m chords. Where the
// survey ends, return to the 10 m coarse nodes over the final 22 m.
inline float Page::nodeHeight(float a,float b,const Land& land)const{
    if(!native&&!river)return height(a,b,land);
    if((a==x||a==x+600)&&b>=y&&b<=y+600){
        float d=native&&(links&(a==x?1:2))?5.f:10.f;
        float s=(b-y)/d,r=std::floor(s);
        if(s>r){float t=y+r*d;return (1.f-s+r)*height(a,t,land)+(s-r)*height(a,t+d,land);}
    }
    if((b==y||b==y+600)&&a>=x&&a<=x+600){
        float d=native&&(links&(b==y?4:8))?5.f:10.f;
        float s=(a-x)/d,r=std::floor(s);
        if(s>r){float t=x+r*d;return (1.f-s+r)*height(t,b,land)+(s-r)*height(t+d,b,land);}
    }
    return height(a,b,land);
}
