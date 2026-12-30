#pragma once
// G-LAKB, post-refit. Atlas source coordinates start at the lower left.
// Panel measurements are in mm in the canted plane, from the centre of
// the 107 x 174.7 LX mounting pattern. Position and cant are estimates.
namespace cockpit {
constexpr int atlasWidth=1024,atlasHeight=1024;
struct Rect {double x,y,w,h;};
struct Gauge {double x,z,r;}; // eye-relative metres, outer radius
constexpr double lxCentre=-.225, faceCos=.9824244517; // 1/sqrt(1+.19²)
constexpr Gauge gauge(double x,double z){return {x*.001,lxCentre+z*(.001*faceCos),.0297};}
constexpr Gauge gauges[]={gauge(-90.5,55.6),gauge(90.1,55.2),gauge(90.4,-7.1),gauge(-90.3,-6.3)};
constexpr double dialX(int i){return i==3?424.:128+256*i;}
constexpr double dialY(int i){return i==3?535.:256.;}
constexpr double dialRadius(int i){return i==3?98.:122.;}
inline double scaleDegrees(int i,double v){
    switch(i){
        case 0: // Clockwise scale, with the working arc spread out down the right.
            return v<30 ? 3.+std::clamp(v,0.,30.)*1.67 :
                   v<105 ? 53.1+(v-30)*2.55 : 244.35+(std::min(v,160.)-105)*2.01;
        case 1:return -90+std::clamp(v,-10.,10.)*9.4;
        case 2:return v*.36;
        default:return 0.; // electronic FCU
    }
}
constexpr Rect vhf{2,2,244,124},xpdr{254,2,244,124};
constexpr Rect canopySign{509,4,245,117};
constexpr Rect twill{772,196,240,184};
constexpr Rect badge{772,132,184,56};
// Reprojected from IMG_4765..69. Ten cuts, only five scheduled
// flight settings. The two intermediate pairs are not extra polar data.
constexpr double gateCentre=.461;
constexpr double gateCuts[]={-.07118,-.06358,-.05613,-.0451,-.03457,
                             -.02352,-.01224,0.,.01209,.02559};
constexpr int flightSlots[]={9,7,5,4,2}; // -1, 0, +1, +2, +3
inline double selectorTravel(double setting){
    double v=std::clamp(setting+1.,0.,4.);
    int i=std::min(3,int(v));
    double a=gateCuts[flightSlots[i]],b=gateCuts[flightSlots[i+1]];
    return a+(v-i)*(b-a);
}
constexpr Rect flapScale{772,68,184,56};
constexpr Rect trimScale{772,4,184,56};
constexpr Rect flapTag{225,388,142,40};
constexpr Rect seatMark{3,388,214,40};
constexpr Rect trimTag{375,388,142,40};
constexpr Rect canvas{525,388,430,40};
constexpr Rect nav{4,438,306,454};
// This is in the LAK variometer patch. Each aircraft uses one face at a time.
constexpr Rect localChart{265,162,240,170};
constexpr Rect compass{562,440,206,103};
constexpr Rect ventRose{550,650,140,140};
constexpr Rect skinMap{562,551,206,44};
constexpr Rect gearTag{562,599,206,36};
constexpr Rect wheelScale{779,440,238,43};
constexpr Rect breaker{779,490,238,44};
constexpr Rect caution{779,541,238,47};
constexpr Rect placard{779,595,238,40};
constexpr Rect gripMarks{322,652,152,196};
constexpr Rect towMark{708,650,124,124};
constexpr Rect fireSign{695,787,180,36},testSign{875,787,144,62};
constexpr Rect powerSign{872,655,122,68},mainSign{872,732,122,48};
constexpr Rect onSign{870,857,83,33};
constexpr Rect ampSign{701,841,148,42};
constexpr Rect denim{3,900,548,120};
constexpr Rect release{558,901,218,115};
constexpr Rect trimCard{782,901,238,64};
constexpr Rect locks{782,971,238,49};
constexpr Rect legendLX{509,650,32,186};
constexpr Rect dataCard{326,854,225,40};
// Dirty regions in bottom-left pixel coordinates. Copy to the CPU image
// and to the GPU only after drawing these live pages in the cached atlas.
inline constexpr Rect liveRects[]={{0,432,320,464},{256,130,256,252},{556,436,218,112},{348,448,152,155}};
}
