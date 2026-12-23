// Included after Shape in AirModels.hpp. Only used on the club grid.
namespace airside::standby {
struct Parked {
    V centre{};
    Mesh distant,body,acrylic;
};
constexpr V mainContact{0.,.125,-.603},tailContact{0.,-4.462,-.161};
inline V wingContact(bool two,double side){
    // The low point is inboard of the turned-up winglet, or on the
    // little wingtip wheel of the broad-winged two-seater.
    return two?V{side*8.397,.005,.164}:V{side*8.38,-.138,.283};
}
template<class Height> Frame fit(Frame t,bool two,double side,Height terrain){
    // Constrain all three contacts to the sampled ground. The neighbouring
    // aircraft can stand across the edge of a runway or on sloping grass.
    V tip=wingContact(two,side);
    auto gap=[&](V at){V q=t.at(at);return q.z-terrain(q.x,q.y);};
    for(int i=0;i<6;i++){
        t.o.z-=gap(mainContact);
        double pitch=gap(tailContact)/(mainContact.y-tailContact.y);
        double roll=gap(tip)/tip.x;
        t.f=(t.f+t.u*pitch).unit();
        t.u=(t.r-t.u*roll).cross(t.f).unit();
        t.r=t.f.cross(t.u).unit();
    }
    t.o.z-=gap(mainContact);
    return t;
}

// Empty seats, shoulder straps over the back pads, coamings and rudder
// pedal wells. Do not draw the low-detail airborne pilot on the apron.
inline void cabin(Shape a,bool two){
    Paint seat=two?Paint{62,77,101}:Paint{66,74,75};
    a.box({-.19,.581,-.175},{.19,two?2.644:1.932,-.066},rubber);
    for(int i=0;i<=int(two);i++){
        double y=.819+i*.827;
        a.beam({-.155,y-.033,.066},{.155,y-.033,.066},.108,.108,seat,9,true);
        a.box({-.081,y-.086,.138},{.081,y-.015,.232},ink);
        a.beam({-.087,y-.039,.23},{.087,y-.039,.23},.061,.061,seat,8,true);
        for(double side:{-1.,1.}){
            double x=.108*side;
            a.face({x-.024,y-.038,.183},{x+.024,y-.038,.183},
                   {x+.019,y+.094,.021},{x-.018,y+.094,.021},{105,101,87},{0,1,1});
            a.beam({x,y+.014,.151},{x,y+.031,.137},.014,.014,steel,4);
            a.beam({side*.201,y+.62,-.026},{side*.209,y+.74,-.064},.034,.031,trim,6);
        }
        double panel=y+(i==0&&two?.487:.716);
        a.beam({-.182,panel,.048},{.182,panel,.048},.105,.105,ink,10,true);
        a.box({-.126,panel-.077,.025},{.126,panel+.097,.142},rubber);
        a.beam({0.,panel-.229,-.103},{.018,panel-.264,.063},.012,.019,ink,6);
        a.box({-.254,y+.21,-.051},{-.237,y+.312,.053},trim);
        a.beam({-.255,y+.184,.027},{-.255,y+.267,.039},.013,.014,red,6);
    }
}
template<class Station> void airfoil(Shape a,double side,Station at,Paint dye,bool white,int i){
    // A crowned leading edge, cambered skin and narrow aileron seal.
    struct Pt {double u,h;};
    constexpr Pt foil[]={{1.,-.003},{.77,-.006},{.32,-.035},{.09,-.026},
               {.015,-.014},{0.,0.},{.017,.023},{.09,.053},{.24,.073},
               {.362,.074},{.55,.061},{.766,.033},{.781,.031},{1.,.003},{1.,-.003}};
    auto v=[&](int k,int j){return at(k,foil[j].u,foil[j].h);};
    for(int j=1;j<15;j++){
        auto l=v(i,j-1),r=v(i+1,j-1),t=v(i+1,j),b=v(i,j);
        V outside{0.,foil[j-1].h-foil[j].h,foil[j].u-foil[j-1].u};
        Paint c=j==12?tone(trim,.83):j<6&&white?cream:dye;
        a.face(l,r,t,b,c,outside);
        if(i==4)a.tri(at(5,.375,.012),r,t,dye,{side,0.,0.});
    }
}
inline void detail(Shape a,bool two,Paint stripe,int id){
    // Skid housing, small tow-fairing opening, TE probe and elevator cut.
    for(double r:{1.,-1.}){
        a.beam({r*.046,-4.444,.038},{r*.036,-4.464,-.094},.034,.017,light,6);
        a.beam({r*.068,.022,-.275},{r*.071,.129,-.447},.06,.028,light,7);
        a.beam({r*.049,-4.385,.221},{r*.029,-4.401,1.068},.006,.004,trim,4);
        a.beam({r*.006,-4.423,1.16},{r*1.418,-4.44,1.154},.006,.004,trim,4);
        a.beam({r*.013,-3.981,1.147},{r*1.414,-4.183,1.148},.031,.017,snow,7);
        a.beam({r*.004,-4.552,1.147},{r*1.443,-4.503,1.148},.013,.009,cream,6);
    }
    a.beam({0.,-3.468,.107},{0.,-4.059,1.159},.041,.038,snow,7);
    a.beam({0.,-4.699,.067},{0.,-4.57,1.164},.018,.014,cream,6);
    a.beam({0.,-2.632,.191},{0.,-2.641,.564},.008,.005,steel,5);
    a.beam({0.,-2.641,.564},{0.,-2.555,.609},.005,.004,ink,5);
    double y=two?3.382:2.39;
    a.beam({0.,y-.02,-.125},{0.,y+.027,-.125},.034,.019,rubber,8,true);
    // Fine seams and the DV-panel frame over the left cockpit rail.
    double bow=two?.78:0.;
    for(double side:{-1.,1.}){
        double width=two?.367:.325;
        a.beam({side*width,.655,.02},{side*(width-.006),two?1.602:1.209,.016},.012,.012,cream,5);
        a.beam({side*(width-.006),two?1.602:1.209,.016},
               {side*(two?.256:.204),1.91+bow,-.047},.012,.009,cream,5);
        if(!two){
            double z=.73+(id%4)*.021;
            a.beam({side*.055,-4.067,z},{side*.044,-4.52,z+.054},.025,.015,stripe,5);
        }
    }
    V a0{two?-.367:-.334,.864,.072},b0{two?-.366:-.327,1.135,.074};
    V c0=b0+V{.023,0.,.101},d0=a0+V{.023,0.,.101};
    for(auto e:{std::pair<V,V>{a0,b0},{b0,c0},{c0,d0},{d0,a0}})
        a.beam(e.first,e.second,.005,.005,light,4);
}
}
