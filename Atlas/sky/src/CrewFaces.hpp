// Included by Crew. Frame positions are in metres, baked parts in tenths
// of a millimetre. Only skin and cloth use the diffuse materials.
    int style=0;
    bool close=false;
    bool headset=false;
    static constexpr float flesh=1.02734375f,cloth=1.03125f;
    Paint complexion()const{
        constexpr Paint skinTones[]={{207,153,119},{209,159,124},{218,165,136},{126,81,60},{194,143,108}};
        return skinTones[style%5];
    }
    enum class Hold { Rest, Support, Radio, Flat };
    static double logTray(double y){return 1.114+.167*(y-.417);}
    // Finger relaxation and support contact on the wing or log.
    static V wrapped(V p,Hold hold,double curl,double slope){
        auto sat=[](double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);};
        double thumb=sat((-.041-p.x)/.015)*sat((.094-p.y)/.018);
        if(hold==Hold::Rest||hold==Hold::Support){
            V free=p;
            double run=std::max(0.,curl),bend=sat((p.y-.077)/.093);
            free.x*=1.-(.284+.105*run)*bend-(.264+.055*run)*thumb;
            free.y-=(.016+.037*run)*bend+(.006+.012*run)*thumb;
            free.z+=(.026+.019*run)*bend+(.008+.019*run)*thumb;
            if(hold==Hold::Rest)return free;
            p.z-=std::max(0.,p.y-.081)*(.26+slope)*(1.-thumb);
            p.z-=.039*thumb*sat((p.y-.014)/.057);
            return free*(1.+curl)-p*curl;
        }
        p.z-=std::max(0.,p.y-.065)*.306*(1.-thumb);
        p.z*=1.-.69*thumb;
        return p;
    }
    void part(int id,V centre,V right,V front,V up,Paint tint={1,1,1},Hold hold=Hold::Rest,V wristAxis={},double curl=0.,V face={},bool junior=false){
        const auto& mesh=(close?crewparts::fine:crewparts::far)[id];
        // Mirror the hand at the wrist while preserving outward winding.
        auto& m=a.m;
        size_t begin=m.size();
        m.resize(begin+mesh.count);
        const bool underHat=id<5&&(style==0||style==16)&&!headset;
        const bool fitted=id==5&&wristAxis.dot(wristAxis)>.5;
        const V hand=front.unit();
        // Palm tilt relative to the local underside of the wing.
        double cs=up.unit().dot(face);
        double sn=hand.dot(face);
        double pitch=std::clamp(sn/std::max(.6,cs),-.325,.66);
        auto vertex=[&](unsigned index){
            auto& p=mesh.corners[index];
            V local=V{double(p.x),double(p.y),double(p.z)}*.0001;
            if(junior&&id<5){
                double lower=std::clamp(-local.z/.102,0.,1.);
                local.z*=1.-.154*lower;
                local.x*=1.+.067*std::sin(lower*3.14159)-.082*lower*lower;
                local.y-=.036*lower*std::max(local.y,0.);
            }
            if(underHat&&local.z>.034){
                // Tuck the crown under the fitted hat. Keep the forehead
                // visible right up to the inner edge of the sweat band.
                double fit=1.-.175*std::clamp((local.z-.034)/.013,0.,1.);
                local.x*=fit;local.y*=fit;
            }
            if(id<5&&local.z<-.077&&local.y<.032){
                double t=std::clamp((-.077-local.z)/.023,0.,1.);
                local.x*=1.-.41*t;
                local.y-=.59*(.029+local.y)*t;
            }
            V N{double(p.nx),double(p.ny),double(p.nz)};
            const double depth=local.y;

            if(hold==Hold::Radio){
                const auto& grip=(close?crewparts::radio_fine:crewparts::radio_far)[index];
                local=V{double(grip.x),double(grip.y),double(grip.z)}*.0001;
                N={double(grip.nx),double(grip.ny),double(grip.nz)};
            }else if(id==5){
                V d=wrapped(local,hold,curl,pitch);
                if(curl!=0.){
                    auto x=wrapped(local+V{.0001,0.,0.},hold,curl,pitch)-d;
                    auto y=wrapped(local+V{0.,.0001,0.},hold,curl,pitch)-d;
                    auto z=wrapped(local+V{0.,0.,.0001},hold,curl,pitch)-d;
                    N=(y.cross(z)*N.x+z.cross(x)*N.y+x.cross(y)*N.z).unit();
                }
                local=d;
            }
            V v=right*local.x+front*local.y+up*local.z;
            V n=right*N.x+front*N.y+up*N.z;
            double light=1.;
            if(fitted&&depth<.049){
                // The hand crop ends 25 mm behind the wrist axis and
                // 12 mm to one side. Bring that opening inside the cuff.
                // Rotate progressively into the forearm, preserving the
                // width of the wrist even when holding the radio up.
                double t=std::clamp((.049-depth)/.064,0.,1.);
                t=t*t*(3.-2.*t);
                auto q=(hand*(1.-t)+wristAxis*t).unit();
                auto axis=hand.cross(q);
                double factor=1./std::max(.001,1.+q.dot(hand));
                auto rotate=[&](V r){
                    return r+axis.cross(r)+axis.cross(axis.cross(r))*factor;
                };
                v=rotate(hold==Hold::Radio?v:v+right*(.012*t));
                n=rotate(n);
                light-=.24*t*t*t;
            }
            if(hold==Hold::Support&&depth>.030){
                // Soft tissue yields against the underside of the wing.
                double pressure=std::clamp(-curl,0.,1.);
                double gap=.081*sn+.021*cs-v.dot(face);
                double edge=std::clamp((depth-.030)/.038,0.,1.);
                if(gap<.004)
                    v=v-face*((.004*std::exp((gap-.004)*250.)-gap)*pressure*edge);
            }
            if(hold==Hold::Flat){
                // The keeper's fingertips yield gently on the launch log.
                double paper=logTray(centre.y+v.y)+.005;
                double clearance=centre.z+v.z-paper;
                if(clearance<.005){
                    v.z+=.005*std::exp((clearance-.005)*200.)-clearance;
                    light*=.87+.13*std::clamp(clearance/.005,0.,1.);
                }
            }
            Paint c{tint.x*p.r,tint.y*p.g,tint.z*p.b};
            return Vertex{point(a.at(centre+v)),point(a.basis.rotate(n).unit()),
                          tone(c,light/255.),flesh};
        };
        // A close hand contains 691 unique points but over 4,000 triangle
        // corners. Curl and reorient the palm once per unique point.
        if(id==5){
            constexpr auto capacity=std::size(crewparts::hand0_fine_p);
            static_assert(std::size(crewparts::hand0_far_p)<=capacity);
            static thread_local std::array<Vertex,capacity> cache;
            auto count=close?capacity:std::size(crewparts::hand0_far_p);
            for(size_t i=0;i<count;++i)cache[i]=vertex(i);
            for(unsigned j=0;j<mesh.count;++j)m[begin+j]=cache[mesh.index[j]];
        }else for(unsigned j=0;j<mesh.count;++j)m[begin+j]=vertex(mesh.index[j]);
        auto reverse=right.cross(front).dot(up)<0.;
        if(reverse)for(unsigned j=0;j<mesh.count;j+=3)
            std::swap(m[begin+j],m[begin+j+1]);
    }
    // The base hand has a relaxed curl, with thumb to -X, fingers along
    // +Y and palm towards +Z. Roll the supporting hand palm up at the tip.
    void fingers(V wrist,V along,V palm,double side,double size=1.,Hold hold=Hold::Rest,V wristAxis={},double curl=0.){
        V dir=along.unit(),cross=dir.cross(palm).unit();
        if(cross.dot(cross)<.5)cross=dir.cross({0,1,0}).unit();
        V top=cross.cross(dir).unit();
        Paint hue=complexion();
        part(5,wrist,cross*(-side*size),dir*size,top*size,
            {hue.x/207.f,hue.y/156.f,hue.z/125.f},hold,wristAxis,curl,palm.unit());
    }
    void ball(V p,V size,Paint colour,int segments=8,int levels=6){
        auto at=[&](int i,int j){
            double q=2.*airside::pi*i/segments,r=airside::pi*(double(j)/levels-.5);
            return p+V{cos(q)*cos(r)*size.x,sin(q)*cos(r)*size.y,sin(r)*size.z};
        };
        for(int i=0;i<segments;i++)for(int j=0;j<levels;j++){
            auto c=at(i,j),d=at(i+1,j),e=at(i+1,j+1),f=at(i,j+1);
            auto n=[&](V u){V t=u-p;return a.basis.rotate({t.x/(size.x*size.x),t.y/(size.y*size.y),t.z/(size.z*size.z)}).unit();};
            auto vertex=[&](V u){a.v(u,n(u),colour);};
            if(j){vertex(c);vertex(d);vertex(e);}
            if(j!=levels-1){vertex(c);vertex(e);vertex(f);}
        }
    }
    struct Sample { V p,n; Paint colour; float material=cloth; };
    void quad(Sample p,Sample q,Sample r,Sample s){
        auto emit=[&](const Sample& v){
            a.m.push_back({point(a.at(v.p)),point(a.basis.rotate(v.n).unit()),
                           tone(v.colour,1./255.),v.material});
        };
        bool inverse=(q.p-p.p).cross(s.p-p.p).dot(p.n)<0.;
        if(inverse)std::swap(q,s);
        emit(p);emit(q);emit(r);emit(p);emit(r);emit(s);
    }
    // A floppy cotton gliding hat. The wells in the crown and the droop
    // of the brim are sewn into the same cloth, continuous all round.
    void bucket(Paint colour){
        struct Row {double width,depth,z,fall,gain;};
        constexpr Row sections[]={
            {.078,.097,.034,0.,.48},{.089,.108,.041,0.,.69},
            {.106,.128,.033,.45,.64},{.126,.148,.018,1.,.70},
            {.126,.148,.021,1.,.98},{.123,.145,.024,.96,.93},
            {.108,.130,.033,.48,1.},{.089,.109,.044,0.,1.},
            {.09,.11,.048,0.,.72},{.087,.108,.064,0.,.86},
            {.086,.107,.066,0.,.68},{.084,.104,.094,0.,1.},
            {.077,.092,.119,0.,.972},{.073,.088,.123,0.,.81},
            {.065,.077,.128,0.,.95},{.046,.052,.132,0.,1.},
            {.0002,.0002,.136,0.,.97}
        };
        const int N=close?32:16;
        Sample prev[32]{},row[32]{};
        for(int i=0;i<17;i++){
            auto band=sections[i],lo=sections[std::max(i-1,0)],hi=sections[std::min(16,i+1)];
            for(int j=0;j<N;j++){
                double phi=2*airside::pi*j/N,x=cos(phi),y=sin(phi);
                double crease=.0016*sin(8*phi+.36*i)+.0011*sin(6*phi-.14*i);
                double crumple=crease*(i>8?(i<14?1.:.46):.33);
                double dz=band.fall*(.006*sin(3*phi+.4)+.003*sin(5*phi)+.013*y);
                V p{(band.width+crumple)*x,(band.depth+crumple)*y-.004,
                    band.z+dz+.0023*x+.004*y+.4*crease};
                V n{x*(hi.z-lo.z),y*(hi.z-lo.z),lo.width-hi.width};
                n=(n.unit()+V{x,y,0}*(3.*dz*band.fall)+V{-y,x,0}*(crease*25.)).unit();
                if(i>=3&&i<=5)n=V{x*.68,y*.68,1}.unit();
                double gain=band.gain+crease*13.;
                if(i>8&&i<15&&j%8==2)gain*=.92;
                row[j]={p,n,tone(colour,gain)};
            }
            for(int j=0;j<N&&i>0;j++){
                int k=(j+1)%N;
                quad(prev[j],prev[k],row[k],row[j]);
            }
            std::copy(row,row+N,prev);
        }
        if(close)for(double k:{-1.,1.})for(double y:{-.024,.004}){
            V pos{k*.086,y,.084};
            a.beam(pos-V{k*.007,0.,0.},pos,.0043,.0043,tone(colour,.56),8,true);
            a.beam(pos,pos+V{k*.0009,0.,0.},.0026,.0026,ink,8,true);
        }
    }
    // Taper the hair to a temple and nape instead of applying a second
    // hard-edged sphere over the head. Highlights run along the strands.
    void cut(int type,Paint hair,bool tied){
        constexpr int max=44;
        int n=close?max:16;
        Sample prev[max],row[max];
        int rows=close?9:5;
        for(int i=0;i<=rows;i++){
            for(int j=0;j<n;j++){
                double t=double(i)/rows,phi=2*airside::pi*j/n;
                double wave=sin(11*phi+type),front=sin(phi),side=cos(phi);
                double amount=t*(2.-t),combed=(tied?.034:.23)*amount;
                double a0=.57*front+.082-.17*side*side+.044*wave;
                if(type==1)a0+=.172*std::max(front,0.);
                double r=a0+(.5*airside::pi-.001-a0)*t;
                double wiggle=1.+.027*wave+.011*sin(8*phi+3.*t);
                double x=cos(phi+combed)*cos(r),y=sin(phi+combed)*cos(r),z=sin(r);
                double edge=(i==0?.936:i==1?.991:1.);
                double volume=type==3?.898:type==4?.954:.976;
                V pos{x*.086*edge*wiggle+.008*amount*amount,
                      y*.113*edge*wiggle-(tied?.011:.006)-(type==4?.009:0.),
                      .021+.114*volume*z+.0026*wave*(1.-t)+.004*y};
                V normal=V{x-.115*wave*y,y+.115*wave*x,z+wiggle-.99}.unit();
                double gain=(i==0?.60:.973)+.083*wave+.045*sin(19*phi-.31*t);
                row[j]={pos,normal,tone(hair,gain)};
            }
            if(i)for(int j=0;j<n;j++){int k=(j+1)%n;quad(prev[j],prev[k],row[k],row[j]);}
            std::copy(row,row+n,prev);
        }
        if(tied){
            form({.001,-.098,.046},{.023,-.162,-.156},{{-.11,.009,.009,hair},
               {.018,.029,.028,hair},{.175,.026,.026,hair},{.205,.027,.027,ink},
               {.23,.029,.029,ink},{.276,.033,.032,hair},{.51,.033,.028,tone(hair,.81)},
               {.86,.027,.022,hair},{1.,.009,.012,tone(hair,.88)}},{1,0,0},14);
            if(close)for(int j=-3;j<=3;j++){
                V tip{j*.007+.023,-.164,-.138-.009*cos(j*1.52)};
                a.beam(tip,tip+V{.003*j,.008,-.04},.009,.001,tone(hair,.96+.027*j),5);
            }
        }
    }
    void sunglasses(int type){
        constexpr double eyeY[]={.0791,.0797,.0652,.0766,.0682};
        double set=eyeY[type]+.022;
        Paint frame=style%3==2?Paint{51,40,34}:Paint{28,31,33};
        int n=close?22:10;
        for(double k:{-1.,1.}){
            // Convex lenses with a tilted brow, outward wrap and shaped
            // nose notches. Smoothed normals feed the sky reflection.
            auto at=[&](double phi,double w){
                double v=std::cos(phi),d=std::sin(phi);
                auto edge=[](double q){return std::copysign(std::pow(std::abs(q),.68),q);};
                double across=w*edge(v)*(.96+.074*d),rise=w*edge(d);
                double z=.012+.020*rise+.0027*across+.0034*rise*rise-.003*across*across;
                double y=set+.003*(type==1)-.014*across-.006*across*across+.003*rise-.003*rise*rise;
                return Sample{{k*(.037+.030*across),y,z},
                             V{k*(.49+.45*across),1.,-.115+.32*rise}.unit(),
                             type==2?Paint{41,36,31}:Paint{25,38,39},1.0234375f};
            };
            auto bridge=at(airside::pi,.992).p;
            a.beam({0,set+.012,.018},bridge+V{0.,0.,.006},.0029,.0031,frame,6,true);
            for(int i=0;i<n;i++){
                double u=2*airside::pi*i/n,v=2*airside::pi*(i+1)/n;
                auto p=at(u,1.),q=at(v,1.);
                quad(p,q,at(v,.001),at(u,.001));
                if(close){
                    double thickness=.002+.0009*std::sin(u);
                    a.beam(p.p,q.p,thickness,thickness,frame,6,true);
                }
            }
            V hinge=at(.33,1.).p;
            a.beam(hinge,{k*.079,.055,.023},.0046,.0043,frame,6);
            a.beam({k*.079,.055,.023},{k*.078,.014,.021},.0044,.0036,frame,6);
            a.beam({k*.078,.014,.021},{k*.077,-.024,.004},.0037,.0028,frame,6);
            if(close)ball(hinge+V{k*.003,.001,.001},{.0018,.002,.0013},steel,6,4);
        }
    }
    void head(V chest,V neck,V centre,double turn,double tilt){
        const auto toneFace=complexion();
        bool female=style%5==2;
        form(chest,neck,{{-.24,.080,.078,cuff},{.06,.074,.069,tone(toneFace,.54)},
              {.32,female?.051:.061,.059,tone(toneFace,.64)},
              {.82,female?.043:.054,.056,tone(toneFace,.84)},{1.39,.049,.05,toneFace}});
        Frame frame{neck,turn,tilt};auto old=a.basis;
        frame.o=frame.at(centre-neck);
        a.basis.o=old.at(frame.o);a.basis.r=old.rotate(frame.r);
        a.basis.f=old.rotate(frame.f);a.basis.u=old.rotate(frame.u);
        const int type=style%5;
        part(type,{},{1,0,0},{0,1,0},{0,0,1});
        constexpr Paint hair[]={{63,47,39},{137,134,125},{79,48,32},{39,33,30},{42,36,33}};
        if((style==0||style==16)&&!headset){
            bucket(style==0?Paint{182,175,151}:Paint{103,112,84});
        }else cut(type,hair[type],female&&!headset);
        sunglasses(type);
        a.basis=old;
    }
