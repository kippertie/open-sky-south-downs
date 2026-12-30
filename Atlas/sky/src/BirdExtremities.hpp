// Inside FlightBird. Tail length, spread, slot depth and the position
// of the feet are related to the body, including at the last few pixels.
double reachAt(double across)const{
    double u=std::abs(across);
    if(role==Kite)return b.aft-(.047-.008*std::abs(g.bank))*(1.-u);
    if(role==Swallow)return b.aft-(1.-u*u*u*u*u)*(a.young?.063:.131);
    if(role==Martin||role==Swift||role==Tern)return b.aft-(role==Tern?.079:role==Martin?.056:.039)*(1.-u);
    if(role==Pheasant||role==Magpie)return mix(b.aft,b.rump*1.174,u*(.473+.527*u));
    if(role==Raven)return b.aft-u*.052;
    if(role==Gannet)return b.aft-u*.046;
    if(role==Grouse)return b.aft-.018*u*u;
    if(auk||role==Kingfisher)return b.aft-.011*u*u;
    return b.aft-b.fan*(raptor?.39:corvid?.437:.24)*u*u;
}
Paint tailColour(double q,double u,double shadow)const{
    Paint c=m.primary;
    if(role==Kite||role==Kestrel)c=blend(m.top,rust,.47);
    if(role==Gannet||role==Gull||role==Kittiwake||role==Tern||role==Egret)c=ivory;
    if(role==Eagle&&a.young&&q<.71)c=ivory;
    if(role==Kingfisher)c=m.mark;
    if(role==Kestrel&&q<.765&&!a.female&&!a.young)c=m.nape;
    if(role==Kestrel&&q>.768&&q<.952)c=plumeBlack;
    if(role==Buzzard||role==Osprey||role==Peregrine||role==Grouse||role==Pheasant){
        c=blend(m.top,m.primary,.29+.361*bars(q,u,role==Pheasant?6.:3.1,.235));
        if(q>.767&&q<.948&&role==Buzzard)c=m.primary;
    }
    if(role==Pigeon)c=q>.772?soot:m.top;
    if(role==Lapwing||role==Oystercatcher)c=q<.721?ivory:soot;
    if(role==Mallard)c=std::abs(u)>.496?chalk:soot;
    if(role==Magpie)c=blend(m.primary,{40,78,78},.4+.3*u);
    if(goose&&q<.63)c=boneTone();
    if((role==Gull||role==Kittiwake)&&a.young&&q>.743)c=m.primary;
    return shade(c,shadow);
}
void tail(){
    double angle=g.bank*.22+g.effort*.046*std::sin(g.phase-.884);
    double trim=folded?.004:g.effort*.023*std::sin(g.phase-1.27)+.031*g.pitch;
    double width=b.fan*(folded?.48:family==Form::Game?.741:1.);
    if(role==Swallow||role==Tern||role==Kite)width*=1.043;
    double root=-.614*b.rump;
    V up={-std::sin(angle),0.,std::cos(angle)};
    V side={std::cos(angle),0.,std::sin(angle)};
    V base{0.,root,b.half*.146};
    int count=tier==3?12:tier==2?8:tier==1?6:2;
    int steps=tier==3?(role==Pheasant?7:4):tier==2?2:1;
    for(int i=0;i<count;i++){
        double x=2.*i/count-1.,y=2.*(i+1)/count-1.,u=(x+y)*.5;
        double offset=.946+.097*unit(7911+811*i);
        auto edge=[&](double a,double q){
            double d=reachAt(a);
            double fan=mix(b.half*.546,width,q)*a;
            double z=trim*q+.006*q*(1.-a*a);
            if(role==Pheasant||role==Magpie)z+=.019*q*q;
            double slide=g.bank*(raptor?.066:.025)*q;
            V p=base*(1.-q)+V{slide,-d,0.}*q+side*fan+up*z;
            V normal=(up+side*(.136*a)+forward*(.061*q)).unit();
            return Point{p,normal,tailColour(q,u,offset-.073*a*a)};
        };
        auto l=edge(x,0.),r=edge(y,0.);
        for(int j=1;j<=steps;j++){
            double q=j/double(steps);
            if(tier==3&&steps==4)q=j==1?.352:j==2?.731:j==3?.901:1.;
            auto a=edge(x,q);
            auto v=edge(y,q);
            patch(l,a,v,r);l=a;r=v;
        }
        if(tier>=2){
            Point tip=edge(u,1.);
            tip.p=(l.p+r.p)*.5+V{0.,-.0019,.0001};
            tri(l,tip,r);
        }
    }
}
void feet(){
    double stand=folded?1.:sat(g.legs);
    bool wader=family==Form::Needle||role==Lapwing;
    bool show=folded||wader||webbed||stand>.04||family==Form::Game;
    if(!show&&tier<2)return;
    if(!tier&&!heron)return;
    // Long tarsi trail clear of the tail on a flying heron. Raptors
    // carry their toes folded well forward under the belly in a glide.
    double scale=heron?.313:wader?.151:family==Form::Game?.132:
                 auk?.077:role==Pigeon?.089:corvid?.108:role==Kingfisher?.031:raptor?.089:.069;
    double foot=heron?.077:wader?.06:webbed?.083:role==Kingfisher?.037:family==Form::Game?.063:.062;
    double shank=heron?.0051:wader?.0046:family==Form::Game?.009:auk?.009:raptor?.006:.0048;
    double slope=std::tan(g.pitch)*stand;
    double zlevel=-b.half*1.248-scale;
    double foldedTarsus=-b.rump*(auk?1.037:webbed?.837:raptor?.623:.662);
    if(heron)foldedTarsus=-.312;
    else if(wader)foldedTarsus=-.198;
    for(double sign:{-1.,1.}){
        double offset=sign*(webbed?.016:.009)*stand;
        double x=sign*b.half*(webbed?.468:.511);
        V thigh{x,-b.rump*.21,-b.half*.684};
        V hock{x*1.12,mix(-.653*b.rump,offset-(auk?.081:.074),stand),mix(-b.half*(webbed?.607:1.044),zlevel+scale*.62,stand)};
        if(heron)hock.y-=.059*(1.-stand);
        V heel{x*1.327,mix(foldedTarsus,offset-.035,stand),
               mix(-b.half*(heron?.76:webbed?.465:.966),zlevel,stand)};
        heel.z-=slope*heel.y;
        if(!stand&&webbed){
            heel.y-=.003*sign*std::sin(g.phase);
            hock=between(thigh,heel,.627)-vertical*.005;
        }
        Paint col=role==Egret?Paint{44,54,41}:m.feet;
        if(!tier){
            V delta=right*(shank*1.21),depth=forward*(shank*1.12);
            if(!folded)depth=vertical*(shank*1.16);
            for(V shift:{delta,depth}){
                s.face(thigh-shift,thigh+shift,hock+shift,hock-shift,col,vertical);
                s.face(hock-shift,hock+shift,heel+shift,heel-shift,col,vertical);
            }
            continue;
        }
        if(!show){
            // During a glide the feet are carried against the belly.
            // Only a small part of a tucked claw projects into the flow.
            if(passerine||role==Kingfisher||role==Pigeon)continue;
            heel={x*.998,-b.rump*.492,-b.half*(raptor?1.096:.956)};
            hock=between(thigh,heel,.518);
            V claw=heel+V{0.,.0185,-.004};
            s.beam(thigh,hock,shank*1.39,shank,m.top,4);
            s.beam(hock,heel,shank,.78*shank,col,4);
            s.beam(heel,claw,shank*.942,shank*.557,col,4);
            if(tier==3&&raptor)for(int i=-1;i<=1;i++){
                V back=claw+V{i*shank*.713,-.009,-.006};
                s.beam(claw,back,.57*shank,.13*shank,black,3);
            }
            continue;
        }
        int n=tier==3?6:tier==2?4:3;
        s.beam(thigh,hock,shank*(stand>.33?1.648:1.217),shank,(stand>.33&&!webbed)?m.top:col,n);
        s.beam(hock,heel,shank,shank*.754,col,n);
        double toeLength=foot*mix(heron?.818:diver?.493:webbed?.422:.497,1.,stand);
        double turn=pi*(1.-stand);
        V dir{0.,std::cos(turn),-.546*std::sin(turn)};
        auto toe=[&](int i){
            double reach=toeLength*(1.-.159*std::abs(i));
            V p=heel+dir*reach+V{i*toeLength*(webbed?.422:.312),0.,-.0061};
            p.z-=slope*(p.y-heel.y);
            return p;
        };
        if(webbed){
            auto mid=toe(0);
            auto last=toe(-1),first=toe(1);
            V left=between(heel,last,.941),right=between(heel,first,.941);
            V a=between(left,mid,.453)+dir*(toeLength*.063),c=between(mid,right,.54)+dir*(toeLength*.057);
            s.tri(heel,left,a,m.feet,vertical);
            s.tri(heel,a,mid,m.feet,vertical);
            s.tri(heel,mid,c,m.feet,vertical);
            s.tri(heel,c,right,m.feet,vertical);
        }
        if(tier==1){
            if(folded)for(int toeID:{-1,1}){
                V v=toe(toeID);
                s.tri(heel,heel+right*.008,v,m.feet,vertical);
            }
            continue;
        }
        for(int i=-1;i<=1;i++){
            V v=toe(i);
            V bend=between(heel,v,.562)+vertical*(webbed?.0008:folded?.003:.004);
            s.beam(heel,bend,.662*shank,.412*shank,m.feet,3);
            s.beam(bend,v,.412*shank,.217*shank,m.feet,3);
            if(tier==3&&!webbed){
                V nail=v+V{0.,.007,-.0023-.007*slope};
                s.beam(v,nail,.263*shank,0.,soot,3);
            }
        }
        if(stand>.09&&!webbed){
            V back=heel+V{0.,-.53*foot,-.0081+.53*foot*slope};
            s.beam(heel,back,.586*shank,.197*shank,m.feet,4);
        }
    }
}

