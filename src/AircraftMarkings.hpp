#pragma once
// JM lettering. Normalised to cap height from the blue registration and
// competition-number decal sheet. Procedural ribbons conform to curved
// surfaces on both sides, including the taper of the aft fuselage.
namespace livery18 {
constexpr A blue{.092,.154,.419};
double advance(char c){
    switch(c){
      case 'M': return .834;
      case '1': return .39;
      case 'f': case 's': return .52;
      default: return .66667;
    }
}
template<class Project>
void stencil(Builder& b,const char* word,Project project,A ink,A normal,
             double slant=0,double stroke=.164,double tracking=.166) {
    double pen=0;
    for(auto t=word;*t;t++)pen+=advance(*t)+tracking;
    pen=-.5*(pen-tracking);
    auto p=[&](double x,double y){return project(pen+x+slant*(y-.5),y);};
    auto band=[&](double l,double r,double y,double u,double v,double z){
        // Follow both principal curvatures. A single long triangle across
        // the head of the J disappears into the rounded fin leading edge.
        int n=std::max(1,int(std::ceil(std::max({std::abs(z-y),std::abs(u-l),std::abs(v-r)})*8.)));
        int m=std::max(1,int(std::ceil(std::max(r-l,v-u)*6.)));
        auto at=[&](int i,int j){
            double x=double(j)/m,t=double(i)/n;
            return p(ship::mix(ship::mix(l,r,x),ship::mix(u,v,x),t),ship::mix(y,z,t));
        };
        for(int j=0;j<m;++j){
            A first=at(0,j),second=at(0,j+1);
            for(int i=1;i<=n;++i){
                A third=at(i,j+1),fourth=at(i,j);
                b.panel(first,second,third,fourth,normal,ink);
                first=fourth;second=third;
            }
        }
    };
    auto rectangle=[&](double x,double y,double w,double h){band(x,x+w,y,x,x+w,y+h);};
    auto arc=[&](double x,double y,double w,double h,double start,double end){
        int steps=int(std::ceil(std::abs(end-start)*4));
        auto at=[&](double t,double edge){return p(x+cos(t)*(w+edge),y+sin(t)*(h+edge));};
        A a=at(start,0),d=at(start,-stroke);
        for(int i=1;i<=steps;i++){
            double t=ship::mix(start,end,double(i)/steps);
            A c=at(t,-stroke),e=at(t,0);
            b.panel(a,d,c,e,normal,ink);a=e;d=c;
        }
    };
    for(;*word;++word){
        double w=advance(*word),m=w*.5,h=stroke;
        auto roundBottom=[&](){
            arc(.224,.221,.224,.221,pi,pi*1.5);
            rectangle(.224,0,w-.448,h);
            arc(w-.224,.221,.224,.221,pi*1.5,2*pi);
        };
        switch(*word){
            case 'G':
                roundBottom();
                rectangle(0,.221,h,.558);
                arc(.224,.779,.224,.221,pi*.5,pi);
                rectangle(.224,1-h,w-.448,h);
                arc(w-.224,.779,.224,.221,0,pi*.5);
                rectangle(w-h,.692,h,.087);
                rectangle(w-h,.221,h,.264);
                rectangle(.33,.336,w-.33,h);
                break;
            case '-':rectangle(0,.42,w,h);break;
            case 'L':rectangle(0,0,h,1);rectangle(h,0,w-h,h);break;
            case 'A':
                band(0,h,0,m-h/2,m+h/2,1);
                band(w-h,w,0,m-h/2,m+h/2,1);
                rectangle(.119,.229,w-.238,h);
                break;
            case 'K':
                rectangle(0,0,h,1);
                band(.08,.27,.335,w-.18,w,1);
                band(w-.202,w,0,.235,.406,.59);
                break;
            case 'B':
                rectangle(0,0,h,1);
                for(double v:{0.,.5-h/2,1.-h})rectangle(h,v,w-.226-h,h);
                for(double v:{.25+h/4,.75-h/4})arc(w-.226,v,.226,.25+h/4,-pi*.5,pi*.5);
                break;
            case 'J':
                roundBottom();
                rectangle(0,.221,h,.114);
                rectangle(w-h,.221,h,.779);
                rectangle(0,1-h,w-h,h);
                break;
            case 'M':
                rectangle(0,0,h,1);
                rectangle(w-h,0,h,1);
                band(m-.09,m+.09,.293,0,h,1);
                band(m-.09,m+.09,.293,w-h,w,1);
                break;
            // Smaller sloping fuselage legend, LAK 17 bfes.
            case '1':rectangle(.2,0,h,1);rectangle(0,0,w,h*.67);
                band(0,.08,.81,.195,.2+h,1);break;
            case '7':rectangle(0,1-h,w,h);band(.022,.022+h,0,w-h,w,.94);break;
            case 'b':rectangle(0,0,h,1);arc(m,.329,m,.329,-pi*.8,pi*.8);break;
            case 'f':rectangle(.135,-.16,h,.98);rectangle(.03,.57,w-.045,h);
                arc(.33,.81,.195,.19,.2*pi,pi);break;
            case 'e':arc(m,.333,m,.333,.0,1.86*pi);rectangle(.04,.31,w-.045,h*.81);break;
            case 's':arc(m,.486,m,.183,.055*pi,1.55*pi);
                arc(m,.184,m,.183,-.937*pi,.55*pi);break;
            case ' ':w=.18;break;
        }
        pen+=w+tracking;
    }
}
void badges(Builder& b,int side){
    A normal{0,double(side),0};
    auto boom=[&](double u,double v){
        double x=-1.837+.182*side*u;
        double z=.250+.004*(x+2.)+.162*(v-.5);
        return flank(x,z,side,.0033);
    };
    stencil(b,"G-LAKB",boom,blue,normal);
    auto number=[&](double u,double v){
        auto row=fin(.524+.242*v);
        double x=-3.751+.222*side*u;
        return row.at(.25+(row.centre.x-x)/row.chord,side)+normal*.0020;
    };
    stencil(b,"JM",number,blue,normal);
    auto type=[&](double u,double v){
        double x=1.048+.046*side*u;
        double z=.052-.141*(x-1.021)+.050*(v-.5);
        return flank(x,z,side,.0016);
    };
    stencil(b,"LAK17bfes",type,blue,normal,.290,.104,.102);
}
void registration(Builder& b){
    auto base=[&](double u,double v){
        auto r=wing(2.76+.475*u,-1,b.f);
        return r.at(.714-.571*v,-1)-r.up*.0018;
    };
    stencil(b,"G-LAKB",base,blue,{0,0,-1});
}
} // namespace livery18
