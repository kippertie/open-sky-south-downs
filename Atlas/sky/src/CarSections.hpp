// Datum surfaces in the car's local frame. These are shared between glass,
// painted steel and the inexpensive outlines. Measurements in Cut come from
// a side elevation. The roll across the bonnet is a separate section.
double lipRise(double s)const{
    if(s<0.)return flatbed?.031:bus?.013:a.has(Bubble|Round)?.027:.019;
    return a.has(Forward)?.008:retro&&!tiny?.014:rough?.019:tiny?.027:.022;
}
double scuttleRise(double s)const{
    if(s>0.)return .001*a.cut.scuttle-edge;
    return flatbed?.021:bus?.016:retro?.018:.031;
}
double cowlLead(double s)const{
    if(s<0.)return flatbed||bus||retro?.009:a.has(Boot)?.058:.031;
    return a.has(Forward)?.009:retro?.025:bus?.069:tiny?.079:swift?.111:.096;
}
double belt(double x)const{
    double high=a.cut.shoulder*.001;
    if(x>nose){
        const double along=clamp01((x-nose)/(toe-nose));
        const double outer=a.cut.tip*.001-lipRise(1.);
        const double camber=(a.cut.bow*.001)*(rough?.96:.89);
        return mix(edge,outer,along)+4.*camber*along*(1.-along);
    }
    if(x<tail){
        if(flatbed)return high;
        const double along=clamp01((tail-x)/(tail-base));
        return mix(high,a.cut.boot*.001-lipRise(-1.),along)+
               (retro?.002:.004)*4.*along*(1.-along);
    }
    const double u=clamp01((nose-x)/(nose-tail));
    const double rise=high-edge;
    const double kick=bus||retro||flatbed?.028:rough?.318:a.has(Boot)?.143:.226;
    return edge+rise*(u-kick*u*(1.-u));
}
double width(double x,double t)const{
    double p=clamp01((x-base)/(toe-base));
    const bool round=a.has(Bubble|Round|Forward);
    const bool square=bus||expedition()||a.cut.face==Design::Square;
    double turn=std::pow(1.-p,square?12.:9.)+std::pow(p,square?13.:10.);
    double wheel=1.-curve((std::abs(std::abs(x)-ax)-arch-.021)/.247);
    // A broad, relatively flat door below the pressed shoulder. Let the
    // direction change once, instead of making two waves along each door.
    double wall=1.-(square?.031:.065)*sq((t-.544)*1.73)
                   -(square?.015:.034)*std::pow(t,7.);
    wall-=.009*(1.-curve((t-.107)/.109));
    wall+=.007*curve((t-.63)/.131);
    if(round)wall-=.036*sq(2.*t-1.);
    const double flare=(a.has(Flare)?.033:rough?.015:square?.003:.007)*wheel;
    return w*(wall-(round?.137:square?.059:retro?.071:.095)*turn+flare);
}
double roundEnd(double sign,double y)const{
    double l=sign>0.?front-toe:base-back;
    const double k=retro||bus?.087:a.has(Bubble|Round)?.44:sign>0?.214:.117;
    return l*(1.-k*y*y-(1.-k)*std::pow(y,6.));
}
double bevel(double sign)const{
    if(sign<0.)return flatbed||bus?.862:retro?.807:a.has(Bubble|Round)?.535:.687;
    return 1.-std::min(.974,a.cut.inset*.001/(front-toe));
}
double apronAt(double sign,double t)const{
    const double upper=bevel(sign);
    const bool plain=bus||retro;
    const bool round=a.has(Bubble|Round);
    const double high=sign>0?(plain?.505:round?.381:.339):.359;
    const double v=clamp01((t-high)/(1.-high));
    const double u=clamp01((high-t)/high);
    const double set=sign>0?(round?.209:plain?.192:.276):.387;
    // A short lower return, full bumper face and a much flatter rise to
    // the bonnet shut line. No vertical ellipse through the headlamps.
    double rake=sign>0?(round?.36:plain?.122:.242):.527;
    return 1.-set*u*u-(1.-upper)*((1.-rake)*v+rake*v*v);
}
double transverse(double y,double sign)const{
    double k=a.has(Bubble|Round)?.676:bus||retro?.213:sign>0.?.296:.499;
    return 1.-k*y*y-(1.-k)*std::pow(y,6.);
}
V endPanel(double sign,double y,double t,double offset=0.)const{
    double x=sign>0?toe:base;
    double z=mix(chine,belt(x),t)+lipRise(sign)*t*transverse(y,sign);
    return {x+sign*(roundEnd(sign,y)*apronAt(sign,t)+offset),y*width(x,t),
            z-.011*sq(1.-t)*(1.-y*y)};
}
V deckAt(double sign,double t,double y)const{
    const double start=sign>0?nose:tail,end=sign>0?toe:base;
    double x=mix(start,end,t);
    const double sweep=cowlLead(sign)*(1.-y*y);
    const double peak=roundEnd(sign,y)*bevel(sign);
    double lead=mix(sweep,peak,t);
    double lift=sign>0?.001*a.cut.bow*(rough?.04:.11)*4.*t*(1.-t):0.;
    double crown=mix(scuttleRise(sign),lipRise(sign),t)+lift;
    // Leave the middle third of modern bonnets almost flat. Two shallow
    // pressed folds rise towards the wings. Fade out at the cowl and nose
    // so the outer panels and glass retain the same meeting edges.
    double rail=0.;
    if(sign>0&&!retro&&!a.has(Bubble|Round|Forward)){
        double track=.745-.174*t;
        double v=std::abs(y);
        double ridge=curve((v-track+.181)/.181)*curve((track+.124-v)/.124);
        rail=(rough?.011:bus?.005:.009)*ridge*4.*t*(1.-t);
    }
    return {x+sign*lead,y*width(x,1.),belt(x)+crown*transverse(y,sign)+rail};
}
