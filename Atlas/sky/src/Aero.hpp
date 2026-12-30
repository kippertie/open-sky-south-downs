#pragma once
#include "Core.hpp"
#include "Planform.hpp"

// SI, X forward, Y starboard, Z down. Shared unsteady strip solver for
// the 18 m and the G 109 B. Section curves, interference and stiffness
// are engineering estimates. No measured spin derivatives or trajectory fits.
namespace aero {
constexpr double gravity=9.80665, rho0=1.225, rad=ship::rad;
constexpr double v2=2.*ship::dryMass*gravity/(rho0*ship::area);
inline double square(double a){return a*a;}
inline double sat(double x){return std::clamp(x,0.,1.);}
inline double smooth(double a,double b,double x){double t=sat((x-a)/(b-a));return t*t*(3.-2.*t);}
inline double relax(double a,double b,double rate,double h){return a+(b-a)*(-std::expm1(-rate*h));}

constexpr int n=FlowHistory::stations, count=2*n;
constexpr double dy=ship::halfSpan/n;
struct Strip {
    double y,x,z,chord,incidence,flap,aileron,spoiler,flex,slope,flexSlope,sweep;
};
constexpr double factor=.07957747154594767; // 1/(4 pi)
struct Lattice {
    Strip strip[count];
    double inner[count][count],outer[count][count];
    double nearLoss[count]{},farLoss[count]{};
    template<class Wing> explicit Lattice(Wing){
        constexpr double dy=Wing::halfSpan/n;
        for(int j=0;j<count;++j){
            double sign=(j&1)?1.:-1.,y=(j/2+.5)*dy;
            double l=y-dy*.5,r=l+dy;
            auto overlap=[&](double a,double b){return std::max(0.,std::min(r,b)-std::max(l,a))/dy;};
            strip[j]={sign*y,Wing::quarter(y),-Wing::height(y),Wing::chord(y),Wing::incidence(y),
                overlap(Wing::flapStart,Wing::aileronStart),overlap(Wing::aileronStart,Wing::aileronEnd),
                overlap(Wing::brakeStart,Wing::brakeEnd),Wing::flexShape(y),
                sign*(Wing::height(r)-Wing::height(l))/dy,
                sign*(Wing::flexShape(r)-Wing::flexShape(l))/dy,
                sign*(Wing::quarter(r)-Wing::quarter(l))/dy};
        }
        // Excess velocity over the semi-infinite horseshoe for a
        // rectangular loop closed by a transverse filament at x=-L.
        // The finite-leg and closing-segment terms combine to
        // (sqrt(L²+y²)-L)/(Ly), rationalised here. Project these two
        // short-lived corrections into the undeformed wing plane.
        for(int i=0;i<count;++i)for(int j=0;j<count;++j){
            double offset=strip[i].y-strip[j].y;
            auto closed=[&](double distance){
                auto leg=[&](double y){
                    return y/(distance*(std::hypot(distance,y)+distance));
                };
                return factor*(leg(offset+dy*.5)-leg(offset-dy*.5));
            };
            inner[i][j]=closed(.60*strip[j].chord);
            outer[i][j]=closed(3.80*strip[j].chord);
            // Project each kernel on a locally coherent change in
            // circulation for the dissipative part of the short wake.
            nearLoss[i]+=inner[i][j];
            farLoss[i]+=(1.+.60/3.20)*outer[i][j];
        }
    }
};
inline const Lattice lattice{Planform<false>{}}, touringLattice{Planform<true>{}};

// Linear fin derivative used by both the four tail strips and the
// optional pedal coordinator. The actual loads still use local flow.
constexpr double finSlope=3.20,rudderGain=.53;
struct FinGeometry {
    double area=0,arm=0,height=0;
    template<class Wing> explicit FinGeometry(Wing){
        const double ds=(Wing::tailHeight-Wing::finBottom)/4.;
        for(int i=0;i<4;++i){
            const double z=Wing::finBottom+(i+.5)*ds;
            const double stripArea=ds*Wing::finChord(z);
            area+=stripArea;
            arm-=stripArea*Wing::finQuarter(z);
            height+=stripArea*z;
        }
        arm/=area;height/=area;
    }
};
inline const FinGeometry finGeometry{Planform<false>{}}, touringFin{Planform<true>{}};

// Induced work uses a common, deformed cross-section of the wake.
// Gamma jumps at the 33 edges are the trailing vortex strengths.
// Integrating each log-potential difference exactly over the receiving
// span gives a reciprocal operator, including across the root. Heights
// include instantaneous dihedral and bending, flow remains streamwise.
struct Trefftz {
    double w[count][count],tail[count];
    template<class Wing> Trefftz(double left,double right,const Lattice& lattice,Wing){
        constexpr double dy=Wing::halfSpan/n;
        constexpr double core=.21;
        double phi[count+1][count+1],height[count+1];
        for(int i=0;i<=count;++i){
            const double y=(i-n)*dy;
            height[i]=Wing::height(y)+(y<0?left:right)*Wing::flexShape(y);
            for(int j=0;j<=i;++j){
                double r2=square((i-j)*dy)+square(height[i]-height[j]);
                phi[i][j]=phi[j][i]=.5*factor/dy*std::log(r2+square(core));
            }
        }
        auto edge=[](int i){return (i&1)?n+i/2:n-1-i/2;};
        for(int i=0;i<count;++i){
            const int a=edge(i);
            for(int j=0;j<=i;++j){
                const int b=edge(j);
                w[i][j]=w[j][i]=phi[a+1][b]+phi[a][b+1]-phi[a+1][b+1]-phi[a][b];
            }
            // Average bound and trailing filament influence over the
            // horizontal stabilizer with two-point Gauss integration.
            const auto& strip=lattice.strip[i];
            const double h=Wing::tailHeight-.5*(height[a]+height[a+1]);
            const double d=Wing::tailArm+strip.x;
            auto end=[&](double y){
                double radius=std::sqrt(d*d+h*h+y*y);
                return factor*(y*(1.+d/radius)/(y*y+h*h)+d*y/((d*d+h*h)*radius));
            };
            auto point=[&](double y){return end(y+.5*dy)-end(y-.5*dy);};
            const double offset=Wing::tailSpan*.28867513459481287;
            tail[i]=.5*(point(strip.y+offset)+point(strip.y-offset));
        }
    }
};

// Wind expressed as aircraft velocity minus local air velocity in body axes.
// A static tunnel may provide only centre, two tips and tail vectors.
struct Inflow {
    Axis centre,left,right,tail;
    double wind=0,leftZ=0,rightZ=0;
    const Axis* local=nullptr;
    const double* vertical=nullptr;
    const Axis* tailPanels=nullptr; // four tailplane strips followed by four fin strips
};
struct Loads {
    Axis force{},moment{};
    double bending[2]={};
    void apply(Axis r, Axis f, double pitch=0.){
        force=force+f;
        moment=moment+r.cross(f);
        moment.y+=pitch;
    }
};
// Smooth approach to a section lift limit. The separated branch continues
// through reversed flow. Parameters below specify onset and transition width.
inline double limited(double lift,double maximum,double shoulder){
    double remaining=std::max(0.,maximum+shoulder-lift);
    return lift<=maximum-shoulder?lift:maximum-square(remaining)/(4.*shoulder);
}
inline void separate(double& f,double target,double chordsPerSec,double h){
    f=relax(f,target,chordsPerSec/(target>f?2.5:5.),h);
}
struct Element {
    Axis r,normal;
    double u,d,inv,q,cl,cd,cm;
    Axis chordAxis{1,0,0};
};
inline Axis section(const Element& e,double L,double D){
    // Resolve loads perpendicular and parallel to the *local* path.
    Axis F=e.normal*((-L*e.u-D*e.d)*e.inv);
    F=F+e.chordAxis*((L*e.d-D*e.u)*e.inv);
    return F;
}
// Fraction of dynamic pressure lost by deflecting a sealed plain surface.
// Below the useful camber range the penalty is predominantly viscous.
// Beyond that range a separated pocket grows behind the hinge. No drag
// term depends directly on the input device, rate or commanded attitude.
inline double hingeLoss(double deflection,double hinge,double optimum,double useful){
    const double ratio=(1.-hinge)/.24;
    const double travel=std::abs(deflection),beyond=std::max(0.,travel-useful);
    return ratio*(.039*square(deflection)+.17*square(beyond))
           +.013*ratio*square(deflection-optimum);
}
inline double profile(double cl,double deflection,double re){
    // Reynolds band and a travelling low-drag bucket. The centre shifts
    // with local camber. Incidence and separation set additional losses.
    double r=std::clamp(re*.000001,.25,4.);
    double floor=.00525+.00124/std::sqrt(r)+.0012*square(std::max(0.,1.-r));
    // A reflexed setting delays transition at small positive lift
    // on the faster sections. The gain decays on leaving that bucket.
    const double reflex=smooth(.0,.080,-deflection);
    const double laminar=smooth(.75,2.2,r)*(1.-smooth(.35,.72,std::abs(cl)));
    floor-=laminar*(.00046+.00118*reflex);
    // Additional high-lift profile loss as laminar flow gives way to
    // earlier transition. Keep the low-CL cruise bucket unchanged.
    floor+=.00265*smooth(.92,1.43,cl);
    double off=cl-(.61+2.35*deflection);
    return floor+.00325*square(off)+.033*square(std::max(0.,std::abs(off)-.32));
}
// E 580 family estimate. Fit the low-speed side and cruise side separately.
// Lift and viscous work still come from each strip at its own Reynolds
// number. Projected area for the fixed gear is outside this profile term.
inline double touringProfile(double cl,double re){
    const double r=std::clamp(re*1.e-6,.25,4.);
    const double lower=std::max(0.,.53-cl),upper=std::max(0.,cl-.72);
    return .00545+.00172/std::sqrt(r)+.00075*square(1.-std::min(1.,r))
           +.010*square(lower)+.004*square(upper)+.0012*smooth(.27,.51,cl)
           +.021*square(std::max(0.,cl-.60))+.0044*smooth(.752,1.010,cl);
}
// Band-limited separated-flow forcing. Each local process is keyed
// entirely by the saved flight, including the seed and filter state.
// Correlation times scale with local convective speed. Subtracting
// a slower mean rejects static pressure bias. The bounded innovation
// has zero mean and approximately unit variance before filtering.
inline double eddy(FlowHistory& hist,double& fast,double& slow,double passage){
    if(hist.meanOnly)return 0.;
    auto draw=[&](){
        auto& x=hist.seed;
        if(!x)x=0x452bd43u;
        x^=x<<13;x^=x>>17;x^=x<<5;
        return (double(x)+.5)*(1./2147483648.)-1.;
    };
    double innovation=draw();
    innovation+=draw();innovation+=draw();
    const double a=std::exp(-passage/.78);
    fast=a*fast+std::sqrt(1.-a*a)*innovation;
    slow+=(1.-std::exp(-passage/5.5))*(fast-slow);
    return fast-slow;
}
template<bool touring> inline Loads solve(Flight& f,const Inflow& air,double rho,double h){
    using Wing=Planform<touring>;
    constexpr double dy=Wing::halfSpan/n;
    const auto& lattice=touring?touringLattice:aero::lattice;
    const Axis omega{f.rollRate,f.pitchRate,f.yawRate};
    const Deflections& ctrl=f.surfaces;
    auto& hist=f.flow;
    const double v=std::max(.01,air.centre.length());
    double qS=.5*rho*v*v*Wing::area;
    // The image vortex reduces the induced work within the last few
    // metres. Retain lift-induced curvature at the stall and in a flare.
    const double clearance=touring?std::max(.20,f.tourer.wingClearance):100.;
    const double nearGround=touring?.73/(1.+square(16.*clearance/grob::span)):0.;
    const double washSpeed=touring?std::max(0.,f.tourer.engine.slipstream):0.;
    Loads total;
    f.profileDrag=f.inducedDrag=f.surfaceDrag=f.detachedDrag=0;
    f.gearDrag=f.brakeDrag=f.bodyDrag=f.tailDrag=0;
    const double viscosity=1.7894e-5*std::pow(std::clamp(rho/rho0,.18,1.1),.18);
    Element e[count];
    double gamma[count],wake=0.,dragArea=0.;
    double root=0,tip=0,rootA=0,tipA=0,half[2]={},warning=0;
    int inboardCount=0;
    // Strip kinematics and local attached-flow data. The force is
    // resolved at the quarter chord. Angle is sampled half a chord aft
    // to include the pitch-rate term in the section boundary condition.
    struct Local {
        double t,delta,spoiler,shift,speed,pitchVelocity,reynolds;
        double sep,angle,onset,peak,limit,loss,convective,pressure,dcl;
    } state[count]{};
    double w[count]{},eddies[count]{};
    for(int i=0;i<count;++i){
        const Strip& s=lattice.strip[i];
        const int side=i&1;
        const double flex=side?f.flexRight:f.flexLeft, flexRate=side?hist.flexRateR:hist.flexRateL;
        const double t=std::abs(s.y)/Wing::halfSpan;
        const Axis ambient=air.local?air.local[i]:air.centre+((side?air.right:air.left)-air.centre)*t;
        const double phi=Structure::shape(t);
        const Axis r{s.x+f.cgShift,s.y,s.z-flex*s.flex-f.structure.mode*phi};
        const double slope=s.slope+flex*s.flexSlope+
            f.structure.mode*t*(8.4*t-3.6)*(side?1.:-1.)/Wing::halfSpan;
        const Axis normal=Axis{0,slope,1}.unit();
        // The section plane is normal to the local quarter-chord
        // tangent. This preserves the effect of slip on swept tips and
        // keeps lift work zero in the local air-relative velocity.
        const Axis chordAxis=Axis{s.sweep,1,-slope}.cross(normal).unit();
        Axis motion=ambient+omega.cross(r);
        if constexpr(touring){
            // Only the roots sit in the contracted propeller stream.
            motion.x+=.68*washSpeed*std::exp(-square(s.y/.76));
        }
        // Keep the low-speed first-mode arithmetic identical to 0.5.
        motion.z-=flexRate*s.flex;
        motion.z-=f.structure.modeRate*phi;
        const double u=chordAxis.dot(motion),d=normal.dot(motion),speed=std::sqrt(u*u+d*d+1.e-12);
        const double da=(side?ctrl.right:ctrl.left)*s.aileron;
        const double df=ctrl.flap*s.flap;
        const double spoiler=ctrl.brake*s.spoiler;
        auto& a=state[i];
        a.t=t; a.delta=df+da; a.spoiler=spoiler;
        if constexpr(touring)
            a.shift=2.63*rad+.46*da-.170*spoiler-.044*ctrl.brake*smooth(.20,.44,t)*(1.-smooth(.45,.62,t));
        else
            a.shift=2.80*rad+.40*df+.48*da-.043*spoiler+.15*f.structure.twist*phi;
        a.speed=speed;
        a.convective=speed*h/s.chord;
        a.reynolds=rho*speed*s.chord/viscosity;
        a.pitchVelocity=.5*s.chord*normal.dot(omega.cross(chordAxis*(-1.)));
        e[i]={r,normal,u,d,1./speed,.5*rho*speed*speed*s.chord*dy,0,0,0,chordAxis};
        w[i]=hist.induced[i];
        eddies[i]=eddy(hist,hist.gust[i],hist.filtered[i],a.convective);
    }

    // Adjacent stations share pressure structures over a few local
    // chords. A common centre section overlaps the two half-wings.
    // The outer panels have independent disturbances even in still air.
    for(int i=0;i<count;++i){
        double sum=0,norm=0;
        for(int j=-2;j<=2;++j){
            int k=i+2*j;
            if(k<0)k=-1-k;
            if(k>=count)continue;
            const double weight=1./(1.+.66*j*j);
            sum+=weight*eddies[k];norm+=weight*weight;
        }
        state[i].pressure=sum/std::sqrt(norm);
    }

    const Trefftz sheet(f.flexLeft,f.flexRight,lattice,Wing{});
    // The wake carries near and older circulation, transported in
    // chord-passage time. Subtract consecutive circulation strengths
    // to close each ring. Shed vorticity vanishes in steady flight.
    // B = W*Gamma + R1*(Gamma-G1) + R2*(G1-G2).
    double instantaneous[count][count],history[count]{};
    for(int i=0;i<count;++i)for(int j=0;j<count;++j){
        const double near=lattice.inner[i][j],far=lattice.outer[i][j];
        instantaneous[i][j]=(1.-nearGround)*sheet.w[i][j]+near;
        history[i]+=(far-near)*hist.attached[j]-far*hist.far[j];
    }
    auto downwash=[&](const double* coefficients){
        double down=0.;
        for(int j=0;j<count;j+=2)
            down+=coefficients[j]*gamma[j]+coefficients[j+1]*gamma[j+1];
        return down;
    };
    // Iterate a common time level. The under-relaxation damps spatial
    // seesaw at hinge transitions. Physical memory advances only once.
    constexpr int passes=7;
    for(int iteration=0;iteration<passes;++iteration){
        for(int i=0;i<count;++i){
            auto& a=state[i];const auto& s=lattice.strip[i];
            a.angle=std::atan2(e[i].d+a.pitchVelocity-w[i],e[i].u)+s.incidence;
            const double local=a.angle+a.shift;
            const double absA=std::abs(local);
            const double sign=std::copysign(1.,local);
            // At positive camber the lift limit increases more slowly
            // than the attached lift. Low-Re sections lose margin first.
            double lowRe=sat(1.-a.reynolds/1.e6);
            if constexpr(touring){
                const double brakeInset=ctrl.brake*smooth(.13,.26,a.t)*(1.-smooth(.48,.72,a.t));
                a.peak=((local>=0?1.86:1.02)+sign*.75*a.delta-.741*a.spoiler-.08*lowRe-.262*brakeInset)
                      *(1.-.215*f.wetness);
            }else{
                a.peak=((local>=0?1.55:.98)+sign*.94*a.delta-.22*a.spoiler-.045*lowRe)*
                       (1.-.07*f.wetness);
            }
            // A little more attached tip during a slow, loaded turn. Leave
            // the inner break and the fully separated branch intact.
            double reserve=smooth(.38,.91,a.t)*smooth(.04,.18,local);
            a.onset=a.peak/6.08-.057+.060*a.t*a.t+.010*reserve;
            // Delay detachment during an incidence rise, and vice versa.
            const double delta=hist.initialized?std::clamp(local-hist.rawAlpha[i],-.050,.050):0.;
            const double delayed=std::abs(local-.55*delta)+.005*hist.separation[i];
            const double target=smooth(a.onset,a.onset+.122,delayed);
            const double tau=target>hist.separation[i]?3.3+.8*reserve:5.-.45*reserve;
            a.sep=target+(hist.separation[i]-target)*std::exp(-a.convective/tau);
            const double attached=square(.5+.5*std::sqrt(std::max(0.,1.-a.sep)));
            double bound=sign*limited(6.08*absA,a.peak,.16);
            a.limit=bound*(.86+.14*attached);
            a.loss=smooth(.58+.035*reserve,1.,a.sep)*(.46+.54*smooth(.29,.52,absA));
            const double clQS=a.limit*(1.-a.loss)+a.loss*.79*std::sin(2.*a.angle);
            // Pressure fluctuations act on the wing itself. Amplitudes
            // are estimated from the order of section lift scatter in
            // stall tests, with an extended separated shear layer.
            const double active=smooth(.002,.47,a.sep);
            a.dcl=(.041+.028*a.sep)*std::sqrt(active)*a.pressure;
            e[i].cl=clQS+a.dcl;
            gamma[i]=.5*s.chord*a.speed*e[i].cl;
        }
        if(iteration==passes-1)break;
        double residual=0;
        for(int i=0;i<count;++i){
            double step=downwash(instantaneous[i])+history[i]-w[i];
            residual=std::max(residual,std::abs(step));
            w[i]+=(touring?.34:.54)*step;
        }
        if(residual<2.e-5)break;
    }

    double pressurePower=0,wakeLoss[count];
    for(int i=0;i<count;++i){
        auto& a=state[i];const auto& s=lattice.strip[i];auto &elem=e[i];
        pressurePower+=s.chord*dy*square(a.dcl);
        hist.rawAlpha[i]=hist.initialized?relax(hist.rawAlpha[i],a.angle+a.shift,a.speed/(2.8*s.chord),h):a.angle+a.shift;
        const double oldNear=hist.attached[i],oldFar=hist.far[i];
        hist.attached[i]=relax(hist.attached[i],gamma[i],a.speed/(.60*s.chord),h);
        hist.far[i]=relax(hist.far[i],hist.attached[i],a.speed/(3.20*s.chord),h);
        // The two convecting lags leave a velocity defect as loading
        // changes. Retain the dissipative part, omitting recoverable
        // near-field storage. Mid-step circulation differences, m²/s.
        const double near=.5*(oldNear+hist.attached[i]);
        const double far=.5*(oldFar+hist.far[i]);
        wakeLoss[i]=rho*dy*(lattice.nearLoss[i]*square(gamma[i]-near)
                           +lattice.farLoss[i]*square(near-far));
        hist.induced[i]=w[i];
        hist.separation[i]=a.sep;
        const double cl=elem.cl;
        const double cp=(touring?touringProfile(cl,a.reynolds):profile(cl,a.delta,a.reynolds))
                         +ship::wetProfileCd*f.wetness;
        // Outboard control motion relative to the matched flap schedule.
        // Strong reflex opens the lower side of the hinge. Differential
        // drag on the up-going flaperon also relieves adverse yaw.
        const double rollDeflection=((i&1)?ctrl.right:ctrl.left)-.83*ctrl.flap;
        const double rollLoss=.080*square(rollDeflection)+.14*square(std::min(0.,rollDeflection+.08));
        const double ch=hingeLoss(a.delta,Wing::wingHinge,0.,.13)+s.aileron*rollLoss;
        const double cb=(touring?.395:.260)*a.spoiler;
        // Chordwise suction loss tends toward the normal-force limit
        // as separated area grows. Blend to plate drag at full break.
        const double sine=std::sin(a.angle);
        // The suction loss saturates once the aft low-pressure
        // region opens up. The plate branch replaces it at the break.
        const double fraction=touring?square(a.sep)/(.62+1.8*square(a.sep)):a.sep/(.072+2.1*a.sep);
        const double cs=fraction*std::abs((a.limit+a.dcl)*sine)*(1.-a.loss)+a.loss*(.024+1.25*sine*sine);
        elem.cd=cp+ch+cb+cs;
        f.profileDrag+=elem.q*cp;
        f.surfaceDrag+=elem.q*ch;
        f.brakeDrag+=elem.q*cb;
        f.detachedDrag+=elem.q*cs;
        // Rearward pressure-centre travel before the main lift break.
        elem.cm=(-.061-.225*a.delta+.018*a.spoiler-(.20*a.sep+.055)*a.sep*cl)*(1.-a.loss)-.22*a.loss*cl
                -.32*a.dcl*(1.-a.loss);
        if constexpr(touring)elem.cm+=(-.032+.009*a.spoiler)*(1.-a.loss);
        if(std::abs(s.y)<Wing::tailSpan*.5){
            dragArea+=s.chord*elem.cd;
            ++inboardCount;
        }
        wake+=sheet.tail[i]*gamma[i];
        auto& data=f.strips[i];
        data.alpha=float(a.angle);
        data.wind=float(air.vertical?air.vertical[i]:ship::mix(air.wind,(i&1)?air.rightZ:air.leftZ,a.t));
        double area=s.chord*dy;
        half[i&1]+=area*a.sep;
        if(a.t<.5){root+=area*a.sep;rootA+=area;}
        if(a.t>.65){tip+=area*a.sep;tipA+=area;}
        warning+=area*smooth(a.onset-.010,a.onset+.043,std::abs(a.angle+a.shift));
    }
    hist.initialized=true;
    f.sepL=2.*half[0]/Wing::area;f.sepR=2.*half[1]/Wing::area;
    f.stall=.5*(f.sepL+f.sepR);f.rootSep=root/rootA;f.tipSep=tip/tipA;
    f.shudder=relax(f.shudder,warning/Wing::area,14,h);
    double bend[2]={},lift=0,drag=0;
    for(int i=0;i<count;++i){
        // Far-wake induced work plus unsteady dissipation. Each is zero
        // at zero lift in an empty wake. The latter vanishes at trim.
        const double down=(1.-nearGround)*downwash(sheet.w[i]);
        auto& a=e[i];
        const Strip& s=lattice.strip[i];
        double L=a.q*a.cl,D=a.q*(a.cd+a.cl*down*a.inv)+wakeLoss[i];
        f.inducedDrag+=L*down*a.inv+wakeLoss[i];
        Axis F=section(a,L,D);
        total.apply(a.r,F,a.q*s.chord*a.cm);
        f.strips[i].lift=float(L);f.strips[i].drag=float(D);
        bend[i&1]-=F.z*s.flex;
        total.bending[i&1]-=F.z*std::abs(s.y);
        lift+=L;drag+=D;
    }
    f.clWing=lift/qS; f.cdWing=drag/qS;
    // First bending mode, metres at the tip. Generalized aerodynamic
    // loads and point velocities use the same mode shape.
    auto flex=[&](double load,double& x,double& dx){
        if constexpr(touring)dx+=h*(load-7700.*x-288.*dx)/36.;
        else{
            const double m=23.+.06*f.ballast;
            dx+=h*(load-3350.*x-167.*dx)/m;
        }
        x+=h*dx;
    };
    flex(bend[0],f.flexLeft,hist.flexRateL);flex(bend[1],f.flexRight,hist.flexRateR);
    // Two lags approximate convection from the wing to the tail. See
    // Trefftz for vortex influence averaged over the stabilizer.
    double convect=2.*std::abs(air.centre.x)/Wing::tailArm;
    hist.wake=relax(hist.wake,wake*(1.-nearGround),convect,h);
    f.downwash=relax(f.downwash,std::atan2(hist.wake,v),convect,h);
    // Approximate deficit from momentum conservation in a Gaussian wake.
    // dragArea here is mean inboard drag area per metre span. Project the
    // convected wake onto each empennage station. The wake broadens as
    // separation increases, so a high T-tail can miss its centre entirely.
    hist.wakeDrag=relax(hist.wakeDrag,dragArea/inboardCount,.5*convect,h);
    const double centreHeight=Wing::height(0.)+Wing::tailArm*(air.centre.z/v-f.downwash);
    const double width=.15+.21*f.rootSep;
    // A broad turbulent layer can reach the T-tail even when the
    // narrower region of mean momentum deficit passes below it. Filter
    // the wing-root separation and convect this strength to the tail.
    hist.convected=relax(hist.convected,f.rootSep,.5*convect,h);
    const double wakeNoise=eddy(hist,hist.wakeBuffet,hist.wakeOffset,v*h/.66);
    const double reach=.35+.25*hist.convected;
    const double wash=.069*std::sqrt(hist.convected)*wakeNoise*
                      std::exp(-.5*square((Wing::tailHeight-centreHeight)/reach));
    // The response supplied to head and sound is an envelope of the
    // same pressure field, not an additional force on the airframe.
    const double power=pressurePower/Wing::area+square(.85*wash);
    f.unsteady=std::sqrt(relax(square(f.unsteady),sat(power/square(.052)),8.,h));
    auto empennage=[&](bool fin){
        // Quarter-chord tail and vertical-fin elements, with finite aspect
        // ratio slopes and a separated branch. Positive rudder drives the
        // tail LEFT. The incidence incorporates local rotational velocity.
        double span=fin?Wing::tailHeight-Wing::finBottom:Wing::tailSpan;
        Axis nrm=fin?Axis{0,1,0}:Axis{0,0,1};
        double& sep=fin?hist.fin:hist.tail;
        double alpha=0,target=0,integral=0;
        for(int j=0;j<4;++j){
            double s=span*((j+.5)*.25)+(fin?Wing::finBottom:-.5*span);
            double c=fin?Wing::finChord(s):Wing::tailChord(s);
            Axis r=fin?Axis{Wing::finQuarter(s)+f.cgShift,0,-s}:
                Axis{Wing::tailQuarter(s)+f.cgShift,s,-Wing::tailHeight};
            Axis motion=(air.tailPanels?air.tailPanels[(fin?4:0)+j]:air.tail)+omega.cross(r);
            if constexpr(touring){
                // The lower fin intercepts the slipstream, and the high
                // tailplane normally remains outside the fast core.
                const double jet=washSpeed*std::exp(-square(r.y/.77)-square((r.z+.06)/.84));
                motion.x+=.76*jet;
                if(fin)motion.y+=.014*jet;
            }
            double u=motion.x,d=motion.dot(nrm),speed=std::sqrt(u*u+d*d+1.e-12);
            double flow=std::atan2(d,u);
            double angle=flow-(fin?0.:f.downwash+wash+(touring?1.78:1.25)*rad);
            double a=angle+(fin?rudderGain*ctrl.rudder:.52*ctrl.elevator);
            double cl=std::copysign(limited(std::abs(a)*(fin?finSlope:4.30),fin?1.12:1.20,.19),a);
            cl=cl*(1.-sep)+sep*.89*std::sin(2.*(angle+.6*(a-angle)));
            // A fin slope of 3.2/rad reaches the shoulder near .29 rad.
            // Let it approach that load before rolling off a large pedal.
            target+=.25*smooth(fin?.30:.23,fin?.54:.46,std::abs(a)+.015*sep);
            double cd=.0075+(fin?.095:.061)*cl*cl+sep*(.14+1.45*square(std::sin(angle)));
            double control=hingeLoss(fin?ctrl.rudder:ctrl.elevator,fin?Wing::finHinge:Wing::tailHinge,0.,.10);
            // Extra pocket loss at the large tail deflections used in
            // manoeuvres. The useful range includes clean cruise trim.
            const double travel=std::abs(fin?ctrl.rudder:ctrl.elevator);
            control+=(fin?.080:.50)*square(std::max(0.,travel-(fin?.18:.11)));
            double shape=std::exp(-.5*square((-r.z-centreHeight)/width));
            double deficit=.19947*hist.wakeDrag/width*shape;
            double q=.5*rho*speed*speed*c*span*.25*square(1.-sat(deficit));
            f.tailDrag+=q*cd;
            f.surfaceDrag+=q*control;
            Axis F=section({r,nrm,u,d,1./speed,q,cl,cd,0},q*cl,q*(cd+control));
            total.apply(r,F);
            integral+=F.dot(nrm);
            alpha+=.25*angle;
        }
        separate(sep,target,v/(fin?.7:.4),h);
        if(fin) f.finForce=integral;
        else { f.tailLift=-integral;f.tailAlpha=alpha; }
    };
    empennage(false);empennage(true);
    // Fuselage. Slender-body destabilising moment and dissipative
    // crossflow drag at four loft stations, plus zero-lift drag area.
    const Axis u=air.centre;
    const double area=touring?.067:.025;
    f.bodyDrag=.5*rho*v*v*area;
    total.apply({},u*(-.5*rho*v*area),(touring?1.02:.46)*rho*u.x*u.z);
    total.moment.z-=(touring?.98:.46)*rho*u.x*u.y;
    for(double station:{1.51,.27,-1.54,-3.35}){
        Axis r{station+f.cgShift,0,.02};
        Axis c=u+omega.cross(r);
        double scale=-.5*rho*std::sqrt(c.y*c.y+c.z*c.z);
        double area=station>0?.87:.36;
        const Axis force=Axis{0,1.15*c.y,c.z}*(area*scale);
        total.apply(r,force);
        f.bodyDrag-=force.dot(c)/std::max(.01,c.length());
    }
    // Centroid of the exposed wheel and doors below CG. The force is
    // resolved in their local stream, hence any trim change follows r × F.
    if constexpr(touring){
        // Two faired mains and the tailwheel. At the mains the wake
        // remains separated from the wing. Both drag and pitch persist.
        for(int i=-1;i<=1;++i){
            const bool main=i!=0;
            const Axis r{(main?grob::mainX:grob::rearX)+f.cgShift,grob::track*.5*i,
                         main?-grob::mainZ:-grob::rearZ};
            const Axis flow=u+omega.cross(r);
            const double exposed=main?.0145:.0038;
            f.gearDrag+=.5*rho*flow.dot(flow)*exposed;
            total.apply(r,flow*(-.5*rho*flow.length()*exposed));
        }
    }else if(ctrl.gear>0){
        const double ext=ctrl.gear;
        Axis r{ship::gearAxleX(ext)+f.cgShift,0,-ship::gearAxleZ(ext)};
        Axis flow=u+omega.cross(r);
        double speed=flow.length();
        // Equivalent flat-plate areas in m². The doors open before the
        // axle swings clear of the belly. Slot and strut drag persist
        // with the wheel down, with extra door exposure in transit.
        // Flight Deck tuning. Total deployed CdA is 0.038 m². The
        // incremental area follows the exposed tyre and open well, including
        // during a reversal. No drag or pitching moment with the gear stowed.
        const double wheel=.023*sat((r.z+.18-.383)/.257);
        const double exposed=wheel+.015*smooth(0.,.32,ext)+.009*4.*ext*(1.-ext);
        f.gearDrag=.5*rho*speed*speed*exposed;
        total.apply(r,flow*(-.5*rho*speed*exposed));
    }
    return total;
}
inline Loads evaluate(Flight& f,const Inflow& air,double rho,double h){
    return f.isGrob()?solve<true>(f,air,rho,h):solve<false>(f,air,rho,h);
}
}
