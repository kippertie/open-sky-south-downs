#pragma once
// Mounted and unmounted path users share the same pose scale and trail
// lighting. A four-beat walk, including the rider's seat, is evaluated at
// all distances. The helmet follows the head, the reins follow the bit.
inline void hack(Body& b,double u,int seed,bool near,bool portrait,pathmotion::Slope slope={}){
    const auto pose=bridle::walk(u,seed,slope);
    if(b.support){
        for(const auto& step:pose.legs)
            b.support->add(step.sole.x,step.sole.y,.135,.165,.565*std::exp(-5.4*step.flight),b.top.z);
        b.support->add(0.,-.065,.521,1.084,.147,b.top.z);
    }
    auto pt=[](Axis a){return airside::point(a);};
    const float t=float(u*tau);
    const P c=pt(pose.croup),w=pt(pose.withers),g=pt(pose.barrel);
    const P poll=pt(pose.poll),nose=pt(pose.muzzle),seat=pt(pose.seat);
    const P chest=seat+P{-.51f*seat.x,.052f-.043f*float(slope.fore),.521f};
    const P head=chest+P{0,.044f,.178f};
    constexpr P coats[]={{.635f,.617f,.574f},{.452f,.237f,.132f},{.242f,.133f,.091f},{.312f,.17f,.118f},
                         {.326f,.309f,.284f},{.386f,.195f,.104f},{.127f,.104f,.089f},{.496f,.329f,.211f}};
    const int colour=(seed%4)+((seed/41)%2?4:0);
    const auto coat=coats[colour]*float(.928+.129*trailfit::uniform(seed+753u));
    const P blaze{.848f,.812f,.761f},mane=coat*(seed%4==0?.615f:colour==1?.604f:.363f);
    const P leather{.153f,.107f,.08f},hide{.101f,.081f,.067f},nickel{.55f,.556f,.533f},hoof{.112f,.102f,.101f};
    constexpr P jackets[]={{.23f,.343f,.417f},{.464f,.226f,.187f},{.402f,.461f,.39f},
      {.13f,.17f,.24f},{.26f,.37f,.25f},{.39f,.22f,.31f}};
    const P jacket=jackets[(seed/19)%6],cream=seed%5?P{.68f,.6f,.492f}:P{.193f,.19f,.215f};
    const float breadth=float(.961+.097*trailfit::uniform(seed+324u));
    const int n=portrait?10:near?7:5,m=portrait?8:near?5:4;
    auto line=[&](P a,P z,float width,P dye){
        b.rod(a,z,width,width,dye,portrait?5:3);
    };
    // A broad croup, a shallow dip behind the withers and a much deeper
    // girth above the elbows. Let the underside carry most of the depth.
    const P loins=c+(g-c)*.425f,ribs=g+(w-g)*.532f;
    const P hip=c+P{0,-.312f,-.017f},breast=w+P{0,.357f,-.049f};
    if(near){
        b.trailLimb({{hip+P{0,-.074f,-.018f},.012f,.019f,coat},
            {hip,.193f,.223f,coat*.922f},{c+P{0,-.191f,0},.312f*breadth,.321f,coat},
            {c+P{0,-.059f,.012f},.344f*breadth,.364f,coat},
            {c,.345f*breadth,.36f,coat},{loins,.303f*breadth,.331f,coat},
            {g,.332f*breadth,.362f,coat},{ribs,.336f*breadth,.396f,coat},
            {w,.306f*breadth,.402f,coat},{w+P{0,.212f,-.009f},.272f,.346f,coat},
            {breast,.192f,.228f,coat*.947f},{breast+P{0,.059f,.017f},.018f,.014f,coat*.933f}},n);
    }else b.trailLimb({{hip,.148f,.221f,coat},{c,.341f,.358f,coat},{g,.338f,.37f,coat},
                         {w,.321f,.402f,coat},{breast,.153f,.237f,coat}},n);
    const auto a=w+P{0,.07f,.18f};
    const auto root=a+(poll-a)*.354f+P{0,0,.089f},crest=a+(poll-a)*.691f+P{0,0,.077f};
    // The mane runs along the crest of the neck and falls to one side.
    b.trailLimb({{a-P{0,.063f,.068f},.239f,.309f,coat},{root,.181f,.269f,coat},
                 {crest,.116f,.19f,coat},{poll,.096f,.124f,coat}},n);
    const auto maneStart=w+P{0,-.046f,.368f},maneTop=root+P{0,-.169f,.178f};
    const auto sweep=crest+P{0,-.113f,.139f},forelock=poll+P{0,-.028f,.113f};
    b.trailLimb({{maneStart,.019f,.025f,mane},{maneStart+(maneTop-maneStart)*.508f+P{0,.008f,.037f},.046f,.041f,mane},{maneTop,.053f,.052f,mane},
                 {sweep,.051f,.049f,mane},{forelock,.046f,.04f,mane}},m);
    if(portrait){
        auto edge=[&](float v){
            const float f=v*3.f;
            const P guide[]={maneStart,maneTop,sweep,forelock};
            int k=std::min(2,int(f));
            return guide[k]+(guide[k+1]-guide[k])*(f-k);
        };
        for(int i=0;i<13;++i){
            const float v=(i+.5f)/13.f;
            const P anchor=edge(v);
            const P tip=anchor+P{.14f-.056f*v,.051f,-.133f-.042f*float(sin(i*3.1))};
            b.rod(anchor,tip,.031f,.006f,mane*(.861f+.068f*(i%4)),4);
        }
    }
    const auto jaw=poll+(nose-poll)*.328f+P{0,-.062f,-.041f};
    const auto bridge=poll+(nose-poll)*.659f+P{0,.009f,.013f};
    const auto muzzle=nose+P{0,.04f,-.043f};
    b.trailLimb({{poll+P{0,-.057f,.122f},.034f,.043f,coat},{poll,.105f,.135f,coat},
                 {jaw,.138f,.182f,coat},{bridge,.091f,.11f,coat},
                 {nose,.099f,.11f,coat*.849f},{muzzle,.093f,.084f,coat*.642f},
                 {muzzle+P{0,.031f,-.042f},.021f,.028f,coat*.574f}},n);
    const auto brow=poll+P{0,.135f,-.006f};
    if(seed%3==0&&near){
        auto blaze1=bridge+P{0,.101f,.055f};
        b.rod(brow,blaze1,.033f,.019f,blaze,5);
        b.rod(blaze1,nose+P{0,.088f,.042f},.019f,.029f,blaze,5);
    }
    if(near){
        const auto tuft=poll+P{0,.062f,.102f};
        b.rod(forelock,tuft,.055f,.066f,mane,6);
        b.rod(tuft,brow+P{.02f,.017f,-.023f},.066f,.017f,mane,6);
    }
    const P dock=c+P{0,-.304f,.122f},outer=dock+P{.062f*float(sin(t+.3f)),-.215f,-.221f};
    const auto end=outer+P{.114f*float(sin(t-.45f)),-.102f-.031f*float(cos(t)), -.877f};
    b.trailLimb({{dock,.051f,.068f,mane},{dock+(outer-dock)*.344f+P{0,-.041f,.016f},.062f,.068f,mane},
                 {outer,.065f,.077f,mane},
                 {outer+(end-outer)*.248f+P{0,-.036f,.0f},.081f,.075f,mane},
                 {outer+(end-outer)*.593f+P{0,-.023f,.0f},.079f,.058f,mane},
                 {end,.084f,.039f,mane},{end+P{.016f,-.015f,-.084f},.017f,.011f,mane}},m);
    if(portrait)for(int i=0;i<9;i++){
        const auto k=float(i-4)/4.f;
        const auto tip=end+P{.097f*k,-.042f+.026f*k*k,-.077f-.073f*float(std::cos(i*4.33))};
        b.rod(outer+P{.046f*k,.0f,.0f},tip,.031f,.007f,mane*(.732f+.083f*(i%5)),4);
    }
    for(int k=0;k<4;k++){
        const bool front=k%2;
        const auto& f=pose.legs[k];
        float side=k>1?1.f:-1.f;
        P hip=pt(f.root),elbow=pt(f.upper),knee=pt(f.knee),ankle=pt(f.fetlock),p=pt(f.pastern);
        const auto lower=seed%3&&(!front||(seed+k)%7==0)?blaze:seed%4==0?coat:coat*.45f;
        const float upper=front?.123f:.153f;
        const P foot=pt(f.sole);
        if(near){
            b.trailLimb({{hip+P{0,0,.152f},upper*.74f,upper*.919f,coat},
                {hip,upper,front?.189f:.213f,coat},
                {hip+(elbow-hip)*.526f+P{side*.009f,0,0},upper*.95f,upper*1.335f,coat},
                {elbow,upper*.72f,upper*1.013f,coat},
                {elbow+(knee-elbow)*.26f,.081f,front?.094f:.129f,coat},
                {elbow+(knee-elbow)*.73f,.048f,.061f,coat*.94f},
                {knee,.058f,.067f,coat*.81f},
                {knee+(ankle-knee)*.168f,.039f,.043f,coat*.7f},
                {knee+(ankle-knee)*.692f,.034f,.043f,lower},
                {ankle,.051f,.058f,lower},{p,.04f,.052f,lower}},m);
            const float pitch=static_cast<float>(slope.fore-f.roll);
            auto hoofPoint=[&](int j,float z){
                const float angle=float(j*tau/m),x=(.067f-z*.17f)*cosf(angle);
                const float y=(.088f-z*.245f)*sinf(angle)-.269f*z;
                return foot+P{x,y,z+float(slope.across)*x+pitch*y};
            };
            for(int i=0;i<m;i++){
                auto v=hoofPoint(i,0),v1=hoofPoint(i+1,0);
                b.trailPatch(v,v1,hoofPoint(i+1,.103f),hoofPoint(i,.103f),hoof,norm(v-foot));
                if(portrait){
                    b.trailTri(foot,v,v1,hoof*.716f,up*(-1.f));
                    b.trailTri(p+up*.013f,hoofPoint(i,.103f),hoofPoint(i+1,.103f),hoof,up);
                }
            }
        }else{
            b.trailLimb({{hip,upper,upper*1.496f,coat},{elbow,.103f,.119f,coat},
                {knee,.063f,.073f,coat*.847f},{ankle,.049f,.049f,lower},
                {foot+up*.023f,.063f,.072f,hoof}},3);
        }
    }
    // The numnah follows the barrel under the saddle. The rider sits
    // between the pommel and cantle, with heels below the irons.
    const P pad=g+P{0,.031f,.324f};
    if(near){
        b.oval(pad,{.272f,.339f,.081f},jacket*.725f,9);
        const P pommel=seat+P{0,.188f,-.058f},cantle=seat+P{0,-.218f,-.008f};
        b.trailLimb({{cantle,.171f,.052f,leather},{seat+P{0,-.116f,-.056f},.182f,.058f,leather},
                     {seat+P{0,.03f,-.077f},.132f,.051f,hide},{pommel,.108f,.071f,leather}},7);
    }
    auto look=trailfit::wardrobe(seed,trailfit::Rambler);
    look.shortSleeve=false;look.waxed=false;look.hood=false;
    look.jacket=jacket;look.trousers=cream;look.trim=jacket*.73f;
    look.build=.94f+.051f*float(std::sin(seed*3.743));
    auto fit=trailfit::proportions(look,seed);
    const auto neck=chest+P{0,.019f,.071f};
    const float turn=.133f*float(std::sin(t))+.112f*float(std::cos(seed));
    b.trailTorso(seat,chest,neck,look,seed,portrait?2:near?1:0);
    const P skin{.746f,.561f,.418f};
    if(portrait){
        auto rider=b.character(seed,false);
        rider.headset=true;
        launchview::Pose p{};
        p.neck=airside::xyz(neck);p.head=airside::xyz(head);
        p.turn=turn;p.tilt=-.034+.17*pose.nod;
        look.hat=trailfit::WalkingCap;
        b.rod(neck-up*.053f,head,.052f,.054f,skin,7);
        b.trailFace(rider,p,look,seed);
    }else{
        b.rod(neck-up*.044f,head+up*.046f,.059f,.081f,skin,6);
        if(near)b.oval(head,{.076f,.097f,.112f},skin,7);
    }
    // A short peak and a chin strap, with the edge just above the eyes.
    const auto peak=head+P{.082f*turn,.115f,.028f};
    if(near){
        b.oval(head+P{0,-.01f,.08f},{.109f,.129f,.085f},dark,n);
        line(head+P{-.073f,.063f,.032f},peak+P{0,.013f,.002f},.011f,dark);
        line(head+P{.073f,.063f,.032f},peak+P{0,.013f,.002f},.011f,dark);
        b.trailPanel(peak,{.066f,0,0},{0,.043f,-.007f},dark);
        if(seed%3)b.rod(head+P{0,-.097f,.032f},head+P{.016f,-.146f,-.184f},.034f,.016f,mane);
    }else b.rod(head+up*.011f,head+up*.149f,.124f,.061f,dark,5);
    for(float d:{-1.f,1.f}){
        const auto base=poll+P{d*.066f,.017f,.081f};
        const auto tip=base+P{d*.041f,.038f+.03f*d*float(sin(t)),.146f};
        b.rod(base,tip,.044f,.006f,coat,near?6:3);
        const P bit=nose+P{d*.099f,-.013f,-.002f};
        if(near){
            b.rod(base+P{0,.032f,.014f},tip+P{0,.006f,-.021f},.022f,.001f,mane,4);
            const P eye=jaw+P{d*.113f,.092f,.068f};
            b.oval(eye,{.026f,.031f,.021f},mane,7);
            if(portrait){
                b.oval(eye+P{d*.018f,.003f,0},{.015f,.021f,.014f},P{.058f,.053f,.051f},7);
                b.oval(eye+P{d*.031f,.009f,.007f},{.003f,.005f,.004f},nickel,5);
            }
            b.oval(nose+P{d*.081f,.063f,.015f},{.02f,.019f,.029f},dark,6);
            line(poll+P{d*.097f,0,.091f},jaw+P{d*.143f,.034f,.034f},.012f,hide);
            line(jaw+P{d*.143f,.034f,.034f},bit,.011f,hide);
            line(bit+P{d*.005f,-.036f,.077f},nose+P{0,.052f,.128f},.018f,leather);
            line(bit,muzzle+P{d*.052f,.052f,-.016f},.008f,dark);
            const auto cheek=head+P{.082f*d,.008f,-.033f};
            line(head+P{.073f*d,.061f,.037f},cheek,.008f,dark);
            line(head+P{.081f*d,-.053f,.041f},cheek,.008f,dark);
            line(cheek,head+P{0,.049f,-.105f},.007f,dark);
        }
        const P thigh=seat+P{d*.108f,-.011f,-.001f};
        const P knee=seat+P{d*.388f,.284f,-.297f};
        const P ankle=seat+P{d*.363f,.038f,-.626f};
        const P toe=ankle+P{d*.032f,.166f,-.016f};
        const P heel=ankle+P{0,-.059f,-.063f};
        const P upper=knee+(ankle-knee)*.172f;
        if(near){
            auto stirrup=ankle+P{.019f*d,.106f,-.073f};
            // Contour the cloth pad over the back, below the upper leg.
            // The girth and stirrup leathers hang outside the rolled edge.
            auto flap=[&](int j,int i,bool saddle){
                const float v=i*.33333f,q=j*.25f,k=1.f-q;
                const float end=saddle?.263f:.241f,start=saddle?-.218f:-.332f;
                float y=start+(end-start)*q;
                float x=(.064f+.293f*std::sin(v*1.439f))*breadth;
                float drop=.031f+.412f*(1.f-std::cos(v*1.41f));
                if(saddle){x+=.026f;drop-=.014f;}
                return seat+P{x*d,y,-drop+.072f*(q*q*q+k*k*k)*v};
            };
            for(bool saddle:{false,true})for(int i=0;i<3;++i)for(int j=0;j<4;++j){
                auto a=flap(j,i,saddle),l=flap(j+1,i,saddle);
                auto e=flap(j+1,i+1,saddle),h=flap(j,i+1,saddle);
                b.trailPatch(a,l,e,h,saddle?leather:jacket*.69f,{d,0,.324f});
                if(portrait&&i==2)line(h,e,.007f,saddle?hide:jacket);
            }
            const auto bottom=g+P{.106f*d,.191f,-.343f};
            const auto band=w+P{.291f*d,-.327f,-.234f};
            line(flap(4,3,true),band,.035f,hide);line(band,bottom,.034f,hide);
            line(seat+P{d*.321f,.054f,-.244f},stirrup+P{0,0,.161f},.013f,hide);
            for(float k:{-1.f,1.f}){
                line(stirrup+P{0,0,.161f},stirrup+P{k*.071f,0,0},.009f,nickel);
            }
            line(stirrup-P{.068f,0,0},stirrup+P{.068f,0,0},.012f,nickel);
            b.trailLimb({{thigh,.094f,.107f,cream},{thigh+(knee-thigh)*.407f+P{d*.081f,.009f,.013f},.091f,.093f,cream},
                {thigh+(knee-thigh)*.746f+P{d*.039f,0,0},.082f,.079f,cream},
                {knee,.071f,.078f,cream},{upper,.065f,.066f,cream},
                {knee+(ankle-knee)*.492f,.064f,.075f,dark},
                {ankle,.045f,.054f,dark}},m);
            b.rod(upper,upper+(ankle-upper)*.142f,.071f,.068f,hide,m);
            b.trailLimb({{heel,.046f,.037f,dark},{ankle+P{0,.028f,-.02f},.053f,.067f,dark},
                {toe,.047f,.034f,dark},{toe+P{0,.024f,0},.031f,.016f,dark}},m);
        }else{
            b.rod(thigh,knee,.103f,.075f,cream,4);
            b.rod(knee,ankle,.068f,.05f,dark,4);b.rod(heel,toe,.064f,.047f,dark,4);
        }
        const P shoulder=chest+P{d*fit.pivot,0,-.044f};
        const P hand=seat+P{d*.108f,.352f-.26f*float(pose.nod),.231f+.117f*float(pose.nod)};
        P elbow=pt(launchview::joint(airside::xyz(shoulder),airside::xyz(hand),.296,.274,{d*.164,-.86,-1.}));
        if(near){
            b.trailArm(shoulder,elbow,hand,d,fit,look,skin,portrait?2:1);
            b.oval(hand,{.038f,.055f,.047f},hide,6);
            b.rod(hand+P{0,.011f,.014f},hand+P{-d*.023f,.052f,.043f},.018f,.012f,hide,4);
            const auto v=hand+(bit-hand)*.19f+P{d*.074f,0,-.041f};
            const auto bow=hand+(bit-hand)*.412f+P{d*.138f,0,-.084f};
            const auto sag=hand+(bit-hand)*.656f+P{d*.111f,0,-.074f};
            line(hand,v,.008f,hide);line(v,bow,.008f,hide);
            line(bow,sag,.008f,hide);line(sag,bit,.008f,hide);
            if(portrait){
                for(int i=0;i<7;++i){
                    auto iron=[&](int k){return bit+P{d*.012f,.029f*float(sin(tau*k/7)),.029f*float(cos(tau*k/7))};};
                    line(iron(i),iron(i+1),.005f,nickel);
                }
            }
        }else{
            b.rod(shoulder,elbow,.061f,.054f,jacket,3);
            b.rod(elbow,hand,.051f,.037f,jacket,3);
        }
    }
}
inline void drawLead(Body& b,P hand,P ring,int tier,float scale){
    // Slack gathers towards the centre when the dog slows. Clamp the
    // arc on a steep descent so it clears the path and the dog's back.
    const auto delta=ring-hand;
    const auto distance=airside::xyz(delta).length()/scale;
    if(distance<.317||distance>2.65)return;
    const float loose=std::clamp(float(1.70-distance),.04f,.711f);
    const float fall=std::clamp(.033f+loose*.163f+delta.z*.049f/scale,.014f,.167f);
    const auto strap=P{.207f,.188f,.146f};
    const int slices=tier==2?9:tier==1?5:3;
    const float w=(tier==2?.00597f:tier?.00719f:.00894f)*scale;
    P last=hand;
    for(int i=1;i<=slices;i++){
        const float t=float(i)/slices;
        const P pos=hand+delta*t-up*(fall*4.f*t*(1.f-t)*scale);
        b.rod(last,pos,w,w,strap,tier==2?5:3);
        last=pos;
    }
    if(tier==2){
        const auto along=norm(delta);
        const auto clip=ring-along*(.039f*scale);
        b.rod(clip,ring,w*1.669f,w*1.283f,{.611f,.592f,.553f},6);
        const P handle=hand-along*(.034f*scale);
        const P loop=handle+P{0,.003f,-.079f}*scale;
        b.rod(hand,handle,w,w,strap,4);
        b.rod(handle,loop,w,w,strap,4);
        b.rod(loop,hand+along*(.027f*scale),w,w,strap,4);
    }
}
void Life::trail(Mesh& out,Axis feet,Axis direction,double travelled,int variant,bool riding,double range,
                 double visibility,double crossGrade,Axis sun,const Scene* view,double speed,Support* support,Lead* line){
    if(line)line->held=false;
    using namespace trailfit;
    P fore{float(direction.x),float(direction.y),0},right=cross(fore,up);
    const bool relative=relativeTrail(view,feet);
    const Axis origin=relative?feet-airside::xyz(view->cam.eye):feet;
    const float material=relative?elements::closeWingTag():1.f;
    const size_t before=out.size();
    if(riding){
        const float size=float(bridle::stature(variant)*visibility);
        Body body{out,airside::point(origin),right*size,fore*size,up*size,airside::point(sun),material};
        const double apparent=range*(view?std::clamp(double(view->cam.tanH)/.84,.26,1.08):1.);
        body.support=support;
        hack(body,bridle::phase(travelled,variant),variant,apparent<120.,apparent<43.,{direction.z,crossGrade});
        body.finishTrail(before);
        return;
    }
    const uint32_t seed=seedOf(variant);
    Role role=requested(variant);
    if(role==Auto)role=chooseRole(seed,speed,view?view->atmosphere.ordinal:172,
                                view?view->atmosphere.moisture:0.);
    const auto outfit=wardrobe(seed,role);
    const double stature=outfit.stature;
    const float size=float(stature*visibility);
    Body body{out,airside::point(origin),right*size,fore*size,up*size,airside::point(sun),material};
    const bool running=role==Runner&&speed>=1.97;
    const auto pace=running?runPace(travelled,speed,stature,seed):
                                  pathmotion::pace(travelled,speed,stature,int(seed));
    const double apparent=range*(view?std::clamp(double(view->cam.tanH)/.84,.26,1.08):1.);
    body.support=support;
    P grip{};
    const bool held=line&&!outfit.poles&&role!=Junior&&!running;
    float look=0,chin=-.041f,yaw=.071f*std::sin(.82*travelled+seed);
    if(view&&!held&&!running&&!outfit.poles&&outfit.role!=Runner&&
       view->shadow.centre.z>feet.z+11.&&view->shadow.centre.z<feet.z+210.){
        // A spectator turns towards a close low pass. Fixed observers and
        // changing lenses cannot summon a wave. One walker in a group may
        // look up, and only a few greet the glider with a free hand.
        const auto ship=airside::xyz(view->shadow.centre)-feet;
        double span=std::hypot(ship.x,ship.y),turn=std::atan2(ship.x*direction.y-ship.y*direction.x,
                                                           ship.x*direction.x+ship.y*direction.y);
        auto s=[](double u){u=std::clamp(u,0.,1.);return u*u*(3.-2.*u);};
        auto angle=std::atan2(ship.z,std::max(.1,span));
        double weight=s((240.-ship.length())/65.)*s((1.846-std::abs(turn))/.61)*
                      s((angle-.046)/.175)*s((1.53-angle)/.46)*s((ship.z-11.)/20.);
        chin+=float(weight*(std::min(angle,.83)-chin));
        yaw+=float(weight*(std::clamp(turn,-1.10,1.10)-yaw));
        double give=(seed*0x9e3779b9u>>16)*(1./65536.);
        if(give<.295)look=float(weight*s((218.-ship.length())/39.));
    }
    body.walker(pace,variant,look,chin,yaw,apparent,
                {direction.z,crossGrade},relative?nullptr:nearby(view,feet),nullptr,&outfit,held?&grip:nullptr,running);
    if(held)*line={feet+airside::xyz(grip),true};
    body.finishTrail(before);
}

