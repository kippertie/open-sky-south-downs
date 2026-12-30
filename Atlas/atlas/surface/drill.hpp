#pragma once
// The close views in Elements.h, bake/tone.py and LashamFinish.py use
// world coordinates relative to the south-west corner of the Downs.
// Material on a 1 m pane uses the exact same tyre centres at all scales.
struct Drill {
    float c,s,width,mid,head;
    static const Drill* table(){
        static const auto marks=[](){
            std::array<Drill,512> lookup{};
            for(unsigned tag=0;tag<512;tag++){
                float a=float(tag&31u)*.09817477f;
                bool early=tag&256u;
                float q=std::sin(float(tag&255u)*59.187f);
                lookup[tag]={std::cos(a),std::sin(a),early?24.f:18.f+6.f*float(((tag&255u)*5+2)%3),
                             early?.934f:.913f,early?5.65f:6.5f+1.55f*q};
            }
            return lookup;
        }();
        return marks.data();
    }
    inline float centre(float east,float north)const{
        float x=east-502000.f,y=north-108000.f;
        return c*y-s*x+1.12f*std::sin(.006f*x+.004f*y);
    }
    // Approximate how much of each 34 cm tyre falls inside a pixel.
    // A distant pane sees less contrast and a slightly broader imprint.
    inline float pair(float d,float m)const{
        float r=.53f*m+.14f;
        return (smooth(r,0.f,std::abs(d-mid))+smooth(r,0.f,std::abs(d+mid)))*(.96f/r);
    }
};
