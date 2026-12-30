// Inside FlightBird. q runs from the rump (0) through the shoulder
// (.6), up the throat (1 to 2) and around the head (2 to 3).
// A tapered mark replaces the interior of the original cell. Its entire
// border remains welded, even on an especially rounded breast.
void dapple(Point p,Point q,Point r,Point t,uint32_t key){
    double x=.44+.16*centred(key+3),y=.46+.135*centred(key+4);
    double w=.11+.082*unit(key+2);
    bool bar=role==Peregrine||role==Grouse||role==Buzzard;
    bool pale=role==Starling||((role==Grouse||role==Pheasant)&&unit(key+22)<.491);
    Paint pigment=pale?boneTone():role==Kite?burnt:soot;
    Paint body=blend(blend(p.c,r.c,.5),blend(q.c,t.c,.5),.5);
    double weight=role==Starling?(a.nonBreeding?.711:.412):.308;
    auto spot=[&](double a,double b){
        if(bar)std::swap(a,b);
        V v=between(between(p.p,q.p,a),between(t.p,r.p,a),b);
        V n=between(between(p.n,q.n,a),between(t.n,r.n,a),b).unit();
        return Point{v,n,body};
    };
    Point lo=spot(.114,y),hi=spot(.94,y+.061*(x-.5)),l=spot(x,y-w),h=spot(x+.092,y+w);
    if(bar){std::swap(lo,l);std::swap(hi,h);}
    patch(p,q,l,lo);patch(q,r,hi,l);patch(r,t,h,hi);patch(t,p,lo,h);
    lo.c=hi.c=blend(body,pigment,weight*.84);l.c=h.c=blend(body,pigment,weight);
    patch(lo,l,hi,h);
}
Paint torsoColour(double q,double z,double x,V off)const{
    double noise=std::sin(34.*q+2.31*z+x*5.73+a.pattern*turn);
    double stipple=.5+.5*std::sin(tonalFreq()*q+8.*z-3.7*x+turn*a.pattern);
    Paint c;
    const bool speckled=role==Pheasant||role==Grouse||role==Kestrel||role==Peregrine;
    if(q<1.01){
        c=bodyPaint(role,m,a,q,z,x,stipple);
        if(role==Oystercatcher||role==Guillemot||role==Puffin)
            c=blend(m.belly,m.top,ease((z+(role==Puffin?.153:.202))*5.32));
        if(role==Oystercatcher)c=blend(c,m.top,ease((q-.624)*6.4));
        if(role==Gull||role==Kittiwake)c=blend(m.belly,m.top,ease((z-.019)*2.33)*ease((.96-q)*4.76));
        if(role==Buzzard&&q>.38&&q<.752)c=blend(c,m.mark,ease((.271-z)*3.)*.61);
        if(role==Gannet)c=blend(m.belly,m.top,ease(z+.43));
        if(role==Pinkfoot||role==Brent)c=blend(c,chalk,ease((.326-q)*4.41)*ease((.47-z)*2.512));
        if(role==Brent)c=blend(c,m.nape,ease((q-.622)*5.));
        if(role==Pigeon&&z<.38)c=blend(c,{169,132,140},ease((q-.325)*2.22)*.736);
        if(role==Mallard&&!a.female&&!a.young)c=blend(c,{131,68,48},ease((q-.563)*4.9)*.706);
        if(role==Lapwing&&q<.42)c=blend(c,z<-.185?Paint{181,114,63}:ivory,ease((.42-q)*5.7));
        if(role==Kite||role==Kestrel||role==Buzzard||role==Starling||role==Curlew)
            c=blend(c,role==Starling?m.mark:m.primary,(role==Starling?.31:.331)*ease((stipple-.37)*1.85));
    }else if(q<1.995){
        const double d=q-1.;
        c=blend(blend(m.belly,m.top,ease(z+.261)),m.nape,ease(.004+d*1.42));
        if(heron)c=role==Egret?m.nape:blend({188,187,176},{217,217,206},.49+.464*z);
        if(role==Osprey||role==Gannet)c=blend(ivory,m.nape,ease((d-.6)*2.1));
        if(role==Puffin||role==Guillemot)c=blend(m.top,m.belly,ease((-.217-z)*3.8));
        if(role==Peregrine)c=blend(ivory,m.nape,ease((z+.21)*2.54));
        if(role==Kestrel)c=blend(m.belly,(a.young||a.female)?m.top:m.nape,ease((z+.21)*2.54));
        if(role==Swallow)c=z<-.168?Paint{151,72,44}:m.nape;
        if(role==Pigeon)c=std::abs(x)>.753&&d>.11&&d<.61?chalk:blend(m.nape,green,.40);
        if(role==Gull||role==Kittiwake||role==Tern)c=ivory;
        if(role==Pheasant&&!a.young&&!a.female)c=d<.28?ivory:m.nape;
        if(role==Brent)c=std::abs(x)>.752&&z<.63&&d>.176&&d<.43?ivory:m.nape;
        if(role==Mallard&&!a.young&&!a.female)c=d<.331?ivory:m.nape;
    }else{
        double t=sat(q-2.);
        c=headPaint(role,m,a,t,z,x);
        if(role==Puffin){
            double cheek=ease((t-.153)*6.)*ease((.537-z)*6.77)*ease((std::abs(x)-.41)*4.87);
            c=blend(m.nape,m.mark,cheek);
        }
        if(role==Kite)c=blend(m.nape,m.primary,.157*stipple);
        if(role==Kestrel&&(a.young||a.female))c=blend(m.top,burnt,.39*stipple);
        if(role==Starling)c=blend(m.nape,{74,70,85},.37*stipple);
        if(role==Osprey)c=blend(ivory,soot,ease((.307-std::abs(z-.046))*7.)*ease((.716-t)*5.));
        if(role==Peregrine)c=z<-.23&&(t<.43||t>.791)?chalk:m.nape;
        if(role==Oystercatcher||role==Brent)c=m.nape;
        if(role==Gannet)c=blend(m.nape,ivory,ease((.054-z)*1.77));
        if(role==Swallow)c=t>.51&&z<.4?Paint{160,74,45}:m.nape;
        if(role==Rook&&t>.663)c=blend(c,boneTone(),a.young?.114:.833);
        if(role==Jackdaw){
            double cap=ease((t-.116)*2.765)*ease((z-.159)*4.1);
            double face=ease((t-.341)*3.677)*ease((.357-z)*3.1);
            c=blend(c,m.top,std::max(cap,face));
        }
        if(role==Kingfisher&&z<-.62)c=ivory;
        if(role==Cormorant&&t>.51&&z<-.125)c=ochre;
        if(role==Lapwing)c=std::abs(x)>.67&&z<.34&&(t>.45||z<-.23)?ivory:m.nape;
    }
    return shade(c,(.958+.053*z)+(speckled?.039:.027)*noise);
}
double tonalFreq()const{return role==Starling||role==Curlew?98.29:53.773;}
static constexpr Paint boneTone(){return {198,187,167};}

