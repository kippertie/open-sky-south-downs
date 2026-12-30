// Body member geometry. Outfit sleeves, shells and straps follow the
// same solved hips, shoulders and arms used by the path motion.

void trailPatch(P a,P b,P c,P d,P colour,P outside){
    P n=norm(cross(b-a,d-a));
    const float orient=n.x*outside.x+n.y*outside.y+n.z*outside.z;
    if(orient<0){std::swap(a,b);std::swap(c,d);n=n*(-1.f);}
    v(a,n,colour);v(b,n,colour);v(c,n,colour);
    v(a,n,colour);v(c,n,colour);v(d,n,colour);
}
void trailTri(P a,P b,P c,P colour,P outside){
    P n=norm(cross(b-a,c-a));
    const float orient=n.x*outside.x+n.y*outside.y+n.z*outside.z;
    if(orient<0){std::swap(b,c);n=n*(-1.f);}
    v(a,n,colour);v(b,n,colour);v(c,n,colour);
}
void trailPanel(P centre,P a,P b,P paint){
    trailPatch(centre-a-b,centre+a-b,centre+a+b,centre-a+b,paint,cross(a,b));
}
P trailFace(launchview::Crew& body,const launchview::Pose& pose,const trailfit::Outfit& kit,uint32_t seed){
    const auto old=body.a.basis;
    const airside::Frame frame{pose.neck,pose.turn,pose.tilt};
    const auto centre=frame.at(pose.head-pose.neck);
    body.a.basis.o=old.at(centre);
    body.a.basis.r=old.rotate(frame.r);body.a.basis.f=old.rotate(frame.f);body.a.basis.u=old.rotate(frame.u);
    const int kind=body.style%5;
    constexpr P hair[]={{63,47,39},{137,134,125},{79,48,32},{39,33,30},{42,36,33}};
    const bool junior=kit.role==trailfit::Junior;
    if(junior){
        body.a.basis.r=body.a.basis.r*trailfit::proportions(kit,seed).head;
        body.a.basis.f=body.a.basis.f*1.029;
    }
    // Fill out the cheeks and shorten the lower face of younger hikers.
    body.part(kind,{},{1,0,0},{0,1,0},{0,0,1},{1,1,1},launchview::Crew::Hold::Rest,{},0.,{},junior);
    body.close=false;
    const auto colour=junior&&kind==1?hair[2]:hair[kind];
    body.cut(kind,colour,kind==2&&kit.hat!=trailfit::ShellHood);
    const bool sun=kit.shortSleeve||kit.hat==trailfit::WalkingCap||kit.hat==trailfit::Headband;
    if(!junior&&(kit.hat!=trailfit::ShellHood)&&trailfit::uniform(seed+381u)>(sun?.51:.93))
        body.sunglasses(kind);
    body.a.basis=old;
    return airside::point(centre);
}
void trailTorso(P hip,P chest,P neck,const trailfit::Outfit& kit,uint32_t seed,int lod){
    const auto fit=trailfit::proportions(kit,seed);
    const bool light=kit.shortSleeve,run=kit.role==trailfit::Runner;
    const float width=fit.rib,depth=fit.depth;
    // Fit the waist, ribs and sloping shoulder separately. Use a more
    // rounded front and flatter back for the fabric under a pack.
    constexpr float fraction[]={0,.128f,.344f,.563f,.732f,.855f,.934f,1.f};
    const float hipWidth=std::max(fit.pelvis*1.055f,.187f+.056f*(fit.leg-1.f));
    const float half[]={hipWidth,hipWidth*.987f,fit.waist,fit.waist*.55f+width*.45f,
        width,width*1.014f,width*.875f,light?.067f:.084f};
    const float profile[]={1.138f,1.105f,.934f,.971f,1.f,.948f,.786f,.638f};
    const P bottom=hip+P{0,-.004f,kit.waxed?-.119f:run?-.036f:-.071f};
    const P top=chest+P{0,.010f,light?.033f:.052f};
    auto ring=[&](double a,int level){
        float c=float(cos(a)),s=float(sin(a));
        const auto p=bottom+(top-bottom)*fraction[level];
        const float swell=1.f+.014f*float(sin(a*3.+seed*.017))*(level<6);
        const float shift=(level==5?.012f:level==6?.021f:.0f);
        return p+P{half[level]*c*swell,depth*profile[level]*s*(s>0?1.01f:.952f),
               (.007f*s-shift*c*c)*(level==7?0.f:1.f)};
    };
    const int around=lod>1?12:lod?8:5;
    int prev=0;
    for(int j=1;j<=7;j++){
        if(lod<2&&(j==1||j==3||j==6))continue;
        if(!lod&&j==4)continue;
        for(int i=0;i<around;++i){
            const double a=i*tau/around,b=(i+1)*tau/around,w=(a+b)*.5;
            const bool side=std::abs(cos(w))>.752,yoke=j>5;
            const float fade=.981f+.038f*float(trailfit::uniform(seed+uint32_t(i)*313u+uint32_t(j)*1799u));
            auto dye=kit.jacket*fade;
            if(kit.role==trailfit::RainShell&&(side||yoke))dye=trailfit::mix(dye,kit.trim,.441);
            if(kit.role==trailfit::Summit&&j%2==0)dye=dye*.953f;
            if(run&&side)dye=kit.trim*fade;
            if(kit.waxed&&yoke)dye=kit.trim*.831f;
            auto normal=[&](double phi,int k){
                return norm({float(cos(phi))*.721f,float(sin(phi)),k>=7?.944f:k>=6?.614f:k>=5?.211f:k==0?-.19f:.015f});
            };
            const auto A=ring(a,prev),B=ring(b,prev),C=ring(b,j),D=ring(a,j);
            const auto nA=normal(a,prev),nB=normal(b,prev),nC=normal(b,j),nD=normal(a,j);
            v(A,nA,dye);v(B,nB,dye);v(C,nC,dye);
            v(A,nA,dye);v(C,nC,dye);v(D,nD,dye);
            if(j==7&&lod){v(C,nC,dye);v(D,nD,dye);v(top,up,dye);}
        }
        prev=j;
    }
    if(lod==2)for(int i=0;i<around;++i){
        auto a=ring(i*tau/around,0),b=ring((i+1)*tau/around,0);
        trailPatch(a,b,b+up*.014f,a+up*.014f,kit.jacket*.9f,norm((a+b)*.5f-bottom));
        trailTri(bottom,a,b,kit.jacket*.71f,up*(-1.f));
    }
    if(!light)rod(chest+P{0,-.009f,-.018f},neck+P{0,0,.017f},.078f,.067f,kit.trim*.84f,lod>1?9:5);
    if(!lod)return;
    if(!light){
        P last{};
        for(int j=0;j<8;j++){
            if(lod==1&&(j==1||j==3||j==6))continue;
            P zip=ring(tau*.25,j)+P{0,.003f,0};
            if(j)rod(last,zip,.0057f,.005f,kit.buckle,lod==2?4:3);
            last=zip;
        }
        rod(last+P{0,.006f,-.028f},last+P{.005f,.012f,.002f},.007f,.004f,kit.trim*1.12f,4);
        if(lod==2)for(float side:{-1.f,1.f}){
            const P p=hip+P{side*fit.waist*.56f,depth*.907f,.094f},q=p+P{side*width*.249f,-.025f,.115f};
            rod(p,q,.004f,.005f,kit.buckle,4);
            rod(q,q+P{-.014f*side,.014f,-.025f},.0053f,.0045f,kit.trim*1.15f,4);
            if(kit.waxed){
                const auto pocket=p+P{0,-.004f,.011f};
                trailPanel(pocket,{.038f,-side*.016f,-.005f},{0,.005f,.046f},kit.jacket*.9f);
                rod(pocket+P{-.040f,.013f+side*.016f,.048f},pocket+P{.039f,.013f-side*.016f,.048f},.0077f,.0077f,kit.trim,5);
            }
        }
    }else{
        const P badge=ring(tau*.339,4);
        trailPanel(badge,{.018f,.007f,0},{0,-.0005f,.013f},kit.trim*1.1f);
        if(lod==2)for(int i=0;i<10;i++){
            auto collar=[&](int j){return ring(tau*j*.1,7);};
            rod(collar(i),collar(i+1),.006f,.006f,kit.trim*.86f,3);
        }
    }
}

