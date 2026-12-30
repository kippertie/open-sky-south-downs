// Included inside groundfleet::cars.
inline void Car::bodySides(){
    struct Station{double x,z;};
    std::vector<Station> curve;
    auto straight=[&](double left,double right,int sections){
        for(int i=0;i<=sections;++i)curve.push_back({mix(left,right,double(i)/sections),chine});
    };
    auto archway=[&](double x){
        int n=fine()?14:7;
        for(int i=0;i<=n;i++){
            double theta=i*M_PI/n;
            curve.push_back({x-arch*std::cos(theta),r+arch*std::sin(theta)});
        }
    };
    straight(base,-ax-arch,fine()?2:1);
    archway(-ax);straight(-ax+arch,ax-arch,fine()?7:3);
    archway(ax);straight(ax+arch,toe,fine()?2:1);
    const double levels[]={0.,.139,.465,.678,.804,.928,1.};
    // Keep the sill and waistline continuous across the wheel openings.
    // Extra stations directly above the tyre fold into the same fender.
    for(double s:{-1.,1.}){
        for(size_t j=1;j<curve.size();j++){
            Station a0=curve[j-1],a1=curve[j];
            double x=.5*(a0.x+a1.x);
            bool over=std::abs(std::abs(x)-ax)<arch+.00001;
            if(a1.x-a0.x>1.e-5){
                int n=fine()?6:4;
                for(int i=0;i<n;i++){
                    auto at=[&](Station a,int k){
                        double t=fine()?levels[k]:k==0?0.:k==1?.144:k==2?.49:k==3?.822:1.;
                        return flank(s,a.x,std::max(a.z,mix(chine,belt(a.x),t)));
                    };
                    V u=at(a0,i),v=at(a1,i),p=at(a1,i+1),q=at(a0,i+1);
                    if(p.z<=v.z&&q.z<=u.z)continue;
                    P c=i==0?sillPaint():body;
                    if(fine()&&i==1)c=tint(body,.956);
                    if(fine()&&i==4)c=tint(body,.976);
                    if(fine()&&i==5)c=tint(body,1.027);
                    float mat=i==0&&(rough||bus||retro)?blacktop:paint;
                    auto norm=[&](V w){return sideNormal(s,w.x,w.z);};
                    strip(u,v,p,q,norm(u),norm(v),norm(p),norm(q),c,mat);
                }
            }
            auto q=flank(s,a0.x,a0.z),p=flank(s,a1.x,a1.z);
            if(over){
                auto into=[&](V x){x.y=(w-.288)*s;return x;};
                polygon(q,p,into(p),into(q),soot,blacktop);
                if(fine()){
                    // The painted fold runs around the actual opening,
                    // following the curved side of the wing.
                    auto curl=[&](V q,double t){
                        V d=q-V{x<0?-ax:ax,q.y,r};
                        if(d.z<0.)d.z=0.;
                        V p=q+d.unit()*(lip*t);
                        return flank(s,p.x,p.z,.003+.008*(1.-t));
                    };
                    P shade=rough?slate:tint(body,.952);
                    // Follow the stamped return with a broad reflection.
                    // A separate flat normal per segment looks like chrome.
                    auto normal=[&](V v){
                        V u=v-V{x<0?-ax:ax,v.y,r};
                        u.z=std::max(0.,u.z);
                        return (sideNormal(s,v.x,v.z)+u.unit()*.168).unit();
                    };
                    auto left=normal(q),right=normal(p);
                    strip(curl(q,0.),curl(p,0.),curl(p,1.),curl(q,1.),
                          left,right,right,left,shade,rough?blacktop:paint);
                    polygon(curl(q,0.),q,p,curl(p,0.),coal,blacktop);
                }
            }else polygon(q,p,{p.x,(w-.277)*s,chine},{q.x,(w-.277)*s,chine},rubber,blacktop);
        }
    }
    upper(toe,base,-w+.271,w-.271,chine,soot,blacktop);
    // The inner faces close the wells above and behind each tyre.
    // Two separate liners. Keep their tops below the sloping bonnet of
    // a low sports car, including well ahead of the axle centreline.
    for(double s:{-1.,1.})for(double x:{-ax,ax}){
        double y=s*(w-.287);
        double radius=arch+.014;
        auto rim=[&](int k){
            double angle=M_PI*k/8.;
            return V{x-radius*std::cos(angle),y,r+radius*std::sin(angle)};
        };
        for(int k=0;k<8;k++){
            V p=rim(k),q=rim(k+1);
            polygon({p.x,y,chine},{q.x,y,chine},q,p,soot,blacktop);
        }
    }
}
inline void Car::wheel(double s,double x){
    int n=fine()?20:10;
    double face=flank(1.,x,r).y-.012;
    // Alloy lips sit outside the nominal rim diameter and catch
    // light separately from the rubber sidewall and recessed brake disc.
    const auto spec=rims(a);
    const double t=spec.ratio;
    const double wall=std::min(.246,(rough?.639:swift?.664:.604)*r);
    const bool dish=spec.stamped()||spec.type==Wheel::Dome||spec.type==Wheel::Cover;
    const bool cap=spec.type==Wheel::Dome,rotor=spec.type==Wheel::Rotor;
    const double hub=(cap?.58:rough?.316:spec.stamped()?.36:.274)*t;
    const P alloy=spec.face;
    auto& group=centreFaces.span[(s>0.?2:0)+(x>0.?1:0)];
    auto at=[&](double i,double radius,double inset){
        double u=i*(2.*M_PI/n)-M_PI*.5;
        return V{x+r*radius*std::cos(u),s*(face-inset),r+r*radius*std::sin(u)};
    };
    auto turn=[&](double radius,double depth,double other,double end,P c,float k,bool smooth=true){
        for(int i=0;i<n;++i){
            auto a=at(i,radius,depth),b=at(i+1,radius,depth);
            auto d=at(i,other,end),e=at(i+1,other,end);
            if(!smooth){polygon(a,b,e,d,c,k);continue;}
            auto z=[&](double j){
                double u=j*(2.*M_PI/n)-M_PI*.5;
                return V{(end-depth)*std::cos(u),s*r*(other-radius),(end-depth)*std::sin(u)}.unit()*(-1.);
            };
            auto p=z(i),q=z(i+1);
            if((p.y*s<-.0001&&std::abs(end-depth)<.005)||
               (radius>=.85&&p.dot(a-at(i,0.,depth))<0.)){p=p*(-1.);q=q*(-1.);}
            strip(a,b,e,d,p,q,q,p,c,k);
        }
    };
    auto disc=[&](double size,double inset,P c,float k){
        int step=size<.33&&fine()?2:1;
        for(int i=step;i<n-step;i+=step){
            double a=s>0.?-i:i,b=s>0.?-i-step:i+step;
            tri(at(0,size,inset),at(a,size,inset),at(b,size,inset),c,k);
        }
    };
    auto facePlate=[&](V a,V b,V c,V d,P col,float mat=steel){
        if((b-a).cross(c-a).y*s<0.)polygon(a,d,c,b,col,mat);
        else polygon(a,b,c,d,col,mat);
    };
    if(!fine()){
        turn(1.,wall,1.,0.,tyre,blacktop);
        disc(1.,0.,tyre,blacktop);
        disc(t,-.002,alloy,steel);
        group.back=uint32_t(parts.size());
        disc(t*.881,-.004,dish?tint(alloy,.80):slate,steel);
        group.first=uint32_t(parts.size());
        int count=dish?std::min(8,spec.holes):spec.holes;
        for(int j=0;j<count;j++){
            const double gap=double(n)/count,i=j*gap;
            const double h=gap*(dish?.147:rotor?.316:spec.twin()?.251:.146);
            const double radius=t*(dish?.578:.196);
            const double base=dish?.976:rotor?1.01:1.83;
            facePlate(at(i-h*base,radius,-.007),at(i-h,t*(dish?.809:.946),-.007),
                      at(i+h,t*(dish?.809:.946),-.007),at(i+h*base,radius,-.007),dish?slate:alloy);
        }
        group.last=uint32_t(parts.size());
        disc(hub*.93,-.009,cap?tin:slate,steel);return;
    }
    // Rounded shoulders and a recess for the barrel. The wheel centre
    // sits inboard of the rim. Keep the contact band full radius.
    turn(1.,wall,1.,.026,tyre,blacktop);
    turn(1.,.026,.926,.002,{39,42,44},blacktop);
    turn(.926,.002,t,.009,{36,39,41},blacktop);
    turn(t,.009,t*.942,.003,tint(alloy,1.08),steel);
    turn(t*.942,.003,t*.889,dish?.032:.069,dish?tint(alloy,.48):slate,steel);
    // A stamped or full-cover wheel shows recessed apertures. Open
    // alloys reveal an iron rotor and one calliper behind the spokes.
    group.back=uint32_t(parts.size());
    if(dish){
        disc(t*.914,.031,alloy,steel);
        turn(t*.833,.03,hub,.012,tint(alloy,.836),steel);
    }else{
        disc(t*.93,.073,{24,27,30},blacktop);
        disc(t*(x>0?.775:.702),.058,{82,86,88},steel);
        disc(t*.408,.054,{52,59,62},steel);
        double k=(x>0.?.75:.25)*n;
        auto cover=(swift&&a.fascia==3)?P{127,48,39}:P{75,79,79};
        for(int j=-1;j<1;j++)
            facePlate(at(k+j,t*.54,.046),at(k+j,t*.83,.042),at(k+j+1,t*.83,.042),at(k+j+1,t*.54,.046),cover);
    }
    group.first=uint32_t(parts.size());
    for(int j=0;j<spec.holes;j++){
        const double gap=double(n)/spec.holes,i=double(n)*j/spec.holes;
        if(dish){
            const double lo=cap?.692:spec.stamped()?.593:.431;
            const double hi=cap?.826:spec.stamped()?.796:.851;
            const double width=gap*(spec.type==Wheel::Van?.232:cap?.105:spec.stamped()?.181:.259);
            const double skew=spec.type==Wheel::Cover?.086*gap:0.;
            auto hole=[&](double u,double v){
                const double p=lo+(hi-lo)*v;
                return at(i+u*width+v*skew,t*p,.010+.017*(p-hub/t)/(.833-hub/t));
            };
            facePlate(hole(-.62,0.),hole(-1.,.294),hole(.986,.294),hole(.621,0.),slate,blacktop);
            facePlate(hole(-1.,.294),hole(-.806,1.),hole(.798,1.),hole(.986,.294),
                      spec.stamped()?P{34,38,40}:P{59,65,70},blacktop);
        }else if(spec.twin()){
            bool sport=spec.type==Wheel::Sports;
            for(double k:{-1.,1.}){
                double centre=sport?.195:.127,delta=sport?.084:.063;
                const auto root=at(i+gap*k*(sport?.047:.008),hub*.893,.018);
                auto edge=[&](double x){return at(i+gap*k*(centre+x),t*.948,.003);};
                facePlate(root,edge(-delta),edge(.24*delta),
                          at(i+gap*.226*k,hub*.929,.014),alloy);
                facePlate(at(i+gap*.226*k,hub*.929,.014),edge(.24*delta),edge(delta),
                          at(i+gap*.348*k,hub*.966,.018),tint(alloy,.50));
            }
        }else{
            const double reach=spec.type==Wheel::Six?.167:rotor?.331:spec.type==Wheel::Five?.122:.116;
            const double sweep=rotor?.21:swift?.087:spec.type==Wheel::Six?.042:.01;
            auto spoke=[&](double along,double across){
                double width=mix(rotor?.389:.34,reach,along);
                return at(i+gap*(across*width+sweep*along),mix(hub*.841,t*.959,along),
                         .005+.011*sq(1.-along)-.005*(1.-std::abs(across)));
            };
            facePlate(spoke(0.,-1.),spoke(1.,-1.),spoke(1.,.55),spoke(0.,.561),alloy);
            facePlate(spoke(0.,.561),spoke(1.,.55),spoke(1.,1.),spoke(0.,1.),tint(alloy,rotor?.32:.58));
        }
    }
    for(int i=0;i<n;i+=2)
        facePlate(at(i,hub,.022),at(i+2,hub,.022),at(i+2,hub*.892,.0),at(i,hub*.892,.0),cap?tin:tint(alloy,.661));
    disc(hub*.892,0.,cap?tin:tint(alloy,.877),steel);
    if(cap){
        for(int i=0;i<n;i+=2)
            facePlate(at(i,hub*.88,-.001),at(i+2,hub*.88,-.001),
                      at(i+2,hub*.471,-.021),at(i,hub*.471,-.021),tin);
        disc(hub*.476,-.021,tin,steel);
    }else{
        disc(hub*.449,-.004,spec.stamped()?coal:slate,steel);
        // Dark nut recesses, sized in metres across all wheel diameters.
        double h=.009/r;
        for(int i=0;i<spec.bolts;i++){
            double p=i*(double(n)/spec.bolts),d=.023*n;
            facePlate(at(p-d,hub*.68-h,-.001),at(p-d,hub*.68+h,-.001),
                      at(p+d,hub*.68+h,-.001),at(p+d,hub*.68-h,-.001),coal,blacktop);
        }
    }
    group.last=uint32_t(parts.size());
}
inline void Car::decks(){
    for(double s:{-1.,1.}){
        auto deck=[&](double t,double y){return deckAt(s,t,y);};
        if(flatbed&&s<0.)continue;
        skin([&](double t,double y){return deck(t,2.*y-1.);},fine()?5:3,fine()?14:6,{0,0,1},body);
        if(fine()&&s>0)for(double side:{-1.,1.}){
            auto seam=[&](double t,double y){
                double p=side*(mix(.822,.724,t)+.007*y);
                return deck(t,p)+V{0,0,.003};
            };
            skin(seam,5,1,{0,0,1},tint(body,.685));
        }
    }
}
inline void Car::noseTail(){
    int n=fine()?14:8;
    for(double s:{-1.,1.}){
        auto face=[&](double u,double t){return endPanel(s,u,t);};
        panel(face,-1.,.0,1.,.144,n,1,{s,0.,0.},sillPaint(),blacktop);
        panel(face,-1.,.144,1.,.42,n,fine()?2:1,{s,0.,0.},body);
        panel(face,-1.,.42,1.,1.,n,fine()?4:2,{s,0.,0.},body);
        if(s>0)frontTrim();else rearTrim();
    }
}
