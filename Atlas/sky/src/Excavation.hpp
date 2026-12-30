// Included in equipment. The underside of an excavator is narrower than the
// counterweight when retracted. Keep the cab on the rotating upper works.
inline void turntable(Shape& a,const DiggerSpec& d,double width,double rear,bool mini,
                      const Finish& f,int lod,uint32_t key){
    double half=width*(mini?.935:.913),R=half*1.36;
    double height=mini?.622:d.shovel?1.37:d.grab?1.041:1.177;
    double extent=mini?.433:d.shovel?.992:.81;
    auto end=[&](double u,double station){
        double x=u*half;
        return station+R-std::sqrt(std::max(.0,R*R-x*x));
    };
    int n=lod==2?14:lod?8:4;
    Colour belt=tone(f.guard,.708);
    for(int i=0;i<n;++i){
        auto at=[&](int k,double z,double shift){
            double v=k*2./n-1.;
            return V{v*half,end(v,rear+shift),z};
        };
        V outer{(2.*i+1)/n-1.,-1.,0.};
        auto band=[&](double z,double Z,double from,double to,Colour c){
            a.face(at(i,z,from),at(i+1,z,from),at(i+1,Z,to),at(i,Z,to),c,outer);
        };
        band(.058,height*.263,.042,-.005,tone(f.body,.86));
        band(height*.263,height*.713,-.005,.019,f.body);
        band(height*.713,height*.88,.019,.074,belt);
        band(height*.88,height,.074,.161,f.body);
        V l=at(i,height,.161),r=at(i+1,height,.161);
        a.face(l,r,{r.x,rear+extent+.568*half,height},{l.x,rear+extent+.568*half,height},f.body,vertical);
        if(lod==2&&((i==1)||(i==n-2))){
            V p=at(i,.374*height,-.012),q=at(i+1,.374*height,-.012);
            a.face(p,q,q+vertical*.044,p+vertical*.044,{154,54,39},outer);
        }
    }
    double corner=end(1.,rear);
    double front=rear+extent+.568*half;
    for(double s:{-1.,1.}){
        V u{s,0.,0.};
        double x=s*half;
        a.face({x,corner,.06},{x,front,.06},{x,front,height},{x,corner+.158,height},f.body,u);
        V left{x,corner+.064,.713*height},right{x,front-.006,.713*height};
        a.face(left+u*.011,right+u*.011,right+vertical*(.162*height)+u*.011,
               left+V{0,.056,.162*height}+u*.011,belt,u);
        if(lod){
            auto q=V{x,corner+.277*(front-corner),.409*height};
            wearPanel(a,q,{0.,1.,0.},vertical,u,f,key,lod,.66*(front-corner),.456*height);
        }
    }
    a.face({-half,front,.07},{half,front,.07},{half,front,height},{-half,front,height},f.body,{0,1,0});
    V l{-half,corner,.071},r{half,corner,.071};
    a.face(l,r,{half,front,.071},{-half,front,.071},belt,{0,0,-1});
    // Offside tank and non-slip walk along the back of the cab.
    double fwd=d.length*(mini?.141:.172),z=height*(mini?.808:.937);
    double low=std::min(front-.381,-.26*d.length);
    roundBox(a,{.071,low,.089},{half*.99,fwd,z},.092,f.body,lod);
    if(!lod)return;
    V mesh{half+.007,.5*(fwd+low),z*.61};
    louvers(a,mesh,{0,1,0},vertical,{1,0,0},f,lod==2?8:4,(fwd-low)*.637,.451*z);
    V point{half*.614,rear+std::min(.882*half,.596*extent+.544*half),height-.014};
    exhaust(a,point,mini?.239:.439,mini?.031:.052,f,lod);
    if(lod==2){
        V vent{-.418*half,rear+extent*.72+.314*half,height+.009};
        plate(a,vent,{.286*half,0,0},{0,.213*extent,0},belt);
        for(int k=0;k<8;++k)plate(a,vent+V{0,(k-3.5)*.052*extent,.009},{.242*half,0,0},{0,.014*extent,0},f.steel);
        for(double u:{.476,.743}){
            V p{u*half,fwd-.19,z};
            a.beam(p,p+vertical*.034,.077,.067,f.frame,8,true);
        }
        if(!mini)rails(a,{half*.921,low+.162,z},{half*.921,fwd-.015,z},.258,belt,lod);
    }
}

inline void dipperBucket(Shape& a,V wrist,double tilt,double width,double depth,double fill,
                        uint32_t key,const Finish& f,int lod){
    // The lip curls back towards the tracks. The pin is close to the rear
    // wall. Rotate the scoop and its contents about that pin together.
    Shape b=at(a,wrist,0.,tilt);
    struct Tooth{double y,z;};
    constexpr Tooth outline[]={{-.232,.018},{.11,-.057},{.261,-.22},{.295,-.482},
        {.206,-.729},{.021,-.881},{-.207,-.958},{-.738,-.952},{-.916,-.964}};
    double half=.5*width;
    auto q=[&](int k,double s){auto v=outline[k];return V{half*s,depth*v.y,depth*v.z};};
    Colour raw=blend(f.steel,f.dust,.341);
    for(int i=0;i<8;++i){
        V l=q(i,-1.),r=q(i,1.),u=q(i+1,1.),v=q(i+1,-1.);
        V outside={0.,l.z-v.z,v.y-l.y};
        b.face(l,r,u,v,i==7?raw:tone(f.guard,.942+.06*(i%2)),outside);
        if(lod){
            V shift=outside.unit()*(-.041*depth);
            b.face(l+shift,r+shift,u+shift,v+shift,raw,outside*(-1.));
        }
    }
    for(double s:{-1.,1.}){
        V centre{s*half,-.132*depth,-.557*depth};
        for(int i=0;i<9;++i)b.tri(q(i,s),q((i+1)%9,s),centre,tone(f.body,.839),{s,0,0});
        if(lod){
            b.beam(q(0,s),q(8,s),.029*depth,.042*depth,raw,5);
            for(int j=2;j<7;j++)b.beam(q(j,s*.683),q(j+1,s*.683),.033*depth,.033*depth,f.steel,4);
            V link{s*width*.217,0.,0.};
            b.beam(link,link+V{0,.163,-.24}*depth,.087*depth,.106*depth,f.body,5);
        }
    }
    pin(b,{},.087*depth,width*.695,f,lod);
    if(lod){
        int count=width<.81?3:5;
        for(int i=0;i<count;++i){
            V p=q(8,.854*((i*2.)/(count-1.)-1.));
            b.beam(p,p+V{0.,-.197,-.048}*depth,.069*depth,.043*depth,raw,5,true);
        }
    }
    if(fill>.05)loadRubble(b,{0.,-.269*depth,-.871*depth},half*.844,.348*depth,fill*depth*.51,f,key,lod);
}

