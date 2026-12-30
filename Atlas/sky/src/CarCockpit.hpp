// The interior follows the actual door tops, scuttle and rear deck. +Y
// is vehicle left and the steering column is on the British driver's side.
inline void Car::inner(){
    const bool touring=nose-tail>1.76;
    const P leather=touring?P{149,100,65}:P{142,92,54};
    const P cushion=tint(leather,1.13),lining{61,56,53},dash{45,48,50},seam{96,65,47};
    const P skin{194,144,106};
    const double bench=std::max(tail+.298,rf-.61),mid=bench+.24;
    const double sill=w*.768,leg=edge-.342;
    const int arcs=fine()?10:5;
    // Narrow painted shoulder, soft door cap, inset door card and floor.
    for(double sign:{-1.,1.}){
        auto along=[&](double t,double v){
            double x=mix(tail,nose,t);
            double curve=1.-std::pow(2.*t-1.,4.);
            double cap=mix(width(x,1.),sill+.05,curve);
            return V{x,sign*mix(width(x,1.),cap,v),belt(x)+.014*v+.014*std::sin(v*M_PI)};
        };
        panel(along,0.,0.,1.,1.,arcs,1,{0,0,1},body);
        for(int j=0;j<arcs;j++){
            double u=j/double(arcs),v=(j+1)/double(arcs);
            V p=along(u,1.),q=along(v,1.);
            V r{p.x,sign*sill,edge-.028},s{q.x,sign*sill,edge-.028};
            polygon(p,q,s,r,slate,blacktop);
            polygon(r,s,{s.x,sign*sill,leg},{r.x,sign*sill,leg},lining,blacktop);
        }
        if(fine()){
            box({mid,sign*(sill-.046),edge-.142},{.266,.052,.037},leather,blacktop);
            box({mid+.142,sign*(sill-.012),edge-.061},{.078,.017,.012},rail,steel);
        }
        rod(windshield(1.,sign,.992),windshield(1.,sign,.0),.03,body,paint,fine()?6:4,true);
    }
    upper(tail,nose,-sill,sill,leg,soot,blacktop);
    box({tail+.086,0,edge-.125},{.117,sill+.048,.166},rubber,blacktop);
    // Binnacle, cowl and transmission tunnel. Padded lid and the gear
    // lever break up the long dark strip on an open car seen from above.
    double dashEdge=std::min(nose-.166,bench+.716);
    box({.5*(nose+dashEdge),0,edge-.096},{.5*(nose-dashEdge)+.01,sill+.041,.126},dash,blacktop);
    box({mid+.074,0,leg+.082},{.47,.105,.089},slate,blacktop);
    box({mid-.037,0,edge-.144},{.186,.086,.076},lining,blacktop);
    if(fine()){
        rod({mid+.245,0,leg+.141},{mid+.221,0,edge-.076},.014,tin,steel,5);
        ellipsoid({mid+.221,0,edge-.064},{.033,.03,.035},rubber,blacktop,6,3);
        box({dashEdge-.012,0.,edge-.041},{.028,.10,.062},coal,blacktop);
        box({dashEdge-.043,0.,edge-.038},{.005,.075,.043},glazing,glass);
        V mirror=windshield(1.,0.,.86);
        rod(mirror,mirror+V{-.065,0,-.022},.012,rubber,blacktop,4);
        box(mirror+V{-.072,0,-.034},{.017,.102,.038},coal,blacktop);
    }
    const double centerY=.44*w;
    for(double s:{-1.,1.}){
        double y=s*centerY;
        // Split bolsters around a narrower leather insert. The backs
        // rake forward from the headrest down to the seat cushion.
        auto bucket=[&](double u,double v){
            double w=.218-.036*v+.027*std::sin(1.73*M_PI*v);
            double rise=.572-.075*u*u;
            return V{bench+.183*(1.-v)+.071*u*u+.021*std::sin(v*M_PI),
                     y+w*u,leg+.098+v*rise};
        };
        if(touring){
            box({tail+.326,y,leg+.116},{.174,.25,.094},leather,blacktop);
            box({tail+.18,y,edge-.098},{.082,.246,.161},lining,blacktop);
            ellipsoid({tail+.189,y,edge+.085},{.085,.143,.084},leather,blacktop,7,3);
        }else{
            // Low roll-over hoops, rounded across the top. They have
            // mounting points on the deck, not a free standing rectangle.
            V last{};
            int n=fine()?7:3;
            for(int i=0;i<=n;i++){
                double t=M_PI*i/n;
                V p{tail+.149,y+.164*std::cos(t),edge+.046+.201*std::sin(t)};
                if(i)rod(last,p,.025,slate,blacktop,4);
                last=p;
            }
        }
        box({mid+.078,y,leg+.057},{.219,.214,.069},leather,blacktop);
        if(s>0.)ellipsoid({mid+.086,y,leg+.132},{.205,.192,.042},cushion,blacktop,fine()?9:6,3);
        for(double d:{-1.,1.}){
            ellipsoid({mid+.07,y+d*.186,leg+.149},{.214,.054,.067},leather,blacktop,fine()?7:4,3);
            auto side=[&](double u,double v){return bucket(d*u,v);};
            panel(side,.71,0.,1.,1.,1,fine()?5:2,{1.,0.,0.},leather,blacktop);
            for(int k=0;k<(fine()?5:2);k++){
                double n=fine()?5.:2.;
                V a=bucket(d,k/n),b=bucket(d,(k+1)/n);
                V c=b-V{.147,0.,.011},e=a-V{.147,0.,.011};
                polygon(a,b,c,e,seam,blacktop);
                if(d>0.){
                    polygon(c,e,bucket(-1.,k/n)-V{.147,0.,.011},bucket(-1.,(k+1)/n)-V{.147,0.,.011},lining,blacktop);
                }
                if(fine())rod(bucket(d*.69,k/n),bucket(d*.69,(k+1)/n),.005,seam,blacktop,3);
            }
        }
        panel(bucket,-.71,0.,.71,1.,fine()?4:2,fine()?5:2,{1,0,0},cushion,blacktop);
        auto cover=[&](double u,double v){return bucket(u,1.)-V{.146*v,0,.012*v};};
        panel(cover,-1.,0.,1.,1.,6,1,{0,0,1},leather,blacktop);
        // Passenger head support. The occupied side is behind the head.
        ellipsoid({bench-.057,y,edge+.22},{.073,.133,.094},leather,blacktop,fine()?8:5,4,.191);
    }
    // Right-hand drive. The arms bend at the elbows. Both hands reach
    // the same inclined rim as the spokes and steering column.
    V driver{bench+.169,-centerY,edge+.036};
    V wheel{bench+.543,-centerY,edge+.009};
    V skull=driver+V{.012,0.,.177};
    auto grip=[&](double theta){
        return wheel+V{.069*std::cos(theta),.159*std::sin(theta),.143*std::cos(theta)};
    };
    // Align the occiput with the head restraint. Keep the neck clear of
    // the shirt and preserve the gap inside each elbow in a side view.
    ellipsoid(driver+V{.015,0.,-.118},{.119,.178,.202},band,blacktop,fine()?9:6,4,.19);
    rod(driver+V{-.004,0.,.032},skull-V{.012,0.,.059},.053,skin,blacktop,fine()?7:5);
    ellipsoid(skull,{.094,.076,.109},skin,blacktop,fine()?9:6,fine()?5:4);
    const P hair{62,44,34};
    ellipsoid(skull+V{-.018,0.,.045},{.095,.08,.076},hair,blacktop,fine()?9:6,fine()?4:3,.29);
    if(fine()){
        ellipsoid(skull+V{.039,0.,-.057},{.052,.054,.048},skin,blacktop,6,3);
        ellipsoid(skull+V{.09,0.,-.009},{.022,.014,.023},skin,blacktop,5,3);
        for(double s:{-1.,1.}){
            ellipsoid(skull+V{-.013,s*.075,-.007},{.017,.01,.028},skin,blacktop,5,3);
            V lens=skull+V{.087,s*.035,.013};
            ellipsoid(lens,{.012,.037,.021},ceramic,glass,7,3);
            rod(lens+V{0,s*.027,0.},skull+V{-.014,s*.08,.009},.005,seal,blacktop,4);
        }
        rod(skull+V{.093,-.014,.014},skull+V{.093,.014,.014},.004,seal,blacktop,4);
    }
    rod(wheel,{dashEdge+.039,-centerY,edge-.105},.042,slate,blacktop,6);
    ellipsoid({dashEdge+.043,-centerY,edge+.037},{.139,.184,.066},slate,blacktop,fine()?9:6,3);
    int n=fine()?12:6;
    for(int k=0;k<n;k++)rod(grip(2.*M_PI*k/n),grip(2.*M_PI*(k+1)/n),.016,rubber,blacktop,4);
    for(double theta:{-1.54,1.54,M_PI})rod(wheel,grip(theta),.018,dash,blacktop,4);
    ellipsoid(wheel,{.039,.056,.049},slate,blacktop,6,3);
    for(double sign:{-1.,1.}){
        V start=driver+V{.002,sign*.157,-.012},elbow=driver+V{.146,sign*.184,-.207};
        V hand=grip(sign*1.238);
        V hem=scaled(start,elbow,.632);
        rod(start,hem,.056,band,blacktop,fine()?7:4,true);
        rod(hem,elbow,.043,skin,blacktop,fine()?6:4);
        if(fine()){
            ellipsoid(start,{.061,.058,.059},band,blacktop,7,4);
            ellipsoid(elbow,{.042,.043,.043},skin,blacktop,6,3);
            rod(elbow,scaled(elbow,hand,.551),.039,skin,blacktop,6);
        }
        rod(elbow,hand,.031,skin,blacktop,fine()?6:4);
        ellipsoid(hand,{.043,.036,.041},skin,blacktop,6,3);
    }
    if(fine()){
        V p=driver+V{-.012,-.148,.045},q=driver+V{.151,.13,-.25};
        V a=driver+V{.082,-.116,.018},b=driver+V{.142,-.014,-.078};
        V t{0,.035,.019};
        for(auto ends:{std::pair{p,a},std::pair{a,b},std::pair{b,q}}){
            auto [u,v]=ends;
            polygon(u,u+t,v+t,v,rubber,blacktop);
        }
    }
}
