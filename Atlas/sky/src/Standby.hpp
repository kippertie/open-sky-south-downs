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
    if(two)return;
    // Individual competition stripe on the parked single seaters.
    for(double s:{-1.,1.}){
        double z=.73+(id%4)*.021;
        a.beam({s*.046,-4.067,z},{s*.027,-4.52,z+.054},.02,.011,stripe,5);
    }
}
}
