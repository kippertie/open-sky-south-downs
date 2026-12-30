// Common geometry for moving, apron and parked cars. At these screen
// sizes concentrate on the outline, wheel contact, window rhythm and
// large loads. Reuse the body hard points, including each end overhang.
inline void Car::outline(){
    const bool mid=lod>0,forward=a.has(Forward);
    const double f=front-.024,b=back+.022;
    const double bw=w*(retro||bus?.88:.829),fw=w*(retro||bus?.865:.802);
    const double l=belt(tail)+(mid?.007:.033),h=belt(nose)+(mid?.016:.048);
    const double bl=belt(base)+lipRise(-1.)*.61,fl=belt(toe)+lipRise(1.)*.72;
    const double lower=mid?chine:chine*.88;
    const double cap=large?rv:hb+(cabrio?.041:.018);
    const double high=top-(mid?.039:.031);
    const double brow=rf-(large?.172:bus?.079:.124);
    const double rearTop=rr+(large?.087:bus?.063:.104);
    const P hubMetal{114,121,124},leatherTone{105,74,59};
    const P lid=roofPaint();
    auto plane=[&](V p,V q,V z,V t,V n,P c,float k=paint){
        n=n.unit();strip(p,q,z,t,n,n,n,n,c,k);
    };
    auto sheet=[&](V a,V b,P col,float mat=paint){
        V p=a,q=b;p.y*=-1.;q.y*=-1.;
        polygon(p,q,b,a,col,mat);
    };
    // Corner breaks sit just inboard of the bumper ends. Do not let
    // a very short overhang turn the rear pillar inside out.
    double frontLip=front-.001*a.cut.inset;
    double rearLip=back+(base-back)*(1.-bevel(-1.));
    double x0=std::min(tail,rearLip+.186),x1=std::max(nose,frontLip-.194);
    double ws=w*.955;
    V sill{tail,ws,l},cowl{nose,ws,h};
    V leftEnd{rearLip,bw,bl},rightEnd{frontLip,fw,fl};
    auto foot=[&](double x){
        return std::abs(x-rearLip)<.0001?b:std::abs(x-frontLip)<.0001?f:x;
    };
    auto window=[&](double u,double s){return V{mix(tail,nose,u),s*ws,mix(l,h,u)};};
    auto crown=[&](double u,double s){return V{mix(rr,rf,u),s*rw,mid?cap:large?high-.103:high-.032};};
    for(double s:{-1.,1.}){
        V view{0,s,0};
        auto at=[&](V p){p.y*=s;return p;};
        auto sidePart=[&](V p,V q){
            V a{foot(p.x),p.y*.975,lower},b{foot(q.x),q.y*.975,lower};
            V n=V{p.y-q.y,q.x-p.x,.0}.unit()*s;
            if(mid){
                V d{foot(p.x),p.y*1.037,lower+.116},e{foot(q.x),q.y*1.037,lower+.116};
                plane(a,b,e,d,n-V{0.,0.,.24},sillPaint());
                V u=(n-V{0.,0.,.024}).unit(),v=(n+V{0.,0.,.217}).unit();
                strip(d,e,q,p,u,u,v,v,body,paint);
            }else plane(a,b,q,p,n,body);
        };
        V A=at(leftEnd),B=at(sill),D=at(cowl),E=at(rightEnd);
        if((mid||a.has(Boot))&&x0<tail-.015){
            V u=at({x0,ws,mix(bl,l,.289)});
            sidePart(A,u);sidePart(u,B);
            if(s>0.){sheet(leftEnd,u,flatbed?coal:body);sheet(u,sill,flatbed?coal:body);}
        }else{
            sidePart(A,B);if(s>0.)sheet(leftEnd,sill,flatbed?coal:body);
        }
        sidePart(B,D);
        if(x1>nose+.015){
            V u=at({x1,ws,belt(x1)+.015});
            sidePart(D,u);sidePart(u,E);
            if(s>0.){sheet(cowl,u,body);sheet(u,rightEnd,body);}
        }else{sidePart(D,E);if(s>0.)sheet(cowl,rightEnd,body);}
        if(!cabrio){
            const bool opaque=bus&&!a.has(GlassBack|Crew);
            const double d0=door(0.),d1=door(1.);
            auto baseLight=[&](double u){
                return scaled(window(u,s),crown(u,s),mid?(bus?.073:.091):.0);
            };
            auto upperLight=[&](double u){
                return scaled(window(u,s),crown(u,s),mid?.914:1.);
            };
            auto piece=[&](double u,double v,double U,double W,P colour,float material=paint){
                plane(baseLight(u),baseLight(v),upperLight(W),upperLight(U),{0.,s,.234},colour,material);
            };
            const P edge=forward?lid:body;
            if(!mid){
                if(opaque){piece(0.,d0,0.,d1,edge);piece(d0,1.,d1,1.,glazing,glass);}
                else{
                    double end=retro?.069:bus?.05:.117;
                    piece(0.,end,0.,end+.03,edge);
                    piece(end,.962,end+.03,.951,glazing,glass);
                    piece(.962,1.,.951,1.,lid);
                }
            }else{
                plane(B,D,baseLight(1.),baseLight(0.),view+V{0,0,.195},body);
                plane(upperLight(0.),upperLight(1.),crown(1.,s),crown(0.,s),view+V{0,0,.31},lid);
                double pillar=.063/(nose-tail);
                double bottom=bus?(a.has(Crew)?.365:.038):flatbed?.056:a.has(Three)?.103:.081;
                double upper=bus?(a.has(Crew)?.361:.049):flatbed?.076:retro?.106:swift?.201:.161;
                upper=std::min(upper,d1-pillar-.017);
                if(opaque)piece(0.,d0-pillar,0.,d1-pillar,edge);
                else{
                    piece(0.,bottom,0.,upper,edge);
                    piece(bottom,d0-pillar,upper,d1-pillar,privacy,glass);
                }
                piece(d0-pillar,d0+pillar,d1-pillar,d1+pillar,bus||retro?edge:ceramic);
                double post=bus?.031:.053;
                piece(d0+pillar,1.-post,d1+pillar,1.-post,glazing,glass);
                piece(1.-post,1.,1.-post,1.,lid);
                // Two-plane mirror pods retain the full shoulder span of
                // an approaching vehicle as the windscreen comes into view.
                V stalk{nose-(bus?.25:.36),s*(w-.077),h+.046};
                V tip=stalk+V{-.059,s*(bus?.302:.221),bus?.13:.074};
                V up{0,0,bus?.105:.056};
                V face=stalk+V{-.018,-s*.052,-.014};
                polygon(face,tip-up,tip+up,face+up,retro||bus?rubber:pane);
                tri(face+up,tip+up,tip+V{.11,0.,0.},body);
            }
            double y=s*rw*(mid?.942:1.);
            plane(crown(0.,s),crown(1.,s),{brow,y,high},{rearTop,y,high},view+V{0,0,.394},lid);
        }
        // Pressed arch shadows and a visible road tread. Use an actual
        // round face even in the smaller parked-car representation.
        for(double x:{-ax,ax}){
            const double y=s*(w+.006);
            auto on=[&](double angle,double frac,double outset){
                double theta=(angle-.5)*M_PI*.25;
                double radius=frac*r*1.08;
                return V{x+radius*std::sin(theta),y+s*outset,r-radius*std::cos(theta)};
            };
            if(mid){
                V a=on(0,1,0),b=on(0,.649,.005);
                for(int k=0;k<8;k++){
                    V p=on(k,1,0.),q=on(k+1,1,0.);
                    if(k>0&&k<7){
                        tri(a,p,q,tyre,blacktop);
                        tri(b,on(k,.649,.005),on(k+1,.649,.005),rough||swift?hubMetal:rail,steel);
                    }
                    if(k<=1||k==7){
                        V t{0.,-s*.202,0.};
                        polygon(p,q,q+t,p+t,tyre,blacktop);
                    }
                }
                for(int j=0;j<8;j+=2)
                    tri(on(j,.551,.012),on(j+1,.551,.012),on(j+.5,.185,.011),bump,steel);
            }else{
                auto q=[&](double i){
                    double a=(i-.5)*M_PI/3.;
                    return V{x+r*1.058*std::sin(a),y,r-r*1.15*std::cos(a)};
                };
                plane(q(0),q(1),q(2),q(5),view,tyre,blacktop);
                plane(q(5),q(2),q(3),q(4),view,tyre,blacktop);
                V t{0.,-s*.199,0.};
                polygon(q(0),q(1),q(1)+t,q(0)+t,rubber,blacktop);
                auto cap=[&](int i){
                    V t=q(i);
                    return V{mix(x,t.x,.617),y+s*.006,mix(r,t.z,.617)};
                };
                for(int k=1;k<5;k++)tri(cap(0),cap(k),cap(k+1),hubMetal,steel);
            }
        }
        if(blue){
            double y=(w+.018)*s;
            if(!mid)side(y,-ax,ax,h-.49,h-.113,jacket);
            else for(int i=-3;i<3;i++){
                double x0=i*ax*.378,x1=x0+ax*.378;
                side(y,x0,x1,h-.487,h-.264,i%2?band:jacket);
                side(y,x0,x1,h-.264,h-.053,i%2?jacket:band);
            }
        }
    }
    for(double s:{-1.,1.}){
        double x=s>0.?f:b,span=s*(s>0.?fw:bw),ceiling=s>0.?fl:bl;
        double upper=s>0.?frontLip:rearLip;
        double a=span*.978;
        if(mid){
            double k=span*1.037;
            polygon({x,-a,lower},{x,a,lower},{x,k,lower+.116},{x,-k,lower+.116},sillPaint());
            a=k;
        }
        double bottom=lower+(mid?.116:0.);
        polygon({x,-a,bottom},{x,a,bottom},{upper,span,ceiling},{upper,-span,ceiling},body);
    }
    if(mid)upper(x1,x0,-ws,ws,lower,soot,blacktop);
    V root=crown(0.,1.),tip=crown(1.,1.);
    if(!cabrio){
        bool rearBlank=bus&&!a.has(GlassBack);
        if(mid&&!rearBlank){
            V a=scaled(sill,root,.162),b=scaled(sill,root,.912);
            sheet(sill,a,body);sheet(a,b,privacy,glass);sheet(b,root,lid);
        }else sheet(sill,root,rearBlank?body:privacy,rearBlank?paint:glass);
        double y=mid?rw*.942:rw;
        for(double s:{-1.,1.}){
            double x=s>0.?rf:rr;
            double g=s>0.?brow:rearTop;
            polygon({x,-rw*s,root.z},{x,rw*s,root.z},{g,y*s,high},{g,-y*s,high},lid);
        }
        if(mid){
            for(double s:{-1.,1.}){
                const V u{0.,0.,1.},v=V{0.,s*.27,1.}.unit();
                strip({rearTop,0.,high+.026},{brow,0.,high+.026},{brow,y*s,high},{rearTop,y*s,high},u,u,v,v,
                      a.has(Sky)?ceramic:lid,a.has(Sky)?glass:paint);
                tri({brow,0.,high+.026},{brow,y*s,high},{brow,0.,high},lid);
                tri({rearTop,0.,high+.026},{rearTop,0.,high},{rearTop,y*s,high},lid);
            }
        }else upper(rearTop,brow,-y,y,high,a.has(Sky)?ceramic:lid,a.has(Sky)?glass:paint);
    }else{
        sheet(sill,cowl,soot,blacktop);
        for(double s:{-1.,1.}){
            double x=std::max(tail+.298,rf-.61);
            double y=s*w*.44;
            if(mid){
                auto a=scaled(cowl,tip,.964);
                tri({a.x,a.y*s,a.z},{cowl.x,cowl.y*s,cowl.z},{cowl.x-.37,cowl.y*s,cowl.z},rubber,blacktop);
                box({x+.009,y,edge+.126},{.083,.152,.15},leatherTone,blacktop);
                if(s<0.){
                    V u{x+.182,y,edge+.203};
                    ellipsoid(u,{.108,.084,.122},P{175,127,94},blacktop,5,3);
                    ellipsoid(u+V{-.016,.0,.055},{.104,.081,.075},slate,blacktop,5,3);
                    box({x+.176,y,edge+.043},{.102,.193,.077},band,blacktop);
                }
            }
            else end(x,y-.175,y+.175,edge,edge+.25,leatherTone,blacktop);
        }
    }
    if(mid){
        V a=scaled(cowl,tip,.085),b=scaled(cowl,tip,.903);
        sheet(tip,b,lid);sheet(b,a,screen,glass);sheet(a,cowl,body);
    }else sheet(tip,cowl,screen,glass);
    if(a.has(Cap))box({(tail+back)*.5,0.,(high+l)*.5},{.435*(tail-back),rw,.499*(high-l)},body);
    if(blue)box({centre+.136,0.,high+.08},{.104,.648,.068},beacon0,lens);
    {
        auto mark=[&](bool front,double y,double Y,double z,double Z,P col,float material,double offset=.008){
            double x=front?f:b,lip=front?frontLip:rearLip,t=front?1.:-1.;
            auto p=[&](double y,double u){
                return V{mix(x,lip,u)+t*offset,y,mix(lower+(mid?.116:0.),front?fl:bl,u)};
            };
            polygon(p(t*y,z),p(t*Y,z),p(t*Y,Z),p(t*y,Z),col,material);
        };
        const bool slim=a.cut.face==Design::Slot||a.cut.face==Design::Visor;
        if(!forward&&!a.has(Electric)){
            mark(true,-.419*w,.419*w,slim?.691:.381,.889,vent,blacktop);
            if(mid)mark(true,-.574*w,.574*w,.0,slim?.403:.191,soot,blacktop);
        }
        for(double s:{-1.,1.}){
            mark(true,s*w*.594-.137,s*w*.594+.137,slim?.645:.52,.894,aluminium,lens,.013);
            double y=s*w*(bus||flatbed?.741:.599);
            mark(false,y-(bus?.043:.162),y+(bus?.043:.162),bus?.341:.573,.908,cherry,lens);
        }
        if(mid)mark(false,-.25,.25,.314,.472,plate,paint,.019);
        if(mid)mark(true,-.25,.25,.251,.416,enamel,paint,.021);
    }
    if(a.has(Spare))box({back-.106,0,a.waist+.118},{.089,r*.929,r*.916},tyre,blacktop);
    if((a.has(Box|Board|Trades|Rack)||forward)&&!flatbed){
        const double z=high+.106;
        if(a.has(Board)){
            // Keep the bow, stern and raised coaming at middle distance.
            double x=(front+back)*.5-.066;
            for(double s:{-1.,1.}){
                V p{x-2.187,0.,z+.278},q{x+2.187,0.,z+.281};
                V m{x-.2,.327*s,z+.157},u{x-.2,0.,z+.344},d{x-.2,0.,z};
                tri(p,m,u,P{217,111,28});tri(u,m,q,P{217,111,28});
                tri(p,d,m,chalk);tri(m,d,q,chalk);
            }
            if(mid)box({x-.164,0,z+.336},{.324,.151,.039},rubber,blacktop);
        }else if(a.has(Rack)&&bus){
            box({rf-.411,0,z+.058},{.119,.538,.062},amber,lens);
        }else if(a.has(Rack)){
            box({centre,0,z+.061},{(rf-rr)*.44,rw*.856,.04},rubber,blacktop);
            box({centre-.245,0,z+.21},{.482,.486,.14},P{92,97,72},blacktop);
            if(mid)box({centre+.558,0,z+.173},{.289,.467,.089},pane);
        }else if(a.has(Box)&&mid){
            Form::skin({centre-1.035,centre+1.036,.384,z,.129},
                {centre-.838,centre+.631,.341,z+.251,.165},slate,blacktop,true);
        }else{
            double len=a.has(Box)?1.036:.391*(rf-rr);
            double h=forward?.077:a.has(Trades)?.094:.148;
            box({centre,0.,high+(forward?.005:.102)+h},{len,forward?.602:a.has(Trades)?.569:.388,h},
                forward?enamel:a.has(Trades)?rail:rubber,paint);
        }
        if(mid&&!forward)for(double s:{-1.,1.})box({centre+s*.56,0,high+.04},{.034,rw,.053},coal,blacktop);
    }
    if(a.has(Bike)){
        // At a distance the two wheel openings matter much more than
        // spokes or tread. Retain the rear triangle and straight fork.
        double z=high+.112;
        V a{centre-.525,0.,z+.397},b{centre+.525,0.,z+.397};
        V seat{centre-.231,0.,z+.941},bb{centre-.064,0.,z+.334},bar{centre+.319,0.,z+.945};
        V p=scaled(seat,bb,.212),q=scaled(bar,b,.257);
        int n=mid?8:6;
        for(V c:{a,b}){
            auto ring=[&](int j,double r){
                return c+V{std::sin(2.*j*M_PI/n)*r,0.,std::cos(2.*j*M_PI/n)*r};
            };
            for(int j=0;j<n;j++)polygon(ring(j,.349),ring(j+1,.349),ring(j+1,.298),ring(j,.298),tyre,blacktop);
        }
        auto tube=[&](V a,V b,P c){
            V u=V{a.z-b.z,.0,b.x-a.x}.unit()*.028;
            polygon(a-u,b-u,b+u,a+u,c,blacktop);
        };
        tube(a,p,band);tube(seat,bb,band);tube(p,q,band);tube(bb,q,band);tube(bar,b,coal);
        if(mid){
            tube(a,bb,band);
            tube(seat-V{.112,0.,0.},seat+V{.119,0.,0.},rubber);
            polygon(bar+V{-.016,-.225,0},bar+V{.016,-.225,0},bar+V{.016,.225,0},bar+V{-.016,.225,0},rubber,blacktop);
        }
        side(.002,centre-.826,centre+.825,high+.049,z+.064,slate,steel);
    }
}