void trailHat(P centre,double yaw,double tilt,const trailfit::Outfit& kit,uint32_t seed,int lod){
    if(kit.hat==trailfit::Uncovered)return;
    const float c=float(cos(yaw)),s=float(sin(yaw)),ct=float(cos(tilt)),st=float(sin(tilt));
    auto p=[&](P x){
        const float v=x.y*ct-x.z*st;
        return centre+P{x.x*c+v*s,-x.x*s+v*c,x.y*st+x.z*ct};
    };
    const auto kind=kit.hat;
    const int n=lod==2?17:lod?12:8;
    const auto fabric=trailfit::mix(kit.trim,kit.jacket,kind==trailfit::ShellHood?.78:.43);
    const P darkEdge=trailfit::mix(fabric,kit.buckle,.42);
    struct Band{float rx,ry,z,y;};
    const Band fibre[]={
        {.104f,.109f,-.006f,-.004f},{.110f,.120f,.036f,-.006f},
        {.104f,.105f,.102f,-.005f},{.069f,.075f,.143f,-.012f}};
    const Band cap[]={
        {.106f,.114f,.025f,-.004f},{.111f,.119f,.058f,-.006f},
        {.098f,.108f,.104f,-.007f},{.065f,.075f,.122f,-.018f}};
    const Band hood[]={
        {.139f,.102f,-.156f,-.048f},{.124f,.114f,-.066f,-.028f},
        {.119f,.124f,.061f,-.006f},{.096f,.104f,.132f,-.017f}};
    const Band band[]={{.105f,.111f,.039f,-.005f},{.105f,.114f,.052f,-.004f},
        {.105f,.111f,.062f,-.004f},{.101f,.110f,.071f,-.006f}};
    const auto* rings=kind==trailfit::WoolHat?fibre:kind==trailfit::ShellHood?hood:
                      kind==trailfit::Headband?band:cap;
    auto q=[&](int i,int j){
        const double a=i*tau/n;
        const auto r=rings[j];
        return p({r.rx*float(cos(a)),r.y+r.ry*float(sin(a)),r.z});
    };
    for(int j=0;j<3;++j)for(int i=0;i<n;++i){
        const double mid=(i+.50)*tau/n;
        const bool opening=kind==trailfit::ShellHood&&j<2&&sin(mid)>.49;
        if(opening)continue;
        const P normals{float(cos(mid))*c+float(sin(mid))*s,-float(cos(mid))*s+float(sin(mid))*c,j==2?.37f:0.f};
        const auto paint=(j==0&&kind==trailfit::WoolHat)?darkEdge:fabric;
        trailPatch(q(i,j),q(i+1,j),q(i+1,j+1),q(i,j+1),paint*(.92f+float(i%3)*.033f),normals);
        if(j==2&&kind!=trailfit::Headband)
            trailTri(q(i,3),q(i+1,3),p({0,-.012f,rings[3].z+.013f}),fabric,up);
        if(j==0&&lod==2&&kind==trailfit::WoolHat)
            rod(q(i,0)-up*.003f,q(i,1),.0028f,.0026f,darkEdge*1.17f,4);
    }
    if(kind==trailfit::WalkingCap||kind==trailfit::BucketHat){
        const double span=kind==trailfit::BucketHat?tau:tau*.50;
        const float fore=kind==trailfit::BucketHat?.142f:.189f;
        const float side=kind==trailfit::BucketHat?.158f:.127f;
        auto brim=[&](int i,bool rim){
            const double a=i*span/(kind==trailfit::BucketHat?n:n-1);
            const float rip=float(.011*cos(2.*a+seed*.13));
            return p({(rim?side:.102f)*float(cos(a)),(rim?fore:.108f)*float(sin(a))-.013f,
                      rim?.015f+rip:.041f});
        };
        const int steps=kind==trailfit::BucketHat?n:n-1;
        for(int i=0;i<steps;++i){
            auto a=brim(i,false),b=brim(i+1,false),c=brim(i+1,true),d=brim(i,true);
            trailPatch(a,b,c,d,fabric,up);
            trailPatch(a-up*.007f,b-up*.007f,c-up*.007f,d-up*.007f,darkEdge,up*(-1.f));
        }
    }
    if(kind==trailfit::ShellHood&&lod){
        for(float side:{-1.f,1.f}){
            const P a=p({side*.095f,.058f,-.165f}),b=p({side*.108f,.078f,-.04f}),
                    c=p({side*.096f,.106f,.058f}),d=p({side*.077f,.081f,.117f});
            rod(a,b,.011f,.010f,darkEdge,5);
            rod(b,c,.010f,.009f,darkEdge,5);
            rod(c,d,.009f,.007f,fabric,5);
            if(lod==2)rod(a,a+P{side*.016f,.016f,-.108f},.004f,.006f,kit.buckle,5);
        }
    }
}

