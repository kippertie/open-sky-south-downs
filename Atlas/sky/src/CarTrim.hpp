// Fascia coordinates. The optical unit runs from the centre panel over
// the corner onto the wing. Width is relative to the width of the end,
// then measured in half-body widths past the actual return.
V facingAt(double sign,double y,double v,double offset=0.)const{
    double s=std::copysign(1.,y);
    double u=std::abs(y);
    if(u>1.){
        double x=(sign>0.?toe:base)-sign*(u-1.)*w;
        return flank(s,x,mix(chine,belt(x),v),offset);
    }
    double lateral=curve((u-.65)/.35);
    V p=endPanel(sign,y,v,offset*(1.-lateral));
    p.y+=s*offset*lateral;
    return p;
}
// Front or rear trim, projected along the actual curvature. The width
// across the bottom and top of each insert can differ.
void inset(double sign,double left,double right,double lowLeft,double lowRight,
           double leftTop,double rightTop,double highLeft,double highRight,
           double lift,P c,float k=paint,int n=4,int h=1){
    double mid=.25*(left+right+leftTop+rightTop);
    V view{sign,mid*.88,0.};
    auto panelAt=[&](double y,double v){return facingAt(sign,y,v,lift);};
    ribbon(panelAt,left,lowLeft,right,lowRight,rightTop,highRight,leftTop,highLeft,
           fine()?n:std::min(3,n),fine()?h:1,view.unit(),c,k);
}
void moulding(double sign,double left,double right,double z,double high,
              double offset,P c,float k=paint,int n=4){
    inset(sign,left,right,z,z,left,right,high,high,offset,c,k,n);
}
void scoop(double width,double upper,double low,double high,double cut,double slope,P frame,
           int slats=0,bool upright=false){
    // The lower grille typically curves or tapers at the outer corners.
    auto form=[&](double u,double v,double trim,double depth){
        double y=u*2.-1.,outside=std::pow(y,6.);
        double reach=mix(width,upper,v)+trim;
        double z=mix(low+cut*outside-trim,high-.49*cut*outside+trim,v);
        return facingAt(1.,y*reach,z+y*y*slope,depth);
    };
    if(fine()&&frame.x!=vent.x){
        skin([&](double u,double v){return form(u,v,.019,.009);},8,2,{1,0,0},frame,steel);
    }
    skin([&](double u,double v){return form(u,v,.0,.016);},fine()?8:4,fine()?2:1,
         {1,0,0},vent,blacktop);
    if(!fine())return;
    for(int i=0;i<slats;i++){
        double t=(i+1.)/(slats+1.);
        if(upright){
            double h=.0055/std::max(.21,std::min(width,upper));
            skin([&](double u,double v){return form(t+(u-.5)*h,mix(.092,.927,v),0.,.023);},
                 1,2,{1,0,0},slate,steel);
        }else{
            double h=.015/(high-low);
            skin([&](double u,double v){return form(.014+u*.972,t+(v-.5)*h,0.,.026);},
                 6,1,{1,0,0},bump,steel);
        }
    }
}
void optics(double sign,double root,double innerLow,double innerHigh,
            double rimLow,double rimHigh,double end,double lift,double arch=0.){
    bool f=sign>0;
    bool old=a.cut.face==Design::Square||a.cut.face==Design::Work;
    bool split=a.cut.face==Design::Split;
    bool flush=a.cut.face==Design::Stream||a.cut.face==Design::Visor||a.cut.face==Design::Slit;
    double wing=f?std::max(.006,toe-ax-this->arch-.019):std::max(.006,-ax-this->arch-base-.016);
    double outer=std::min(end,1.+wing/w);
    for(double s:{1.,-1.}){
        // Armature, optical glass and reflector are separate surfaces
        // but share their angular break at the same outboard station.
        auto at=[&](double u,double v,double d){
            double edge=mix(root,outer,u);
            double t=clamp01((edge-root)/(.937-root));
            double q=clamp01((edge-.935)/(outer-.935));
            double endFall=1.-curve(.722*q+.194);
            double lower=mix(innerLow,rimLow,t)-arch*t*(1.-t)*4.;
            if(split&&f)lower+=.061*std::max(0.,1.-std::abs(t-.291)*6.2);
            double upper=mix(innerHigh,rimHigh,t)+.014*t*(1.-t)*4.;
            double k=.5*(lower+upper)+lift*q;
            double z=std::min(.992,k+(v-.5)*(upper-lower)*endFall);
            return facingAt(sign,s*(edge+(v-.5)*(1.-u)*(f?.022:-.058)),z,d);
        };
        auto part=[&](double u0,double v0,double u1,double v1,double d,P c,float mat,int n,int m=1){
            auto sample=[&](double u,double v){return at(mix(u0,u1,u),mix(v0,v1,v),d);};
            skin(sample,n,m,V{sign*.8,s*.68,.0}.unit(),c,mat);
        };
        if(!fine()){
            part(0.,0.,1.,1.,.016,f?P{157,167,167}:red,f?glass:lens,4);
            part(.012,f?.76:.16,.918,f?.915:.41,.026,f?enamel:cherry,lens,3);
            continue;
        }
        double corner=std::min(.964,(.992-root)/(outer-root));
        P trim=f?(old?rail:rubber):P{95,19,20};
        part(0.,0.,1.,1.,.011,trim,f?steel:lens,9,2);
        part(.017,.071,.958,.908,.018,
             f?(old?P{131,147,153}:flush?P{52,63,67}:P{74,89,97}):P{157,32,31},f?glass:lens,9,2);
        if(f){
            // Two hooded reflectors in a recessed housing. Thin daytime
            // light along an edge, a smoked outboard indicator at rest.
            if(!flush){
                for(int i=0;i<2;i++){
                    double left=corner*(.058+i*.328),right=left+corner*.289;
                    part(left,.212,right,.741,.022,inkBlack(),glass,3);
                    part(left+.017,.244,right-.019,.584,.027,i?tin:rail,steel,3);
                    part(left+.017,.502,right-.019,.543,.03,aluminium,lens,2);
                }
            }
            double base=a.cut.face==Design::Vee||flush?.686:.117;
            part(.061,base,.897,base+(flush?.187:.126),.031,P{224,228,216},lens,8);
            if(split||a.cut.face==Design::Shield)
                part(.035,.169,.063,.648,.033,enamel,lens,1);
            part(corner*.79,.313,std::min(.94,corner*.945),.609,.029,P{170,152,111},lens,2);
            if(!old)part(.011,.875,.847,.968,.023,seal,blacktop,8);
        }else{
            bool reverse=old||a.cut.face==Design::Swept||a.cut.face==Design::Loop;
            double line=reverse?.423:.144;
            part(.054,line,.642,line+.168,.027,reverse?P{186,175,150}:P{116,29,30},lens,6);
            part(.022,.701,.955,.873,.028,cherry,lens,8);
            part(.397,.136,.91,.27,.029,P{208,33,24},lens,6);
            part(.677,.252,.755,.744,.027,red,lens,2);
            if(!reverse)part(.065,.358,.323,.503,.028,P{191,192,176},lens,3);
        }
    }
}
static constexpr P inkBlack(){return {24,32,37};}
void platePanel(double sign,double z,double mid=0.){
    const double h=.053/(belt(sign>0?toe:base)-chine);
    const double k=.253/width(sign>0?toe:base,z);
    const bool f=sign>0;
    // A stiff, flat plate on the carrier. Hint at two groups of
    // characters in dark paint. These deliberately incomplete strokes
    // avoid copying or issuing a registration number.
    double x=endPanel(sign,mid,z).x;
    double w=std::abs(k*width(f?toe:base,z));
    auto at=[&](double u,double v,double d){
        V p=endPanel(sign,mid,z+h*v);
        return V{x+sign*d,mid+sign*w*u,p.z};
    };
    auto tile=[&](double x0,double y0,double x1,double y1,double d,P c){
        polygon(at(x0,y0,d),at(x1,y0,d),at(x1,y1,d),at(x0,y1,d),c,paint);
    };
    double depth=.035;
    tile(-1.047,-1.112,1.047,1.112,depth,rubber);
    tile(-1.,-1.,1.,1.,depth+.004,f?enamel:plate);
    if(!fine())return;
    for(int i=0;i<7;i++){
        double x=(i-3)*.241+(i>=4?.087:.0);
        unsigned bit=unsigned(i*3+a.fascia+int(a.length*100))%7;
        auto stroke=[&](double a,double b,double c,double e){
            tile(x+.168*(a-.5),1.34*b-.67,x+.168*(c-.5),1.34*e-.67,depth+.006,soot);
        };
        if(bit!=1)stroke(.0,.028,.221,bit==2?.684:1.);
        if(bit!=6)stroke(.769,bit==5?.365:.0,.989,.898);
        if(bit!=0)stroke(.137,.808,.865,1.);
        if(bit!=1&&bit!=5)stroke(.093,.395,.939,.531);
        if(bit%2)stroke(.15,.0,.881,.146);
    }
    if(!retro)tile(-.984,-.951,-.867,.952,depth+.006,navy);
}
