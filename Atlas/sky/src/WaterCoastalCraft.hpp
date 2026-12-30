#pragma once
#include "WaterCraftParts.hpp"

namespace activity::water::craft {

constexpr Station fishing[]={{-.50,.327,-.006},{-.467,.431,.006},{-.360,.488,.027},
    {-.144,.493,.006},{.117,.482,.119},{.313,.421,.305},{.434,.216,.558},{.486,.076,.661},{.50,.020,.726}};
constexpr Station launch[]={{-.50,.323,.015},{-.473,.392,.018},{-.368,.479,.009},{-.17,.493,0.},
    {.122,.461,.058},{.327,.342,.147},{.444,.187,.273},{.489,.079,.390},{.50,.020,.455}};

inline void railingPosts(Vessel& m,double a,double b,double base,double y,double height){
    Axis rail[]={{a,y*.83,base+.045},{a+.071*m.length,y,base},
        {(a+b)*.5,y,base},{b-.058*m.length,y,base+.041},{b,y*.79,base+.108}};
    m.guard(rail,height,m.length>17.?.030:.021,steel);
}

inline void workingMast(Vessel& m,double x,double y,double z,double h,Vec3 paint){
    Axis base{x,y,z},tip{x-.12,y,z+h};
    tube(m,base,tip,.071,.044,paint,6);
    m.spar(tip+Axis{.028,-h*.235,-h*.204},tip+Axis{.028,h*.235,-h*.204},.035,paint,6);
    if(m.fine&&m.range<690.*m.farDetail){
        m.spar(tip+Axis{0,0,-.20},tip+Axis{0,0,.45+h*.22},.018,charred,5);
        m.spar(base+Axis{0,h*.285,0},tip+Axis{0,0,-h*.318},.013,zinc,5);
        m.spar(base-Axis{0,h*.285,0},tip+Axis{0,0,-h*.318},.013,zinc,5);
    }
    m.navigationLight(tip,.081,ivory);
}

inline void crate(Vessel& m,double x,double y,double z,double a,double b,Vec3 colour){
    m.box(x-a,x+a,b,z,z+.192,blend(colour,navy,.28f),colour,y,.021);
    if(m.fine&&m.range<270.*m.farDetail){
        for(double s:{-1.,1.}){
            double edge=y+s*b;
            m.spar({x-a*.94,edge,z+.165},{x+a*.95,edge,z+.165},.017,blend(colour,cream,.31f),4);
        }
    }
}

inline void lobsterPot(Vessel& m,double x,double y,double z,double length,double width){
    Axis cap[2][5];
    for(int k=0;k<2;++k){
        const double e=x+(k?1.:-1.)*length*.5;
        for(int j=0;j<5;++j){
            double a=M_PI*j/4.;
            cap[k][j]={e,y+std::cos(a)*width*.5,z+std::sin(a)*width*.56};
        }
        for(int j=0;j<4;++j)m.spar(cap[k][j],cap[k][j+1],.013,zinc,4);
    }
    for(int j=0;j<5;++j){
        m.spar(cap[0][j],cap[1][j],.012,zinc,4);
        if(j&&m.range<160.*m.farDetail)m.spar(cap[0][j-1],cap[1][j],.006,rope,4);
    }
    m.spar(cap[0][0],cap[0][4],.013,charred,4);
    m.spar(cap[1][0],cap[1][4],.013,charred,4);
}

inline void potter(Vessel& m){
    double L=m.length,B=m.beam,D=.819;
    Vec3 paint=blend(m.colour,navy,.15f),cabColour=blend(ivory,paint,.09f);
    shell(m,fishing,{L,B,0,D,.592,paint,blend(cream,ivory,.37f),nonslip,steel,.82,false,true});
    const double a=.003*L,b=.277*L,wide=.343*B,roof=D+2.044;
    caprail(m,fishing,D,.241,paint,ivory);
    m.cabin(a,b,wide,D+.053,D+1.171,roof,-.064*B,cabColour,3);
    wheelhouseDetails(m,a,b,wide,D,roof,cabColour);
    m.coil({-.36*L,.132*B,D+.042},.239,rope);
    m.box(.299*L,.397*L,.216*B,D+.282,D+.455,steel,ivory,0,.078);
    for(double s:{-1.,1.}){
        railingPosts(m,-.429*L,a-.12,D,s*.454*B,.419);
        m.rail(.295*L,.412*L,s*.287*B,D+.273,.585);
        if(m.close(507.))m.side(-.294*L,a-.15,s*.492*B,D-.158,D-.118,white);
    }
    workingMast(m,.173*L,.031*B,roof,1.265,cabColour);
    pairLights(m,b-.69,wide+.029,D+1.191,.082);
    if(m.range<620.*m.farDetail){
        m.exhaust(a-.22,-.266*B,D+.093,.337,1.79,paint);
        m.spar({a-.294,.307*B,D+.048},{a-.345,.331*B,D+1.811},.051,zinc,6);
        m.spar({a-.341,.332*B,D+1.811},{a-.538,.47*B,D+1.367},.045,zinc,6);
        m.spar({a-.54,.468*B,D+1.36},{a-.39,.24*B,D+.364},.019,rope);
        winch(m,-.071*L,.16*B,D+.040,.724,paint);
        for(int i=0;i<4;++i){
            double x=L*(-.382+i*.080);
            if(m.fine&&m.range<258.*m.farDetail){
                lobsterPot(m,x,-.220*B,D+.072,.59,.53);
                lobsterPot(m,x,-.225*B,D+.367,.51,.44);
            }else crate(m,x,-.218*B,D+.070,.291,.282,zinc);
            if(m.fine&&m.range<310.*m.farDetail)
                m.orb({x+.103,-.349*B,D+.611},{.060,.046,.066},i&1?orange:cream,7);
        }
        crate(m,-.30*L,.213*B,D+.09,.309,.215,blend(paint,cream,.58f));
        crate(m,-.177*L,.244*B,D+.091,.235,.185,navy);
    }
    Axis lever{-.071*L-.325,.108*B,D+.991};
    if(m.close(327.)){
        m.spar(lever-Axis{-.173,0,.754},lever,.023,zinc,5);
        m.orb(lever,{.052,.034,.035},charred);
    }
    auto fisher=standing({lever.x-.475,lever.y-.19,D+.039},-.06,Wear::Work);
    fisher.leftGrip=lever;
    figure(m,fisher,21);
    if(m.key&8u)figure(m,standing({-.399*L,.189*B,D+.039},-.91,Wear::Work),22);
}

inline void sternTrawler(Vessel& m){
    double L=m.length,B=m.beam,D=.997;
    Vec3 base=blend(m.colour,navy,.25f),trim=(m.key&8u)?copper:signalRed;
    shell(m,fishing,{L,B,0,D,.671,base,trim,steel,steel,.83,false,true});
    caprail(m,fishing,D,.426,base,trim);
    double left=.005*L,right=.284*L,wide=.361*B,roof=D+2.218;
    m.cabin(left,right,wide,D+.043,D+1.294,roof,-.062*B,cream,4);
    wheelhouseDetails(m,left,right,wide,D,roof,cream);
    m.box(.073*L,.226*L,.234*B,roof+.033,roof+.478,base,cream,0,.079);
    if(m.close(338.)){
        m.hatch(.342*L,0,D+.38,.335,.31);
        m.coil({-.356*L,.04,D+.047},.33,rope);
        for(int k=0;k<8;k++){
            double x=-.295*L+.194*k;
            m.orb({x,-.19*B,D+.51+.124*std::sin(k*1.81)},{.102,.108,.098},k%3?orange:cream,6);
        }
    }
    const double gantryX=-.317*L,gantryHeight=D+2.74;
    for(double s:{-1.,1.}){
        double y=s*.426*B;
        tube(m,{gantryX+.349,y,D},{gantryX-.119,y*.896,gantryHeight},.090,.073,trim,7);
        tube(m,{gantryX-.712,y,D},{gantryX-.009,y*.896,gantryHeight},.067,.067,trim,6);
        m.spar({gantryX-.121,y*.891,gantryHeight},{gantryX-.121,0,gantryHeight},.082,trim,7);
        m.spar({gantryX-.121,y*.891,gantryHeight-.45},{gantryX-.121,0,gantryHeight-.45},.052,zinc,6);
        m.rail(-.412*L,-.034*L,y,D+.064,.618);
        m.side(-.342*L,-.16*L,s*.496*B,D-.19,D-.122,ivory);
    }
    workingMast(m,.174*L,0,roof+.465,2.063,cream);
    radar(m,{.174*L,0,roof+2.079},.612,m.key%11);
    m.exhaust(-.045*L,-.297*B,D+.24,.52,2.38,base);
    if(m.fine&&m.range<640.*m.farDetail){
        winch(m,-.118*L,0,D+.032,1.17,trim);
        for(double s:{-1.,1.}){
            double y=s*.225*B;
            m.spar({-.141*L,y,D+.487},{gantryX-.131,y,gantryHeight-.27},.018,rope,5);
            m.spar({gantryX-.131,y,gantryHeight-.27},{-.469*L,y*.715,D+.097},.021,rope,5);
            m.orb({-.252*L,y,D+.217},{.524,.234,.164},blend(base,rope,.30f),7);
            for(int i=0;i<3;++i)crate(m,-.302*L+.262*i,y*.70,D+.055,.128,.121,steel);
        }
    }
    pairLights(m,.208*L,wide+.013,D+1.214,.086);
    auto crew=standing({-.251*L,.322*B,D+.041},-.49,Wear::Work);
    figure(m,crew,24);
    if(m.near(335.))figure(m,standing({-.366*L,-.261*B,D+.055},.25,Wear::Work),25);
}

inline void lifeboat(Vessel& m){
    // Hard-chine, waterjet rescue launch. A low armoured collar wraps
    // around the rising bow. The outside helm is open to the rear.
    constexpr Station form[]={{-.5,.359,.006},{-.444,.441,.008},{-.321,.487,.012},
        {-.13,.494,.025},{.119,.482,.115},{.279,.422,.218},{.402,.278,.322},
        {.468,.132,.423},{.50,.032,.522}};
    double L=m.length,B=m.beam,D=1.114;
    Vec3 enamel{216,87,28},blue{26,47,77},rubberBand{31,40,49};
    shell(m,form,{L,B,0,D,.64,blue,enamel,nonslip,steel,.817,false,true,.146});
    caprail(m,form,D,.172,rubberBand,enamel,.998);
    sheerBead(m,form,L,B,D-.194,0,.043,ivory);
    const double a=-.201*L,b=.235*L,w=.345*B,roof=D+1.985;
    m.cabin(a,b,w,D+.095,D+1.17,roof,-.044*B,enamel,5);
    wheelhouseDetails(m,a,b,w,D,roof,enamel);
    m.box(-.126*L,.109*L,.216*B,roof+.014,roof+.484,enamel,enamel,0,.149);
    m.box(-.043*L,.123*L,.181*B,roof+.442,roof+.731,enamel,navy,0,.036);
    if(m.near(585.)){
        m.material({.121*L,-.163*B,roof+.714},{.121*L,.163*B,roof+.714},
            {.098*L,.149*B,roof+1.084},{.098*L,-.149*B,roof+1.084},glass,1.0546875f);
        m.spar({.098*L,-.149*B,roof+1.084},{.098*L,.149*B,roof+1.084},.021,zinc);
    }
    Axis crown{-.071*L,0.,roof+1.921};
    for(double s:{-1.,1.}){
        Axis arch{-.095*L,s*.24*B,roof+.023};
        Axis joint=crown+Axis{0,s*.102*B,0};
        tube(m,arch,joint,.091,.069,enamel,6);
        m.spar(joint,crown,.087,enamel);
        m.spar({.018*L,s*.243*B,roof+.068},joint,.041,ivory,5);
        m.spar(joint,joint+Axis{-.289,s*.061,.91},.017,steel);
        m.rail(-.432*L,a-.09,s*.405*B,D+.115,.752);
        Axis guard[]={{.211*L,s*.391*B,D+.275},{.306*L,s*.36*B,D+.331},
                      {.416*L,s*.221*B,D+.491},{.475*L,s*.066*B,D+.574}};
        m.guard(guard,.624,.024,steel);
        if(m.close(438.)){
            Axis grip=guard[1]+Axis{0,0,.61};
            m.spar(grip,guard[3]-Axis{0,0,.022},.011,navy);
            m.cleat(-.397*L,s*.338*B,D+.097,.105);
            m.cleat(.382*L,s*.14*B,D+.316,.097);
            m.box(-.441*L,-.331*L,.066*B,D+.03,D+.352,steel,ivory,s*.329*B,.087);
            m.box(-.509*L,-.482*L,.091*B,.102,.562,blue,steel,s*.218*B,.058);
            m.spar({-.511*L,s*.218*B,.313},{-.534*L,s*.218*B,.313},.149,rubber,9);
            m.spar({-.11*L,s*.126*B,roof+.463},crown+Axis{0,s*.033,.16},.013,navy);
            m.box(-.383*L,-.262*L,.036*B,D+.488,D+.79,orange,enamel,s*.405*B,.025);
            m.hoop({-.311*L,s*.444*B,D+.637},.177,ivory);
            m.spar({-.188*L,s*.215*B,roof+.037},arch,.023,steel);
        }
    }
    m.box(-.149*L,-.081*L,.162*B,roof+.354,roof+.631,enamel,rubber,0.,.055);
    m.orb(crown+Axis{0,0,.09},{.196,.196,.181},white,8);
    m.spar(crown,crown+Axis{0,0,.332},.054,steel,5);
    radar(m,crown+Axis{0,0,.289},.584,m.key%9);
    m.hatch(.345*L,0,D+.371,.264,.269,enamel);
    m.coil({-.32*L,-.112*B,D+.078},.224,rope);
    winch(m,-.258*L,.043*B,D+.063,.611,blue);
    pairLights(m,b-.756,w*1.02,D+1.158,.078);
    figure(m,standing({-.338*L,.177*B,D+.018},-.621,Wear::Rescue),16);
    if(m.key&4u)figure(m,standing({-.427*L,-.097*B,D+.014},.658,Wear::Rescue),19);
}

inline void pilotRib(Vessel& m){
    constexpr Station rigid[]={{-.5,.300,.006},{-.449,.448,-.012},{-.302,.491,-.025},{-.006,.480,.012},
        {.273,.381,.140},{.425,.236,.215},{.5,.016,.321}};
    double L=m.length,B=m.beam,D=.453;
    Vec3 tubePaint=(m.key&16u)?blend(orange,copper,.32f):blend(m.colour,navy,.48f);
    shell(m,rigid,{L,B*.78,0,D,.309,blend(tubePaint,charred,.38f),navy,cream,nonslip,.81,true,false});
    double section=.106*B;
    for(double s:{-1.,1.}){
        Axis side[]={{-.5*L,s*.281*B,D+.073},{-.454*L,s*.388*B,D+.069},{-.333*L,s*.405*B,D+.058},
            {-.10*L,s*.399*B,D+.081},{.177*L,s*.355*B,D+.151},{.345*L,s*.244*B,D+.267},{.454*L,s*.109*B,D+.358},
            {.484*L,0,D+.374}};
        // Sweep one continuous inflated tube through the corner bisectors.
        // Breaks between straight pipes used to expose the deck through it.
        const double widths[]={.56,.95,1.,1.,.97,.913,.82,.753};
        const int cuts=m.close(91.)?12:m.close(285.)?8:5;
        std::array<Vertex,12> prev;
        Axis cable{},ropeLast{};
        for(int i=0;i<=7;++i){
            double width=section*widths[i];
            Axis tangent=(side[std::min(7,i+1)]-side[std::max(0,i-1)]).unit();
            if(i==7)tangent={0,-s,0};
            Axis horiz=Axis{0,0,1}.cross(tangent).unit();
            Axis up=tangent.cross(horiz);
            std::array<Vertex,12> ring;
            for(int j=0;j<cuts;j++){
                double angle=tau*j/cuts;
                Axis d=horiz*std::cos(angle)+up*std::sin(angle);
                ring[j]=m.point(side[i]+d*width,m.normal(d),tubePaint,1.04296875f);
            }
            for(int j=0;j<cuts;j++){
                int k=(j+1)%cuts;
                if(i)m.patch(prev[j],prev[k],ring[k],ring[j]);
                else{
                    m.mesh.push_back(ring[k]);m.mesh.push_back(ring[j]);
                    m.mesh.push_back(m.point(side[0]-tangent*.037,m.normal(tangent*-1.),rubber));
                }
            }
            Axis nextCable=side[i]+horiz*(s*width*.988);
            Axis loop=side[i]+up*(width*.999);
            if(m.close(399.)&&i){
                m.spar(cable,nextCable,.029,rubber,5);
                if(i<7)m.orb(loop,{.099,.071,.025},charred,7);
                if(i>1&&m.close(171.)){
                    Axis dip=(loop+ropeLast)*.5+Axis{0,s*.142,-.056};
                    m.spar(ropeLast,dip,.011,rope);
                    m.spar(dip,loop,.011,rope);
                    m.spar(loop-Axis{.073,0,0},loop+Axis{.073,0,0},.018,rubber);
                }
            }
            cable=nextCable;ropeLast=loop;
            for(int j=0;j<cuts;++j)prev[j]=ring[j];
        }
    }
    m.box(-.334*L,.308*L,.257*B,.075,.238,navy,nonslip,0,.057);
    double x=.052*L;
    m.box(x-.191,x+.706,.181*B,.243,D+.684,navy,cream,0,.116);
    m.cabin(x-.154,x+.509,.173*B,D+.582,D+.716,D+1.147,.245,cream,2);
    if(m.close(339.)){
        m.box(-.352*L,-.242*L,.22*B,.264,D+.174,navy,blend(tubePaint,black,.34f),0,.069);
        m.coil({.296*L,0,.298},.173,cream);
        m.spar({-.337*L,-.174*B,.21},{-.354*L,-.191*B,D+1.277},.036,steel,6);
        m.spar({-.337*L,.174*B,.21},{-.354*L,.191*B,D+1.277},.036,steel,6);
        m.spar({-.354*L,.191*B,D+1.277},{-.354*L,-.191*B,D+1.277},.036,steel,6);
        m.navigationLight({-.354*L,0,D+1.312},.049,white);
    }
    if(m.key&16u)awning(m,-.163*L,.218*L,.282*B,D,D+1.918,tubePaint,3);
    else m.spar({-.354*L,.091*B,D+1.299},{-.369*L,.091*B,D+2.422},.014,black);
    for(double s:{-1.,1.}){
        double y=s*.124*B;
        m.box(-.506*L,-.419*L,.078*B,D-.469,D+.217,rubber,navy,y,.071);
        m.box(-.312*L,-.27*L,.144,D+.161,D+.225,rubber,tubePaint,y,.037);
        m.box(-.526*L,-.397*L,.084*B,D+.164,D+.497,navy,blend(navy,ivory,.12f),y,.082);
        if(m.close(233.)){
            m.orb({-.461*L,y,D+.477},{.413,.193,.135},blend(navy,black,.51f),9);
            m.side(-.498*L,-.439*L,y+s*.069*B,D+.335,D+.382,ivory);
        }
        m.box(-.132*L,-.056*L,.070*B,D+.059,D+.493,steel,rubber,y,.069);
    }
    auto pilot=sitting({x-.845,.106*B,D+.579},.01,Wear::FloatVest);
    wheel(m,pilot,{x-.352,.108*B,D+.925},.158,.237);
    figure(m,pilot,5);
    if(m.key&72u)figure(m,sitting({-.099*L,-.119*B,D+.574},.10,Wear::Work),9);
    pairLights(m,x+.011,.177*B,D+.82,.064);
}

inline void tug(Vessel& m){
    constexpr Station s[]={{-.50,.341,.092},{-.453,.468,.017},{-.269,.499,0.},
        {-.019,.499,.020},{.194,.456,.151},{.357,.342,.361},{.459,.201,.527},{.499,.080,.605}};
    double L=m.length,B=m.beam,D=1.014;
    Vec3 paint=blend(m.colour,black,.32f),stripe=blend(m.colour,signalRed,.74f);
    shell(m,s,{L,B,0,D,.733,paint,stripe,nonslip,steel,.89,false,true});
    double a=-.156*L,b=.266*L,w=.371*B;
    caprail(m,s,D,.361,paint,nonslip);
    m.box(a,b,w,D+.018,D+1.116,cream,ivory,0,.153);
    m.cabin(a+.122,b-.015,w-.046,D+.990,D+1.723,D+2.757,-.092*B,cream,5);
    wheelhouseDetails(m,a,b,w,D,D+2.757,cream);
    m.coil({-.251*L,.226*B,D+.057},.249,rope);
    if(m.close(334.)){
        for(double k:{-1.,1.}){
            m.hoop({.224*L,.429*B*k,D-.142},.236,rubber);
            for(int n=0;n<3;n++)m.portlight({a+.72+n*.094*L,k*(w-.063),D+.658},.093,k,zinc);
            m.box(-.336*L,-.294*L,.081*B,D+.042,D+.279,paint,nonslip,k*.337*B,.028);
            m.rail(a+.221,b-.218,k*(w-.035),D+1.108,.463);
        }
    }
    m.exhaust(a-.349,-.247*B,D+.073,.552,3.563,stripe);
    workingMast(m,.131*L,0,D+2.793,1.501,cream);
    radar(m,{.115*L,0,D+3.775},.571,m.key%13);
    winch(m,-.294*L,0,D+.114,1.176,stripe);
    for(double side:{-1.,1.}){
        double y=side*.493*B;
        railingPosts(m,-.442*L,-.188*L,D,y*.916,.563);
        m.rail(.243*L,.387*L,y*.674,D+.311,.613);
        if(m.fine&&m.range<480.*m.farDetail){
            for(int j=0;j<4;++j){
                double x=L*(-.395+j*.151);
                m.spar({x,y*.964,D+.141},{x,y,D-.033},.022,rope,5);
                const double tire=.245*(.81+.25*grain(m.key+116u*unsigned(j)));
                m.hoop({x,y,D-.218},tire,rubber);
            }
            m.cleat(-.401*L,side*.270*B,D+.105,.131);
        }
    }
    for(int j=-3;j<=3;++j){
        double y=B*j*.0375;
        m.orb({.494*L-std::abs(y)*.22,y,D+.529},{.183,.145,.423},rubber,9);
    }
    pairLights(m,.188*L,w+.043,D+1.754,.091);
    figure(m,standing({-.376*L,-.188*B,D+.048},.218,Wear::Work),16);
}

inline void fastCatFerry(Vessel& m){
    constexpr Station demi[]={{-.5,.265,0.},{-.467,.377,-.011},{-.331,.484,.014},
        {-.111,.496,.051},{.111,.462,.093},{.291,.355,.142},{.412,.201,.254},{.5,.024,.355}};
    double L=m.length,B=m.beam;
    double deck=std::max(.813,.051*L),gap=.352*B,beam=.297*B;
    Vec3 paint=blend(m.colour,navy,.33f),tint=blend(ivory,white,.48f);
    for(double side:{-1.,1.}){
        shell(m,demi,{L,beam,side*gap,deck,.53,paint,cream,tint,zinc,.80,false,true});
        sheerBead(m,demi,L,beam,deck-.189,side*gap,.052,paint);
    }
    double a=-.379*L,b=.326*L;
    m.box(a-.067,b-.14,.439*B,deck-.35,deck+.179,tint,cream,0,.226*B);
    m.cabin(a,b,.418*B,deck+.151,deck+.914,deck+2.307,.251*B,tint,10);
    m.hatch(-.17*L,.147*B,deck+2.389,.291,.227);
    m.hatch(-.17*L,-.147*B,deck+2.389,.291,.227);
    double bridge=deck+3.662;
    m.cabin(.112*L,.296*L,.309*B,deck+2.304,deck+2.837,bridge,.199*B,tint,5);
    for(double side:{-1.,1.}){
        m.traveller(-.31*L,.171*L,.371*B*side,deck+2.419,.032,zinc);
        m.vent(.201*L,side*.14*B,bridge+.06,.179);
        m.box(-.091*L,.031*L,.084*B,deck+2.348,deck+2.621,steel,ivory,.15*B*side,.073);
    }
    Axis roof{.177*L,0,bridge};
    workingMast(m,roof.x,roof.y,roof.z,1.789,cream);
    radar(m,roof+Axis{.123,0,1.275},.736,m.key%19);
    pairLights(m,.158*L,.307*B,bridge-.49,.092);
    for(double side:{-1.,1.}){
        double y=side*.437*B;
        railingPosts(m,-.456*L,-.317*L,deck+.121,y,.717);
        m.rail(.284*L,.408*L,side*.378*B,deck+.108,.682);
        if(m.fine&&m.range<530.*m.farDetail){
            m.raft(-.241*L,side*.326*B,deck+2.322,.581);
            m.raft(-.151*L,side*.326*B,deck+2.322,.581);
            m.hoop({-.317*L,side*.415*B,deck+.996},.255,orange);
            m.side(-.259*L,.156*L,side*.419*B,deck+.498,deck+.677,paint);
        }
    }
    if(m.near(333.)){
        figure(m,standing({-.429*L,.259*B,deck+.146},1.731,Wear::Day),29);
        figure(m,standing({-.404*L,-.231*B,deck+.146},-.513,Wear::Day),31);
    }
}

inline void excursion(Vessel& m){
    double L=m.length,B=m.beam,D=std::max(.793,.072*L),roof=D+2.361;
    Vec3 paint=blend(m.colour,mahogany,.21f),awningPaint=blend(cream,ivory,.37f);
    shell(m,launch,{L,B,0,D,.497,paint,cream,blend(teak,ivory,.45f),cream,.842,false,true});
    m.cabin(-.050*L,.307*L,.376*B,D+.116,D+.813,roof,.186*B,cream,6);
    m.traveller(-.031*L,.212*L,.301*B,roof+.113,.032,zinc);
    m.traveller(-.031*L,.212*L,-.301*B,roof+.113,.032,zinc);
    m.cabin(.137*L,.278*L,.291*B,roof+.037,roof+.531,roof+1.236,.14*B,cream,4);
    awning(m,-.404*L,-.059*L,.416*B,D+.074,roof-.171,awningPaint,5);
    m.exhaust(.049*L,0,roof+.016,.451,1.739,paint);
    m.spar({.295*L,0,roof+.26},{.284*L,0,roof+2.52},.054,cedar,6);
    radar(m,{.281*L,0,roof+1.823},.571,m.key%17);
    for(double s:{-1.,1.}){
        m.rail(-.445*L,-.056*L,s*.439*B,D+.090,.735);
        m.rail(.303*L,.417*L,s*.329*B,D+.114,.694);
        m.side(-.322*L,.194*L,s*.478*B,D-.172,D-.103,ivory);
        if(m.fine&&m.range<415.*m.farDetail){
            m.hoop({-.20*L,s*.431*B,D+.975},.211,orange);
            m.raft(-.279*L,s*.302*B,roof-.171,.616);
        }
    }
    for(int j=0;j<4;++j){
        double x=L*(-.35+.08*j);
        bench(m,x,0,.607*B,D+.477,teak);
        if(m.near(313.)){
            double s=j&1?1.:-1.;
            figure(m,sitting({x+.073,s*.201*B,D+.552},s*.34),30u+unsigned(j));
        }
    }
    pairLights(m,.178*L,.288*B,roof+.547,.081);
}

inline void harbourBarge(Vessel& m){
    constexpr Station flat[]={{-.5,.342,.052},{-.473,.460,.027},{-.29,.497,.015},
        {.102,.499,.015},{.366,.460,.051},{.478,.354,.127},{.50,.235,.171}};
    double L=m.length,B=m.beam,D=.688;
    Vec3 paint=blend(m.colour,charred,.49f),gear=blend(orange,cream,.07f);
    shell(m,flat,{L,B,0,D,.444,paint,cream,steel,steel,.95,false,false});
    m.cabin(-.429*L,-.206*L,.351*B,D+.055,D+.673,D+1.738,.191*B,cream,4);
    caprail(m,flat,D,.103,paint,cream);
    m.hatch(-.35*L,0,D+1.821,.186,.188);
    m.vent(-.266*L,.171*B,D+1.799,.11);
    m.coil({.394*L,.114*B,D+.091},.236,rope);
    m.exhaust(-.412*L,-.275*B,D+.141,.437,1.835,paint);
    double boxWidth=.225*B;
    for(double x:{-.104*L,.057*L,.229*L}){
        for(double s:{-1.,1.}){
            m.box(x-.068*L,x+.068*L,boxWidth*.802,D+.042,D+.386,paint,blend(m.colour,ivory,.22f),s*boxWidth,.092);
            if(m.close(277.)){
                for(int k=-2;k<=2;++k){
                    double at=x+k*.023*L;
                    m.box(at-.025,at+.025,boxWidth*.758,D+.376,D+.413,paint,steel,s*boxWidth,.009);
                }
                for(double edge:{-1.,1.})m.spar({x-.041*L,s*boxWidth+edge*boxWidth*.61,D+.421},
                    {x+.041*L,s*boxWidth+edge*boxWidth*.61,D+.421},.012,rope,4);
            }
            m.side(x-.061*L,x+.063*L,s*boxWidth*.436,D+.321,D+.372,cream);
        }
    }
    m.spar({-.126*L,.316*B,D+.067},{-.126*L,.316*B,D+1.648},.079,gear,7);
    Axis joint{-.126*L,.316*B,D+1.648},tool{.169*L,.136*B,D+2.611};
    m.box(-.148*L,-.104*L,.06*B,D+.025,D+.552,gear,rubber,.316*B,.044);
    m.orb(joint,{.158,.134,.157},gear,8);
    tube(m,joint,tool,.094,.075,gear,6);
    if(m.range<490.*m.farDetail){
        Axis hook=tool-Axis{0,0,1.106};
        m.spar(tool,hook,.019,rubber,4);
        m.spar(hook,hook+Axis{.089,.012,-.092},.029,zinc,5);
        auto ram=joint+(tool-joint)*.297;
        m.spar({-.119*L,.316*B,D+.721},ram,.043,zinc,6);
        m.spar({-.119*L,.316*B,D+.721},ram*.71+Axis{-.119*L,.316*B,D+.721}*.29,.081,gear,7);
        m.spar(joint+Axis{0,.08,.01},tool+Axis{0,.08,.027},.012,rubber);
        for(double k:{-1.,1.}){
            m.rail(-.187*L,.387*L,k*.472*B,D,.567);
            m.cleat(.404*L,k*.302*B,D+.174,.114);
        }
    }
    fenders(m,.157*L,.463*B,D+.124,.137);
    workingMast(m,-.283*L,0,D+1.753,1.046,steel);
    pairLights(m,-.311*L,.346*B,D+.68,.079);
    figure(m,standing({.352*L,-.193*B,D+.073},-.82,Wear::Work),23);
}

} // namespace activity::water::craft
