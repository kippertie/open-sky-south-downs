// Included in equipment. A continuous casing, an inset rim and a hub.
// Only the visible face of a twin pair receives the outer wheel detail.
inline void tyres(Shape& a,V hub,double radius,double width,double roll,const Finish& f,int lod,
                  int style=0,double outside=0.){
    bool solid=style==2;
    const int n=lod==2?(solid?20:24):lod?14:8;
    const Colour shoe=blend(f.rubber,f.dust,.025+.091*f.wear);
    const Colour wall=tone(f.rubber,.822),rim=blend(f.body,f.steel,.17+f.wear*.37);
    const Colour lip=blend(rim,f.stripe,.38),inner=tone(rim,.674);
    const double rimR=solid?.574:style==1?.534:.468;
    const double shoulder=solid?.428:.357,tread=lod==2&&!solid?.958:1.;
    V vectors[25];
    for(int i=0;i<=n;++i){
        double angle=i*(2.*pi/n);
        vectors[i]={0.,std::sin(angle),std::cos(angle)};
    }
    auto p=[&](int i,double x,double r){return hub+V{width*x,0.,0.}+vectors[i]*(radius*r);};
    auto band=[&](double x0,double r0,double x1,double r1,Colour c){
        auto l=p(0,x0,r0),r=p(0,x1,r1);
        for(int i=1;i<=n;++i){
            V u=p(i,x0,r0),v=p(i,x1,r1);
            V normal=(vectors[i-1]+vectors[i])*(width*.5*(x1-x0))+V{radius*(r0-r1),0,0};
            a.face(l,r,v,u,c,x0+x1<0?normal*(-1.):normal);
            l=u;r=v;
        }
    };
    auto disk=[&](double x,double r,double side,Colour c){
        V centre=hub+V{width*x,0,0},prev=p(0,x,r);
        for(int k=1;k<=n;k++){
            V next=p(k,x,r);
            a.tri(centre,prev,next,c,{side,0,0});
            prev=next;
        }
    };
    if(!lod){
        band(-.486,1.,.486,1.,shoe);
        for(double s:{-1.,1.}){
            if(s==outside){
                band(.486*s,1.,.487*s,rimR,wall);
                disk(.487*s,rimR,s,rim);
            }else disk(.486*s,1.,s,wall);
        }
        return;
    }
    band(-shoulder,tread,shoulder,tread,shoe);
    for(double s:{-1.,1.}){
        if(s!=outside){
            band(s*shoulder,tread,.484*s,.821,wall);
            disk(.484*s,.821,s,tone(wall,.86));
            continue;
        }
        if(lod<2){
            band(s*shoulder,tread,.493*s,.828,shoe);
            band(.493*s,.828,.493*s,rimR,wall);
            disk(.493*s,rimR,s,rim);
            continue;
        }
        band(s*shoulder,tread,.452*s,.93,shoe);
        band(.452*s,.93,.501*s,.827,wall);
        band(.501*s,.827,.509*s,.669,tone(wall,1.08));
        band(.509*s,.669,.472*s,rimR+.036,wall);
        band(.472*s,rimR+.036,.485*s,rimR,tone(wall,.78));
        band(.485*s,rimR,.492*s,rimR-.037,lip);
        band(.492*s,rimR-.037,.378*s,rimR-.064,inner);
        band(.378*s,rimR-.064,.369*s,rimR*.624,rim);
        band(.369*s,rimR*.624,.431*s,rimR*.576,tone(rim,.726));
        band(.431*s,rimR*.576,.518*s,rimR*.392,rim);
        disk(.518*s,rimR*.392,s,tone(rim,.883));
        int nuts=radius>.62?10:6;
        for(int j=0;j<nuts;++j){
            double b=roll+j*(2.*pi/nuts),r=radius*rimR*.727;
            V p=hub+V{width*s*.382,r*std::sin(b),r*std::cos(b)};
            a.beam(p,p+V{s*.042*width,0.,0.},radius*.026,radius*.022,tone(f.steel,.64),5,true);
        }
    }
    if(lod<2||solid)return;
    // Broad rock lugs or the longer, opposing chevrons on a traction tyre.
    const int count=style==1?14:radius>1.?22:18;
    for(int j=0;j<count;++j)for(double s:{-1.,1.}){
        double angle=roll+2.*pi*(j+(s>0?.444:0.))/count;
        double skew=style==1?.222:.061;
        Colour c=blend(shoe,f.dust,.115+.056*(j%3));
        auto v=[&](double x,double t,double r){
            double u=angle+skew*x+t*2.*pi/count;
            return hub+V{s*width*x,radius*r*std::sin(u),radius*r*std::cos(u)};
        };
        V centre{0.,std::sin(angle),std::cos(angle)};
        auto l=v(.017,-.131,1.),r=v(.017,.159,1.);
        auto b=v(.363,.339,1.),q=v(.363,-.237,1.);
        auto u=v(.473,.343,.936),w=v(.473,-.223,.936);
        a.face(l,r,b,q,c,centre);
        a.face(q,b,u,w,tone(c,.883),{s,centre.y,centre.z});
        a.face(l,q,v(.405,-.245,.938),v(.017,-.167,.946),tone(wall,.93),{0.,-centre.z,centre.y});
        a.face(r,v(.017,.183,.946),v(.405,.351,.938),b,wall,{0.,centre.z,-centre.y});
    }
}
inline void wheelGuard(Shape& a,V at,double rad,double width,double side,const Finish& f,int lod,
                       double forward=1.26,double rearward=1.26){
    int n=lod==2?13:lod?6:4;
    V edge{side*.54*width,0.,0.};
    auto p=[&](int k,double r){
        double u=-rearward+(forward+rearward)*k/n;
        return at+V{0,std::sin(u),std::cos(u)}*(r*rad);
    };
    for(int j=0;j<n;j++){
        auto b=p(j,1.129),t=p(j+1,1.129);
        V normal=(b+t)*.5-at;
        a.face(b-edge,b+edge,t+edge,t-edge,f.body,normal);
        if(lod){
            a.face(b+edge,t+edge,p(j+1,1.043)+edge,p(j,1.043)+edge,
                   tone(f.guard,.764),{side,0.,0.});
            if(lod==2)a.face(p(j,1.043)+edge,p(j+1,1.043)+edge,p(j+1,1.043)-edge,p(j,1.043)-edge,
                  f.soot,normal*(-1.));
        }
    }
    if(lod){
        V start=p(0,1.088),end=start+V{0.,-.078,-rad*.55};
        a.face(start-edge,start+edge,end+edge*.966,end-edge*.966,f.rubber,{0,-1,0});
        V inside=at-edge;
        a.beam(inside,inside+V{0.,0.,rad*1.087},rad*.081,rad*.06,f.frame,5);
    }
}

