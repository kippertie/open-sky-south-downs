#pragma once
// Included inside reach. Terrain returns near a cutting often include a
// ditch on one side of the track. Infer the formation from longitudinal
// samples of the mapped way. Roads, ballast, tyre contact and the terrain
// under them must all use the same surface, including on a replay seek.
namespace formation_fit {
struct Patch {
    float w=0,x=0,y=0,z=0,xx=0,xy=0,yy=0,xz=0,yz=0,cover=0;
    void add(float u,float v,float h,float nx,float ny,float weight,float side){
        w+=weight;x+=weight*u;y+=weight*v;z+=weight*h;
        xx+=weight*(u*u+side*nx*nx);
        yy+=weight*(v*v+side*ny*ny);
        xy+=weight*(u*v+side*nx*ny);
        xz+=weight*u*h;yz+=weight*v*h;
    }
    float level()const{
        // Local least squares plane, penalising crossfall much more
        // strongly than longitudinal grade. At a junction both ways
        // contribute in proportion to their width and station spacing.
        float s=1.f/w;
        float a=xx-x*x*s+.11f*w,b=xy-x*y*s,c=yy-y*y*s+.11f*w;
        float d=xz-x*z*s,e=yz-y*z*s;
        float inv=1.f/std::max(.001f*w*w,a*c-b*b);
        float dx=(c*d-b*e)*inv,dy=(a*e-b*d)*inv;
        return (z-x*dx-y*dy)*s;
    }
};
}
inline void Page::formWays(const Entry& e){
    formation.reset();
    if(core||!e.tier||map.empty())return;
    const float step=pitch();
    const int last=int(600/step),stride=last+1;
    std::vector<formation_fit::Patch> sum;
    // A raised bridge is a separate deck. Its mask must not cut a hole
    // in the lower railway. Where a mapped lane spans a narrow drain,
    // the road deck continues over the culvert, not down into the ditch.
    auto protectedBank=[](uint32_t mask){
        unsigned line=(mask&255u),water=(mask>>29)&3u,road=(mask>>8)&255u;
        if(water==3u&&line>=104u&&road>=77u&&!(mask>>31))return false;
        return water==2u||line<129u;
    };
    auto station=[&](float a,float b,float fx,float fy,float spacing,float half,int kind){
        if(a<0.f||b<0.f||a>600.f||b>600.f||protectedBank(at(x+a,y+b)))return;
        const bool rail=kind==16;
        const float inner=half+(rail?.91f:.68f)*step;
        const float feather=.55f+step*1.11f;
        const float radius=inner+feather;
        const float length=std::max(step*2.1f,rail?29.f:kind<3?22.f:kind<6?14.f:10.f);
        const float span=std::min(.75f*half,rail?.61f:1.08f);
        float low=surveyHeight(a,b);
        auto side=[&](float k){
            return surveyHeight(std::clamp(a-fy*k,0.f,600.f),std::clamp(b+fx*k,0.f,600.f));
        };
        float l=side(-span),r=side(span);
        // Prefer the measured crown, replacing a single bad return with
        // the interval between the two samples either side of the line.
        float height=std::clamp(low,std::min(l,r)-.036f,std::max(l,r)+.036f);
        float dx=std::abs(fx)*length+std::abs(fy)*radius;
        float dy=std::abs(fy)*length+std::abs(fx)*radius;
        int left=std::max(1,int((a-dx)/step)),right=std::min(last-1,int((a+dx)/step));
        int bottom=std::max(1,int((b-dy)/step)),top=std::min(last-1,int((b+dy)/step));
        if(sum.empty())sum.resize(stride*stride);
        float importance=spacing*(rail?1.21f:kind<3?1.38f:kind<6?1.f:.58f)/length;
        float across=rail?85.f:19.f;
        for(int j=bottom;j<=top;++j)for(int i=left;i<=right;++i){
            float u=a-i*step,v=b-j*step;
            float q=fx*u+fy*v,h=fy*u-fx*v;
            float d=q/length,k=h/radius;
            if(d*d>=1.f||k*k>=1.f)continue;
            float run=1.f-d*d,edge=1.f-k*k;
            auto& p=sum[j*stride+i];
            p.add(u,v,height,-fy,fx,importance*run*run*run*edge*edge,across);
            float tip=std::max(0.f,std::abs(q)-spacing*.5f);
            float range=std::sqrt(h*h+tip*tip);
            p.cover=std::max(p.cover,elements::ease((radius-range)/feather));
        }
    };
    for(int slot=0;slot<9;++slot){
        xcstreets::Index source(slot==4?e.streets:adjoining[slot]);
        float dx=600.f*(slot%3-1),dy=600.f*(slot/3-1);
        for(unsigned i=0;i<source.count;++i){
            xcstreets::Segment s;
            std::memcpy(&s,source.bytes+i*sizeof(s),sizeof(s));
            if(!s.kind||(s.kind>8&&s.kind!=16)||s.half<1000||s.half>7500)continue;
            float a=dx+s.ax/32.f,b=dy+s.ay/32.f;
            if(a< -19.f||b< -19.f||a>619.f||b>619.f)continue;
            float ex=(s.bx-s.ax)/32.f,ey=(s.by-s.ay)/32.f;
            float run=std::sqrt(ex*ex+ey*ey);
            if(run<.045f||run>18.1f)continue;
            int n=int(std::ceil(run/std::max(2.6f,step*.8f)));
            for(int j=0;j<n;++j){
                float u=(j+.5f)/n;
                station(a+ex*u,b+ey*u,ex/run,ey/run,run/n,s.half*.001f,s.kind);
            }
        }
    }
    if(sum.empty())return;
    auto lift=std::make_shared<std::vector<int16_t>>(sum.size(),0);
    for(int j=1;j<last;++j)for(int i=1;i<last;++i){
        int k=j*stride+i;
        auto& p=sum[k];
        if(p.cover<=0.f||p.w<.015f)continue;
        float a=i*step,b=j*step;
        auto mask=at(x+a,y+b);
        if(protectedBank(mask))continue;
        unsigned kind=(mask>>8)&255;
        if(kind==44||kind==210||kind==225)continue;
        float v=surveyHeight(a,b);
        float shift=p.level()-v;
        // Do not move shared boundary vertices, stream banks, very steep
        // scarps or the floors of mapped buildings. Coarser pages use a
        // smaller correction because a node supports more adjacent land.
        float seam=std::min({a,b,600.f-a,600.f-b});
        float influence=p.cover*elements::ease(seam/11.f);
        if(kind<77u)influence*=elements::ease(((mask&255u)-128.f)/12.f);
        // The interpolated 5 m blocker can extend across a narrow lane.
        // Protect the footprint itself, not a blurred roof above paving.
        if(!built.empty()&&built[cell(x+a,y+b)].roof>12){
            if(fronts.inWall(-100.f,-100.f,a,b,-.81f))influence*=.09f;
            else if(kind<77u)influence*=.11f+.89f*elements::ease((p.cover-.23f)/.55f);
        }
        if(!native)influence*=step>5?.38f:.69f;
        float limit=kind>75?2.1f:1.76f;
        influence*=1.f-elements::ease((std::abs(shift)-limit)*.51f);
        (*lift)[k]=int16_t(std::lround(1000.f*std::clamp(shift,-limit,limit)*influence));
    }
    formation=std::move(lift);
}