void trailBackpack(P hip,P chest,const trailfit::Outfit& kit,uint32_t seed,int lod){
    using namespace trailfit;
    if(kit.pack==None)return;
    const auto fit=proportions(kit,seed);
    const bool expedition=kit.pack==ExpeditionPack,vest=kit.pack==HydrationVest,hill=kit.pack==HillPack;
    const float w=expedition?.173f:hill?.149f:vest?.123f:.128f,
                d=expedition?.142f:hill?.126f:vest?.047f:.089f;
    // The running pack is worn against the inclined rib cage. The
    // taller packs extend to the hip belt and rest on the lower back.
    const auto axis=chest-hip;
    const P base=hip+axis*(vest?.399f:expedition?.14f:.221f)+P{0,-fit.depth*.841f-d*.707f,0};
    const P tip=chest+axis*(expedition?.312f:vest?-.066f:.041f)+P{0,-fit.depth*.674f-d*.816f,0};
    const float h=tip.z-base.z;
    const P pad=mix(kit.bag,kit.buckle,.51);
    if(!lod){
        const P lower=base+P{0,d*.725f,0},upper=tip+P{0,d*.67f,0};
        const auto r=P{w*.907f,0,0};
        const auto y=P{0,-d*1.58f,0};
        trailPatch(lower-r,lower+r,upper+r,upper-r,kit.bag,{0,1,0});
        trailPatch(lower-r+y,lower+r+y,upper+r+y,upper-r+y,kit.bag,{0,-1,0});
        for(float s:{-1.f,1.f})
            trailPatch(lower+r*s,upper+r*s,upper+r*s+y,lower+r*s+y,pad,{s,0,0});
        trailPatch(upper-r,upper+r,upper+r+y,upper-r+y,kit.bag,up);
        if(kit.mat)rod(tip-r*1.12f,tip+r*1.10f,.059f,.059f,kit.trim,4);
        return;
    }
    constexpr float sec[]={.0f,.116f,.337f,.743f,.892f,1.f},broad[]={.76f,.914f,1.f,.985f,.846f,.629f},
        thick[]={.81f,.97f,1.f,.945f,.82f,.651f};
    const int n=lod==2?12:7;
    auto trail=[&](int i,int j){
        const double u=i*tau/n;
        P at=base+(tip-base)*sec[j];
        return at+P{w*broad[j]*float(cos(u)),d*thick[j]*float(sin(u)),0.f};
    };
    for(int j=0;j<5;++j)for(int i=0;i<n;++i){
        const float melon=.928f+.087f*float(uniform(seed+uint32_t(i)*717u+uint32_t(j)*813u));
        const float angle=float(tau*(i+.5)/n);
        const P outward{cosf(angle),sinf(angle),.07f};
        P dye=kit.bag*melon;
        if(j==0||j==4)dye=mix(dye,kit.buckle,.298);
        trailPatch(trail(i,j),trail(i+1,j),trail(i+1,j+1),trail(i,j+1),dye,outward);
        if(j==0)trailTri(trail(i+1,0),trail(i,0),base,kit.bag*.68f,up*(-1.f));
        if(j==4)trailTri(trail(i,5),trail(i+1,5),tip+up*.009f,kit.bag,up);
    }
    const P back=base+(tip-base)*.427f+P{0,-d*.911f,.01f};
    if(!vest&&lod==2){
        oval(back,{w*.744f,d*.46f,h*.25f},kit.bag*1.081f,9);
        const auto zipper=back+P{0,-d*.43f,h*.087f};
        rod(zipper+P{-w*.51f,d*.143f,-.014f},zipper,.005f,.006f,kit.buckle,4);
        rod(zipper,zipper+P{w*.51f,d*.143f,.011f},.006f,.005f,kit.buckle,4);
        rod(zipper,zipper+P{.007f,-.006f,-.032f},.005f,.004f,kit.trim,4);
    }
    if(kit.mat){
        const P a=tip+P{-w*1.031f,-d*.094f,.042f},b=tip+P{w*1.111f,-d*.094f,.042f};
        const auto mat=mix(kit.trim,{.391f,.426f,.321f},.536);
        rod(a,b,.057f,.057f,mat,lod>1?11:7);
        for(float x:{-.071f,.071f}){
            const P centre=tip+P{x,-d*.094f,.042f};
            rod(centre-P{.011f,0,0},centre+P{.012f,0,0},.059f,.059f,kit.buckle,8);
        }
        for(P end:{a,b})for(int i=0;i<8;i++){
            auto circle=[&](int j){return end+P{0,.057f*float(cos(tau*j/8)),.057f*float(sin(tau*j/8))};};
            trailTri(end,circle(i),circle(i+1),mat*.789f,{end.x>tip.x?1.f:-1.f,0,0});
        }
    }
    // The harness narrows over the shoulder and follows the armhole
    // before turning under the arm. A flat ribbon reads as webbing, even
    // on the lean of a runner. No free ends at the top of the shoulders.
    for(float side:{-1.f,1.f}){
        const float x=fit.pivot*side;
        const float r=vest?.035f:expedition?.031f:.024f;
        const float rise=kit.shortSleeve?.014f:.027f;
        const P route[]={
            base+(tip-base)*(expedition?.78f:.91f)+P{x*.59f,d*.064f,0},
            chest+P{x*.656f,-.055f,rise*.762f},
            chest+P{x*.663f,.007f,rise},
            chest+P{x*.66f,.054f,-.012f},
            hip+axis*.896f+P{x*.64f,fit.depth*.875f,0},
            hip+axis*.722f+P{x*.65f,fit.depth*.814f,0},
            hip+axis*(vest?.557f:.412f)+P{x*.784f,fit.depth*.688f,0},
            hip+axis*(vest?.53f:.316f)+P{side*fit.waist*1.026f,0,0},
            base+(tip-base)*(vest?.238f:.138f)+P{side*w*.862f,d*.279f,0}
        };
        auto strap=[&](int j,float edge){
            const P normal=j<1?P{0,-1,0}:j<3?P{0,0,1}:j<7?P{0,1,0}:P{side,0,0};
            P width=j<6?P{1,0,0}:j==6?P{.71f,0,-.71f*side}:P{0,0,-side};
            return route[j]+width*(edge*r*(j>=6?.64f:1.f))+normal*.004f;
        };
        for(int j=0;j<8;j++){
            const P n=j<3?P{0,0,1}:j<6?P{0,1,0}:P{side,0,0};
            const P a=strap(j,-1),b=strap(j,1),c=strap(j+1,1),e=strap(j+1,-1);
            trailPatch(a,b,c,e,j>5?kit.buckle:pad,n);
            if(lod==2&&j<6){
                rod(a,e,.004f,.004f,kit.buckle,3);
                rod(b,c,.004f,.004f,kit.buckle,3);
            }
        }
        if(lod==2){
            const P buckle=route[5]+(route[6]-route[5])*.662f;
            trailPanel(buckle+P{0,.011f,0},{.024f,0,0},{0,0,.015f},kit.buckle*1.55f);
        }
        if(kit.bottle&&side>0.f){
            const P b=vest?route[6]+P{-.028f,.026f,-.009f}:base+(tip-base)*.179f+P{w*.927f,-d*.189f,0};
            const auto dye=mix(kit.trim,{.338f,.447f,.488f},.51);
            const P axis=vest?route[4]-route[6]+P{.016f,0,0}:norm(tip-base)*.211f;
            const P p=b+axis*.807f;
            rod(b,p,.032f,.029f,dye,lod>1?8:5);
            rod(p,b+axis,.027f,.021f,kit.buckle*1.33f,6);
            if(lod==2){
                rod(b,b+axis*.49f,.036f,.035f,pad,8);
                rod(b+axis*.45f,b+axis*.52f,.037f,.037f,kit.buckle,8);
                rod(b+axis,b+axis*1.041f,.022f,.002f,dye,6);
            }
        }
    }
    if(hill||expedition||vest){
        const P c=hip+axis*(vest?.753f:.21f);
        const float w=vest?fit.pivot*1.084f:fit.pelvis*1.013f;
        const float height=vest?.009f:.018f;
        auto loop=[&](int i){
            const double angle=i*tau*(vest?.12:.33)/6.;
            return c+P{w*float(sin(angle))*(vest?1.635f:1.f),fit.depth*(vest?1.04f:1.107f)*float(cos(angle)),0};
        };
        for(int i=-6;i<6;i++){
            auto u=loop(i),v=loop(i+1);
            trailPatch(u-up*height,v-up*height,v+up*height,u+up*height,kit.buckle,norm(u-c));
        }
        const auto clip=loop(0)+P{0,.011f,0};
        trailPanel(clip,{vest?.016f:.033f,0,0},{0,0,height*.84f},kit.buckle*1.47f);
    }
}
void trailStock(const trailfit::Pole& pole,const trailfit::Outfit& kit,int lod){
    const P bottom=airside::point(pole.tip),grip=airside::point(pole.grip),axis=airside::point(pole.axis);
    const P mid=bottom+(grip-bottom)*.39f;
    const auto stick=trailfit::mix(kit.trim,{.448f,.464f,.467f},.447);
    rod(bottom,mid,.0062f,.0083f,stick,lod>1?8:5);
    rod(mid,grip,.0073f,.0101f,stick*.82f,lod>1?8:5);
    rod(grip-axis*.097f,grip+axis*.047f,.020f,.021f,kit.buckle,lod>1?10:6);
    if(lod){
        rod(bottom+axis*.078f,bottom+axis*.093f,.026f,.025f,kit.buckle,8);
        rod(bottom,bottom+axis*.044f,.0075f,.0086f,kit.buckle,6);
        if(lod>1){
            const P p=grip+axis*.028f,q=grip+P{.052f,-.05f,.004f},r=grip+P{.029f,-.043f,-.079f};
            rod(p,q,.0054f,.0054f,kit.buckle,4);
            rod(q,r,.0054f,.0054f,kit.buckle,4);
        }
    }
}
