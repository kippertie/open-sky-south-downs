// Windshield and side lights with painted A-pillars and a separate
// rubber surround. The moving sky reflection belongs to the glass only.
// Behind a tinted windshield the seat backs and driver's outline are
// suggested in tone, without another pass for a transparent interior.
void windshield(double x0,double x1,double z0,double z1,double half,double bow,
                bool split=false,bool driver=true,bool shade=true){
    int steps=quality(2,4,8,12);
    auto at=[&](double s,double v,double pad=0.){
        return V{x0+(x1-x0)*v+bow*(1.-s*s)+pad,s*half*(1.-v*.036),z0+v*(z1-z0)};
    };
    if(!lod){
        polygon(at(-1,0),at(1,0),at(1,1),at(-1,1),glazing,glass);return;
    }
    auto paneAt=[&](double u,double t){
        double s=u*2.-1.;
        return Point{at(s,t),V{1.,2.*bow*s/half,(x0-x1)/(z1-z0)}.unit()};
    };
    if(lod==1)surface(paneAt,steps,1,glazing,glass);
    else{
        auto drift=[&](double from,double to,P c){
            auto panel=[&](double u,double v){return paneAt(u,from+(to-from)*v);};
            surface(panel,steps,1,c,glass);
        };
        drift(.0,.042,ink);
        drift(.042,.204,P{36,47,53});
        drift(.204,.91,P{48,62,71});
        drift(.91,1.,shade?P{26,37,45}:glazing);
    }
    auto seal=[&](double u,double v,double x,double y,double radius,P col=coal){
        rod(at(u,v,.007),at(x,y,.007),radius,col,blacktop,4);
    };
    if(lod>=2){
        if(split)seal(0,0,0,1,.024);
        for(double s:{-1.,1.})seal(s,.01,s,.99,.026);
        if(lod==3){
            for(double v:{.007,.997})for(int j=0;j<6;j++)
                seal(-1.+j/3.,v,-1.+(j+1)/3.,v,.013);
            if(driver){
                // Right-hand driving position, leader and passenger side
                // kept subtle through the dark tint.
                auto patch=[&](double a,double b,double low,double hi,P c,double off=.009){
                    polygon(at(a,low,off),at(b,low,off),at(b,hi,off),at(a,hi,off),c,glass);
                };
                for(double s:{-.548,.548}){
                    patch(s-.113,s+.113,.205,.378,P{34,46,57});
                    patch(s-.083,s+.083,.378,.512,P{38,52,63});
                }
                auto oval=[&](double u,double v,double rx,double rz,P c,double pad){
                    const auto pos=[&](int j){
                        double a=j*.25*M_PI;
                        return at(u+rx*std::cos(a)/half,v+rz*std::sin(a)/(z1-z0),pad);
                    };
                    for(int j=0;j<8;j++)tri(at(u,v,pad),pos(j),pos(j+1),c,glass);
                };
                oval(-.566,.256,.226,.133,P{35,44,50},.014);
                oval(-.56,.391,.092,.122,P{59,61,61},.016);
                oval(-.56,.448,.093,.071,P{35,45,50},.018);
            }
            // Each wiper runs along the curved pane. Wedge brackets sit
            // above the seal and hold the blades clear of the painted cowl.
            for(double s:{-.492,.44}){
                auto hinge=at(s-.259,.01,.033);
                auto joint=at(s+.043,.146,.041);
                rod(hinge,joint,.014,ink,blacktop,4);
                rod(at(s-.274,.129,.039),joint,.012,coal,blacktop,4);
                rod(joint,at(s+.343,.163,.039),.012,coal,blacktop,4);
            }
        }
    }
}
void doorPane(double s,double y,V back,V front,V head,V tail,bool vent=false){
    back.y=front.y=s*y;
    head.y=tail.y=s*(y-.019);
    auto point=[&](double x,double z,double pad){
        V foot=back+(front-back)*x,cap=tail+(head-tail)*x;
        return foot+(cap-foot)*z+V{0.,s*pad,0.};
    };
    auto fill=[&](double l,double r,double a,double b,P c,double pad,float m=glass){
        polygon(point(l,a,pad),point(r,a,pad),point(r,b,pad),point(l,b,pad),c,m);
    };
    if(!lod){fill(0,1,0,1,glazing,.002);return;}
    fill(0,1,0,1,ink,.0,blacktop);
    fill(.036,.97,.048,.965,glazing,.005);
    if(lod>1){
        fill(.036,.97,.221,.951,P{49,65,74},.01);
        if(vent)fill(.74,.771,.022,.995,ink,.018,blacktop);
        fill(.072,.193,.05,.474,P{32,46,53},.018);
        if(lod==3){
            fill(.068,.211,.469,.583,P{34,48,55},.018);
            if(s<0.){
                double h=(head.z-front.z);
                auto centre=point(.381,.381,.021);
                centre.z=std::max(centre.z,back.z+.262);
                dome(centre,{.114,.01,std::min(.124,.145*h)},P{53,59,61},glass,8,4,.185);
                dome(centre+V{-.024,-.006,.073},{.109,.01,.064},P{32,44,54},glass,7,3);
                fill(.198,.405,.06,.271,P{35,47,52},.024);
            }
        }
    }
}
void blindSpots(double root,double width,double z,bool van=false,bool coach=false){
    if(lod<2)return;
    const double h=van?.169:.231,arm=van?.166:coach?.221:.258;
    for(double s:{-1.,1.}){
        V c{root+(coach?.338:.047),s*(width+arm),z};
        V base{root-.169,s*(width-.035),z+(van?-.111:coach?.372:.336)};
        V far=c+V{0,0,van?-.088:.254};
        V joint{c.x-.086,c.y-.077*s,base.z};
        rod(base,joint,.028,coal,blacktop,5);
        rod(joint,far,.023,coal,blacktop,5);
        if(!van&&!coach)rod({root-.074,s*(width-.037),z-.403},c-V{0,0,.326},.025,coal,blacktop,4);
        if(lod==2){
            box(c,{.059,.114,h+.043},coal,blacktop,true);
            continue;
        }
        auto mirror=[&](double dz,double height){
            V v=c+V{0.,0.,dz};
            mould({{v.x-.056,v.z,.102,height*.921},{v.x-.039,v.z,.122,height},
                {v.x+.031,v.z,.116,height*.955},{v.x+.071,v.z,.081,height*.76}},coal,blacktop,8,v.y,.52);
            end(v.x-.059,v.y+.093,v.y-.093,v.z-height*.831,v.z+height*.831,P{118,137,144},glass);
        };
        mirror(0,h);
        if(!van&&!coach)mirror(-h-.113,.109);
    }
}
