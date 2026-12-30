// Included inside activity::birds. Dimensions follow unfolded span, the
// same scale used on the wing. At this range even the line of water on a
// folded flank is visible. Lay the speculum on the surface of each wing.
struct PaddlingBird {
    Shape s;
    Species role;
    const Morph& m;
    Appearance look;
    Gesture g;
    int detail;
    struct Band {V p;double w,h;};
    struct VertexPaint {V p,n;Paint c;};
    bool goose=role==Greylag;
    bool male=!goose&&!look.female&&!look.young;
    bool eclipse=male&&look.ordinal>192&&look.ordinal<243;
    bool drake=male&&!eclipse;
    double span=goose?1.024:1.229;
    double radius=goose?.0358:.0496;
    double sway=g.look*(goose?1.26:1.);
    double headHeight=(goose?.219:.164)+.0051*std::sin(g.phase);
    V skull{.089*sway,goose?.176:.159,headHeight};
    V side{std::cos(sway),-std::sin(sway),0.};
    V fore{std::sin(sway),std::cos(sway),0.};
    V up{0.,0.,1.};
    Paint sepia{74,52,37},dark{37,32,31},pale{235,232,213};
    void put(const VertexPaint& a){s.v(a.p,s.basis.rotate(a.n).unit(),a.c);}
    // Share the normal along a ring even at an abrupt pigment change.
    template<class Ink>
    void contour(std::initializer_list<Band> rows,int count,Ink colour,bool head=false){
        VertexPaint ring[2][16];
        auto* path=rows.begin();
        // Keep the profile end points at the lower two levels. Compute
        // derivatives on the full path for consistent lighting in a zoom.
        const int stride=detail>1?1:detail?2:3;
        if(detail<2)count=detail?8:5;
        int pass=0;
        for(int j=0;j<int(rows.size());j++){
            if(j%stride&&j+1<rows.size())continue;
            auto& b=path[j];
            auto& f=path[std::min(j+1,int(rows.size())-1)];
            auto& a=path[j?j-1:0];
            V axis=f.p-a.p,vertical=V{1,0,0}.cross(axis).unit(),right=axis.cross(vertical).unit();
            if(head){right=side;vertical=up;}
            auto *now=ring[pass&1],*last=ring[1-(pass&1)];++pass;
            for(int i=0;i<count;i++){
                double x=std::cos(turn*i/count),z=std::sin(turn*i/count);
                V outside=right*(b.w*x)+vertical*(b.h*z);
                V line=axis+right*((f.w-a.w)*x)+vertical*((f.h-a.h)*z);
                V arc=vertical*(b.h*x)-right*(b.w*z);
                V n=line.cross(arc).unit();
                if((!j||j+1==rows.size())&&b.w<.005)n=axis.unit()*(j==0?-1.:1.);
                now[i]={b.p+outside,n,colour(j,x,z)};
            }
            if(!j)continue;
            for(int i=0,h=count-1;i<count;h=i++){
                put(last[h]);put(now[i]);put(last[i]);
                put(last[h]);put(now[h]);put(now[i]);
            }
        }
    }
    void cover(){
        const double c=m.breast;
        auto r=[&](double y,double z,double w,double h){return Band{{0.,y*span,z},w*c,h*c};};
        contour({r(-.258,.054,.025,.017),r(-.228,.041,.426,.077),
            r(-.197,.026,.61,.197),r(-.167,.021,.695,.411),
            r(-.131,.017,.833,.615),r(-.079,.011,.952,.772),
            r(-.015,.012,1.,.868),r(.037,.012,.975,.879),
            r(.074,.011,.896,.868),r(.108,.014,.798,.788),
            r(.137,.019,.657,.629),r(.161,.018,.471,.438),r(.174,.013,.027,.032)},
            14,[&](int j,double x,double z){
                double v=.5+.5*z;
                double shimmer=.976+.019*std::sin(j*3.49+look.pattern*7.31+x*15.7);
                Paint dye=blend(m.belly,m.top,ease((v-.51)*2.37));
                if(drake){
                    dye=blend({192,187,180},{135,132,127},ease((v-.63)*2.46));
                    if(j>7)dye=blend(dye,{119,59,42},j==8?.702:1.);
                    if(j<=4)dye=(j==0||j==1||z<-.31)?pale:Paint{37,38,41};
                }else{
                    dye=blend(dye,goose?m.primary:sepia,(goose?.277:.532)*(.52+.48*std::cos(j*3.671+v*19.01)));
                    if((j<=3&&z<.0)||(j==0&&goose))dye=pale;
                }
                return shade(dye,shimmer*(.862+.189*v));
            });
        // A folded wing has a high shoulder and a long overlapping tip.
        // The lower margin recedes into the flank. The last row tucks
        // just beneath the breast so that no open edge catches the sun.
        if(!detail)return;
        const int step=detail>1?1:2;
        for(double sign:{-1.,1.}){
            VertexPaint mat[14][8];
            for(int i=0;i<=12;i+=step){
                const double t=i/12.;
                for(int j=0;j<=6;j+=step){
                    const double q=j/6.;
                    const double f=(1.-std::cos(t*pi))*.5;
                    const double along=(.091-.309*f)*span;
                    const double arc=std::sin(pi*t);
                    const double roll=.916*std::cos(.37+q*1.278);
                    double x=c*(.338-.217*f+.798*arc*std::cos(.886-q*1.137));
                    double z=c*(.379+.777*arc*roll+.079*std::cos(5.31*t)-.203*q);
                    if(j==6){x*=.70;z-=.136*c;}
                    if(j==0)x*=.661;
                    if(i==0||i==12)x*=.582;
                    auto& v=mat[i][j];
                    v.p={x*sign,along+span*(.0072*q*arc),z};
                    v.p.y-=.0081*std::sin(.76*j+1.137*i)*arc*q;
                    double light=.95+.094*q-.036*(j&1);
                    Paint dye=drake?Paint{144,135,120}:m.top;
                    double bars=.5+.5*std::sin(2.579*i+1.37*j+.71*look.pattern);
                    if(goose){
                        dye=blend(m.top,m.primary,.527*bars+ease((f-.59)*2.82)*.437);
                        if(j==5)dye=blend(dye,m.mark,.79);
                    }else{
                        if(!drake)dye=blend({182,138,91},sepia,.18+.71*bars);
                        if(i>=10)dye=blend(dye,m.primary,.81);
                    }
                    v.c=shade(dye,light);
                }
            }
            for(int i=0;i<=12;i+=step)for(int j=0;j<=6;j+=step){
                V tangent=mat[std::min(12,i+step)][j].p-mat[i?i-step:0][j].p;
                V roll=mat[i][std::min(6,j+step)].p-mat[i][j?j-step:0].p;
                V n=tangent.cross(roll).unit()*sign;
                mat[i][j].n=n;
            }
            for(int i=0;i<12;i+=step)for(int j=0;j<6;j+=step){
                auto patch=[&](VertexPaint v){
                    if(!goose&&j>=2&&j<5&&i>=6&&i<=10){
                        if(i==6||i==10)v.c=blend(pale,v.c,.147);
                        else if(j==2)v.c=blend(soot,m.mark,.376);
                        else v.c=blend(m.mark,{70,59,139},.34);
                    }
                    if(goose&&i%2==1&&j<5)v.c=blend(v.c,m.mark,.223);
                    put(v);
                };
                patch(mat[i][j]);patch(mat[i+step][j]);patch(mat[i+step][j+step]);
                patch(mat[i][j]);patch(mat[i+step][j+step]);patch(mat[i][j+step]);
            }
        }
        if(drake&&detail>1){
            // The drake's paired upturned central feathers.
            for(double sign:{-1.,1.}){
                V cur{.012*sign,-.172*span,.056};
                for(int k=1;k<=6;++k){
                    double p=k*.751;
                    V next{sign*(.012-.006*k/8.),-.172*span-.028*std::sin(p),
                           .056+.014*(1.-std::cos(p))+.003*k/8.};
                    s.beam(cur,next,.004-.00051*k,.0038-.00053*k,{28,36,38},3);
                    cur=next;
                }
            }
        }
    }
    V relative(double x,double y,double z)const{return skull+(side*x+fore*y+up*z)*radius;}
    void profile(){
        double c=radius;
        const double z=headHeight;
        auto cheek=[&](double y,double h,double w,double d){return Band{relative(0,y,h),c*w,c*d};};
        Paint jade=blend(m.nape,{19,64,63},.43);
        Paint buff=goose?blend(m.nape,{163,151,139},.642):blend(m.nape,{197,151,92},.377);
        // The top of the back and the base of the throat meet inside
        // the breast. The goose carries its head further forward. In the
        // mallard a short, retracted neck leaves a narrow white collar.
        auto neck=[&](double t,double y,double z,double w,double h){
            return Band{{sway*t*.083,y,z},c*w,c*h};
        };
        contour({neck(.0,.066,.016,1.29,1.66),
                 neck(.067,.101,.044,goose?1.48:1.131,goose?1.526:1.188),
                 neck(.221,.114,goose?.078:.067,goose?1.226:.994,goose?1.259:1.064),
                 neck(.36,.115,goose?.107:.081,goose?.924:.832,goose?1.074:.896),
                 neck(.451,.113,goose?.13:.09,.781,.816),
                 neck(.491,.112,goose?.139:.096,.762,.799),
                 neck(.613,goose?.117:.114,goose?.159:.106,.746,.792),
                 neck(.721,goose?.122:.117,goose?.179:.124,.756,.819),
                 neck(.901,goose?.131:.125,z-.021,.759,.792),
                 {relative(0.,-.517,-.116),.716*c,.693*c}},
            10,[&](int j,double x,double h){
                if(drake){
                    if(j<4)return Paint{120,59,39};
                    if(j==4&&detail)return pale;
                    return shade(jade,.86+.128*h+.04*std::cos(2.67*x));
                }
                return shade(blend(buff,m.belly,goose?.172:.264),.913+.066*h+.053*std::sin(9.*x));
            });
        contour({cheek(-1.18,-.213,.061,.034),cheek(-1.012,-.171,.597,.671),
                 cheek(-.741,-.036,.814,.896),cheek(-.398,.006,.971,.978),
                 cheek(-.068,-.01,1.,1.015),cheek(.316,-.031,.938,.957),
                 cheek(.577,-.08,.846,.794),cheek(.821,-.121,.641,.627),
                 cheek(.954,-.175,.397,.386),cheek(1.026,-.211,.04,.077)},14,
            [&](int j,double x,double h){
                if(drake){
                    double light=.822+.214*h+.119*std::cos(3.67*x+.44*j);
                    return shade(blend(jade,m.nape,.34+h*.334),light);
                }
                if(goose)return shade(blend(buff,m.belly,.154*(1.-h)),.942+.056*h+.024*std::sin(j*.6));
                Paint dye=blend(buff,{214,172,112},.487);
                if(h>.546)dye=blend(dye,sepia,.816);
                if(std::abs(h)<.174)dye=sepia;
                if(h<-.31)dye=blend(dye,pale,.278);
                return shade(dye,.996+.052*h+.057*std::cos(j*.47+x*3.6));
            },true);
        // Flattened mallard bill, tapered greylag bill and a small nail.
        const double beak=m.bill*(goose?.937:1.19)/c;
        auto row=[&](double t,double w,double d){
            return cheek(.66+beak*t,-.231-(goose?.209:.188)*t-.052*std::sin(pi*t),w,d);
        };
        contour({row(0.,.606,.461),row(.195,.522,goose?.399:.264),
                 row(.351,.449,goose?.322:.162),row(.611,goose?.406:.441,goose?.235:.14),
                 row(.857,goose?.342:.462,goose?.174:.126),row(.966,goose?.224:.327,.074),
                 row(1.,.101,.029)},10,[&](int j,double x,double h){
            if(j==6)return goose?pale:soot;
            if(!male&&!goose&&j>=2&&j<=4&&h>.23)return Paint{82,65,45};
            return shade(m.beak,.994+.14*h-.10*(x<0.));
        },true);
        for(double sign:{-1.,1.}){
            if(!detail)break;
            // The pupil is inset into the cheek. Keep the light glint
            // nearly flush so it stays attached in the forward view.
            V outer=(side*sign+fore*.273+up*.146).unit(),root=relative(.906*sign,.322,.071);
            if(detail<2){
                s.beam(root-outer*c*.19,root+outer*c*.043,c*.13,c*.102,dark,5,true);
                continue;
            }
            s.beam(root-outer*c*.096,root+outer*c*.017,c*.141,c*.127,goose?Paint{198,121,69}:Paint{77,59,37},8);
            s.beam(root+outer*c*.011,root+outer*c*.043,c*.113,c*.098,{23,19,18},8,true);
            V glint=root+outer*c*.046+up*c*.039+fore*c*.024;
            s.beam(glint,glint+outer*c*.008,c*.029,c*.019,pale,4,true);
            V nostril=relative(sign*.369,.66+beak*.283,goose?-.072:-.204);
            s.beam(nostril-fore*c*.063,nostril+fore*c*.067,c*.035,c*.027,sepia,4);
            V hinge=relative(sign*.489,.66+beak*.211,-.372);
            V half=relative(sign*(goose?.392:.449),.66+beak*.646,-.445);
            V end=relative(sign*(goose?.304:.342),.66+beak*.918,-.463);
            s.beam(hinge,half,.018*c,.016*c,dark,4);
            s.beam(half,end,.016*c,.007*c,dark,4);
        }
    }
    void draw(){cover();profile();}
};
