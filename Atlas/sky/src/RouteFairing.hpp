#pragma once
// Exact convolution of a piecewise linear route with a triangular window.
// Only slope changes inside the window contribute. This keeps every
// straight at its original speed and position and has no frame history.
// The same formula eases a speed change in schedule seconds and a
// steering change in metres. Both directions share the same geometry.
namespace county::flow {
template<class At,class Apply>
inline void fairKnots(int next,int end,double key,double radius,At at,Apply apply){
    auto visit=[&](int k,int sign){
        double mark=at(k),d=std::abs(key-mark);
        if(d>=radius)return false;
        // Taper the kernel at the end stops. Endpoints and timetable
        // durations must stay exact, even on very short polylines.
        double r=std::min({radius,mark-at(0),at(end)-mark});
        if(d<r&&r>1.e-5){
            double h=1.-d/r;
            apply(k,(r/6.)*h*h*h,sign*(.5*h*h));
        }
        return true;
    };
    for(int k=next-1;k>0&&visit(k,-1);--k){}
    for(int k=next;k<end&&visit(k,1);++k){}
}
template<class Point>
inline Axis steering(const Point* b,int next,int end,double arc,double radius){
    auto at=[&](int k){return double(b[k].arc);};
    auto slope=[&](int k){
        const auto& x=b[k-1];const auto& y=b[k];
        double inverse=1./std::max(.001,at(k)-at(k-1));
        return Axis{(y.x-x.x)*inverse,(y.y-x.y)*inverse,0.};
    };
    const auto& start=b[next-1];
    Axis value=Axis{start.x,start.y,0.}+slope(next)*(arc-at(next-1));
    if(radius>0.)fairKnots(next,end,arc,radius,at,[&](int k,double w,double){
        value=value+(slope(k+1)-slope(k))*w;
    });
    return value;
}
template<class Point>
inline void runningTime(const Point* b,const float* t,int& next,int end,double time,
                        double radius,double pace,double& arc,double& fraction,double& speed){
    auto at=[&](int k){return double(t[k]);};
    auto slope=[&](int k){return (double(b[k].arc)-b[k-1].arc)/std::max(1.e-6,at(k)-at(k-1));};
    double velocity=slope(next);
    fairKnots(next,end,time,radius,at,[&](int k,double w,double derivative){
        double step=slope(k+1)-slope(k);
        arc+=w*step;velocity+=derivative*step;
    });
    arc=std::clamp(arc,0.,double(b[end].arc));
    while(next>1&&arc<b[next-1].arc)--next;
    while(next<end&&arc>b[next].arc)++next;
    fraction=std::clamp((arc-b[next-1].arc)/std::max(.001f,b[next].arc-b[next-1].arc),0.,1.);
    speed=std::max(0.,velocity)*pace;
}
}
