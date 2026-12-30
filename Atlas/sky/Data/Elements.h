// Shared scalar implementation. Also prepended to Slope.metal before the
// runtime compilation. Only selected near materials and a narrow strip of sky
// need trigonometry. All distances are metres in the local ENU frame.
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#pragma once
#include <cmath>
#endif
namespace elements {
#ifndef __METAL_VERSION__
using std::abs;
using std::sin;
using std::cos;
using std::exp;
using std::sqrt;
using std::floor;
#endif
// A 32-bit absolute northing loses several centimetres in Scotland.
// These dynamic vertices are translated once in double precision before
// upload. Give the shader the same material response as a world vertex.
// Reserve the interval 1.58984375 .. 1.69140625 for moving scenery
// carrying the original material in 1 .. 1.1015625. The binary fraction
// survives the Metal and software uploads exactly. No layout change.
inline float localActorTag(float material){return material+.58984375f;}
// The road-surface code is exactly 1.75. Strictly between 1.75
// and 1.875, store a coordinate space bit, five material bits and
// eight coverage bits. This is still an exactly representable binary
// fraction. Coverage is uniform across a vehicle, including its trailer.
inline bool fadingActor(float x){return x>1.75f&&x<1.875f;}
inline float fadeActor(float material,bool relative,unsigned opacity){
    return (relative?1.8125f:1.75f)+.5f*(material-1.f)+float(opacity)*(1.f/131072.f);
}
inline bool localActor(float kind){
    return (kind>=1.58984375f&&kind<=1.69140625f)||(kind>=1.8125f&&kind<1.875f);
}
inline float actorMaterial(float kind){
    if(fadingActor(kind)){
        float base=kind>=1.8125f?1.8125f:1.75f;
        return 1.f+float(unsigned((kind-base)*512.f))*(1.f/256.f);
    }
    return localActor(kind)?kind-.58984375f:kind;
}
inline float actorCoverage(float kind){
    return fadingActor(kind)?float(unsigned((kind-1.75f)*131072.f)&255u)*(1.f/255.f):1.f;
}
inline float wakeTag(){return 5.8515625f;}
inline float rippleTag(){return 5.859375f;}
inline float bowTag(){return 5.8671875f;}
inline float washTag(){return 5.875f;}
inline bool waterMark(float kind){
    return kind==wakeTag()||kind==rippleTag()||kind==bowTag()||kind==washTag();
}
// Opaque vehicle glazing with an analytic interior for the two closest
// levels. Channels carry the surface position in the frame of the front
// seats. The upper half of the blue channel marks an unoccupied parked car.
// Every quantity still fits in an ordinary normal, colour and material.
inline float frontGlass(){return 1.08984375f;}
inline float sideGlass(){return 1.09375f;}
inline float backGlass(){return 1.09765625f;}
inline bool carGlass(float kind){return kind>=frontGlass()&&kind<=backGlass();}
#ifdef __METAL_VERSION__
inline float cushion(float3 origin,float3 direction,float3 centre,float3 size,float softness){
    float3 p=(origin-centre)/size;
    float3 d=direction/size;
    float t=max(0.f,-dot(d,p)/max(.0001f,dot(d,d)));
    float3 q=p+d*t;
    return (1.f-smoothstep(1.f-softness,1.f+softness,dot(q,q)))*smoothstep(.04f,.118f,t);
}
// Modern car seats have flat sides and eased corners. Tilt both the
// head restraint and backrest towards the rear parcel shelf. Keep the
// shape distinct from a passenger's head without adding cabin geometry.
inline float seatPad(float3 origin,float3 direction,float3 centre,float3 size,float softness){
    float3 a=origin-centre;
    a.x+=a.z*.214f;
    direction.x+=direction.z*.214f;
    float3 p=a/size,d=direction/size;
    float t=max(0.f,-dot(d,p)/max(.0001f,dot(d,d)));
    float3 q=max(abs(p+t*d)-float3(.455f,.654f,.515f),0.f)*float3(1.835f,2.89f,2.062f);
    return (1.f-smoothstep(1.f-softness,1.f+softness,dot(q,q)))*smoothstep(.04f,.118f,t);
}
inline float3 paneNormal(float3 uv,float kind,float3 axis){
    // Roll in from the two shoulders towards a flatter central panel.
    // Apply this after computing the ray through the fixed window plane.
    float y=(uv.g-.5f)*2.5f;
    float x=(uv.r-.625f)*6.f;
    float z=(uv.b-(uv.b>=.5f?.5f:0.f))*3.2f-.497f;
    float bend=kind==sideGlass()?-sign(y)*.066f*(x+.38f):
               kind==frontGlass()?.164f*y:-.116f*y;
    float3 n=axis+float3(-axis.y*bend,axis.x*bend,z*(kind==sideGlass()?.167f:.214f));
    return n*rsqrt(max(.0001f,dot(n,n)));
}
inline float3 carInterior(float3 coord,float kind,float3 n,float3 view,float distance){
    bool front=kind==frontGlass(),rear=kind==backGlass(),side=kind==sideGlass();
    float3 fallback=front?float3(.165f,.207f,.247f):
                    side?float3(.115f,.157f,.19f):float3(.095f,.126f,.156f);
    if(distance>107.f)return fallback;
    bool parked=coord.b>=.5f;
    float3 p=float3(6.f*(coord.r-.625f),2.5f*(coord.g-.5f),3.2f*(coord.b-(parked?.5f:0.f))-.297f);
    // Recover the cabin orientation from the plane of the window.
    // Sloped glazing keeps reflections while the seat shapes move in
    // the opposite direction to the nearer pillars.
    float2 across=n.xy*rsqrt(max(1.e-6f,dot(n.xy,n.xy)));
    float2 f=side?float2(across.y,-across.x)*sign(p.y):(front?across:-across);
    float3 ray=-float3(dot(view.xy,f),dot(view.xy,float2(-f.y,f.x)),view.z);
    float dim=side?smoothstep(-.56f,-.114f,p.x):front?1.f:.53f;
    float blur=min(.69f,.093f+.008f*distance);
    // Simulate the opening across the cabin. Seen steeply from above,
    // light from the far side is cut off by the dashboard and floor.
    float z=p.z+ray.z*(side?1.32f:1.97f);
    float endGap=smoothstep(-.084f,.129f,z)*(1.f-smoothstep(.262f,.495f,z));
    float near=smoothstep(-.164f,.292f,p.z+ray.z*.329f);
    float passing=smoothstep(.17f,.55f,abs(dot(view,n)));
    float glow=endGap*passing;
    float3 trim=mix(float3(.103f,.113f,.118f),float3(.187f,.222f,.226f),near);
    trim+=glow*float3(.111f,.142f,.134f);
    float arm=0.f,head=0.f;
    for(int j=0;j<2;j++){
        float y=j?.377f:-.377f;
        if(rear||side){
            arm=max(arm,seatPad(p,ray,float3(-.848f,y,-.152f),float3(.089f,.256f,.216f),blur));
            head=max(head,seatPad(p,ray,float3(-.893f,y,.117f),float3(.057f,.119f,.058f),blur));
        }
        if(!rear){
            arm=max(arm,seatPad(p,ray,float3(-.071f,y,-.122f),float3(.086f,.219f,.237f),blur));
            head=max(head,seatPad(p,ray,float3(-.128f,y,.203f),float3(.066f,.114f,.084f),blur));
        }
    }
    trim=mix(trim,float3(.099f,.112f,.116f),.794f*max(arm,head));
    if(!parked&&!rear){
        // Right-hand driving position. A clothed shoulder and a softly
        // lit profile occupy the nearer seat. No facial texture.
        float driver=cushion(p,ray,float3(.093f,-.376f,-.068f),float3(.128f,.221f,.212f),blur);
        float neck=cushion(p,ray,float3(.096f,-.375f,.121f),float3(.067f,.061f,.106f),blur);
        float face=cushion(p,ray,float3(.126f,-.375f,.214f),float3(.096f,.078f,.114f),blur);
        float jaw=cushion(p,ray,float3(.175f,-.375f,.179f),float3(.057f,.066f,.065f),blur);
        float hair=cushion(p,ray,float3(.103f,-.375f,.267f),float3(.099f,.084f,.071f),blur);
        // From the windscreen the forehead occludes the back of the
        // head. The side window sees both the jaw and the nape.
        float profile=smoothstep(-.86f,-.075f,ray.x);
        hair=max(hair,profile*cushion(p,ray,float3(.061f,-.375f,.222f),float3(.051f,.073f,.081f),blur));
        if(distance<48.f){
            float sleeve=cushion(p,ray,float3(.173f,-.542f,.008f),float3(.139f,.063f,.079f),blur);
            float reach=cushion(p,ray,float3(.313f,-.512f,.042f),float3(.13f,.046f,.045f),blur);
            driver=max(driver,max(sleeve,reach)*(1.f-smoothstep(31.f,48.f,distance)));
            float nose=cushion(p,ray,float3(.209f,-.375f,.207f),float3(.034f,.024f,.029f),blur);
            jaw=max(jaw,nose*(1.f-smoothstep(26.f,48.f,distance)));
        }
        float3 skin=float3(.321f,.237f,.184f)*(.934f+.161f*ray.x);
        trim=mix(trim,float3(.099f,.127f,.151f),driver);
        trim=mix(trim,skin*.672f,neck*.852f);
        trim=mix(trim,skin,max(face,jaw)*.776f);
        trim=mix(trim,float3(.094f,.082f,.076f),hair*.88f);
    }
    if(front){
        float t=(.412f-p.x)/min(-.093f,ray.x);
        float3 q=p+ray*max(0.f,t);
        float2 u=abs(q.yz-float2(0,.366f));
        float mirror=1.f-smoothstep(.012f,.026f,max(u.x-.089f,u.y-.016f));
        float stem=1.f-smoothstep(.006f,.019f,max(u.x,.366f-q.z));
        trim=mix(trim,float3(.053f,.058f,.06f),max(mirror,stem)*.88f);
        // Only the rim rises above the dashboard from this angle.
        float r=length(q.yz-float2(-.377f,-.051f));
        float wheel=1.f-smoothstep(.012f,.028f,abs(r-.173f));
        trim=mix(trim,float3(.066f,.073f,.078f),.84f*wheel);
    }
    float edge=1.f-.45f*smoothstep(.317f,.498f,p.z);
    trim=mix(float3(.084f,.118f,.143f),trim*edge,.438f+.306f*dim);
    return mix(trim,fallback,smoothstep(48.f,107.f,distance));
}
#endif
inline float closeWingTag(){return localActorTag(1.f);}
inline float closeFleeceTag(){return localActorTag(1.03125f);}
inline float closePlumeTag(){return localActorTag(1.0859375f);}
inline bool localCreature(float x){return x==closeWingTag()||x==closeFleeceTag()||x==closePlumeTag();}
inline float cap(float x) {return x<0.f?0.f:(x>1.f?1.f:x);}
inline float ease(float x) {x=cap(x);return x*x*(3.f-2.f*x);}

// Grazing light on chalk grassland. A 5 m step can lie entirely within
// one face of the 20 m survey. Near a tangent, separate the smooth loss
// of incident light from the visibility of the horizon. A distant ridge
// still blocks the beam. Leave flat and sun-facing land unchanged.
inline float pastureBeam(float sunZ,float incidence,float margin){
    float width=.72f*sunZ;
    width=width<.016f?.016f:(width>.29f?.29f:width);
    float x=cap(incidence/width);
    float flux=x*(2.f-x);
    float penumbra=.014f+.042f*(1.f-ease(x));
    return flux*ease(.5f+.5f*margin/penumbra);
}

// Cuckmere and Seven Sisters. Smoothed distances sampled at 100 m
// stations along the existing Reach survey. This gives a direction for
// the breaking swell and a corridor for chalk. The actual water edge
// and the tidal channels still come from the 2 m signed bank distances.
#ifdef __METAL_VERSION__
constant short strand[]={
#else
inline constexpr short strand[]={
#endif
    10592,10636,10650,10664,10698,10712,10630,10630,
    10608,10498,10404,10308,10332,10384,10426,10410,
    10442,10510,10574,10630,10672,10712,10738,10770,
    10822,10852,10906,10950,10988,11038,11110,11150,
    11158,11190,11268,11318,11306,11350,11398,11408,
    11438,11488,11532,11580,11648,11712,11762,11830,
    11890,11968,12074,12192,12300};
inline float coastOffset(float x,float y){
    float u=52.f*cap((x-48400.f)/5200.f);
    int i=int(u);
    if(i>=52)i=51;
    float t=u-i;
    return y+(float(strand[i])+(float(strand[i+1])-float(strand[i]))*t);
}
inline float coastWeight(float x,float y){
    if(x<48400.f||x>53600.f||y> -9700.f)return 0.f;
    float q=coastOffset(x,y);
    return ease((x-48400.f)/270.f)*ease((53600.f-x)/320.f)*
        ease((380.f-q)/132.f)*ease((900.f+q)/470.f);
}
inline bool chalkToe(float x,float y){
    if(x<48400.f||x>=53600.f||y>= -9950.f)return false;
    float q=coastOffset(x,y);
    return q<66.f&&q> -80.f&&(x>50134.f||x<49310.f);
}

struct Airside {
    float u,v;
    bool main;
};
inline Airside airside(float x,float y){
    if(x> -35352.f&&x< -33048.f&&y>34720.f&&y<36144.f)
        return {x+35352.f,36144.f-y,true};
    if(x>4780.f&&x<5896.f&&y>6436.f&&y<7364.f)
        return {x-4780.f,8804.f-y,false};
    if(x>45536.f&&x<46656.f&&y>5735.f&&y<6663.f)
        return {x-44352.f,8103.f-y,false};
    if(x> -7788.f&&x< -7052.f&&y> -7540.f&&y< -6220.f)
        return {x+9356.f,2400.f-6220.f-y,false};
    if(x> -29216.f&&x< -26848.f&&y>40016.f&&y<41936.f)
        return {(.5f*x+14608.f),2400.f+.5f*(41936.f-y),true};
    if(x> -15480.f&&x< -13880.f&&y> -1312.f&&y<64.f)
        return {.5f*(x+15480.f),3384.f+.5f*(64.f-y),false};
    if(x>17416.f&&x<18856.f&&y> -3312.f&&y< -1840.f)
        return {832.f+.5f*(x-17416.f),3360.f+.5f*(-1840.f-y),true};
    return {-1.f,0.f,false};
}
inline float stripPaint(float x,float radius,float edge){
    float amount=cap((radius-abs(x))/edge+.5f);
    return amount*edge>2.f*radius?2.f*radius/edge:amount;
}
// Stroke the numeral centre lines in metres rather than sampling tiny
// dashes on the ground atlas. The second end is read from the westward view.
inline float airNumber(float across,float along,int n,float edge){
    float x=across/2.65f,y=along/8.2f;
    float weight=0.f;
    if(n==0){
        float a=abs(x)-.54f,b=abs(y)-.84f;
        float r=sqrt((a>0?a*a:0.f)*7.02f+(b>0?b*b:0.f)*67.24f);
        weight=stripPaint(r-1.23f,.53f,edge);
    }else if(n==9){
        float a=abs(x)-.54f,b=abs(y-.517f)-.318f;
        float r=sqrt((a>0?a*a:0.f)*7.02f+(b>0?b*b:0.f)*67.24f);
        float arc=stripPaint(r-1.23f,.53f,edge);
        float leg=stripPaint(across-2.565f,.56f,edge)*stripPaint(along+2.83f,4.3f,edge);
        float foot=stripPaint(along+7.5f,.61f,edge)*stripPaint(across-.14f,2.21f,edge);
        weight=arc+leg+foot;
    }else{
        float top=stripPaint(along-7.81f,.61f,edge)*stripPaint(across,2.92f,edge);
        if(n==2){
            float base=stripPaint(along+7.81f,.6f,edge)*stripPaint(across,2.93f,edge);
            float shoulder=stripPaint(across-2.37f,.56f,edge)*stripPaint(along-5.72f,2.04f,edge);
            float diagonal=stripPaint(across-.43f*(along+1.98f),.65f,edge)*stripPaint(along+2.f,5.72f,edge);
            weight=top+base+shoulder+diagonal;
        }else{
            weight=top+stripPaint(across-.318f*along,.61f,edge)*stripPaint(along,8.1f,edge);
        }
    }
    return cap(weight);
}
// Shoreham has a narrower hard strip and unequal displaced thresholds.
// Work directly in runway metres to keep the same stripes in CPU and Metal.
inline float displacedWhite(float x,float y,float footprint){
    float a=x-17821.1f,b=y+3090.5f;
    float s=.34689941f*a+.93790234f*b;
    float r=.93790234f*a-.34689941f*b;
    if(s<0.f||s>1020.469f||abs(r)>9.f||footprint>11.f)return 0.f;
    bool north=s<548.f;
    float u=north?s-168.8f:926.7f-s;
    if(!north)r=-r;
    float e=footprint+.035f;
    float edge=stripPaint(abs(r)-8.65f,.073f,e);
    float paint=0.f;
    if(u< -1.4f){
        float p=u+floor(-u/42.f)*42.f+9.f;
        paint=stripPaint(p+abs(r)*3.65f,.56f,e)*stripPaint(p+3.7f,3.97f,e)
            +stripPaint(r,.155f,e)*stripPaint(p+13.f,9.4f,e);
    }else if(u<2.f)paint=stripPaint(u,.86f,e);
    else if(u<29.f){
        float j=abs(r)>4.2f?5.85f:2.16f;
        paint=stripPaint(abs(r)-j,.77f,e)*stripPaint(u-15.4f,11.6f,e);
    }else if(u<55.f){
        int n=north?(r<0.f?0:2):(r<0.f?2:0);
        paint=airNumber((r<0.f?r+3.07f:r-3.07f)*1.27f,(u-41.f)*1.24f,n,e*1.24f);
    }else{
        float dash=u-80.f-floor((u-80.f)/48.f+.5f)*48.f;
        paint=stripPaint(dash,11.f,e)*stripPaint(r,.19f,e);
    }
    return cap(edge+paint)*(1.f-ease((footprint-3.f)/8.f));
}
inline float runwayWhite(float x,float y,float footprint,float acrossPixel=-1.f){
    if(y<0.f)return displacedWhite(x,y,footprint);
    if(y>40016.f){
        float a=x+28996.4f,b=y-40893.4f;
        float u=.99950634f*a-.03141791f*b,r=.03141791f*a+.99950634f*b;
        if(u<0.f||u>1823.8f||abs(r)>22.5f||footprint>17.f)return 0.f;
        float e=footprint+.04f;
        float at=u-911.9f;
        float dash=at-floor(at/60.f+.5f)*60.f;
        float paint=stripPaint(abs(r)-22.2f,.105f,e)+stripPaint(dash,14.9f,e)*stripPaint(r,.22f,e);
        return cap(paint)*(1.f-ease((footprint-4.f)/13.f));
    }
    float a=x+35073.9f,b=y-35501.5f;
    float s=.99567133f*a+.09294413f*b;
    float r=.09294413f*a-.99567133f*b;
    float u=s<855.3525f?s:1710.7051f-s;
    if(u<0.f||abs(r)>23.1f||footprint>60.f)return 0.f;
    if(s>855.3525f)r=-r;
    float e=footprint+.026f;
    // At eye level a pixel can be many metres along the surface but
    // only a few centimetres across a marking. Integrate separately.
    float w=acrossPixel>0.f?acrossPixel+.021f:e;
    float edge=stripPaint(abs(r)-22.2f,.112f,w);
    float paint=0.f;
    if(u<53.f){
        float j=(abs(r)-2.71f)/3.34f;
        int k=int(floor(j+.5f));k=k<0?0:(k>5?5:k);
        paint=stripPaint(abs(r)-2.71f-float(k)*3.34f,.855f,w)*stripPaint(u-24.f,14.9f,e);
    }else if(u<102.f){
        paint=airNumber(r<0.f?r+4.62f:r-4.62f,u-74.f,s<855.3525f?(r<0.f?0:9):(r<0.f?2:7),sqrt(e*w));
    }else{
        float at=s-855.3525f;
        float dash=at-floor(at/60.f+.5f)*60.f;
        paint=stripPaint(dash,14.9f,e)*stripPaint(r,.237f,w);
        // First pair of touchdown markings and the broad aiming blocks,
        // visible in the approach and through the glider queues.
        paint+=stripPaint(u-149.f,11.3f,e)*stripPaint(abs(r)-10.31f,.975f,w);
        paint+=stripPaint(u-252.f,19.6f,e)*stripPaint(abs(r)-11.66f,2.845f,w);
    }
    return cap(edge+paint)*(1.f-ease((footprint-21.f)/39.f))*(1.f-ease((w-5.f)/9.f));
}

// Geometry is prefetched by page. Visibility is continuous in metres at
// each vertex and independent of load order, wall time or replay speed.
// Keep fine local details and the terrain horizon. Protect at least
// 300 m of fully visible foreground before a shorter range fades.
inline float reachScale(int band,float scale){
    if(band==0||band>=8)return 1.f;
    float floorScale=band==7?.99f:band==6?.76f:band==2?.66f:0.f;
    return scale>floorScale?scale:floorScale;
}
inline float arrival(int band,float range2,float scale=1.f){
    if(band==0||band==15)return 1.f;
    float end=band==1?2740.f:band==2?715.f:band==3?3320.f:
              band==4?2420.f:band==5?930.f:band==6?620.f:
              band==7?470.f:band==8?390.f:band==9?300.f:
              band==10?240.f:band==11?180.f:band==12?125.f:band==13?85.f:54.f;
    end*=reachScale(band,scale);
    float k=range2/(end*end);
    return ease((1.f-k)*(band==1?2.95f:band==3?2.02f:1.74f));
}
inline float promotion(float d2){return ease((d2-2050.f*2050.f)/(2705.f*2705.f-2050.f*2050.f));}
inline float riseToFar(unsigned int target){return (float(target&8191u)-4096.f)*(1.f/32.f);}
inline float farLight(unsigned int target,float sx,float sy,float sz,bool day){
    if(!day)return float(target>>25)*(2.f/127.f);
    float x=float((target>>13)&63u)*(2.f/63.f)-1.f;
    float y=float((target>>19)&63u)*(2.f/63.f)-1.f;
    float z=sqrt(cap(1.f-x*x-y*y));
    return 1.07f+.65f*ease(sz*6.f)*(x*sx+y*sy+(z-1.f)*sz);
}
// The packed static flag 8 expands to the CPU fine-line material.
// Share the discriminator between vertex expansion and pixel coverage.
inline float lineTag(){return 1.125f;}
// Box filter a projected cylinder against one pixel, in screen units.
// x is in [0,1] across a ribbon widened by half a pixel on each side.
inline float lineCoverage(float x,float radiusPixels) {
    float d=abs(x*2.f-1.f)*(radiusPixels+.5f);
    float cut=radiusPixels+.5f-d;
    return cap(cut<2.f*radiusPixels?cut:2.f*radiusPixels);
}
// Use the unbent projection for visibility. Motion still displaces and lights
// the vertices, but cannot switch a whole sheet on and off in a gust.
// Keep the two-sided elevation views and the one-sided overhead view.
inline float crownView(float projection,float d2,bool overhead,bool spray=false) {
    float d=sqrt(d2+.0001f);
    float farMix=ease((d-1050.f)*(1.f/700.f));
    float facing=overhead?-.65f*projection:abs(projection);
    // The sparse outer sprays have less structure than the two main
    // projections. Suppress them sooner when their apparent width collapses.
    float centre=spray?.625f:overhead?.406f+.119f*farMix:.363f+.189f*farMix;
    float halfBand=spray?.213f:overhead?.168f-.047f*farMix:.192f-.074f*farMix;
    return cap(.5f+(facing/d-centre)*(.5f/halfBand));
}

// Leaf clusters peel away at different incidences. Use only the plant's
// UV and premultiplied atlas sample, so each cluster travels with its branch.
// No time seed, screen-space noise, or dependence on the surrounding pixels.
inline float crownRipple(float x) {
    float a=abs(2.f*(x-floor(x))-1.f);
    return a*a*(3.f-2.f*a)-.5f;
}
inline float crownCoverage(float view,float u,float v,float alpha,float green) {
    if(view<=0.f||alpha<=.043f)return 0.f;
    // Preserve the small gaps between leaves, including the thin outer
    // twigs. Keep dense interior texels solid to support early depth tests.
    float edge=ease((alpha-.043f)*1.105f);
    if(view>=1.f)return edge;
    float x=u*8.f,y=v*8.f;
    float dx=x-floor(x)-.5f,dy=y-floor(y)-.5f;
    float lobes=.225f*crownRipple(4.3f*x+2.1f*y)+.182f*crownRipple(7.6f*y-3.15f*x)
               +.10f*crownRipple(12.7f*x+10.8f*y);
    float rank=.49f+lobes+.62f*(dx*dx+dy*dy-.11f)+.40f*(.33f-green/alpha)+.15f*(1.f-alpha);
    rank=.165f+.67f*cap((rank-.165f)*(1.f/.67f));
    return edge*ease(.5f+3.1f*(view-rank));
}

struct Breeze {
    float east,north,load,travel;
    float turbulence,mist,clearPort,clearNose;
    float bottom,top,falloff,extinction;
    float lightX,lightY,lightZ,lightPulse;
    float springCover,stubble,dormant,wetGround;
};
// Shared materials for the close survey. r stores distance to water in
// 2 m cells, with the sign change halfway between adjacent sample centres.
// Angular attenuation is evaluated before cloud shading and aerial haze.
struct ReachColour{float r,g,b;};
// Wind is sampled in a frame carried with the air. The slower, broad
// crests travel across several parcels at once. Each field responds to
// the same crest according to its growth and local upwind protection.
inline float turfPatch(float x,float y);
// Positive distance runs downwind. The steep side faces the direction
// of travel. The longer wake recovers gradually behind each front.
inline float grassPulse(float t){
    return ease(t*1.12f)*(1.f-ease((t-.88f)*8.333333f));
}
inline float gustFront(Breeze b,float x,float y){
    if(b.load<=0.f)return 0.f;
    float a=b.east*x+b.north*y-b.travel,c=b.north*x-b.east*y;
    // Coherent 115–190 m sheets break into roughly 24–70 m fronts as
    // mixing increases. Wavelength is fixed in the advected frame, so
    // the crests do not slip or change speed at a parcel boundary.
    float k=cap(b.turbulence);
    float g=turfPatch(.0031f*a,.0046f*c);
    float bend=(3.4f+5.6f*k)*sin(.034f*c+.015f*a)+2.f*sin(.097f*c-.023f*a);
    float broad=(a+bend+36.f*g)*(.0052f+.0034f*k);
    float shortWave=(a+.70f*bend+2.9f*sin(.048f*a+.081f*c))*(.014f+.023f*k);
    float exchange=ease((g-.76f+1.17f*k)*1.44f);
    float crest=grassPulse(broad-floor(broad)),ripple=grassPulse(shortWave-floor(shortWave));
    float patch=turfPatch(.009f*a,.013f*c);
    return b.load*(.49f+.68f*k)*ease((patch-.23f)*2.46f)*
           ((1.f-exchange)*(crest-.44f)+exchange*(ripple-.39f));
}
// Long uncut stands carry travelling highlights. Most low grass stays quiet.
inline float standResponse(float x,float y){
    return ease((turfPatch(.0041f*x+.0018f*y,.0046f*y-.0019f*x)-.46f)*4.6f);
}
inline float windPatch(Breeze b,float x,float y);
inline float turfPatch(float x,float y);
inline ReachColour pastureLight(Breeze b,ReachColour soil,float x,float y,float d,float foot,
             float tag,float edge,float bank,float path,float blocker,float shade,
             float fine,float broad,float outside,float relief=0.f){
    int kind=int(tag)/32;
    if(!kind||outside<.001f||path>=59.f||bank<141.f||blocker>14.f||d>=2580.f)return soil;
    float edgeMix=ease((edge-.32f)*.36f);
    float weight=outside*edgeMix*ease((2580.f-d)/970.f)*ease((59.f-path)/57.f)
                 *ease((bank-141.f)/20.f)*ease((14.f-blocker)/11.f);
    if(weight<.002f)return soil;
    // The blue channel is zero on legacy pages without a third plane.
    // Match the sub-metre pairs to the same 18 / 24 / 30 m passes as
    // the 2 m modulation layer throughout the XC extension and plateau.
    float zone=relief>1.f?1.f:0.f;
    float angle=(tag-32.f*kind)*.09817477f;
    float cs=cos(angle),sn=sin(angle);
    float along=x*cs+y*sn,crossing=y*cs-x*sn;
    float tram=crossing+1.12f*sin(.006f*x+.004f*y);
    float medium=ease((4.2f-foot)/2.3f),nearby=ease((1.48f-foot)*1.04f);
    float interior=ease((edge-5.f)*.14f);
    float roll=sin(.67f*tram+.78f*broad);
    float dry=.061f*(broad-.5f)+.033f*(fine-.5f);
    float k=1.f,green=0.f,straw=0.f;
    float growth=(kind==2||kind==3)?standResponse(x,y)*(kind==2?.82f:1.f):0.f;
    if(kind==2||kind==1){
        float patch=turfPatch(.084f*x+.028f*y,.065f*y-.047f*x);
        green=(kind==2?.087f:.046f)+.046f*(patch-.5f);
        k+=medium*(.145f*(patch-.5f)+dry);
        if(nearby>.001f)k+=nearby*.154f*(turfPatch(.315f*x,.379f*y)-.5f);
    }else if(kind==3||kind==4){
        // Standing barley and cut stubble. Break rows into shorter
        // turns at the headland, with a wheel pass around the perimeter.
        float stripe=sin(.26179939f*tram+.54f*broad);
        float tramPair=ease((.143f-abs(abs(sin(.13089969f*tram))-.122f))/.095f);
        float turn=ease(1.f-abs(edge-5.65f)*.73f);
        float rows=.051f*stripe+.042f*roll*medium-.145f*tramPair*nearby;
        if(foot<.65f)rows+=.054f*ease((.65f-foot)*2.1f)*sin(5.24f*tram+fine);
        if(zone>.001f){
            float spacing=18.f+6.f*float((int(tag)*5+2)%3);
            float track=abs(tram-spacing*floor(tram/spacing+.5f));
            float width=.14f+foot*.47f;
            float tyre=ease((width+.2f-abs(track-.913f))/(.078f+width));
            float hair=nearby*ease((.535f-foot)*3.1f)*sin(9.14f*tram+.4f*fine);
            float clear=interior*ease((2.55f-foot)*.64f);
            float local=clear*(.023f*hair-.22f*tyre*cap(.325f/width))+.012f*medium*roll;
            rows=rows*(1.f-zone)+zone*local;
            turn*=1.f-zone*.68f;
        }
        k+=rows*interior-.083f*turn*nearby+dry;
        straw=kind==4?.31f:.077f;
        green=.082f*(1.f-interior);
    }else if(kind==5){
        // Windrows run down the parcel with turned ends and offset rakes.
        float row=sin(.476f*tram+.72f*sin(.046f*along)+.35f*fine);
        float windrow=ease((row-.76f)*5.f);
        k+=interior*medium*(.054f*roll+.166f*windrow-.076f*ease((row-.48f)*4.f))+dry;
        straw=.183f+.065f*windrow*medium;
    }else{
        // Broad row shade survives the last individual vine or crown.
        float period=kind==6?3.25f:6.4f;
        float row=abs(sin(3.14159265f*crossing/period));
        float line=ease((.76f-row)*2.5f)*ease((period*.85f-foot)*.75f)*interior;
        if(kind==7)line*=.6f+.4f*cos(.9817477f*along);
        k-=.255f*line;green=.067f+.104f*line;
    }
    // Moisture retention at the edge of the crop and elongated lodging
    // patches in standing grain. Sample in row coordinates to stop the
    // grain running across pasture boundaries or through lanes.
    if((kind==2||kind==3||kind==4)&&foot<5.1f){
        float zoneFade=ease((5.1f-foot)*.37f);
        float vigour=turfPatch(.0121f*along+.0071f*crossing,.039f*crossing);
        float lift=turfPatch(.049f*along-.096f*crossing,.018f*along+.19f*crossing);
        float margin=ease((12.f-edge)*.129f)*(.36f+.64f*vigour);
        float damp=ease((vigour-.21f)*1.53f)*(.21f+.66f*b.wetGround+.18f*b.springCover);
        float turn=(.46f+.54f*medium)*(lift-.5f);
        green+=zoneFade*(margin*.095f+damp*.068f);
        k+=zoneFade*(.061f*turn-.071f*damp-.05f*margin+.025f);
        if(kind==3){
            float fall=ease((vigour+.21f*lift-.841f)*5.6f)*growth*interior;
            k+=zoneFade*fall*(.047f+.064f*turn-.061f*b.wetGround);
            straw+=zoneFade*fall*(.057f+.143f*b.stubble);
        }
    }
    if(b.load>.001f&&growth>.05f){
        float sheen=.154f*gustFront(b,x,y)+.062f*medium*windPatch(b,x,y);
        k+=growth*sheen*(.83f+.42f*fine)*(1.f-.53f*shade);
    }
    if(zone>.001f){
        k+=zone*(relief-128.f)*.00455f*ease((4.5f-foot)/2.9f);
        if(kind==3||kind==4)straw+=zone*(.077f*b.stubble-.052f*b.springCover);
        green+=zone*(.022f*b.springCover-.058f*b.dormant);
    }
    float m=.46f*soil.r+.54f*soil.g;
    float r=soil.r+straw*(1.27f*m-soil.r)+green*(.66f*m-soil.r);
    float g=soil.g+straw*(1.06f*m-soil.g)+green*(1.18f*m-soil.g);
    float blue=soil.b+straw*(.63f*m-soil.b)+green*(.45f*m-soil.b);
    return {soil.r+weight*(r*k-soil.r),soil.g+weight*(g*k-soil.g),soil.b+weight*(blue*k-soil.b)};
}
inline ReachColour reachLight(Breeze breeze,float x,float y,float d,float footprint,
    float vx,float vy,float vz,float sx,float sy,float sz,
    float r,float g,float b,float bank,float path,float code,float shade,float reflection,
    float fine,float broad,float glint,float outside,float parcel=0.f,float drill=1.f){
    float fade=ease((2690.f-d)/690.f);
    float line=(bank-128.f)*.25f;
    float under=ease((code-3.f)*.58f);
    float type=code>=4.f?code-4.f:code;
    float tidal=ease(type)*ease(3.f-type);
    float drains=ease(type-2.f);
    float noise=(broad-.5f)*1.4f+(fine-.5f)*.62f;
    float screen=.82f+.63f*footprint;
    float e=line+noise*2.24f;
    float wet=ease(.5f-e/(1.9f*screen));
    float alluvium=ease(type-1.f)*ease(3.f-type);
    float exposed=cap(ease((7.f+noise*4.f-abs(e))/5.f)+alluvium);
    float deep=ease((-e-.2f)*.079f);
    float open=outside*ease((d-70.f)/750.f);
    // Infer a drill run parallel to the long side of this mapped field.
    // The lines, turns and tramline spacing are an artistic interpretation.
    float gain=1.f;
    if(parcel<.5f && outside>0.f && code>.02f && code<.99f && d<1570.f && footprint<3.f && path<1.f && e>14.f){
        float crop=cap((g-b-.032f)*7.f)*cap((r-.18f)*7.f);
        float theta=.10134170f*(floor(32.f*code+.5f)-1.f);
        float crossRows=-x*sin(theta)+y*cos(theta)+1.17f*sin(.006f*x+.004f*y);
        float pair=abs(sin(.13089969f*crossRows));
        float tyre=ease((.096f-abs(pair-.124f))/.075f)*ease((1.75f-footprint)*.86f);
        float band=.041f*sin(.26179939f*crossRows+.58f*broad)+.026f*sin(crossRows*1.0472f);
        gain+=drill*outside*crop*(band-.115f*tyre)*ease((1570.f-d)/620.f)*ease((3.f-footprint)*.5f);
    }
    float red=r*gain,green=g*gain,blue=b*gain;
    if(outside>0.f&&path>1.f){
        float mown=1.f-ease(abs(path-44.f)*.35f);
        float coverage=ease((path-3.f)/109.f)*outside*(1.f-mown);
        float turf=mown*outside*.37f;
        red+=turf*(.501f+.047f*noise-red);
        green+=turf*(.588f+.058f*noise-green);
        blue+=turf*(.334f+.06f*noise-blue);
        float road=ease((path-96.f)*.019f);
        float rail=.46f*ease((path-72.f)*.04f)*(1.f-ease((path-105.f)*.04f));
        float L=.431f+.084f*noise+.065f*(green-.44f)+.014f*open;
        // The pedestrian street on both sides of Cliffe Bridge is paved in a warm brick.
        float brick=ease((110.f-abs(x-39942.f))*.067f)*ease((7.f-abs(y-2226.f-(x-39942.f)*(x>39942.f?.143f:.036f)))*.65f);
        red+=coverage*(L+.098f*(1.f-road)-.178f*rail+.156f*brick-red);
        green+=coverage*(L+.06f*(1.f-road)-.184f*rail-green);
        blue+=coverage*(L-.019f-.055f*(1.f-road)-.124f*rail-.073f*brick-blue);
    }
    // Grass bank, damp cut and a narrow dark wetting line. The foreshore
    // keeps the wider, warm-grey colour of exposed sand and suspended mud.
    if(drains>.5f)exposed*=.24f;
    if(exposed>0.f){
        float top=ease((e-1.25f+noise*1.55f)*.48f);
        top*=1.f-.77f*ease(type-1.f)*tidal;
        float wash=.11f*noise-.067f*ease(1.35f-abs(e))+
                   alluvium*(.036f*sin(.59f*x-.23f*y+8.f*broad)+.057f*ease(e*.125f));
        float f=exposed*(1.f-.8f*ease((path-18.f)/96.f));
        red+=f*(.351f+.065f*tidal+wash-top*.079f-red);
        green+=f*(.303f+.059f*tidal+wash+top*.051f-green);
        blue+=f*(.225f+.046f*tidal+wash-top*.065f-blue);
    }
    if(wet>0.f){
        // Ripple slopes travel with the same world wind as trees and smoke.
        // A widening pixel integrates the finer ripples before specular light.
        float motion=breeze.travel*.032f;
        float along=x*breeze.east+y*breeze.north;
        float across=x*breeze.north-y*breeze.east;
        float bend=3.4f*(fine-.5f)+1.86f*sin(.217f*across+.085f*along+4.2f*broad);
        float ripple=.34f*sin(along*1.45f-motion*2.7f+bend)+
                     .28f*sin(2.27f*along+.61f*across-motion*3.2f+2.8f*bend)+
                     .19f*sin(4.8f*along+.69f*motion+9.6f*glint)*ease((1.35f-footprint)*1.61f);
        float fineWeight=ease((2.9f-footprint)*.57f);
        float response=(.025f+.044f*cap(breeze.load))*fineWeight;
        float u=(ripple+1.34f*(glint-.5f))*response;
        float v=(.23f*sin(.86f*across+motion+.51f*along-bend)+fine-.5f+.41f*(glint-.5f))*response;
        float nx=u*breeze.east+v*breeze.north,ny=u*breeze.north-v*breeze.east;
        float elevation=cap(-vz-vx*nx-vy*ny);
        float grazing=1.f-elevation, fresnel=.148f+.74f*grazing*grazing*grazing;
        float sky=fresnel*(1.f-.86f*reflection);
        float hx=sx-vx,hy=sy-vy,hz=sz-vz;
        float norm=1.f/sqrt(.0001f+hx*hx+hy*hy+hz*hz);
        float a=hx*norm-nx,c=hy*norm-ny;
        float specular=exp(-(a*a+c*c)/( .0027f+.008f*cap(breeze.load)+.009f*(1.f-fineWeight)));
        float shine=specular*(.42f+.46f*fineWeight)*cap(sz*4.f)*(1.f-reflection);
        float swash=.011f*sin(.056f*x+.083f*y+1.2f*broad)+.019f*noise+.017f*ripple*fineWeight;
        float ocean=tidal*ease((-y-2500.f)/6500.f)*ease((-line-10.f)*.07f);
        float mud=tidal*(1.f-ocean);
        float bottom=.046f*(1.f-deep);
        float wr=.15f+.102f*mud+bottom-.032f*ocean;
        float wg=.255f+.054f*mud+bottom+.054f*ocean;
        float wb=.241f+.04f*mud+.121f*ocean;
        float transmission=1.f-fresnel;
        float shoreShade=1.f-.142f*exposed-.215f*reflection-.19f*drains;
        float rr=(wr*transmission+.69f*sky+.113f*fresnel*reflection+swash+shine)*shoreShade;
        float gg=(wg*transmission+.773f*sky+.177f*fresnel*reflection+swash+shine*.948f)*shoreShade;
        float bb=(wb*transmission+.84f*sky+.109f*fresnel*reflection+swash+shine*.817f)*shoreShade;
        red+=wet*(rr-red);green+=wet*(gg-green);blue+=wet*(bb-blue);
    }
    float occ=cap(under*.40f+shade*(.428f-.064f*wet));
    return {r+(red*(1.f-occ)-r)*fade,g+(green*(1.f-.916f*occ)-g)*fade,b+(blue*(1.f-.79f*occ)-b)*fade};
}

struct Bend {float x,y,shade;};
inline Bend bend(Breeze b,float x,float y,float lever,float d2) {
    if(b.load==0.f||lever<=0.f||d2>=810000.f)return {0.f,0.f,1.f};
    // A gust travels through a stand. Shorter waves cross that gust and
    // move the side sprays differently from the leader. Adjacent cards
    // sample a continuous field, including at both levels of detail.
    float along=x*b.east+y*b.north,across=x*b.north-y*b.east;
    float run=along-b.travel;
    float broad=sin(.086f*run+.029f*across+.9f*sin(.023f*run-.041f*across));
    float pulse=sin(.161f*along-.235f*b.travel-.094f*across+.82f*broad);
    float twitch=sin(.328f*run+.184f*across-.127f*b.travel+.061f*lever);
    float exposure=b.load*ease((810000.f-d2)/690000.f);
    float lean=.028f+.019f*broad+.012f*pulse+.005f*twitch;
    float lateral=.007f*pulse-.0055f*twitch+.003f*broad;
    float length=lever*exposure;
    return {length*(b.east*lean+b.north*lateral),
            length*(b.north*lean-b.east*lateral),
            1.f+exposure*(.032f*twitch+.019f*pulse)};
}

// The A channel of the in-memory cultivation grid carries cover height in
// eighths of a metre. Three upwind samples give a visual shelter estimate.
// A low hedge matters nearby. A tall stand matters further into the field.
// This has no effect on the weather solver or structural load.
inline float fieldExposure(float h6,float h14,float h29){
    float a=ease(h6*.32f),b=.78f*ease(h14*.17f),c=.57f*ease(h29*.09f);
    return .28f+.72f*(1.f-a)*(1.f-b)*(1.f-c);
}

// Small sunlight response from the cross-slope of a ridged crop bed.
// World coordinates and flight time are common to ground shading and tufts.
inline float windPatch(Breeze b,float x,float y){
    if(b.load<=0.f)return 0.f;
    float along=x*b.east+y*b.north-b.travel;
    float crosswind=x*b.north-y*b.east;
    float phase=.039f*along+.052f*sin(.18f*crosswind+.03f*along)+.12f*sin(.096f*crosswind);
    float grain=sin(.65f*along-.17f*crosswind);
    return b.load*(.46f*(grassPulse(phase-floor(phase))-.39f)+.073f*grain)+.66f*gustFront(b,x,y);
}
// Repeatable value noise at ground coordinates. A separate seed for
// each integer point keeps the CPU and Metal passes in registration.
inline float turfKey(int x,int y){
    unsigned k=unsigned(x)*0xa83a44afu+unsigned(y)*0x68bc21ebu+0x239ed832u;
    k^=k>>16;k*=0x7feb352du;k^=k>>15;
    return float(k>>8)*(1.f/16777216.f);
}
inline float turfPatch(float x,float y){
    int i=int(floor(x)),j=int(floor(y));
    float f=ease(x-i),g=ease(y-j);
    return (1.f-g)*((1.f-f)*turfKey(i,j)+f*turfKey(i+1,j))+
           g*((1.f-f)*turfKey(i,j+1)+f*turfKey(i+1,j+1));
}
// One gently curved drill pattern shared by the surface and the actual
// roots. The phase is in rows. Keep the coarser, parcel-specific wheel
// tracks and headland turns already visible in the aerial colour map.
inline float drillPhase(float across,float along){
    return 4.f*across+.83f*sin(.061f*along+.017f*across);
}
// Use the same distance and screen footprint limits in both renderers.
// A slant range is only an upper bound. Oblique views run out of pixels
// sooner, especially when looking across the drill rows.
inline float fieldReach(){return 675.f;}
inline float fineReach(){return 178.f;}
// Binary-exact moving vertex tag. The third normal slot carries coverage.
inline float stalkTag(){return 1.015625f;}
// Rail chairs, sleepers and shoulders receive shadows from the rolling
// stock above them. Keep the track out of the dynamic caster atlas.
inline float trackTag(){return 1.08203125f;}
// Rolled turf and line paint take the players’ shadows.
inline float pitchTag(){return 1.01953125f;}
inline float rowFootprint(float major,float forward){
    // Project the elongated ground footprint onto the cross-drill axis.
    // forward is the component of the unit viewing ray parallel to rows.
    // Use a lower bound as the drill lines themselves bend and ripple.
    float cross2=1.f-forward*forward;
    return major*sqrt(cross2<.16f?.16f:cross2);
}
inline float fieldRelief(Breeze b,float x,float y,float d,float footprint,
                         float bearing,float treatment,float mask,float fleck,
                         float rayEast=0.f,float rayNorth=0.f){
    if(mask<.025f||d>=fieldReach()||footprint>=4.f)return 0.f;
    bool standing=treatment>180.f;
    bool grass=treatment>45.f&&treatment<100.f;
    float rough=grass?cap((treatment-64.f)/35.f):0.f;
    float growth=(standing?1.f:grass?.07f+.78f*rough:0.f)*standResponse(x,y);
    float ripple=windPatch(b,x,y)*growth;
    float detail=ripple*(.093f+.055f*(fleck-.5f))+.063f*growth*gustFront(b,x,y);
    if(bearing>.5f){
        float angle=(bearing-1.f)*.01241736f;
        float u=sin(angle),v=cos(angle);
        float across=u*x+v*y,along=v*x-u*y;
        float sx=.7874f*u-.4843f*v;
        float phase=drillPhase(across,along);
        float drift=phase+.57f*(fleck-.5f);
        float span=rowFootprint(footprint,v*rayEast-u*rayNorth);
        float roll=sin(drift*.590f+.45f*ripple)*ease((1.18f-span)*1.36f);
        float fine=sin(drift*2.60f+.72f*ripple)*ease((.29f-span)*5.3f);
        // Subdue regular tract-wide stripes, particularly as the field
        // comes into view. Irregular lodging still shows between passes.
        float pitch=.054f+.024f*ease((375.f-d)/230.f);
        float slope=pitch*roll+.061f*fine;
        if(span<.125f){
            float t=6.283185f*phase+1.36f*ripple;
            float groove=.052f*cos(t)+.083f*sx*sin(t);
            slope+=groove*ease((.125f-span)*12.f);
        }
        detail+=slope*(.45f+.73f*abs(sx))*(treatment<45.f?.47f:1.f);
        if(standing){
            // Irregular stands flattened by weather, following the run
            // of the crop. Flatter ears catch less transient light.
            float lean=turfPatch(.178f*across,.069f*along);
            detail=detail*(.59f+.66f*lean)+.105f*(lean-.5f);
        }
    }else if(grass){
        // Close grazing, longer tufts and low tussocks. Two independent
        // bands fade before their wavelength falls below a pixel.
        float tuft=turfPatch(.367f*x+.213f*y,.367f*y-.213f*x);
        float relief=.185f*(tuft-.5f)*ease((2.1f-footprint)*.83f);
        if(footprint<.71f){
            float point=turfPatch(1.62f*x+.21f*ripple,1.34f*y-.137f*ripple);
            relief+=.24f*(point-.5f)*ease((.71f-footprint)*2.3f);
        }
        // The low stands are still visible where individual tufts have
        // dropped below a pixel. Retain their uneven spread on rough turf.
        float patch=turfPatch(.113f*x+.047f*y,.125f*y-.087f*x);
        relief+=.10f*(patch-.5f)*(.45f+.55f*rough);
        detail+=relief*(.53f+.76f*rough)+ripple*(tuft-.5f)*.14f;
    }
    return mask*detail*ease((fieldReach()-d)/325.f)*ease((4.f-footprint)*.47f);
}

// The atlas has four tiles across. A bilinear tap needs a half-texel
// guard in the *coarser* mip, including at fractional LOD. Keep the
// interior registration fixed as the observer moves.
inline float tilePoint(float t,float fullAtlasTexelsPerSample){
    float edge=(4.f/2048.f)*fullAtlasTexelsPerSample;
    float q=t-floor(t);
    return q<edge?edge:(q>1.f-edge?1.f-edge:q);
}

// Integrate a stripe across one pixel, in road half-widths. Unlike
// distance alone, the projected road coordinates include bank and slope.
inline float linePaint(float d,float halfWidth,float across){
    across=across<.003f?.003f:across;
    return cap(.5f+(halfWidth-d)/across)-cap(.5f+(-halfWidth-d)/across);
}
// Integral of a repeating white dash. Coordinates are nine-metre periods.
inline float dashIntegral(float t){
    float whole=floor(t);
    return whole*.292f+.292f*cap((t-whole-.354f)/.292f);
}
inline float dashPaint(float run,float along){
    if(along>=1.f)return .292f;
    along=along<.018f?.018f:along;
    float p=run-floor(run);
    return cap((dashIntegral(p+.5f*along)-dashIntegral(p-.5f*along))/along);
}
// The terrain colour already contains tree and building shadows. Carry
// them through the surface treatment, with a stronger sky floor on blue.
// Codes 0..4 are the carriageway, 5..9 are verges, walks and entrances.
struct Paving {float r,g,b,opacity;};
inline float turfLight(float day,float band,float stain){
    return day*(1.f+.49f*(band-.5f)+.14f*(stain-.5f));
}
// 600 x 600 mm flags on club terraces. Weight mortar by its projected
// coverage and lose the small differences in stone tone beyond a few pixels.
inline float apronStone(float u,float v,float du,float dv,float grain,float patch){
    float i=floor(u/.6f),j=floor(v/.6f);
    float edgeU=abs(u-.6f*floor(u/.6f+.5f)),edgeV=abs(v-.6f*floor(v/.6f+.5f));
    float seams=cap(linePaint(edgeU,.008f,du)+linePaint(edgeV,.008f,dv));
    float read=ease((.58f-du-dv)*2.26f);
    float joints=1.f-.437f*seams*read;
    float tone=1.f+read*.176f*(turfKey(int(i),int(j))-.5f);
    float shade=.681f+.198f*ease(v*2.86f)+.121f*ease((v-1.84f)*.787f);
    float grit=1.f+.29f*(patch-.5f)+.39f*(grain-.5f);
    return joints*tone*shade*grit;
}
inline Paving street(float lateral,float run,float type,float across,float along,
                     float light,float fleck,float stain,float band,float r,float g,float b,
                     float spring=0.f,float stubble=0.f,float dormant=0.f,float dampness=0.f){
    // Static vertices keep only an integral material ID. Decode the
    // four-lane road into the asphalt family after unpacking.
    if(type==32.f)type=13.25f;
    bool narrowGauge=type>32.5f&&type<39.5f;
    int trackProfile=narrowGauge?int(floor(type-31.5f)):0;
    if(narrowGauge)type=12.f;
    float u=abs(lateral),grain=fleck-.5f,cloud=stain-.5f;
    float near=ease((.52f-across)*2.8f);
    float shade=ease((.363f-light)*4.55f);
    float gain=1.f+.18f*grain+.17f*cloud;
    float alpha=1.f;
    // Pavement sub-surfaces share the road material and canopy light.
    // Reserve lateral 8..9 for a kerb cap, 10..11 for its front and
    // 12 for stencilled paint. Normal pavement coordinates stay near 0..1.
    if(type>24.5f){
        // Thin surveyed drains. Carry a soft reed and silt shadow through
        // the saddles of the 2 m texture, preserving the original reflections.
        float shadeBank=grain+.55f*cloud+.22f*(band-.5f);
        float core=ease((.72f-u+.21f*shadeBank)*2.22f);
        float grit=ease((.22f+shadeBank)*1.8f);
        gain+=.23f*grain+.21f*cloud-.14f*core;
        r+=.039f*grit-.041f*core;
        g+=.034f*grit-.035f*core;
        b+=.061f*core;
        alpha=ease((1.01f-u+.143f*grain)*2.13f)*(.55f+.26f*run);
    }else
    if(type>21.5f){
        // A narrow root shadow with broken straw along its sheltered lip.
        // Match local field brightness. Fade before the buried edge so
        // the underlying grass, soil texture and sunlight remain visible.
        bool wet=type>22.5f&&type<23.5f;
        bool trail=type>23.5f;
        float weather=grain+.52f*cloud+.31f*(band-.5f);
        float side=lateral+.24f*weather;
        float crest=ease((.39f-abs(side-.08f))*2.57f);
        float cut=ease((.38f-side)*1.23f)*ease((weather+.39f)*1.78f);
        float density=ease((.76f-u+.27f*weather)*1.61f);
        float straw=ease((weather-.085f)*2.92f)*ease((.36f-across)*3.8f);
        float local=cap((light-.22f)*1.96f);
        gain+=.34f*grain+.23f*cloud+.14f*(band-.5f)+.094f*crest-.061f*u;
        gain+=.118f*straw-(wet?.137f:.063f)*cut+.28f*(local-.48f);
        r+=(trail?.043f:.024f)*cut+.036f*straw;
        g-=.028f*cut-.016f*straw;
        b+=.017f*cut-.013f*straw;
        alpha=density*(.46f+.13f*weather)*cap(run);
    }else
    if(type>19.5f){
        // The integral part of half a run identifies both land use and
        // parcel bearing. Its remaining unit is interpolated edge cover.
        // Keep the field constant on all three corners of a triangle.
        float code=floor((run+.32f)*.5f);
        int crop=int(code)/32;
        bool tilled=type<20.5f,grainField=crop==3,cut=crop==4,hay=crop==5;
        float fresh=cap(spring*(1.f-dormant));
        float dry=cap(.08f+.65f*stubble+.45f*dormant+.18f*(cut||hay?1.f:0.f)-.38f*fresh);
        float moist=cap(.82f*dampness+.18f*fresh);
        float vigour=cap(run-2.f*code);
        // Use the same phase as the cultivation plane in bake/tone.py.
        // The 2 m observations set the broad mark. Narrow wheel edges
        // and the straw caught between them disappear below a pixel.
        float phase=sin(59.187f*code);
        float ridge=band-.5f;
        float mottled=.91f*grain+.54f*cloud+.29f*ridge;
        float rim=lateral-.16f*grain-.15f*cloud;
        float taper=(tilled?5.49f:hay?4.33f:crop==1?3.98f:5.56f)+.53f*phase+.86f*cloud;
        float rough=ease((rim-.43f)*.58f)*ease((taper-rim)*.67f);
        float centre=2.58f+.36f*phase+.48f*ridge;
        float lip=ease((.58f+mottled-.36f*abs(rim-centre))*1.68f);
        float open=ease((.51f-mottled)*1.32f);
        float litter=ease((.24f+mottled)*2.59f)*ease((.45f-across)*3.f);
        float width=abs(rim-taper+.88f+.23f*grain);
        float swath=linePaint(width,hay?.26f:.123f,.204f+across);
        float straw=cap((.12f+.47f*dry+.13f*litter)*lip+(hay?.73f:cut?.44f:.16f)*swath);
        float green=cap((.14f+.36f*fresh+.25f*moist-.24f*dry)*lip+.16f*rough);
        gain+=.39f*grain+.24f*cloud+.22f*ridge+.087f*lip;
        gain+=.084f*straw-.139f*moist*open-.081f*dormant;
        r+=.128f*straw-.099f*green+.052f*dormant;
        g+=.056f*green+.035f*straw-.067f*dormant;
        b+=.035f*moist-.029f*green+.021f*straw;
        alpha=(.34f+.30f*lip+.11f*swath)*rough;
        if(tilled){
            float axle=abs(rim-6.43f-.99f*phase-.19f*ridge);
            float tyre=linePaint(abs(axle-.913f),.159f+.049f*moist,.101f+across);
            float wear=ease((2.01f-axle)*1.11f);
            float soil=cap(.47f*wear+.57f*tyre);
            float reveal=ease((vigour-.19f)*2.34f);
            float crown=ease((.72f-axle)*1.92f)*litter;
            r+=(.083f+.072f*dry-.049f*moist)*soil+.055f*dry*crown;
            g-=(.029f+.024f*moist)*soil;
            b+=.028f*soil;
            gain-=(.085f+.064f*moist)*wear+(.176f+.122f*moist)*tyre;
            gain+=(grainField?.021f:.075f)*crown;
            alpha+=(.119f*wear+.456f*tyre+.086f*crown)*reveal;
        }else if(hay){
            // Pale broken rake line with a darker sheltered side.
            float curl=abs(rim-centre-.96f-.38f*cloud);
            float rake=linePaint(curl,.177f+.058f*litter,.21f+across);
            r+=.125f*rake;g+=.062f*rake;
            gain+=.13f*rake-.092f*swath;
            alpha+=.295f*rake*dry;
        }
        alpha=cap(alpha*vigour*ease(((tilled?8.74f:5.55f)-lateral)*1.82f));
    }else
    if(type>15.5f&&type<19.5f){
        // Field wear is a signed weight sampled across the trail at
        // each ground vertex. Positive is standing crop, negative is
        // cut ground. A separate range marks faint, screened lines.
        bool pair=type<16.5f,paved=type>18.5f,loose=type>17.5f&&!paved;
        bool faint=run>1.5f;
        float plot=faint?run-3.f:run;
        float growing=cap(plot),cut=cap(-plot),crop=growing+cut;
        float patch=band-.5f;
        float drift=cloud*.072f+patch*.056f+grain*.039f;
        float slip=(faint?.125f:.039f)*(patch-cloud);
        float lane=abs(lateral+slip);
        float axis=pair?abs(lane-.350f-drift):(lane+(paved?.15f:1.f)*drift);
        // Let shallow worn sections break up, keeping a lighter scuff
        // between the bare prints even across a half-grown field.
        float scar=cap(.67f+.92f*patch-.85f*cloud+.51f*grain);
        float broken=faint?ease((.85f-scar)*1.55f):.0f;
        float radius=pair?.106f:paved?.70f:loose?.445f:.325f;
        float blur=pair?.047f:paved?.029f:loose?.086f:.121f;
        float width=radius+(paved?.025f:pair?.127f:.32f)*(grain+.49f*cloud);
        width*=1.f-.42f*broken;
        width=width<.05f?.05f:width;
        float tread=linePaint(axis,width,across+2.f*blur);
        float rim=cap(linePaint(axis,width+blur+.064f,across+.163f)-tread);
        float reach=1.f+(paved?0.f:.18f)*(grain+cloud-.49f);
        float margin=ease((reach-u)*(paved?3.75f:2.73f))*ease((1.f-u)*8.f);
        float turf=ease((lane-(paved?.52f:.322f)+grain*.32f+cloud*.19f)*4.17f);
        if(pair)turf+=.94f*ease((.308f-lane+grain*.173f)*5.25f);
        float grass=cap(.159f+.91f*turf+.55f*patch-.53f*cloud);
        float worn=cap(tread+.54f*rim);
        float green=grass*(1.f-worn);
        float lip=near*linePaint(abs(axis-width-.026f),.019f,across+.067f);
        float straw=cap((grain+.51f*cloud+.34f*patch-.083f)*4.7f);
        float edge=near*linePaint(abs(axis-width-.179f),.108f,across+.12f);
        float brokenStraw=crop*edge*straw;
        gain+=grain*(paved?.15f:loose?.72f:.55f)+.245f*cloud+.22f*patch
              -.15f*rim+.055f*tread-.16f*lip+.11f*brokenStraw;
        // Crushed ears lie on the lip. In stubble, straw and scattered
        // clods remain visible through warm, discontinuous wheel marks.
        float dry=cut*(.78f+.18f*straw)+.18f*growing;
        r+=(.401f+.118f*straw+.12f*dry-r)*green;
        g+=(.474f+.042f*straw-.052f*dry-g)*green;
        b+=(.248f+.039f*straw+.027f*dry-b)*green;
        r+=.068f*brokenStraw;
        g+=.024f*brokenStraw;
        float opacity=(paved?.984f:.938f)*tread+.565f*rim+
                     (.167f+.43f*grass+.34f*grain+.21f*cloud)*(1.f-worn);
        alpha=margin*cap(opacity+.13f*brokenStraw)*(1.f-.69f*broken);
    }else if(type>14.5f){
        // Soil by the running edge warms towards the lane, then dissolves
        // into the underlying field texture. No second baked shadow.
        float grit=ease((.19f-u+.35f*grain)*5.f);
        gain+=.56f*grain+.22f*cloud+.21f*(band-.5f);
        r+=.086f*grit;g-=.032f*grit;b+=.047f*grit;
        alpha=.93f*ease((.918f-u+.43f*grain+.21f*cloud)*1.79f);
    }else if(type>13.5f){
        gain+=.43f*grain+.21f*cloud-.10f*ease((u-.47f)*3.f);
        alpha=.9f*ease((.96f-u+.34f*grain+.18f*cloud)*2.15f);
    }else if(type>11.5f&&type<12.5f){
        // A dark foot and polished steel head, placed to suit the track,
        // with a toothed rack on the mountain line. The rail bed has a
        // half width of 1 m on miniature and 1.36 m on narrow lines.
        float centres=.435f;
        float sleeper=.79f;
        float hz=15.f;
        if(narrowGauge){
            float gauge=trackProfile==1?.26f:trackProfile==2?.311f:trackProfile==3?.381f:
                        trackProfile==4?.603f:trackProfile==5?.686f:trackProfile==6?.762f:.8f;
            centres=gauge*(trackProfile<=3?.5f:.36764706f);
            hz=trackProfile<=3?23.f:14.f;
            sleeper=centres+(trackProfile<=3?.257f:.308f);
        }
        float repeat=run*hz;
        float ties=linePaint(abs(repeat-floor(repeat)-.5f),.202f,along*hz)*ease((sleeper-u)*13.f);
        float fastener=linePaint(abs(u-centres),.070f,across);
        float head=linePaint(abs(u-centres),.023f,across);
        if(trackProfile==7){
            float tooth=run*75.f;
            float pinion=linePaint(abs(tooth-floor(tooth)-.5f),.256f,along*75.f);
            head+=linePaint(abs(u-.035f),.017f,across)*(.75f+.5f*pinion);
            fastener+=linePaint(u,.092f,across);
        }
        gain+=.51f*grain+.12f*cloud-.12f*ties-.23f*fastener;
        r+=.24f*head+.024f*ties;
        g+=.28f*head-.012f*ties-.018f*fastener;
        b+=.31f*head-.031f*ties-.026f*fastener;
        alpha=ease((1.f-u+.085f*grain)*5.f);
    }else if(type>5.5f&&type<6.5f&&lateral>=7.9f){
        if(lateral<11.5f){
            // Joint every 915 mm. Integrate the seam and the brighter
            // arris separately so the course holds up at grazing angles.
            float t=run*(9.f/.915f);
            float dt=along*(9.f/.915f);
            float stone=floor(t);
            float groove=linePaint(abs(t-stone-.5f),.016f,dt);
            float edge=linePaint(abs(lateral-8.08f),.075f,across);
            float tint=sin(floor(t+.5f)*2.371f);
            gain+=ease((1.2f-dt)*1.33f)*(.051f*tint-.38f*groove)+.19f*edge;
        }else gain=1.f+.15f*grain+.10f*cloud;
    }else if(type<4.5f||type>12.5f){
        float dash=(type>1.5f&&type<3.5f)?dashPaint(run,along)*linePaint(u,.0165f,across):0.f;
        float stripe=(type>.5f&&type<2.5f)?linePaint(abs(u-.929f),.015f,across):0.f;
        if(type>12.5f){
            float split=type>13.125f?(u<.25f?u:abs(u-.5f)):abs(u-.33333f);
            dash=dashPaint(run,along)*linePaint(split,.011f,across);
            stripe=linePaint(abs(u-.943f),.013f,across);
        }
        float paint=(dash+stripe)*g*cap(.94f+.39f*grain+.34f*cloud);
        g=r*.74f+b*.26f;
        // Tyre paths, a warmer abraded crown, dark collected fines and
        // intermittent repairs. Break up only the unpainted outer inches.
        float path=ease(1.f-abs(abs(u-.48f)-.219f)*6.5f);
        if(type>12.5f){
            float dist=type>13.125f?(u<.4795f?abs(u-.24f):abs(u-.719f)):(u<.321f?u:abs(u-.642f));
            path=ease(1.f-abs(dist-(type>13.125f?.126f:.145f))*10.8f);
        }
        float seam=ease((u-.83f+.18f*grain)*6.25f);
        float strip=ease((u-.938f+grain*.14f+cloud*.11f)*18.f);
        float patch=ease((cloud-.043f)*11.f)*ease((u-.62f+cloud*.23f)*18.f);
        // Slightly lighter polished wheel paths beside the darker
        // drainage course. Keep markings readable as the surface recedes.
        float gutter=linePaint(abs(u-.971f),.029f,across);
        gain+=.13f*(band-.5f)+near*(.115f*grain-.16f*gutter+.036f*path);
        gain+=near*(.058f*path-.14f*seam-.085f*patch-.047f*ease(1.f-u*6.f));
        r+=.098f*strip+.44f*paint;g+=.074f*strip+.437f*paint;b+=.047f*strip+.395f*paint;
        alpha=1.f-.57f*strip;
    }else if(type<5.5f){
        float soil=ease((.145f-u+grain*.54f+cloud*.27f)*6.f);
        gain=turfLight(g,band,stain)*(1.f+.33f*grain-.11f*ease((u-.34f)*3.f));
        g=r*1.08f;
        r+=.107f*soil;g+=.032f*soil;b+=.078f*soil;
        alpha=ease((.96f-u+grain*.53f+cloud*.36f)*1.65f);
    }else if(type<7.5f){
        float grass=type>6.5f?ease((.413f-u+grain*.26f)*24.f):0;
        r-=.16f*grass;g-=.072f*grass;b-=.22f*grass;
        float t=run*9.f/1.13f;
        float joint=linePaint(abs(t-floor(t)-.5f),.012f,along*8.f);
        gain-=near*(.16f*joint+.17f*ease((.112f-u)*10.f)+.08f*ease((u-.83f)*6.f));
        alpha=.93f*ease((1.06f-u)*9.f);
    }else if(type<8.5f){
        gain+=.46f*grain;
        alpha=.86f*ease((1.12f-u)*3.6f);
    }else if(type>9.19f&&type<9.48f){
        // Narrow paths within a garden. One unit along the strip is
        // nine metres. Keep the sizes of the slabs independent of
        // the slope and soften the joints before they become subpixel.
        float style=cap((type-9.25f)*5.88f);
        float q=run*(style<.24f?16.67f:style<.73f?14.91f:11.85f);
        float edge=abs(q-floor(q)-.5f);
        float size=along*15.f;
        float joint=linePaint(.5f-edge,.021f,size)*ease((.59f-size)*3.f);
        float wear=ease((u+.171f*grain-.574f)*3.f);
        float shade=.074f*sin(floor(q)*42.13f+style*9.f);
        gain*=1.f+shade*near-.16f*wear-.34f*joint+.20f*cloud;
        if(style>.73f){
            // Individual stepping stones with tufts and grass between.
            float slot=ease((.448f-edge+.05f*grain)*19.f);
            alpha=.95f*ease((1.06f-u-.22f*edge*edge)*9.f)*(.72f+near*(slot-.72f));
        }else alpha=.954f*ease((1.07f-u+.066f*grain)*9.f);
    }else{
        gain-=.115f*ease((u-.876f)*9.f);
        alpha=.97f*ease((1.077f-u)*8.8f);
    }
    return {r*gain*(1.f-.50f*shade),g*gain*(1.f-.44f*shade),b*gain*(1.f-.32f*shade),alpha};
}
// Fine stipple, rubbed edges and directional rubbing on composite,
// painted aluminium and the hand controls. Finish lives on the part.
struct FinishLight {float gain,dust;};
// The thin outer part of a billow breaks up before its centre. Keep
// the boundary at zero opacity, independent of rotation and phase.
inline float billow(float x,float y,float phase){
    float d=x*x+y*y;
    if(d>=1.f)return 0.f;
    float curl=sin(5.6f*x-4.1f*y+phase)+.61f*sin(8.3f*y+3.f*x-phase);
    float holes=sin(12.f*x+8.f*y+1.7f*curl+phase)*sin(11.f*y-3.f*x-phase);
    float soft=1.f-d;
    return cap(soft*soft*(.83f+.22f*curl+.30f*holes));
}
inline FinishLight cockpitFinish(float grade,float u,float v,float micro,float broad){
    float fine=micro-.5f,pool=broad-.5f;
    float rail=grade>2.2f&&grade<2.32f?1.f:0.f;
    float grip=grade>2.32f?1.f:0.f;
    float rub=ease((pool+.02f)*5.f);
    float nick=ease((fine+.22f*pool-.194f)*15.f);
    float drag=rail*cap((sin(483.f*v+.8f*sin(29.f*u))-.82f)*5.55f)*rub;
    float gain=.985f+(.205f-.085f*rail)*fine+.115f*pool+.043f*rub*grip;
    float dust=.006f*rub+.024f*nick+.018f*drag;
    return {gain,dust};
}
struct Passage {
    float x,y,h,speed;         // eye-relative ENU position and groundspeed
    float dx,dy,fade,ice;      // horizontal unit track, end fade, optical thickness
    float scale,climb,glint,contrast; // span/64, vertical slope, sunlight and extinction
    float crosswind,airspeed,life,phase; // wind across wake, age divisor, seconds, station
    float bankCos,bankSin,sunSide,sunHeight;
};
struct Trace {float opacity,light,range;bool trail;};
// The original moving panorama has no depth. Its cloud shadows are
// blue-grey, so an absolute blue minus red test leaked cruise trails.
// Require both blue saturation and a green-red slope in the same sky
// sample, dark cloud and bright cloud alike. Feather thin boundaries.
inline float skyOpening(float r,float g,float b){
    return ease((b-r-.315f*b)*8.5f)*ease((g-r-.118f*b)*14.f);
}
// Additional loss of contrast for a distant, optically thin wake, only
// behind a nearer cloud. Fuselages retain the regular scene transmittance.
inline float wakeTransmission(float alpha){
    return 1.f-ease((alpha-.035f)*2.8f);
}

// Octahedral map of the upper hemisphere. A bin holds one bit per candidate
// so each sky pixel tests only the small subset of tracks that can cover it.
// Includes the backs of the eyes, used by the canopy reflections.
struct Airways {
    Passage flights[24];
    unsigned mask[20*20];
    unsigned count,departures,arrivals,cruise;
};
inline int skyBin(float u) {
    int i=int(10.f+10.f*u);
    return i<0?0:(i>19?19:i);
}

// Evaluate a tapered 3-D capsule in the plane perpendicular to the ray.
// Local coordinates are nose-forward, wing-right and up. Projecting each
// part separately retains fuselage depth and fin area when nearly side-on.
inline float member(float fx,float fy,float fz,float rx,float ry,float rz,
                    float ax,float ay,float az,float bx,float by,float bz,
                    float r0,float r1,float px){
    float dx=bx-ax,dy=by-ay,dz=bz-az;
    float k=dx*rx+dy*ry+dz*rz;
    dx-=k*rx;dy-=k*ry;dz-=k*rz;
    float u=fx-ax,v=fy-ay,w=fz-az;
    k=u*rx+v*ry+w*rz;
    u-=k*rx;v-=k*ry;w-=k*rz;
    float l=dx*dx+dy*dy+dz*dz;
    float t=cap((u*dx+v*dy+w*dz)/(l+.0001f));
    u-=t*dx;v-=t*dy;w-=t*dz;
    float radius=r0+(r1-r0)*t;
    float offset=sqrt(u*u+v*v+w*w);
    return ease(.5f+(radius-offset)/(1.22f*px+.2f))*cap(2.3f*radius/px);
}
inline Trace jetShape(Passage a,float rx,float ry,float rz,float pixel){
    float range=a.x*rx+a.y*ry+a.h*rz;
    if(range<100.f)return {0.f,0.f,0.f,false};
    float vx=range*rx-a.x,vy=range*ry-a.y,vz=range*rz-a.h;
    float limit=40.f*a.scale+2.f*pixel*range;
    float miss=vx*vx+vy*vy+vz*vz;
    if(miss>limit*limit)return {0.f,0.f,0.f,false};
    float px=range*pixel/a.scale+.03f;
    float nose=(vx*a.dx+vy*a.dy)/a.scale;
    float rightOffset=(vx*a.dy-vy*a.dx)/a.scale;
    float up=vz/a.scale;
    float along=rx*a.dx+ry*a.dy,rightRay=rx*a.dy-ry*a.dx;
    float lengthScale=1.f/sqrt(1.f+a.climb*a.climb);
    float x=(nose+a.climb*up)*lengthScale,vertical=(up-a.climb*nose)*lengthScale;
    float dx=(along+a.climb*rz)*lengthScale,verticalRay=(rz-a.climb*along)*lengthScale;
    float side=rightOffset*a.bankCos-vertical*a.bankSin;
    float z=rightOffset*a.bankSin+vertical*a.bankCos;
    float lateral=rightRay*a.bankCos-verticalRay*a.bankSin;
    float dz=rightRay*a.bankSin+verticalRay*a.bankCos;
    float body=member(x,side,z,dx,lateral,dz,-20.f,0.f,.05f,25.f,0.f,0.f,3.1f,3.05f,px);
    float cone=member(x,side,z,dx,lateral,dz,25.f,0.f,0.f,32.f,0.f,-.75f,3.05f,.95f,px);
    float rear=member(x,side,z,dx,lateral,dz,-20.f,0.f,.05f,-32.f,0.f,1.5f,3.1f,.8f,px);
    float fin=member(x,side,z,dx,lateral,dz,-23.5f,0.f,2.f,-31.5f,0.f,12.2f,3.3f,1.1f,px);
    float fus=cap(body+(1.f-body)*(cone+rear+fin));
    float wings=0.f,engines=0.f;
    for(int i=-1;i<=1;i+=2){
        float s=float(i);
        float wing=member(x,side,z,dx,lateral,dz,3.5f,2.f*s,-1.3f,-13.5f,31.f*s,1.8f,4.2f,.85f,px);
        float tail=member(x,side,z,dx,lateral,dz,-22.f,1.f*s,1.4f,-28.8f,11.4f*s,2.1f,2.2f,.62f,px);
        float fan=member(x,side,z,dx,lateral,dz,2.f,10.2f*s,-3.2f,7.7f,10.2f*s,-3.3f,1.54f,1.97f,px);
        wings=cap(wings+wing+tail);engines=cap(engines+fan);
    }
    float opacity=cap(fus+(1.f-fus)*wings+engines*(1.f-fus));
    // As the airframe falls below a few pixels, blend into a soft sample
    // of the integrated silhouette. Avoid a flashing or disappearing point
    // when bright fuselage, dark engines and thin wings cross pixel centres.
    float ratio=miss/(pixel*pixel*range*range+.001f);
    // Keep unresolved jets visible as antialiased points, without
    // increasing physical span or making narrow flashes blink on and off.
    float soft=cap(69.f/px)*.98f*exp(-.73f*ratio);
    float far=ease((px-9.f)/20.f);
    opacity=opacity+(soft-opacity)*far;
    float flank=cap(.48f-.52f*lateral*a.sunSide+.14f*z*a.sunHeight);
    float light=cap(.34f+(.17f+.39f*flank)*fus-.24f*engines+.065f*wings+.045f*fin);
    // An unresolved underside should keep its contrast against the
    // scattering sky, even when the fuselage is narrower than a pixel.
    light+=(.28f-light)*ease((px-3.5f)*.19f)*.80f;
    light+=(.215f-light)*far;
    light+=(1.f-light)*a.glint;
    float glint=a.glint*a.glint*exp(-.36f*ratio);
    return {a.fade*a.contrast*cap(opacity+.38f*glint),light+.15f*glint,range,false};
}
inline Trace track(Passage a,float rx,float ry,float rz,float pixel){
    if(a.fade<=0.f||rz<=.032f||a.h<100.f)return {0.f,0.f,0.f,false};
    Trace plane=jetShape(a,rx,ry,rz,pixel);
    if(plane.opacity>.001f||a.ice<=0.f)return plane;
    // Only level cruise traffic can form ice. Plume centres are the past
    // engine positions advected by upper wind, not the ground wind.
    float aft=(a.x*a.dx+a.y*a.dy)-(rx*a.dx+ry*a.dy)*(a.h/rz);
    float age=aft/a.airspeed;
    if(aft<35.f||age>a.life)return {0.f,0.f,0.f,false};
    // At low elevation an angular pixel subtends much more than
    // range*angle across a nearly horizontal wake. Project the full
    // tangent footprint onto the plane through the two engines.
    float lateral=(ry*a.dx-rx*a.dy)/rz;
    float side=lateral*a.h-(a.y*a.dx-a.x*a.dy);
    float px=a.h*pixel/rz*sqrt(1.f+lateral*lateral);
    float spread=3.05f*a.scale+.415f*age+.0024f*age*age;
    float offset=(10.1f+14.f*age/(age+10.f))*a.scale;
    side-=a.crosswind*age;
    if(abs(side)>34.f+1.2f*age+spread*4.5f+2.f*px)return {0.f,0.f,0.f,false};
    float station=a.phase-a.speed*age;
    float meander=sin(station*.00056f+1.5f*sin(station*.00019f));
    float broken=sin(station*.0029f+.071f*age+meander);
    float ragged=sin(station*.0097f-.096f*age+2.f*broken);
    float centre=side-age*(.78f*meander+.24f*broken+.07f*ragged);
    float width=spread*(1.f+.22f*broken+.085f*ragged);
    float rms=sqrt(width*width+.235f*px*px);
    float d1=(centre-offset)/rms,d2=(centre+offset)/rms;
    float pair=exp(-.5f*d1*d1)+.93f*exp(-.5f*d2*d2);
    float frost=cap(1.f-age*(.64f/a.life)+(.31f*meander+.16f*broken+.08f*ragged)*ease(age*.06f));
    float opacity=.94f*a.ice*a.fade*ease((aft-35.f)/175.f)*ease((1.f-age/a.life)*2.35f);
    opacity*=ease((rz-.054f)*12.f);
    return {cap(opacity*frost*pair*width/rms),1.035f,a.h/rz,true};
}
#ifdef __METAL_VERSION__
inline Trace track(constant Airways& sky,float rx,float ry,float rz,float pixel){
#else
inline Trace track(const Airways& sky,float rx,float ry,float rz,float pixel){
#endif
    if(rz<=.032f||sky.count==0)return {0.f,0.f,0.f,false};
    float inv=1.f/(abs(rx)+abs(ry)+rz);
    unsigned bits=sky.mask[skyBin(rx*inv)+20*skyBin(ry*inv)];
    Trace hit={0.f,0.f,0.f,false};
    while(bits!=0u){
#ifdef __METAL_VERSION__
        unsigned index=ctz(bits);
#else
        unsigned index=__builtin_ctz(bits);
#endif
        bits&=bits-1;
        Trace here=track(sky.flights[index],rx,ry,rz,pixel);
        if(here.opacity>hit.opacity)hit=here;
    }
    return hit;
}
}

// A common display transform for the software and Metal skies. The
// geometry and old photographs are display-referred. Approximate linear
// light here and split out the cool scattered component before applying
// direct extinction.
namespace skylight {
#ifndef __METAL_VERSION__
using std::abs;
using std::sqrt;
using std::exp;
#endif
struct RGB {float r,g,b;};

// The masonry tile occupies four bits. Carry the outward direction
// (two six-bit components) and local wall height in the same 24 exact
// integer bits as a tree normal. Height zero is reserved for roof planes.
// Ordinary painted windows and doors still use a bare tile index.
inline unsigned masonryTag(unsigned tile,float nx,float ny,float metres,bool wall){
    unsigned x=unsigned(32.5f+31.f*nx),y=unsigned(32.5f+31.f*ny);
    unsigned h=wall?unsigned(1.5f+254.f*elements::cap((metres+10.f)/32.f)):0u;
    return tile|(h<<4)|(x<<12)|(y<<18);
}
// Undo the fixed daylight used to construct this face before applying
// the sky's actual azimuth. Keep the colour variation and eave shading.
inline RGB masonryLight(unsigned tag,float sx,float sy,float sz){
    float x=(float((tag>>12)&63u)-32.f)/31.f;
    float y=(float((tag>>18)&63u)-32.f)/31.f;
    float z=(tag&4080u)?0.f:sqrt(elements::cap(1.f-x*x-y*y));
    float old=elements::cap(.7874f*x-.4843f*y+.3817f*z);
    float beam=elements::cap(sx*x+sy*y+sz*z)*elements::ease(sz*8.f);
    float sky=.64f+.135f*z;
    float ambient=.585f+.165f*z;
    return {(ambient+.665f*beam)/(sky+.54f*old),
            (ambient+.566f*beam)/(sky+.46f*old),
            (ambient+.071f+.405f*beam)/(sky+.064f+.32f*old)};
}
// Interpolate height above the sampled terrain along each wall. Rain
// staining extends a little above the narrow band of contact occlusion.
inline float wallShade(float code,float grain){
    if(code<.5f)return 0.f;
    float h=(code-1.f)*(32.f/254.f)-10.f;
    float soil=elements::ease((1.24f+.33f*(grain-1.f)-h)*.81f);
    return .29f*soil+.26f*elements::ease((.32f-h)*3.7f);
}

// A display-referred print curve. Work on luminance to keep the relative
// hue of skin, fields and instruments. Soft toe, firmer middle greys and
// a warm shoulder. Analytic so it works without a new render target or LUT.
inline RGB film(float r,float g,float b){
    float y=elements::cap(.235f*r+.690f*g+.075f*b);
    float w=y*(1.f-y);
    float l=.013f+.954f*y+w*(.82f*y-.384f);
    float sat=.945f+.18f*w;
    float cool=elements::cap(1.f-y*2.f);
    float amber=w*(y-.285f);
    return {l+(r-y)*sat+.096f*amber-.006f*cool,
            l+(g-y)*sat+.009f*w+.001f*cool,
            l+(b-y)*sat-.100f*amber+.008f*cool};
}
// The same elevation transfer is used on cloud, air, pasture and the
// aircraft. A broad twilight lobe remains after the direct disc has set.
inline float daylight(float z){return elements::ease((z+.145f)*2.78f);}

// One opacity and one centroid per pixel. Approximate the fraction
// in front of the first surface, including when the eye is in rain.
inline float rainPath(float opacity,float centre,float metres){
    float width=45.f+850.f*opacity;
    if(width>centre)width=centre;
    return opacity*elements::ease(.5f+.5f*(metres-centre)/(width+.01f));
}
inline float bowBand(float x){
    // Broader toward the bright side, with a steep cut at the caustic.
    x*=x<0.f?1.32f:.86f;
    return exp(-x*x);
}
// Angular coordinates relative to the *antisolar* direction. Use cosine
// space to avoid inverse trigonometry. Primary (red outside) near 42°,
// weak reversed secondary near 51°. The gap receives less backscatter.
inline RGB rainbow(float anti){
    if(anti<.53f)return {};
    float interior=.115f*elements::ease((anti-.736f)*30.f);
    float outer=.038f*elements::ease((.641f-anti)*27.f);
    float fill=interior+outer;
    RGB bands={fill,fill,fill};
    if(anti>.70f&&anti<.80f){
        bands.r+=.87f*bowBand((anti-.7414f)*138.f)+.18f*bowBand((anti-.7596f)*160.f);
        bands.g+=.74f*bowBand((anti-.7491f)*137.f);
        bands.b+=.72f*bowBand((anti-.7566f)*152.f);
    }else if(anti>.55f&&anti<.66f){
        bands.r+=.15f*bowBand((.6293f-anti)*83.f);
        bands.g+=.13f*bowBand((.613f-anti)*76.f);
        bands.b+=.12f*bowBand((.596f-anti)*80.f);
    }
    return bands;
}
// Linear radiance of a rain curtain. The solar term uses the light
// reaching the drops themselves, independent of shade over the pilot.
inline RGB rainLight(float sunDot,float elevation,float beam){
    float sky=daylight(elevation);
    float direct=beam*elements::ease(elevation*14.f);
    float warm=1.f-elements::ease((elevation-.025f)*3.9f);
    float forward=.265f+.64f/(1.f+28.f*(1.f-sunDot));
    RGB bow=rainbow(-sunDot);
    return {.156f*sky+direct*(forward+bow.r),
            .201f*sky+direct*(forward+bow.g)*(.98f-.21f*warm),
            .262f*sky+direct*(forward+bow.b)*(.956f-.53f*warm)};
}
inline float lowSun(float z){return elements::ease((z+.15f)*7.f)*(1.f-elements::ease((z-.014f)*2.98f));}
inline RGB horizon(float cosine,float altitude,float sz){
    float c=elements::cap(cosine);
    float glare=c*c*(.56f+.44f*c*c);
    float above=elements::ease((altitude-770.f)*.00085f);
    // The lower, dustier air is brightest in the forward direction.
    float l=daylight(sz),gold=lowSun(sz)*(.43f+.57f*c);
    return {(.715f+.134f*glare-.045f*above)*l+.48f*gold+.026f*(1.f-l),
            (.789f+.093f*glare-.025f*above)*l+.13f*gold+.048f*(1.f-l),
            (.863f+.047f*glare-.018f*above)*l-.17f*gold+.112f*(1.f-l)};
}
inline RGB airlight(float cosine,float altitude,float d,float light,float sz){
    RGB air=horizon(cosine,altitude,sz);
    float c=elements::cap(cosine);
    float shade=daylight(sz)*(1.f-light)*(.47f+.53f*c*c)*elements::ease((8400.f-d)/3900.f);
    // The mid-ray light sample starts at 260 m. Bring it in gradually.
    shade*=elements::ease((d-260.f)*.003f);
    return {air.r-.16f*shade,air.g-.132f*shade,air.b-.09f*shade};
}
inline RGB dome(float x,float y,float z,float altitude,float sx,float sy,float sz,bool includeDisc=true) {
    float h=elements::cap(z);
    float clear=elements::ease((altitude-700.f)/1050.f);
    // Long, hazy paths at grazing angles and a deeper sky above the layer.
    float v=1.f-exp(-h*(4.45f+1.95f*clear));
    // The long aerosol path at the horizon gives way to a
    // cooler clear sky. Keep the golden-hour gradient and horizon match.
    float scatter=elements::ease((sz-.136f)*2.9f);
    float deep=v*(.75f+.25f*h)*(1.f+.338f*(1.f-h)*(1.f-.87f*clear)*scatter);
    float cosine=x*sx+y*sy+z*sz;
    RGB air=horizon(cosine,altitude,sz);
    float a=1.f-elements::cap(cosine);
    // A narrow solar disc (roughly half a degree) within a broader
    // scattering lobe. Normalise before evaluating tiny angular distances.
    float aureole=.138f/(1.f+a*9.f)+.103f/(1.f+a*112.f)+
                   .124f/(1.f+a*1550.f)+.345f/(1.f+a*21000.f);
    // Metal shades the direct solar disc separately in scene units.
    float disc=includeDisc?.94f*elements::ease((.000020f-a)*69000.f):0.f;
    // A narrow cutoff on the entire circumsolar glow drew a straight
    // orange seam across the view in grazing light. Limit only the disc
    // to the geometric horizon. Feather the aerosol lobe into distant air.
    float spill=aureole*elements::ease((sz+.12f)*6.f)*elements::ease((z+.008f)*17.f)
              +disc*elements::ease((sz+.008f)*140.f)*elements::cap((z+.005f)*150.f);
    float clearTop=deep*(1.f+.096f*clear);
    float l=daylight(sz),warm=lowSun(sz);
    return {air.r+(.016f+.196f*l-air.r)*clearTop+(1.26f+.16f*warm)*spill,
            air.g+(.026f+.445f*l-air.g)*clearTop+(.943f-.15f*warm)*spill,
            air.b+(.067f+.698f*l-air.b)*clearTop+(.51f-.32f*warm)*spill};
}
// Direct solar scatter on the screen side of the canopy. All inputs
// are camera-space direction cosines. Use the same half-angle axis on
// a long lens as at normal pilot FOV. This is applied to sky rays only.
inline RGB flare(float x,float y,float z,float sx,float sy,float sz,
                 float tanX,float tanY,float elevation,float beam){
    RGB zero={0.f,0.f,0.f};
    if(sz<=.12f||z<=0.f||beam<=.002f||elevation<=0.f)return zero;
    float u=sx/sz,v=sy/sz;
    float edge=elements::ease((tanX-abs(u)+.055f)*8.f)*
               elements::ease((tanY-abs(v)+.055f)*8.f);
    if(edge<=0.f)return zero;
    float power=edge*elements::ease(elevation*8.f)*beam;
    // Warm forward bloom, a soft six-ray diffraction pattern and two
    // weak displaced internal reflections along the optical axis.
    float dx=(x/z-u)*sz,dy=(y/z-v)*sz,r2=dx*dx+dy*dy;
    float glow=.083f/(1.f+24.f*r2);
    float star=0.f;
    if(r2<.0361f){
        float a=abs(.866025f*dx+.5f*dy),b=abs(.866025f*dx-.5f*dy);
        float axis=abs(dy);axis=axis<a?axis:a;axis=axis<b?axis:b;
        star=.28f*elements::ease(1.f-30.f*r2)/(1.f+210000.f*axis*axis+285.f*r2);
    }
    float j=x/z+.41f*u,k=y/z+.41f*v;
    float ring=elements::ease(1.f-abs((j*j+k*k)-.0022f)*610.f);
    j=x/z+.78f*u;k=y/z+.78f*v;
    float disc=elements::ease(1.f-1800.f*(j*j+k*k));
    float off=elements::ease(6.f*(u*u+v*v));
    float w=glow+star;
    return {power*(w+off*(.009f*ring+.058f*disc)),
            power*(.86f*w+off*(.036f*ring+.036f*disc)),
            power*(.64f*w+off*(.029f*ring+.017f*disc))};
}
inline float castWeight(float height,float projected){
    // The 2 m blocker map stores a single height. A softer transition
    // for taller blockers avoids a hard, scalloped contour on pasture.
    float width=1.65f+.15f*projected;
    return elements::ease(.5f+.5f*(height-projected)/width)*elements::cap(height*.49f);
}
inline float castFade(float metres,float elevation,float direct){
    return elements::ease((1910.f-metres)*.00125f)*elements::ease(elevation*9.f)*direct*(.78f+.44f*direct);
}
// Match the relative loss of chroma, dark contrast and white peaks in
// the TMG and JM views across a valley. Grade reflected light only.
// Do this before atmospheric scattering, never on the instrument atlas.
inline RGB summer(float r,float g,float b,float metres,bool landscape=true){
    float farView=elements::ease((metres-75.f)*.00063f);
    float local=elements::ease(metres*.037f);
    float y=.23f*r+.69f*g+.08f*b;
    float wash=local*(.058f+.061f*farView);
    float dark=elements::cap(1.f-2.3f*y);
    float high=elements::cap((y-.62f)*2.25f);
    float bias=local*(.029f*dark*dark-.041f*high*high);
    // Preserve the original contrast of bird and vehicle silhouettes,
    // thin wires and other plain colours. Textured landscape gets a
    // gentler shoulder and less colour separation as it recedes.
    if(landscape){
        wash+=local*(.064f+.022f*farView);
        bias+=local*(.034f*(.43f-y)-.010f*high*high);
    }
    return {r+wash*(y-r)+bias+local*.005f,g+wash*(y-g)+bias,b+wash*(y-b)+bias*1.04f};
}
// Intensities assume baked sunlit materials on the 0.7.3 terrain. Let
// shaded pasture retain a little skylight and shift into blue-green.
inline RGB outdoor(float direct,float sz) {
    float low=lowSun(sz),l=daylight(sz);
    float beam=direct*elements::ease(sz*12.f);
    // Keep fully lit colours and the twilight curve. Bring out partial
    // cloud cover while retaining cool diffuse light in the darkest areas.
    float blocked=elements::ease(sz*7.f)*(1.f-direct)*(1.f+1.82f*direct);
    return {(.037f+.94f*l+.23f*low)*sqrt(.342f+.721f*beam-.165f*blocked),
            (.065f+.93f*l-.064f*low)*sqrt(.433f+.611f*beam-.190f*blocked),
            (.127f+.90f*l-.26f*low)*sqrt(.566f+.425f*beam-.212f*blocked)};
}
inline RGB inside(float direct,float sz) {
    RGB k=outdoor(direct,sz);
    return {.23f+.76f*k.r,.26f+.74f*k.g,.28f+.72f*k.b};
}
// The dial sheet also carries two material swatches. Its origin in
// CockpitAtlas.hpp is bottom left, whereas the mesh UVs start at the top.
inline float instrumentWeight(float kind,float u,float v,float green){
    if(kind>2.5f){
        float x=u*1024.f,y=(1.f-v)*1024.f;
        bool cloth=x<553.f&&y>897.f;
        bool fascia=x>770.f&&y>194.f&&y<382.f;
        // The animated arms also use the sheet for their skin detail.
        bool skin=x>=561.f&&x<=769.f&&y>=550.f&&y<=596.f;
        // The arm mesh already has smooth lighting from its vertex
        // normals. Soften the additional flat face shading here.
        return skin?.65f:(cloth||fascia?0.f:1.f);
    }
    // The white painted needles are separate, moving geometry. Use a
    // smooth shoulder so highlights on other pale paint roll off too.
    return kind<2.05f?elements::ease((green-.50f)*3.6f):0.f;
}
// direct is the beam at the pilot's altitude, independent of the
// terrain below. Only the sunlight contributes directional contrast.
inline RGB cockpit(float direct,float sz,float up,float incidence,float markings) {
    RGB fill=inside(direct,sz);
    float day=elements::ease(sz*8.f);
    float protect=.43f*day*markings;
    float surface=day*(1.f-markings);
    float key=direct*elements::cap(incidence);
    float gain=1.f+surface*(-.05f+.06f*up-.137f*direct+.305f*key);
    float warmth=.019f*surface*key;
    return {fill.r*(gain+warmth)+protect*(1.f-fill.r),
            fill.g*gain+protect*(1.f-fill.g),
            fill.b*(gain-warmth)+protect*(1.f-fill.b)};
}
inline float visibility(float d,float h,float z,float skyCosine){
    // Smoothly leave a low aerosol layer. The bright side of the sky
    // veils the view a little further in the direction of the sun.
    float high=elements::ease(((h+z)*.5f-455.f)*.00094f);
    float c=elements::cap(skyCosine);
    float boundary=.000052f*(1.f-high)*(1.f-elements::ease((d-350.f)*.00036f));
    return exp(-d*(.000168f+boundary+d*.0000000102f)*(1.f-.53f*high)*(.92f+.31f*c*c*c));
}
}
