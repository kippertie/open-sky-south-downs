// Included in equipment. Cab corners are opposite points on the footprint.
// Tailor the screen rake, lower sight line and corner widths to the machine.
enum Enclosure { Glasshouse, Digging, Haulage, BigTruck, LoaderCab, OpenView, Broad, Cage };
struct Cab {
    V front,rear;
    double rake=.18;
    bool steps=true;
    Enclosure style=Glasshouse;
};
inline void cabin(Shape& a,Cab c,const Finish& f,const Motion& m,int lod,uint32_t seed){
    const double x0=c.front.x,y0=c.front.y,z0=c.front.z,x1=c.rear.x,y1=c.rear.y,z1=c.rear.z;
    double x=(x0+x1)*.5,w=x1-x0,h=z1-z0,d=y1-y0;
    bool dig=c.style==Digging,all=c.style==LoaderCab,pilot=c.style==OpenView,
         net=c.style==Cage,truck=c.style==Haulage||c.style==BigTruck,broad=c.style==Broad;
    Colour black=tone(f.frame,.499),seal=tone(f.frame,.68),body=net?black:f.body;
    Colour cap=net||pilot||all?seal:blend(f.body,f.stripe,.064);
    Colour shade=blend(f.glass,f.rubber,.17);
    Colour daylight=blend(f.glass,{157,175,180},.163);
    double r=std::clamp(c.rake,.02,.26*d);
    double sill=z0+h*(dig?.125:all?.176:truck?.328:pilot?.155:net?.086:.241);
    double belt=sill+.346*(z1-sill);
    double cut=std::min({.178,w*(all?.139:truck?.163:.107),.188*d});
    double roof=z1-std::clamp(.072*h,.05,.119);
    struct Section{double z,half,back,nose,corner;};
    double nip=all?.043:dig?.022:.038;
    Section rail[]={{z0,.478*w,y0+.036,y1-.067,.70*cut},
        {sill,.498*w,y0,y1,cut},
        {belt,w*(all?.5:.49),y0+.018,y1-.139*r,cut},
        {roof,.5*w-nip,y0+(dig?.02:pilot?.127:.068),y1-r,cut*.85}};
    auto p=[&](int i,int k,double s){
        auto a=rail[i];double q=a.corner;
        switch(k){
            case 0:return V{x+s*(a.half-q*.711),a.back,a.z};
            case 1:return V{x+s*a.half,a.back+q*.733,a.z};
            case 2:return V{x+s*a.half,a.nose-q,a.z};
            default:return V{x+s*(a.half-q),a.nose,a.z};
        }
    };
    // A single glass border, register and reflection for each pane. A
    // door division belongs on the side, without a bar across the screen.
    auto window=[&](V l,V r,V t,V b,V out,int area){
        double width=(r-l).length(),height=(b-l).length();
        if(!lod){a.face(l,r,t,b,area==2?shade:daylight,out);return;}
        bool side=area==1,face=area==0;
        a.face(l,r,t,b,black,out);
        auto point=[&](double u,double v,double inset=.006){
            return ((l*(1.-u)+r*u)*(1.-v)+(b*(1.-u)+t*u)*v)+out*inset;
        };
        double e=std::min(.129,(side?.047:.056)/width);
        double low=std::min(.19,(truck?.081:.051)/height),hi=1.-std::min(.15,.065/height);
        auto panel=[&](double u,double v,double base,double top,Colour dye,double deep=.009){
            a.face(point(u,base,deep),point(v,base,deep),point(v,top,deep),point(u,top,deep),dye,out);
        };
        if(side){
            double mid=net?.175:dig?.34:truck?.29:.32;
            panel(e,mid-.014,low,hi,tone(shade,1.018));
            panel(mid+.018,1.-e,low,hi,daylight);
            if(lod<2)return;
            panel(e,mid-.014,low,.29,tone(shade,.83),.012);
            panel(mid+.018,1.-e,low,.276,shade,.012);
            if(dig||all||pilot)panel(mid+.01,1.-e,.273,.298,seal,.016);
            double pull=mid+.067;
            panel(pull-.024,pull+.024,.246,.453,black,.019);
            panel(pull-.012,pull+.012,.271,.416,f.steel,.022);
            if(net){
                for(int j=0;j<9;j++){
                    double q=.074+.104*j;
                    panel(q,q+.013,low,hi,seal,.029);
                }
                for(int j=0;j<6;j++){
                    double q=low+(hi-low)*(j+.45)/6.;
                    panel(.019,.981,q,q+.021,black,.029);
                }
            }else{
                // Short reflection tucked inside the window reveal.
                a.face(point(.60,.84,.016),point(.755,.84,.016),point(.773,hi,.016),
                       point(.619,hi,.016),tone(daylight,1.07),out);
            }
        }else{
            panel(e,1.-e,low,hi,face?daylight:shade);
            if(lod<2)return;
            panel(e,1.-e,low,.224,face?shade:tone(shade,.89),.012);
            if(face){
                if(dig||pilot)panel(e,1.-e,.272,.299,black,.017);
                for(int j=0;j<(broad?2:1);++j){
                    double centre=broad?.26+j*.48:.52;
                    auto foot=point(centre+(broad?.116:.242),low-.015,.023);
                    auto pivot=point(centre,.253,.025);
                    a.beam(foot,pivot,.012,.009,black,4);
                    a.beam(point(centre-(broad?.156:.263),.203,.025),
                           point(centre+(broad?.137:.273),.305,.025),.012,.011,seal,4);
                }
            }
        }
    };
    for(double s:{-1.,1.}){
        auto u=V{s,0,0},v=V{0,1,0};
        for(int k=0;k<3;k++){
            auto n=k==0?u-v:k==1?u:u+v;
            a.face(p(0,k,s),p(0,k+1,s),p(1,k+1,s),p(1,k,s),body,n);
            if(k==1)window(p(1,k,s),p(1,k+1,s),p(3,k+1,s),p(3,k,s),u,1);
            else{
                a.face(p(1,k,s),p(1,k+1,s),p(3,k+1,s),p(3,k,s),k==0&&!dig?seal:black,n);
                if(lod&&k==2&&(truck||all||broad)){
                    auto l=p(1,k,s),r=p(1,k+1,s);
                    auto h=p(3,k,s),q=p(3,k+1,s);
                    V e=n*.008;
                    a.face(l+(h-l)*.089+e,r+(q-r)*.089+e,q+(r-q)*.070+e,h+(l-h)*.070+e,shade,n);
                }
            }
        }
        if(lod==2){
            auto foot=p(1,2,s)*.29+p(3,2,s)*.71;
            V mirror=foot+V{s*std::min(net?.111:.269,w*.204),.132,.019};
            a.beam(foot-u*.022,mirror,.018,.015,seal,5);
            a.box(mirror+V{-.075,-.032,-.097},mirror+V{.075,.036,.145},seal);
            plate(a,mirror+V{0,-.037,.021},{.061,0,0},{0,0,.098},{133,146,151});
            auto handle=p(1,2,s)+V{s*.065,-.041,-.073};
            auto lower=handle-V{0,.03,std::min(.124,sill-z0-.035)};
            V end=handle+V{0,-.148,.319};
            a.beam(lower,end,.014,.014,truck?f.stripe:f.steel,5);
            for(auto q:{lower,end})a.beam(q,q-u*.11,.013,.013,seal,5);
        }
        // An integral ladder is supported by rails all the way to the deck.
        if(s<0&&c.steps&&lod&&z0>.24){
            double along=y0+.52*d;
            int steps=std::min(5,int((z0-.051)/.244));
            for(double k:{-1.,1.}){
                auto start=V{x0+.057,along+k*.218,z0+.041};
                if(steps)a.beam(start,start+V{-.235,0.,-.244*steps-.045},.025,.027,f.frame,4);
            }
            for(int j=1;j<=steps;++j){
                double z=z0-.244*j;
                double u=x0+.057-.235*j/steps;
                a.box({u-.101,along-.231,z},{u+.084,along+.231,z+.039},f.steel,false);
            }
        }
    }
    for(int k:{0,3}){
        V out{0.,k==0?-1.:1.,0};
        a.face(p(0,k,-1.),p(0,k,1.),p(1,k,1.),p(1,k,-1.),body,out);
        window(p(1,k,-1.),p(1,k,1.),p(3,k,1.),p(3,k,-1.),out,k==3?0:2);
    }
    auto top=rail[3];
    roundBox(a,{x-top.half-.047,top.back-.045,roof-.009},
             {x+top.half+.047,top.nose+(truck?.16:.10),z1},.109,cap,lod,false);
    if(!lod)return;
    for(double s:{-1.,1.}){
        V q{x+.349*w*s,top.nose+(truck?.166:.108),roof+(z1-roof)*.46};
        lamps(a,q,{1,0,0},vertical,{0,1,0},.129,.078,lod);
    }
    if(!net&&!pilot)beacon(a,{x+w*.313,top.back+.175,z1-.01},m,lod);
    if(lod==2){
        double bw=std::min(.341,w*.249);
        roundBox(a,{x-bw,top.back+.116,z1-.009},{x+bw,top.back+d*.358,z1+.044},.042,
                 tone(cap,.916),1,false);
        for(int i=0;i<5;i++){
            auto p=V{x,top.back+.147+i*(.358*d-.184)*.24,z1+.046};
            plate(a,p,{bw*.818,0.,0.},{0,.008,0.},seal);
        }
        if(dig||all){
            double l=.181*d;
            plate(a,{x,top.nose-l-.044,z1+.004},{w*.304,0.,0.},{0,l,0},black);
            plate(a,{x,top.nose-l-.044,z1+.011},{w*.266,0.,0.},{0,l-.031,0},shade);
        }
    }
}

