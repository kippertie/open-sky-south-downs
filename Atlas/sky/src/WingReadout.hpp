#pragma once
#include "Core.hpp"
#include "Airframe.hpp"

// Samples are interleaved at the roots. Draw the entire span in the
// direction a pilot looks across it, without normalising each side.
// The force is the sum of local section lift, not a body-axis load.
struct WingReadout {
    static constexpr int count=FlowHistory::stations;
    static constexpr double metres=ship::halfSpan/count;
    static constexpr double full=550.;
    struct Bar {
        double lift,loss;
        double tone(int mode)const{return mode==1?loss:lift/full;}
    };
    std::array<Bar,2*count> span;
    double newtons[2]={},scale=full;
    static constexpr int sample(int i){
        return i<count?2*(count-1-i):2*(i-count)+1;
    }
    explicit WingReadout(const Flight& f){
        double peak=0.;
        for(int i=0;i<2*count;i++){
            int k=sample(i);
            double force=f.strips[k].lift;
            newtons[k&1]+=force;
            span[i]={force/metres,std::clamp(f.flow.separation[k],0.,1.)};
            peak=std::max(peak,std::abs(span[i].lift));
        }
        if(peak>scale)scale=full*std::ceil(peak/full);
    }
};