void Life::companion(Mesh& out,Axis feet,Axis heading,double metres,double seconds,int variant,double visibility,
                     double crossGrade,Axis sun,const Scene* view,Support* support,const Lead* line){
    using namespace trailfit;
    const auto seed=seedOf(variant);
    const auto breed=dogBreed(seed);
    const double stature=dogStature(seed);
    const float size=float(stature*visibility);
    const Axis across{heading.y,-heading.x,crossGrade};
    const double u=caninePhase(breed,seed,metres,stature);
    const int lod=view&&view->detailedTraffic&&resolves(view,feet,42.)?2:view&&resolves(view,feet,147.)?1:0;
    const bool relative=relativeTrail(view,feet);
    const Axis origin=relative?feet-airside::xyz(view->cam.eye):feet;
    Body dog{out,airside::point(origin),airside::point(across)*size,airside::point(heading)*size,
             up*size,airside::point(sun),relative?elements::closeFleeceTag():1.f};
    dog.support=support;
    const auto tick=seconds+seed%53u;
    dog.pathDog(u,tick,breed,seed,lod);
    if(lod&&line&&line->held&&visibility>.07){
        const auto pose=caninePose(breed,seed,u,tick);
        const P link=dog.rotate(airside::point(dogNeck(breed,pose).lead));
        Body rein{out,airside::point(origin),{1,0,0},{0,1,0},up,airside::point(sun),dog.material};
        drawLead(rein,airside::point(line->grip-feet),link,lod,float(visibility));
    }
}

