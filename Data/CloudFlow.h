#ifndef SOUTH_DOWNS_CLOUD_FLOW
#define SOUTH_DOWNS_CLOUD_FLOW
// Scalar optics shared by the portable pass and the Metal compute kernel.
// Coordinates on entry are relative to the sheared parcel, in radii and depth.
// The material coordinates used for sampling are in metres, then in texels.
#ifdef __METAL_VERSION__
#include <metal_stdlib>
using namespace metal;
#else
#include <cmath>
#endif

namespace cloudflow {
#ifndef __METAL_VERSION__
using std::floor;
using std::sqrt;
using std::abs;
#endif
struct Motion {
    float rx,ry,depth,kind;
    float axisX,axisY,px,py;
    float spinX,spinY,ring,offset;
    float lift,spread,dissolve,supply;
    float tx,ty,tz,beam;
};
struct Coord {float x,y,z;};
struct Flow {
    Coord feed,turn;
    float r2,blend,top,height;
};
struct Noise {float billow,eddy;};
inline float lo(float a,float b){return a<b?a:b;}
inline float hi(float a,float b){return a>b?a:b;}
inline float clip(float t){return t<0.f?0.f:t>1.f?1.f:t;}
inline float bell(float t){t=clip(t);return t*t*(3.f-2.f*t);}
inline float square(float a){return a*a;}
inline float lerp(float a,float b,float t){return a+(b-a)*t;}
inline float repeat96(float v){return v-96.f*floor(v*(1.f/96.f));}
inline Coord uv(float x,float y,float z){
    return {repeat96(x),repeat96(y),repeat96(z)};
}

// Rain shares the drift, radii and radial profile in Cloud::precipitation.
// x/y are the eye's offsets in rain radii, z is in metres above the base.
struct Shower {
    float x,y,z,base;
    float dx,dy,rate,seconds;
};
struct Chord {
    float water,range;
    Coord broad,fine;
};
inline float rainProfile(float x,float y,float vx,float vy,float t){
    return bell(1.f-square(x+t*vx)-square(y+t*vy));
}
inline Chord rainChord(Shower q,Motion f,float dx,float dy,float dz){
    Chord out={};
    float vx=(dx+q.dx*dz)*1.25f/f.rx;
    float vy=(dy+q.dy*dz)*1.25f/f.ry;
    float a=0.f,b=20000.f;
    if(abs(dz)>.0000001f){
        float top=-q.z/dz,ground=(-q.z-q.base)/dz;
        a=hi(a,lo(ground,top));b=lo(b,hi(ground,top));
    }else if(q.z>0.f||q.z< -q.base)return out;
    if(a>=b)return out;
    float speed2=vx*vx+vy*vy;
    if(speed2>1.e-18f){
        float centre=-(q.x*vx+q.y*vy)/speed2;
        float width=1.f-square(q.x+centre*vx)-square(q.y+centre*vy);
        if(width<=0.f)return out;
        float reach=sqrt(width/speed2);
        a=hi(a,centre-reach);b=lo(b,centre+reach);
        if(a>=b)return out;
    }
    // Four Gaussian nodes integrate the sixth-degree profile and its
    // first moment exactly. The centroid locates sunlit water for the bow.
    float m=.5f*(a+b),h=.5f*(b-a);
    float u=.86113631f*h,v=.33998104f*h;
    float p=.34785485f*rainProfile(q.x,q.y,vx,vy,m-u);
    float r=.34785485f*rainProfile(q.x,q.y,vx,vy,m+u);
    float s=.65214515f*rainProfile(q.x,q.y,vx,vy,m-v);
    float t=.65214515f*rainProfile(q.x,q.y,vx,vy,m+v);
    float sum=p+r+s+t;
    if(sum<=0.f)return out;
    out.water=h*sum*q.rate;
    out.range=m+((r-p)*u+(t-s)*v)/sum;
    // Coarse bands follow the shaft. Near the ground, veering flow
    // pulls the finer filaments further sideways. Use the same two
    // repeatable density samples in the Metal and software integrations.
    float height=q.z+out.range*dz;
    float drift=height*(.19f-.56f*height/hi(q.base,25.f));
    float x=(q.x+out.range*vx)*.8f*f.rx+drift*(q.dx+.12f);
    float y=(q.y+out.range*vy)*.8f*f.ry+drift*(q.dy-.16f);
    float z=height+6.f*q.seconds;
    out.broad=uv(f.tx+.009f*x+.005f*y,f.ty+.011f*y-.004f*x,f.tz+.0031f*z);
    out.fine=uv(f.tz+.052f*x-.024f*y,f.tx+.049f*y+.018f*x,f.ty+.016f*z);
    return out;
}
inline float showerOptics(Chord span,float broad,float fine){
    // Distant sheets lose contrast in the intervening air. Without this
    // term a faint cell ten kilometres away can dominate a nearby shower.
    float air=1.f+.000118f*span.range+square(.000226f*span.range);
    // Individual streaks disappear in intervening, moisture-laden air.
    // A few larger strands remain at the sides of a heavy shower. The
    // cloud, wet-wing and canopy probes still sample the same liquid path.
    float veil=bell((span.range-870.f)*.000173f);
    float clump=hi(.16f,1.f+lerp(.73f,.48f,veil)*broad+lerp(.39f,.064f,veil)*fine);
    float tau=span.water*.0012f*clump/air;
    return tau*(1.f-.33f*veil)/(1.f+.49f*veil*tau);
}
inline float showerRange(float rain,float inverseMoment){
    // Weight overlapping showers in reciprocal distance. A distant shaft
    // crossing a nearer one must not move the visible water halfway there.
    return rain>0.f?sqrt(hi(0.f,rain/inverseMoment-180.f)/20000.f):0.f;
}
inline float showerShade(float rate,float z){
    return 1.f-.32f*(rate>1.f?1.f+.37f*(rate-1.f):rate)*bell((.73f-z)*1.8f);
}
// Fast rejection by a generous, analytic envelope. Do not use the old
// brick occupancy test. The plume can now rise into a previously empty cell.
inline bool inside(float x,float y,float z){
    return z>-.08f&&z<1.103f&&x*x+y*y<1.36f;
}

// A thermal ring rises inside, rolls out at its shoulders and sheds down
// its perimeter. Backtrace the rolling tube in its local radial plane.
// The entraining column remains an independent upward stream. Neither
// field is stretched vertically as the solver's parcel head climbs.
inline Flow transport(Motion q,float x,float y,float z){
    float wx=x*q.rx,wy=y*q.ry,h=z*q.depth;
    float a=wx*q.axisX+wy*q.axisY,b=wy*q.axisX-wx*q.axisY;
    float r2=x*x+y*y;
    if(q.kind<-.5f){
        // Passive tracer, with scales fixed in metres as its envelope spreads.
        float rise=h-q.offset*.71f;
        Coord a0=uv(q.tx+.018f*a+.006f*b,q.ty+.019f*b,q.tz+.016f*rise);
        Coord b0=uv(q.tz+.042f*b-.019f*rise,q.tx+.035f*rise,q.ty+.046f*a);
        return {a0,b0,r2,1.f,0.f,z};
    }
    if(q.kind>.5f){
        // Middle sheet of individual rounded elements. At high level,
        // shear draws falling ice into long, curved filaments.
        float u=a*.033f,v=b*.042f;
        if(q.kind>1.5f){
            // A moist ribbon and a much narrower, curved fallstreak.
            // Sample them at different orientations and scales so fibres
            // fade into soft patches instead of forming parallel combs.
            u=a*.0094f+1.32f*z;
            v=b*.028f+(.0000011f+q.ty*.000000019f)*a*a+(.5f-z)*4.9f;
            Coord fibre=uv(q.tx+u,q.ty+v,q.tz+z*3.9f-q.offset);
            Coord veil=uv(q.tz+.0066f*a+.0033f*b,q.tx+.0071f*b-.0018f*a,q.ty+z-.38f*q.offset);
            return {fibre,veil,r2,0.f,0.f,z};
        }
        // For Ac, ring stores total horizontal shear through the slab.
        // In a thin deep-shear layer, tracing the envelope coordinates
        // directly combs every puff into the same slant. Restore most
        // of the metric displacement with height, then tilt the two
        // sample frames differently. Keep the broad shear of the bank.
        float along=a+.78f*(z-.5f)*q.ring;
        u=.0164f*along+.0068f*b;
        v=.0192f*b-.0056f*along;
        Coord s=uv(q.tx+u-2.7f*z,q.ty+v+3.1f*z,q.tz+z*7.9f-q.offset+.13f*v);
        Coord t=uv(q.tz+.74f*u+.54f*v+1.37f*z,q.tx+v*1.34f-.64f*u,q.ty+z*9.1f-.64f*q.offset-.21f*u);
        return {s,t,r2,0.f,0.f,z};
    }
    float core=bell(z*1.54f);
    float dx=a-core*q.px,dy=b-core*q.py;
    float radial=sqrt(dx*dx+dy*dy+4.f);
    // Unequal entrainment around the ring displaces the shoulder axis
    // and staggers the overturning sectors. Avoid a circular horizontal seam.
    float bend=(.28f*dx-.22f*dy)/(radial+.33f*q.ring);
    float dr=radial-q.ring*(1.f+.16f*dx*dy/(radial*radial));
    float dz=h-(q.depth-(.84f+bend)*q.ring);
    // Inverse rotation about a moving centre. The solid-body interior
    // of the ring is tapered into independently advected surroundings.
    float s=(q.ring+q.spinX*dr-q.spinY*dz)/radial;
    float u=q.spinY*dr+q.spinX*dz;
    float roll=bell(1.46f-.66f*(dr*dr+dz*dz)/(q.ring*q.ring));
    // Damp the singular axis and the far side of the backtrace.
    // Unchecked, either would pull one texel into a long streak.
    roll*=bell(radial/q.ring)*bell(3.8f*z)*bell(1.85f*s)*bell((2.10f-s)*1.29f);
    roll*=(.65f+.14f*q.supply-.29f*q.dissolve)*(1.f-.78f*bend);
    float w=h-q.offset;
    // Oblique axes in all three dimensions keep substructure detached
    // from rows in the interpolation lattice. Successive updraughts
    // overtake the shoulders on the way to the developing top.
    Coord feed=uv(q.tx+.048f*a+.015f*w,q.ty+.052f*b-.014f*a,q.tz+.048f*w-.019f*b);
    Coord turn=uv(q.tz+.058f*dx*s-.018f*u,q.tx+.055f*dy*s+.016f*dx*s,q.ty+.058f*u+.016f*dy*s);
    float leaned=square((dx*q.axisX-dy*q.axisY)/q.rx)+square((dx*q.axisY+dy*q.axisX)/q.ry);
    // Under a moist inversion the upper level spreads while the feeder
    // narrows. Preserve the lateral footprint supplied by the solver.
    float shoulder=bell((z-.28f)*2.55f);
    float span=1.f-q.spread*.41f*(1.f-shoulder);
    float radius2=hi(.98f*r2,lerp(r2,leaned,.74f*core)/(span*span));
    // A growing head has a narrower off-centre turret. A weakening
    // plume under a lid leaves a broad, much flatter cap. The phase
    // follows this parcel for its whole life, including a replay seek.
    float turret=q.supply*(.26f+.0071f*q.tx)*(1.f-q.spread);
    // Use distinct shoulders rather than a single axisymmetric cap.
    // A flanking turret is still tied to the parent parcel's phase.
    // The profile can spread with the inversion and remains continuous
    // when scrubbed. The solver keeps ownership of the base and depth.
    float along=dx/(.57f*q.rx+.43f*q.ry);
    float crosswind=dy/(.43f*q.rx+.57f*q.ry);
    float side=.26f+.0034f*q.ty;
    float second=.712f+.0020f*q.tz-.53f*square(along+side)
                 -.99f*square(crosswind-.0048f*q.tx+.18f);
    float primary=.956f-(.66f-.46f*q.spread+.40f*turret)*leaned
                  +.155f*along-.17f*square(crosswind+.12f);
    float cap=hi(primary,second-.12f*q.dissolve);
    float top=lerp(cap,.90f-.19f*leaned,q.spread*.68f)-z;
    float scallop=bell(1.11f-1.3f*square(crosswind+.31f))-.5f;
    radius2*=1.f+.30f*scallop+.25f*along*crosswind;
    return {feed,turn,radius2,roll,top,z};
}
inline float baseHeight(Motion q,float r2,float disturbance) {
    // A small central rise from the LCL under sustained supply, a level
    // shelf and a curl on the outside. Limit relief in very thin scud.
    float edge=bell((r2-.29f)*1.55f);
    float uplift=(6.f+4.7f*q.lift)*(1.f-bell(r2*5.5f));
    float relief=lo(1.f,.0017f*q.depth);
    float roll=edge*(6.f+(43.f+57.f*relief)*disturbance);
    float fragments=(7.f+19.f*relief+26.f*q.dissolve)*disturbance;
    return (uplift+roll+fragments)*lo(1.f,.005f*q.depth);
}
// Analytical continuation of a sun ray beyond the two detailed near
// samples. Integrate the parabolic envelope used for surface illumination.
// p and the unit direction are in the de-sheared, dimensionless coordinates.
inline float sunTail(float x,float y,float z,float dx,float dy,float dz){
    float a=1.f+3.f*dz*dz;
    float centre=-(x*dx+y*dy+2.f*(2.f*z-1.f)*dz)/a;
    float q=1.f-x*x-y*y-square(2.f*z-1.f)+a*centre*centre;
    if(q<=0.f)return 0.f;
    float halfChord=sqrt(q/a),first=hi(-halfChord,-centre);
    if(first>=halfChord)return 0.f;
    return (halfChord-first)*(q-a*(halfChord*halfChord+halfChord*first+first*first)*(1.f/3.f));
}
// Ambient occlusion beneath a developing cumulus. Light the curled
// edge from the side, preserving the brighter sunward top, veil and Ac.
inline float sourceLight(Motion q,float z,float transmitted,float fwd){
    if(q.kind<-.5f)return (q.kind< -1.5f?.83f:.79f)+.14f*z+.41f*fwd;
    float direct=(.63f+fwd)*transmitted*q.beam;
    float level=.359f+.236f*z+direct;
    if(q.kind>.5f)return level;
    float active=bell((q.lift-1.35f)*.35f)*q.supply;
    float shelf=bell((.43f-z)*3.15f)*bell(q.depth/109.f)*(1.f-.73f*q.dissolve);
    // A more legible difference between a hard, lit growing top and
    // a ragged, exhausted remnant. Keep leeward cloud in shade.
    level+=.105f*active*(bell((z-.39f)*2.1f)*transmitted*q.beam-shelf);
    float multiple=.089f*sqrt(transmitted)*q.beam;
    return level-.054f+multiple-shelf*(.041f+.272f*direct)+.034f*bell((z-.37f)*2.f)*q.beam;
}
inline float radiance(float source){
    // Leave some contrast on the sunlit caps before encoding to the
    // compact cloud texture. Saturating at white erases all the relief.
    float over=hi(0.f,source-.76f);
    return source-over*over/(.265f+over);
}
// A slow, oblique field organises neighbouring plumes into distinct
// towers. Its metre-scale coordinates stay fixed as the envelope grows.
inline Coord towers(Motion q,float x,float y,float z){
    float a=x*q.rx,b=y*q.ry,h=z*q.depth-.37f*q.offset;
    return uv(q.ty+.018f*a-.009f*b+.003f*h,
              q.tz+.016f*b+.008f*a-.004f*h,
              q.tx+.013f*h);
}
inline float mass(Motion q,Flow p,Noise plume,Noise roll,Noise group){
    if(q.kind<-.5f){
        float grain=.49f*plume.billow+.21f*plume.eddy+.19f*roll.billow;
        float extent=bell((1.23f-p.r2)*2.1f);
        float z=p.height;
        if(q.kind< -1.5f){
            // Unconnected condensate, thin enough to see blue between the shreds.
            float rising=z-.46f-.39f*grain;
            float cut=grain+.26f*roll.eddy+.039f-.18f*p.r2-1.36f*rising*rising;
            return extent*bell((.28f-square(z-.5f))*5.7f)*bell(cut*4.6f);
        }
        float layer=z-.56f+.34f*p.r2-.27f*grain;
        float dome=bell((.234f-layer*layer)*4.35f);
        return extent*dome*bell((.99f-p.r2+grain)*1.17f)*(.64f+.34f*grain);
    }
    if(q.kind>.5f){
        float x=plume.billow,y=roll.billow;
        float t=p.height-.49f;
        float edge=1.02f-p.r2+.29f*plume.eddy+.26f*y;
        float e=bell(edge*2.75f)*bell((1.32f-p.r2)*3.f)*bell((.28f-t*t)*5.1f);
        if(q.kind>1.5f){
            float threads=bell(.42f+1.35f*x+.46f*plume.eddy);
            float veil=bell(.53f+1.27f*y+.62f*roll.eddy);
            return e*(.20f+.62f*veil)*(.29f+.58f*threads);
        }
        float m=.204f+.65f*x+.31f*y+.20f*plume.eddy-.22f*p.r2-1.08f*t*t;
        return e*bell((m+.08f)*3.2f)*(.75f+.27f*roll.eddy);
    }
    float z=p.height;
    float eddy=lerp(plume.eddy,roll.eddy,p.blend);
    float b=lerp(plume.billow,roll.billow,p.blend);
    float foot=baseHeight(q,p.r2,eddy+.54f*b+.47f*group.eddy);
    float transition=lo(35.f,.055f*q.depth)+1.f;
    float fringe=bell((z*q.depth-foot)/transition+.26f);
    float exposed=bell(z*1.9f);
    float torn=q.dissolve*(.44f-.11f*eddy);
    float cluster=group.billow+.55f*group.eddy;
    float strength=.53f+.0045f*q.tz+.15f*q.dissolve;
    float head=cluster*strength;
    // Break up the floor outboard of the saturated feeding plume.
    // Preserve a common central condensation level for the pilot.
    float rags=bell((p.r2-.12f)*2.2f)*(1.f-bell((z-.08f)*4.2f));
    float taper=(.035f+.0026f*q.ty)*z;
    float rim=.603f+.00063f*q.tx-p.r2-taper-torn+.81f*b+.37f*eddy+head*(.89f+.51f*exposed)
              -rags*(.19f+.21f*q.dissolve-.34f*group.eddy);
    float cap=p.top+(.31f*b+.165f*eddy+.76f*head)*(1.f-.55f*q.spread)-torn*.44f;
    float pulse=bell((q.lift-1.4f)*.35f)*q.supply*(1.f-q.spread);
    float v=lo(rim+.082f*pulse*(1.f-exposed),
               1.9f*(cap+.096f*pulse*bell((.8f-p.r2)*1.4f)));
    float outer=bell((1.33f-p.r2)*3.f)*bell((1.088f-z)*8.f);
    float shelf=bell((.32f-z)*4.8f)*(1.f-q.dissolve);
    float material=hi(.08f,.74f+.29f*b+.18f*eddy+.14f*shelf+.16f*head);
    return (.80f+.18f*q.spread+.42f*q.dissolve)*outer*fringe*bell((v+.089f)*(2.55f+1.75f*exposed+1.62f*pulse))*material;
}
} // namespace cloudflow
#endif