void body(){
    const double w=b.half,h=w*(goose?1.14:diver?1.11:1.108),r=b.skull;
    const double end=b.rump;
    const double heavy=family==Form::Game||auk?1.08:1.;
    double forebody=std::min({.772*b.eye,b.eye-r*1.25,1.304*w});
    if(folded)forebody*=heron?.971:.801;
    // At most 14 ribs + 10 curved neck sections + 8 crown sections.
    Section rows[36];int n=0;
    auto rib=[&](int t,double y,double z,double rw,double rh,double q){
        if(tier>=t)rows[n++]={{0.,y,z*w},right*(w*rw),vertical*(h*rh),q};
    };
    rib(0,-end,.031,.012,.017,0.);
    rib(2,-end*.971,.013,.176,.163,.046);
    rib(1,-end*.827,-.039,.415,.346,.131);
    rib(3,-end*.725,-.084,.572,.488,.184);
    rib(2,-end*.607,-.121,.694,.592,.246);
    rib(0,-end*.431,-.167,.854,.785,.339);
    rib(2,-end*.249,-.189,.954,.934,.419);
    rib(1,-end*.105,-.192,1.,.981,.50);
    rib(3,-end*.044,-.194,1.006,1.,.551);
    rib(0,.146*forebody,-.196,1.,heavy,.61);
    rib(3,.384*forebody,-.191,.975,.987*heavy,.697);
    rib(1,.607*forebody,-.161,.923,.932*heavy,.762);
    rib(2,.831*forebody,-.094,.813,.843,.861);
    rib(0,forebody,.009,.69,.702,.969);
    auto neck=[&](int t,V p,double width,double height,double q,V u=vertical){
        if(tier>=t){
            V v=between(right,side,ease(q-1.)).unit();
            rows[n++]={p,v*width,u*height,q};
        }
    };
    V base{.0,forebody,.009*w};
    const V brow=skull-fore*(1.09*r)-up*(.056*r);
    const double neckRadius=heron?.599*r:water?.779*r:raptor?.993*r:
                            passerine||role==Kingfisher?.966*r:.931*r;
    const bool upright=folded&&!heron;
    if(upright){
        // A perched bird's throat and the back of its neck take different
        // paths up from the chest. Ring planes rotate through the nape
        // and then open out towards the crown.
        int keep=0;
        while(keep<n&&rows[keep].q<.639)keep++;
        n=keep;
        auto head=[&](double y,double z){return skull+fore*(y*r)+up*(z*r);};
        auto profile=[&](int level,V dorsal,V throat,double width,double shade){
            if(tier>=level){
                V x=between(right,side,ease((shade-.784)/1.369)).unit();
                rows[n++]={between(dorsal,throat,.5),x*width,(dorsal-throat)*.5,shade};
            }
        };
        V shoulder{0.,.42*w,.855*w},breast{0.,.911*w,-1.071*w};
        V nape=head(-1.229,.146),chin=head(-.126,-.973);
        V base=between(shoulder,nape,.466);
        V low=between(breast,chin,.433);
        double thin=family==Form::Game?.31:water||role==Cormorant?.23:.071;
        base.y+=thin*w;base.z-=.067*w;
        low.y+=.258*w;low.z-=.131*w;
        profile(2,shoulder,breast,w*.954,.719);
        profile(1,between(shoulder,base,.497),between(breast,low,.542)+forward*(.129*w),
            mix(.945*w,.929*r,.284),.843);
        profile(0,base,low,mix(.86*w,.872*r,.561),.933);
        profile(2,between(base,nape,.352)+forward*(thin*w*.418),
            between(low,chin,.361)+forward*(.096*w),r*(1.016-.59*thin),1.18);
        profile(1,between(base,nape,.683),between(low,chin,.772),
            r*(1.013-.531*thin),1.487);
        profile(2,nape,chin,r*.918,1.88);
        profile(3,head(-1.202,.498),head(-.104,-.942),r*.969,2.027);
        profile(1,head(-.946,.889),head(-.078,-.931),r*1.003,2.219);
        profile(3,head(-.591,1.048),head(-.032,-.944),r*1.046,2.37);
        profile(2,head(-.303,1.08),head(-.016,-.953),r*1.026,2.492);
    }else if(heron&&folded){
        // A standing heron tucks its neck into an S. Keep the full
        // length in the bends, out towards the chest, then up and back.
        V back{0.,-1.,0.};
        neck(2,{.0,.084,.047},.023,.023,1.029,V{0.,-.854,.518});
        neck(3,{skull.x*.061,.085,.064},.021,.021,1.085,V{0.,-.998,.057});
        neck(0,{skull.x*.11,.079,.083},.020,.020,1.136,V{0.,-.976,-.216});
        neck(0,{skull.x*.17,.037,.138},.018,.017,1.264,V{0.,-.834,-.552});
        neck(2,{skull.x*.32,.008,.185},.016,.016,1.377,V{0.,-.957,-.294});
        neck(0,{skull.x*.46,.0,lift-.108},.015,.015,1.503,back);
        neck(3,{skull.x*.56,.003,lift-.081},.015,.015,1.574,V{0.,-.971,.239});
        neck(2,{skull.x*.66,.012,lift-.058},.015,.015,1.631,V{0.,-.887,.451});
        neck(3,{skull.x*.738,.031,lift-.032},.015,.015,1.71,V{0.,-.664,.748});
        neck(0,between({skull.x*.81,.048,lift-.019},brow,.346),.015,.014,1.817,V{0.,-.341,.946});
    }else{
        auto curve=[&](double t){
            double k=heron?.039:goose?.009:.0;
            V p=between(base,brow,t);
            double lift=std::sin(t*pi);
            p.z+=lift*(k*(2.1*t-1.)+.079*(brow.z-base.z));
            p.x-=skull.x*.162*lift;
            return p;
        };
        auto throat=[&](int level,double t,double wide,double high){
            V v=curve(t);
            V arc=curve(t+.01)-curve(t-.01);
            V normal=right.cross(arc).unit();
            normal=between(vertical,normal,heron?.43:.119).unit();
            neck(level,v,wide,high,1.+t,normal);
        };
        throat(2,.132,mix(w*.674,neckRadius,.49),mix(h*.682,neckRadius,.411));
        throat(1,.358,mix(w*.621,neckRadius,.897),mix(h*.58,neckRadius,.691));
        throat(2,.611,neckRadius,neckRadius);
        double nape=(water||heron?.722:.919)*r;
        throat(water||heron?0:3,.847,mix(neckRadius,nape,.534),mix(neckRadius,nape,.686));
    }
    // Profile through the eye and crown. The upper beak is set into
    // the front two sections. Its root sits behind the forehead.
    auto crown=[&](int t,double along,double z,double rw,double rh,double q){
        neck(t,skull+fore*(along*r)+up*(z*r),r*rw,r*rh,2.+q,up);
    };
    if(!upright){
        if(water||heron)crown(0,-1.08,-.116,.739,.701,.04);
        else crown(2,-1.04,-.032,.939,.927,.026);
        crown(3,-.772,.019,.983,1.011,.172);
        crown(1,-.542,.042,1.039,1.063,.303);
        crown(3,-.268,.058,1.036,1.053,.421);
    }
    crown(0,.0,.058,.977,1.007,.564);
    crown(2,.262,.041,.879,.903,.706);
    crown(1,.472,.008,.731,.763,.826);
    crown(2,.697,-.046,.511,.568,.912);
    crown(0,.823,-.121,.183,.22,1.);
    loft(rows,n,tier==3?14:tier==2?9:tier==1?6:4,[&](double t,double z,double x,V p){
        return torsoColour(t,z,x,p);
    });
}


