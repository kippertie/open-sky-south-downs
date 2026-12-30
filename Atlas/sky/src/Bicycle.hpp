inline void Pair::pedalFrame(){
    V front=wheel(1),back=wheel(-1);
    bool step=type==ElectricCycle,trail=type==Mountain;
    V seat{a.saddleX,0,a.saddleZ-.011},upper=crank+(seat-crank)*.712;
    V headTube=type==RoadCycle?crank+V{.377,0.,.591}:V{ax-(drop?.249:trail?.207:.211),0.,trail?.795:.854};
    V crown=headTube+V{trail?.059:.054,0.,drop?-.166:-.138};
    V stem{headTube.x-(a.gripZ-headTube.z)*.371,0.,a.gripZ+(drop?.016:-.025)};
    V centre{a.gripX-(drop?.121:.012),0.,a.gripZ+(drop?.018:-.029)};
    for(double s:{-1.,1.}){
        V axle{front.x,s*.051,front.z},rear{back.x,s*.069,back.z};
        V end=crown+V{0.,s*.031,0};
        if(trail){
            auto slide=axisMix(axle,end,.653);
            link(axle,slide,.024,lining);
            link(slide,end,.017,tin);
        }else if(lod>=2){
            const V rake=axisMix(axle,end,.329)+V{-.023,0.,-.001};
            taper(axle,rake,.009,.016,drop?body:hub,paint,lod==3?5:4);
            taper(rake,end,.016,.022,drop?body:hub,paint,lod==3?5:4);
        }else link(axle,end,.014,drop?body:hub);
        link(upper,rear,.011,body);
        link(crank,rear,.014,body);
        if(lod>=2){
            V dropout=rear+V{0.,0.,-.048};
            link(rear,dropout,.014,hub);
            if(s<0.){
                // Paired chain runs down the right-hand side, sprockets
                // and a tiny derailleur cage beneath the axle.
                V low{crank.x,-.078,crank.z-.079};
                link(low,dropout-V{-.026,0,.052},.0058,hub);
                link(low+V{0,0,.155},rear+V{0,0,.055},.0058,rim);
                link(dropout,dropout-V{-.026,0,.052},.013,coal);
                if(lod>=3){
                    rod(crank+V{0,-.081,0},crank+V{0,-.074,0},.084,hub,steel,10,true);
                    rod(rear,rear+V{0.,.029,0},.058,rail,steel,8,true);
                }
            }
        }
    }
    link(crank,upper,step?.027:.017,body,paint);
    link(upper,seat,.013,coal);
    link(headTube,crown,.023,body);
    link(crown-V{0,.034,0},crown+V{0,.034,0},.017,body);
    link(headTube,stem,.013,rim);
    link(stem,centre,.014,hub);
    if(step){
        link(crank,crown,.044,body,paint);
        link(crank+V{-.022,0,.019},crown+V{-.018,0,.029},.035,tyre,blacktop);
        if(lod>=2)rod(crank-V{0,.048,0},crank+V{0,.048,0},.086,hub,steel,8,true);
    }else{
        link(crank,crown,drop?.024:.021,body,paint);
        link(upper,headTube,.018,body,paint);
    }
    if(lod==1)link(seat+V{-.092,0,0},seat+V{.12,0,0},.033,tyre);
    else mould({{seat.x-.116,seat.z,.05,.012},{seat.x-.055,seat.z,.089,.033},
          {seat.x+.102,seat.z-.009,.026,.014},{seat.x+.126,seat.z-.008,.02,.014}},
          lining,blacktop,lod==3?8:5);
    for(double s:{-1.,1.}){
        V hand=grip(s);
        if(drop){
            // A shallow curved drop. The hood reaches forward from the
            // 80 mm bend; the return is lower and slightly flared out.
            V bend=centre+V{0,s*(a.gripY-.045),0};
            link(centre,bend,.015,hub);
            V reach=centre+V{.08,s*a.gripY,-.009};
            V bottom=centre+V{.034,s*(a.gripY+.019),-.121};
            V plug=bottom-V{.095,-s*.002,.003};
            if(lod>=2){
                const V outer=bend+V{.018,s*.042,0};
                link(bend,outer,.016,tyre,blacktop);
                link(outer,reach,.016,tyre,blacktop);
                V curve[]={reach,reach+V{.016,s*.004,-.048},
                                  reach+V{-.002,s*.011,-.089},bottom,plug};
                for(int i=1;i<5;i++)link(curve[i-1],curve[i],.015,tyre,blacktop);
                auto hood=hand+V{.016,0.,.031};
                taper(reach,hood,.017,.021,lining,blacktop,lod==3?6:4,true);
                link(hand,hood,.021,lining,blacktop);
                link(plug,plug-V{.007,0,0},.015,rim);
            }else{
                link(bend,reach,.014,tyre,blacktop);link(reach,hand,.019,tyre,blacktop);
                link(hand,bottom,.014,tyre,blacktop);link(bottom,plug,.015,tyre,blacktop);
            }
        }else{
            V bend=centre+V{.068,s*a.gripY*.715,hand.z-centre.z};
            link(centre,bend,.014,hub);link(bend,hand,.017,tyre,blacktop);
        }
        if(lod>=2){
            if(!drop)link(hand-V{0,.071*s,0},hand+V{0,.061*s,0},.017,lining,blacktop);
            V lever=hand+V{drop?.023:.049,0,-.009};
            link(hand,lever,.009,rim);
            const auto tip=lever+V{-.027,drop?.016*s:-.061*s,drop?-.078:-.021};
            if(drop){
                const auto pivot=lever+V{-.026,s*.009,-.037};
                link(lever,pivot,.009,hub);link(pivot,tip,.007,hub);
            }else link(lever,tip,.006,rail);
            if(lod==3){
                V prev=drop?centre+V{0,.102*s,0}:lever;
                const auto source=prev;
                for(int k=1;k<=5;k++){
                    double t=k*.2;
                    V next=axisMix(source,crown,t)+V{drop?.042:.103,.016*s,-.019}*std::sin(t*M_PI);
                    link(prev,next,.0024,coal,blacktop,3);prev=next;
                }
            }
        }
    }
    if(lod>=2){
        if(!step){
            V foot=axisMix(crank,crown,.266);
            foot.x-=.044;foot.z+=.041;
            V neck=foot+(crown-crank).unit()*.156;
            taper(foot,neck,.035,.033,pale,paint,6,true);
            link(neck,neck+(crown-crank).unit()*.031,.028,red);
        }
        V lamp=seat-V{.073,0,.064};
        link(seat,lamp,.016,hub);
        box(lamp,{.019,.036,.016},cherry,lens);
        box(centre+V{0,0,.027},{.039,.024,.011},coal,blacktop);
    }
    if(step||type==TouringCycle){
        V rack=back+V{-.031,0.,back.z+.084};
        for(double s:{-1.,1.}){
            V corner=rack+V{-.154,s*.074,.0};
            link(back+V{0.,s*.071,0.},corner,.009,rim);
            link(corner,upper,.009,hub);
            link(corner,rack+V{.128,s*.074,0},.011,hub);
            link(corner,rack+V{-.127,s*.14,-.027},.012,hub);
            if(step&&s>0)continue;
            P fabric=step?textile:P{175,65,43};
            double z=rack.z-.151;
            mould({{back.x-.205,z,.058,.106},{back.x-.119,z,.087,.141},
                   {back.x+.011,z,.089,.147},{back.x+.091,z,.056,.108}},
                fabric,blacktop,lod>=2?6:4,.175*s,.453);
            if(lod>=2){
                box({back.x-.066,.177*s,rack.z-.009},{.133,.091,.026},lining,blacktop);
                V hook{back.x+.026,.073*s,rack.z};
                link(hook,hook+V{0,.101*s,-.056},.009,hub);
                if(lod>=3)for(double dx:{-.118,.017}){
                    V top{back.x+dx,.26*s,rack.z-.022};
                    link(top,top-V{.009,.014*s,.221},.011,lining,blacktop,4);
                }
                box({back.x-.183,.18*s,z},{.028,.054,.026},pale,lens);
            }
        }
        if(lod>=2)box(rack,{.153,.083,.014},hub,steel);
    }
}

