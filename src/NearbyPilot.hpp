#pragma once
// Close-range cabin inserts. Coordinates are in each traffic aircraft's
// own body frame. Only aircraft with see-through windows need an interior.
namespace airside {
inline void rotation(Shape a,V hub,double radius,int blades,double angle=0.,double rpm=0.){
    // Integrate the two lowest angular harmonics over a short exposure.
    // At taxi speed the four blades still leave soft sweeps. At high rpm
    // these merge. The 36 stations cover whole periods for 2 and 4 blades.
    constexpr int around=36;
    constexpr double rings[]={.156,.275,.471,.712,.876,.922,.958,.984,1.};
    constexpr double chord[]={.074,.094,.108,.076,.061,.056,.055,.049,.003};
    constexpr double tint[]={.022,.023,.021,.019,.023,.106,.708,.504,.271};
    auto sinc=[](double v){return std::abs(v)>.00001?std::sin(v)/v:1.;};
    double sweep=blades*pi*std::abs(rpm)/(60.*120.);
    double first=rpm>0.?1.21*sinc(sweep):0.,second=rpm>0.?.39*sinc(2.*sweep):0.;
    V direction[around];double weight[around];
    for(int k=0;k<around;k++){
        double phi=2.*pi*k/around,phase=blades*(phi-angle);
        direction[k]={std::cos(phi),0,std::sin(phi)};
        weight[k]=std::max(.05,1.+first*std::cos(phase)+second*std::cos(2.*phase));
    }
    V normal=a.basis.rotate({0.,1.,0.}).unit();
    Vertex current[around],previous[around];
    for(int j=0;j<9;j++){
        double r=radius*rings[j],fraction=chord[j]*blades/(2.*pi*r);
        for(int i=0;i<around;i++){
            Paint coverage{float(fraction*weight[i]),float(tint[j]),0};
            current[i]={point(a.at(hub+direction[i]*r)-a.viewer),point(normal),coverage,5.75f};
        }
        if(j)for(int i=0;i<around;i++){
            int k=(i+1)%around;
            a.glazing->insert(a.glazing->end(),{previous[i],current[i],current[k],previous[i],current[k],previous[k]});
        }
        std::copy(current,current+around,previous);
    }
}
inline void seated(Shape a,V head,double angle,bool phones,bool robin=false){
    using Crew=launchview::Crew;
    Crew pilot{a,phones?1:4,phones,phones};
    V neck=head+V{0.,-.035,-.103},chest=neck+V{0.,-.016,-.087};
    V hip=chest+V{0.,.097,-.356};
    constexpr Paint nav{51,73,93},cuff{70,96,119},strap{159,161,157};
    pilot.form(hip,chest,{{0.,.13,.11,nav},{.52,.167,.116,nav},{.89,.187,.106,cuff},
                            {1.,.143,.088,cuff},{1.04,.07,.068,nav}},{1,0,0},10);
    pilot.head(chest,neck,head,angle,-.05);
    for(double s:{-1.,1.}){
        V shoulder=chest+V{.156*s,.0,-.046},elbow=shoulder+V{.029*s,.066,-.205};
        V grip=elbow+V{-.063*s,.241,.098};
        if(robin){
            grip=V{s<0?-.347:-.149,s<0?.276:.213,s<0?.138:.163};
            elbow=V{s<0?-.404:-.052,-.021,.068};
            // Four short finger wraps slope down the grip.
            V palm=grip+V{-.018*s,.044,.016};
            for(int j=0;j<4;j++){
                double u=(j-1.5)*.0131;
                V b=palm+V{.008*s,.009,u},c=b+V{-.019*s,.026,-.002};
                a.beam(b,c,.009,.008,Crew::skin,5);
                a.beam(c,c+V{-.019*s,-.015,-.002},.008,.006,Crew::tan,5,true);
            }
            a.beam(grip+V{-.017*s,.028,.036},palm+V{-.024*s,.007,.013},.013,.01,Crew::skin,6,true);
        }
        a.beam(shoulder,elbow,.066,.055,nav,7,true);
        a.beam(elbow,grip,.053,.03,cuff,6,true);
        a.beam(grip,grip+V{-.019*s,.049,.016},.032,.029,Crew::tan,7,true);
        a.beam(chest+V{.092*s,-.086,.011},chest+V{.094*s,.091,.009},.022,.02,strap,5);
        a.beam(chest+V{.094*s,.091,.009},hip+V{.049*s,.139,.035},.021,.015,strap,5);
        if(phones){
            V ear=head+V{.081*s,-.006,.009};
            a.beam(ear,ear+V{.041*s,0,0},.051,.042,rubber,9,true);
            a.beam(ear+V{.04*s,0,0},ear+V{.048*s,0,0},.039,.035,{72,91,81},9,true);
            a.beam(ear+V{.032*s,0,.031},head+V{.058*s,0,.128},.012,.01,ink);
        }
    }
    if(phones){
        a.beam(head+V{-.059,0,.127},head+V{.059,0,.127},.013,.013,ink);
        a.beam(head+V{-.101,.018,-.015},head+V{-.035,.124,-.053},.005,.005,ink,4);
        a.beam(head+V{-.035,.124,-.053},head+V{0.,.128,-.047},.013,.017,rubber);
    }
}
inline void powerCabin(Shape a,bool highWing){
    a.enamel=false;
    double y=highWing?.04:-.151;
    a.box({-.423,-.81,-.09},{.423,.751,highWing?.121:.024},ink);
    a.box({-.406,-.779,.10},{.406,-.672,.295},rubber);
    a.box({-.406,.487,highWing?.095:.01},{.406,.757,.293},ink);
    if(!highWing){
        a.box({-.388,.469,.275},{.388,.787,.315},rubber);
        for(double s:{-1.,1.}){
            V r{.394*s,.47,.206},q{.465*s,.507,.079};
            a.face(r,q,q+V{.022*s,.305,0},r+V{0,.296,.011},ink,{s,0,.2});
            a.face({s*.379,.469,.315},r,r+V{0,.296,.011},{s*.379,.786,.315},rubber,{s,0,.17});
            a.face({s*.385,.715,.3},{s*.401,.59,.029},{s*.47,.979,.068},{s*.288,.99,.241},ink,{s,0,.01});
            a.box({s*.232-.174,-.206,-.022},{s*.232+.174,.055,.055},{62,74,83});
            a.box({s*.222-.155,-.779,.23},{s*.222+.155,-.688,.336},{58,61,66});
        }
        a.beam({-.363,.446,.309},{.363,.446,.309},.016,.016,ink,7,true);
        a.box({-.072,-.37,.018},{.072,.42,.135},rubber);
        a.box({-.047,.455,.118},{.047,.492,.276},steel);
    }
    for(double s:{-1.,1.}){
        double x=s*.225;
        a.box({x-.172,y-.222,.095},{x+.172,y-.153,.397},{64,70,76});
        a.beam({x-.135,y-.188,.403},{x+.135,y-.188,.403},.045,.045,{66,76,87},8,true);
        a.beam({x-.107,-.696,.29},{x+.107,-.696,.29},.051,.046,ink,8,true);
        for(int k=-2;k<=2;k++){
            V c{x+k*.068,.487,.225};
            a.beam(c,c+V{0.,-.012,0.},.031,.03,steel,8,true);
            a.beam(c+V{0.,-.012,0.},c+V{0.,-.017,0.},.026,.026,rubber,8,true);
        }
        a.beam({s*.5,-.612,.107},{s*.526,.423,.081},.017,.019,rubber);
    }
    seated(a,{-.222,y+.014,highWing?.441:.485},-.084,true,!highWing);
    if(highWing){
        a.beam({-.222,.226,.10},{-.179,.319,.257},.011,.015,ink,6);
        a.beam({-.179,.319,.257},{-.179,.305,.297},.018,.016,rubber,7,true);
    }else{
        for(double s:{-1.,1.}){
            // Stick and the two panel throttles. Place the stick
            // between the left-seat pilot's fingers, throttle in left.
            V a0{s*.214,.206,-.051},b{s*.176,.267,.135};
            a.beam(a0,b,.011,.013,steel,7);
            a.beam(b,b+V{-.003*s,.007,.091},.018,.017,ink,9,true);
            a.beam({s*.341,.49,.151},{s*.341,.331,.151},.009,.009,steel,6);
            a.beam({s*.341,.351,.151},{s*.341,.317,.151},.024,.02,rubber,8,true);
        }
        for(double dx:{-.075,.083})a.beam({-.222+dx,-.131,.001},{-.222+dx,.202,.062},.068,.063,ink,8,true);
    }
}
inline void gliderCabin(Shape a,bool two){
    a.enamel=false;
    double bow=two?.78:0.;
    a.box({-.191,.705,-.123},{.191,1.741+bow,-.042},rubber);
    for(int i=0;i<=int(two);i++){
        double y=.903+.764*i;
        seated(a,{0.,y,.192},.063,false);
        a.box({-.148,y-.176,-.06},{.148,y-.115,.249},ink);
        a.beam({-.15,y+.528,.04},{.15,y+.528,.04},.10,.10,ink,9,true);
    }
}
}