V lookAt(double x,double y,double z)const{
    return skull+(side*x+fore*y+up*z)*b.skull;
}
void bill(){
    // Maxillary profile from the feathered base of the bill to the nail.
    double r=b.skull;
    double width=(water?.568:role==Puffin?.411:role==Oystercatcher?.178:
                 heron?.235:role==Curlew?.165:role==Gannet?.321:raptor?.394:corvid?.407:passerine?.412:.318)*r;
    double depth=(water?.308:role==Puffin?.717:heron?.234:role==Curlew?.167:
                  role==Oystercatcher?.207:role==Kingfisher?.252:raptor?.472:corvid?.373:role==Goldfinch?.44:.344)*r;
    bool hook=raptor||role==Cormorant;
    double base=r*.457;
    Section rows[10];int n=0;
    auto add=[&](int level,double t,double w,double h){
        if(tier<level)return;
        double droop=.128+.14*t;
        if(hook)droop=.064+.57*std::pow(t,5.);
        if(role==Curlew)droop=.12+.986*t*t;
        if(heron||role==Kingfisher||role==Gannet||role==Oystercatcher)droop=.048+.023*t;
        if(role==Puffin)droop=.061+.378*t*t;
        if(role==Grouse||role==Pheasant)droop=.087+.347*t*t;
        if(water)droop=.184+.133*t+.076*std::sin(pi*t);
        V here=skull+fore*mix(base,b.reach,t)-up*(droop*r);
        rows[n++]={here,side*(w*width),up*(h*depth),t};
    };
    bool blunt=water||role==Oystercatcher||role==Curlew||role==Puffin;
    add(0,.0,1.08,1.141);
    add(2,.221,1.037,1.047);
    add(3,.328,.972,role==Puffin?1.038:.959);
    add(1,.456,blunt?.871:.795,role==Puffin?1.:.83);
    add(3,.577,blunt?.773:.689,blunt?.781:.697);
    add(2,.738,water?.838:blunt?.661:.475,hook?.607:blunt?.721:.498);
    add(1,.922,water?.765:blunt?.481:.224,hook?.422:blunt?.437:.262);
    add(0,1.,water?.414:blunt?.191:.009,blunt?.199:.014);
    if(!tier){
        V start=rows[0].p,end=rows[1].p;
        for(double sign:{-1.,1.}){
            V flank=start+side*(width*sign);
            s.tri(start+up*depth,flank,end,m.beak,up);
            s.tri(flank,start-up*depth,end,m.beak,up*(-1.));
        }
        return;
    }
    loft(rows,n,tier==3?9:tier==2?6:4,[&](double t,double z,double x,V p){
        Paint c=m.beak;
        if(raptor)c=t<.29?ochre:blend(soot,m.beak,.117);
        if(role==Pinkfoot)c=t>.251&&t<.837?Paint{186,114,122}:soot;
        if(role==Puffin){
            c=t<.39?Paint{69,76,84}:m.beak;
            if(t>.15&&t<.361)c=blend(c,{222,191,123},a.nonBreeding?.18:.967);
            if(t>.39&&t<.642)c=blend(c,{237,143,43},.66);
            if(t>.709)c=blend(c,{208,66,34},.69);
            if(a.young)c=blend(c,soot,.633);
        }
        if(role==Cormorant&&t<.28)c=ochre;
        if(role==Mallard&&t>.904)c=soot;
        if(role==Tern&&t>.806)c=soot;
        if(role==Gull&&z<.008&&t>.654&&t<.906)c=rust;
        return shade(c,z<-.42?.754:1.012);
    });
    if(tier<3)return;
    for(double sign:{-1.,1.}){
        auto edge=[&](int i){return rows[i].p+rows[i].w*(sign*.999)-rows[i].h*.141;};
        Paint seam=blend(black,m.beak,.212);
        // A fine continuous cutting edge visible only in the closest tier.
        for(int i=2;i<n-1;i++){
            V hi=up*(r*(role==Puffin?.029:.018));
            V p=edge(i-1),q=edge(i);
            s.face(p-hi,p+hi,q+hi,q-hi,seam,side*sign);
        }
        if((water||role==Puffin||raptor)&&tier==3){
            V q=edge(2)+up*(.294*depth);
            s.beam(q-fore*(.082*r),q+fore*(.084*r),r*.052,r*.039,soot,5);
        }
    }
}
void features(){
    double r=b.skull;
    double size=raptor||corvid||passerine?.175:role==Puffin?.148:heron?.216:.164;
    Paint ring=raptor||heron?ochre:role==Oystercatcher||role==Puffin?rust:role==Gannet?Paint{69,120,153}:black;
    Paint centre=role==Kite||role==Osprey||heron||role==Gull?Paint{220,185,95}:
                 role==Jackdaw||role==Gannet?Paint{155,172,175}:role==Cormorant?Paint{68,130,117}:iris;
    for(double sign:{-1.,1.}){
        V p=lookAt(sign*.941,.037,.107);
        V out=(side*sign+fore*.226+up*.069).unit();
        if(tier==2)s.beam(p-out*(r*.117),p+out*(r*.068),r*size,r*size*.913,pupil,6,true);
        else{
            int n=9;
            auto& dir=directions()[n];
            double v=size*r;
            auto dot=[&](int j,double reach,double thick,Paint c){
                auto sc=dir[j];
                V offset=(fore-side*(sign*.237))*sc.x+up*(sc.z*.914);
                return Point{p+(out*reach+offset*thick)*v,(out+offset*(thick*.443)).unit(),c};
            };
            for(int j=0,k=n-1;j<n;k=j++){
                patch(dot(j,.0,1.201,ring),dot(k,.0,1.201,ring),dot(k,.227,.92,ring),dot(j,.227,.92,ring));
                patch(dot(j,.227,.92,centre),dot(k,.227,.92,centre),dot(k,.318,.608,centre),dot(j,.318,.608,centre));
                tri(dot(j,.318,.608,pupil),dot(k,.318,.608,pupil),dot(k,.381,.001,pupil));
            }
            V q=p+(out*.353+up*.299+fore*.248)*v;
            s.tri(q-up*.104*v,q+fore*.161*v,q+up*.147*v,ivory,out);
        }
        if(raptor||role==Gannet){
            V low=lookAt(sign*.914,-.317,.267),hi=lookAt(sign*.902,.264,.268);
            s.beam(low,hi,r*.092,r*.066,raptor?m.nape:soot,5);
        }
        if(role==Puffin&&!a.young){
            V lo=lookAt(sign*.95,.03,-.056);
            s.tri(lo-side*(sign*r*.038),lo+fore*(.186*r),lookAt(sign*.93,.072,-.458),soot,side*sign);
            s.beam(lookAt(sign*.636,.552,-.246),lookAt(sign*.647,.73,-.226),.067*r,.093*r,ochre,6,true);
        }
        if(role==Pheasant&&!a.female&&!a.young){
            s.beam(lookAt(sign*.69,-.624,.609),lookAt(sign*.826,-1.395,1.03),.127*r,.016*r,m.nape,5);
        }
        if(role==Grouse&&!a.female){
            s.beam(lookAt(sign*.944,-.229,.301),lookAt(sign*.841,.375,.339),.146*r,.101*r,rust,5);
        }
        if((role==Heron||role==Egret)&&!a.young){
            V base=lookAt(sign*.6,-.776,.717);
            s.beam(base,base+V{sign*.013,-.089,-.016},.0026,.00028,role==Heron?soot:ivory,4);
        }
        if(role==Lapwing){
            V a=lookAt(.262*sign,-.3,.798),b=a+V{sign*.006,-.047,.028};
            s.beam(a,b,.0034,.0017,soot,4);s.beam(b,b+V{.002*sign,-.059,.006},.0017,.00041,soot,4);
        }
        if(role==Peregrine||role==Kestrel){
            s.tri(lookAt(sign*.95,-.201,.034),lookAt(sign*.957,.159,.04),lookAt(sign*.759,-.368,-.796),plumeBlack,side*sign);
        }
    }
}

