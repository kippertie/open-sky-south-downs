#pragma once
#include "CrewParts.hpp"
#include "CrewRadio.hpp"
// The crew member is at arm's length in the wing camera. Rings are
// elliptical and follow the moving bone plane, with a blended normal at
// cuffs and joints. All distances in the handler's local metre frame.
namespace launchview {
using namespace airside;
struct Crew {
    Shape a;
    struct Band {double at,width,depth;Paint col;};
    // Form an elliptical garment over a bone. Smooth the normals across
    // adjacent rings, with small irregular folds near the cuffs and knees.
    void form(V start,V end,std::initializer_list<Band> bands,V side={1,0,0},int n=12){
        V axis=(end-start).unit(),v=axis.cross(side).unit();
        if(v.dot(v)<.95)v=axis.cross({0,1,0}).unit();
        V u=v.cross(axis);
        int count=int(bands.size());auto b=bands.begin();
        const double length=(end-start).length();
        if(!close)n=std::min(n,10);
        bool fabric=length>.152;
        constexpr int maxN=28;
        n=std::min(n,maxN);
        V point[2][maxN],normal[2][maxN];
        auto ring=[&](int i,int slot){
            auto& s=b[i];
            double seed=1.494*style+3.1*start.x+2.3*start.z;
            double across=.0095*length;
            int j0=std::max(0,i-1),j1=std::min(count-1,i+1);
            for(int j=0;j<n;j++){
                double t=2.*airside::pi*j/n;
                double x=cos(t),y=sin(t);
                double dr=0.,dz=0.;
                if(close&&fabric&&i>0&&i<count-1){
                    double phase=3.*t+seed+2.32*i;
                    double fold=sin(phase)+.56*sin(2.*phase+seed);
                    dr=.020*fold+.013*cos(7.*t+2.*s.at);
                    dz=across*fold*std::min(1.,(b[j1].at-b[j0].at)*6.);
                }
                V lateral=u*(x*s.width)+v*(y*s.depth);
                point[slot][j]=start+axis*(s.at*length+dz)+lateral*(1.+dr);
                V tangent=v*(x*s.depth)-u*(y*s.width);
                V longitudinal=axis*((b[j1].at-b[j0].at)*length)+
                    u*(x*(b[j1].width-b[j0].width))+v*(y*(b[j1].depth-b[j0].depth));
                V edge=tangent.cross(longitudinal).unit();
                normal[slot][j]=a.basis.rotate(edge+axis*(dr*3.6)).unit();
            }
        };
        ring(0,0);
        for(int i=1;i<count;i++){
            int p=(i-1)&1,q=i&1;
            ring(i,q);
            auto shade=[&](int r){
                if(!fabric||r==0||r+1>=count)return 1.f;
                double k=(b[r].at-b[r-1].at)/(b[r+1].at-b[r-1].at);
                double groove=(1.-k)*b[r-1].width+k*b[r+1].width-b[r].width;
                return 1.f-float(std::clamp(groove*10.,0.,.096));
            };
            auto emit=[&](int r,int j,float value,Paint col){
                a.m.push_back({airside::point(a.at(point[r][j])),airside::point(normal[r][j]),
                               tone(col,value/255.f),cloth});
            };
            float low=shade(i-1),high=shade(i);
            for(int j=0;j<n;j++){
                int k=(j+1)%n;
                Paint col=b[i].col;
                emit(p,j,low,col);emit(p,k,low,col);emit(q,k,high,col);
                emit(p,j,low,col);emit(q,k,high,col);emit(q,j,high,col);
            }
        }
    }
    constexpr static Paint shirt{80,106,134},cuff{48,65,83},
        denim{71,86,97},
        skin{208,153,122},tan{179,118,86},shade{116,77,56},boot{48,50,53},sole{169,168,157};
    #include "CrewFaces.hpp"
    void sleeve(V shoulder,V elbow,V hand,double hold,double k){
        V fore=hand-elbow;
        form(shoulder,elbow,{{-.225,.021,.029,shirt},{-.19,.052,.054,shirt},
            {-.1,.078,.08,shirt},{.063,.084,.083,shirt},{.216,.077,.073,shirt},
            {.351,.076,.067,shirt},{.449,.071,.069,shirt},{.57,.069,.068,shirt},
            {.67,.061,.064,shirt},{.7,.067,.066,shirt},{.823,.064,.064,shirt},
            {.946,.068,.066,shirt},{1.034,.062,.064,shirt},{1.158,.047,.049,shirt},
            {1.195,.02,.023,shirt}},{1,0,0},16);
        form(elbow,hand,{{-.125,.051,.05,shirt},{-.02,.065,.065,shirt},{.082,.068,.066,shirt},
            {.174,.066,.066,shirt},{.218,.062,.062,shirt},{.254,.065,.064,shirt},
            {.357,.063,.061,shirt},{.524,.053,.059,shirt},{.633,.056,.055,shirt},
            {.709,.052,.05,shirt},{.742,.056,.052,shirt},{.763,.049,.045,tone(shirt,.88)},
            {.817,.043,.044,cuff},{.871,.043,.042,cuff},{.884,.035,.036,cuff},
            {.924,.032,.03,tone(complexion(),.87)},{1.,.031,.027,complexion()}},{1,0,0},16);
        V extent=V{k*.82,.54,.018}*hold+fore.unit()*(1.-hold);
        V palm=V{0,0,1}*hold+V{-k,.16,.16}*(1.-hold);
        fingers(hand,extent,palm,k,.96);
    }
    void trouser(V hip,V knee,V ankle,double step,double k,Paint denim=Crew::denim){
        form(hip,knee,{{-.11,.062,.061,denim},{.025,.09,.105,denim},{.30,.096,.094,denim},
            {.52,.085,.089,denim},{.671,.081,.084,denim},{.73,.08,.083,denim},
            {.79,.077,.082,denim},{.852,.08,.081,denim},{.91,.076,.079,denim},{.99,.071,.075,denim},
            {1.1,.062,.054,denim},{1.13,.025,.023,denim}});
        form(knee,ankle,{{-.073,.061,.072,denim},{.099,.075,.073,denim},{.245,.074,.083,denim},
            {.61,.059,.071,denim},{.73,.062,.06,denim},{.795,.059,.063,denim},{.924,.062,.066,denim},
            {.97,.057,.061,cuff},{1.035,.051,.053,cuff}});
        V dir{.057*k,.986,-.38*step};
        V heel=ankle-dir*.06+V{0,0,-.027},toe=ankle+dir*.191+V{0,0,-.04};
        form(heel,toe,{{-.08,.02,.018,boot},{0.,.05,.052,boot},{.33,.055,.065,boot},
            {.62,.052,.047,boot},{.84,.058,.037,boot},{1.01,.032,.021,boot},{1.06,.009,.012,cuff}});
        if(close){
            V facing{k*.095,0.,0.};
            V top=hip+facing*.91,mid=knee+facing*.83,base=ankle+facing*.63;
            a.beam(top,mid,.0028,.0021,tone(denim,.84),4);
            a.beam(mid,base,.0021,.0026,tone(denim,.83),4);
            V along=toe-heel;
            for(int i=0;i<4;i++){
                auto p=heel+along*(.33+i*.077)+V{0,0,.067-.0048*i};
                double slant=i%2?.012:-.012;
                a.beam(p+V{.037,slant,-.013},p,.003,.003,sole,4);
                a.beam(p,p+V{-.037,-slant,-.013},.003,.003,sole,4);
            }
        }
        V low{0,0,-.044};
        form(heel+low,toe+low+V{0,0,.006},{{0.,.048,.02,sole},{.55,.057,.017,sole},
             {.89,.061,.018,sole},{1.05,.026,.012,sole}});
    }
};
}

#include "CrewLayer.hpp"