namespace trailshow {
bool draw(Mesh& mesh,int variant,uint32_t seed,double phase,const Style& style){
    using namespace trailfit;
    if(variant<0||!std::isfinite(phase+style.bearing+style.scale+style.origin.x+style.origin.y+style.origin.z+
       style.sun.x+style.sun.y+style.sun.z)||style.scale<=0.)return false;
    const double u=pathmotion::cycle(phase),t=u*3.694;
    const auto light=airside::point(style.sun);
    const airside::Frame frame{style.origin,style.bearing,0.,0.,style.scale};
    auto figure=[&](Axis p,Role r,uint32_t key,double stride,P* hand=nullptr){
        const auto profile=wardrobe(key,r);
        const double size=profile.stature;
        Body body{mesh,airside::point(frame.at(p)),airside::point(frame.r*size),
                  airside::point(frame.f*size),airside::point(frame.u*size),light};
        const double speed=r==Runner?2.83:1.24;
        auto pace=r==Runner?runPace(0.,speed,size,key):pathmotion::pace(0.,speed,size,int(key%2147483647u));
        pace.phase=pathmotion::cycle(stride);
        body.walker(pace,int(key&0x00ffffffu),0.,0.,0.,style.tier==2?11.:style.tier==1?81.:271.,{},nullptr,nullptr,&profile,hand,r==Runner);
        if(hand)*hand=body.origin+*hand;
    };
    auto dog=[&](Axis p,Breed breed,uint32_t key,double stride){
        const double size=dogStature(key);
        Body body{mesh,airside::point(frame.at(p)),airside::point(frame.r*size),
                  airside::point(frame.f*size),airside::point(frame.u*size),light};
        body.pathDog(pathmotion::cycle(stride),t,breed,key,style.tier);
        const auto pose=caninePose(breed,key,pathmotion::cycle(stride),t);
        return airside::point(frame.at(p+dogNeck(breed,pose).lead*size));
    };
    if(variant>=canineOffset&&variant<canineOffset+BreedCount){
        dog({},Breed(variant-canineOffset),seed,u);
        return true;
    }
    constexpr Role individual[]={Summer,Rambler,Expedition,RainShell,Summit,Poles,DogWalk,Runner,Junior};
    if(variant<int(std::size(individual))){
        figure({},individual[variant],seed,u);
        return true;
    }
    if(variant==9){
        P hand;
        figure({-.188,-.296,0.},DogWalk,seed,u,&hand);
        const auto end=dog({.348,.889,0.},dogBreed(seed+17u),seed+17u,u+.145);
        Body repro{mesh,{},{1,0,0},{0,1,0},up,light};
        drawLead(repro,hand,end,style.tier,float(style.scale));
        return true;
    }
    if(variant==10){
        figure({.319,.413,0.},Rambler,seed,u);
        figure({-.288,-.979,0.},Expedition,seed+7103u,u+.36);
        figure({-.264,1.48,0.},Junior,seed+1177u,u+.11);
        return true;
    }
    if(variant==11){
        int key=int(seed%33119u);
        const float size=float(bridle::stature(key)*style.scale);
        Body mount{mesh,airside::point(style.origin),airside::point(frame.r*(size/style.scale)),
                   airside::point(frame.f*(size/style.scale)),airside::point(frame.u*(size/style.scale)),light};
        hack(mount,u,key,style.tier>=1,style.tier>=2);
        return true;
    }
    return false;
}
} // namespace trailshow
