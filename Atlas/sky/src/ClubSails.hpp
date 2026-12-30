// Small sailplanes for the grid and local traffic. Included inside airside.
// Aerodynamic subdivision stops when the part is smaller than a pixel.
namespace clubglider {
using S=Shape::Section;
inline void shell(Shape a,int detail,Paint mark,bool gear,bool two,bool trainer,bool school){
    const int n=detail>1?20:detail?10:6;
    const double b=two?.78:0;
    S form[]={
        {-4.76,.15,0,0},{-4.57,.113,.046,.065},{-4.37,.092,.056,.081},
        {-2.51,.035,.092,.134},{-1.46,.018,.138,.17},{-.73,.013,.219,.263},
        {-.269,.009,.281,.322},{.15,.012,.318,.371},{.426,.015,.332,.401},
        {.67,.016,.336,.422},{.963,.016,.336,.432},{1.22+.49*b,.007,.323,.413},
        {1.541+b,-.016,.285,.357},{1.771+b,-.039,.241,.291},{1.91+b,-.05,.204,.248},
        {2.112+b,-.078,.154,.182},{2.274+b,-.102,.112,.125},
        {2.367+b,-.115,.077,.084},{2.410+b,-.119,.042,.046},{2.425+b,-.12,0,0}
    };
    if(trainer){
        // Wider, deeper tandem with a single continuous belly below the rail.
        form[0].y=-4.93;form[1]={-4.704,.129,.053,.08};form[2]={-4.46,.118,.077,.119};
        form[3]={-2.51,.095,.13,.16};form[4]={-1.46,.076,.191,.201};
        form[5]={-.73,.065,.266,.289};form[6]={-.269,.056,.324,.357};
        form[7]={.15,.053,.353,.402};form[8]={.426,.059,.364,.44};
        form[9]={.65,.059,.369,.465};form[10]={1.057,.059,.371,.485};
        form[11]={1.61,.046,.367,.479};form[12]={2.13,.016,.347,.439};
        form[13]={2.489,-.027,.306,.361};form[14]={2.79,-.064,.255,.282};
        form[15]={3.033,-.079,.205,.223};form[16]={3.185,-.091,.162,.169};
        form[17]={3.30,-.109,.119,.119};form[18]={3.388,-.125,.058,.062};
        form[19]={3.409,-.132,0.,0.};
    }
    int left=0;
    for(int i=0;i<19;){
        int j=i+1;
        if(!detail){
            switch(i){case 0:case 3:case 5:case 7:case 9:case 12:case 17:j=i+2;break;case 14:j=17;break;}
        }else if(detail==1&&(i==0||i==3||i==5||i==7||i==9||i==12||i==15||i==17))j=i+2;
        a.loft(form[i],form[j],n,[&](double h,double side){
            if(i>=9&&i<14&&h>.08)return a.acrylic(tone(glass,.84+.49*h+.07*side));
            if(school)return i>=17||((i<9||i>=14)&&h>-.27&&h<.05)?mark:snow;
            if(trainer)return (h>.07&&h<.34&&i<9)?snow:mark;
            if(i>=15)return mark;
            return i>4&&h<0.&&h>-.31?mark:snow;
        },i?form+left:nullptr,j<19?form+j+1:nullptr);
        left=i;i=j;
    }
    if(a.parkedCanopy)standby::cabin(a,two);
    else if(a.glazing)gliderCabin(a,two);
    if(!detail)return;
    for(int j:{9,11,14})if(j!=11||two)a.hoop(form[j],snow,j==11?.043:.023,detail==2?12:6);
    if(detail<2)return;
    for(double s:{-1.,1.}){
        auto rail=[&](int k){S u=form[k];return V{s*(u.rx+.003),u.y,u.z};};
        for(int j=9;j<14;++j){
            V l=rail(j),r=rail(j+1);
            a.beam(l,r,.012,.012,cream,6);
            a.beam(l+V{0.,0.,.012},r+V{0.,0.,.012},.004,.004,ink,4);
        }
        if(s>0)continue;
        // Sliding clear-vision vent follows the actual curvature of the hood.
        auto vent=[&](double y,double angle){
            int j=9;while(form[j+1].y<y)++j;
            double t=(y-form[j].y)/(form[j+1].y-form[j].y);
            return Shape::ring(form[j],pi-angle)*(1.-t)+Shape::ring(form[j+1],pi-angle)*t+V{-.004,0.,.003};
        };
        double front=two?1.189:1.284,back=front-.284;
        for(double y:{back,front})for(double t:{.113,.235})a.beam(vent(y,t),vent(y,t+.122),.004,.004,light,4);
        for(double t:{.113,.357})a.beam(vent(back,t),vent(front,t),.004,.004,light,4);
    }
    V nose{0.,form[19].y,form[19].z};
    a.beam(nose-V{0,.018,0},nose+V{0,.009,0},.035,.017,rubber,8,true);
    // Boom-mounted total energy probe. Its root follows the two boom profiles.
    double z=trainer?.237:.159;
    a.beam({0.,-2.632,z},{0.,-2.641,z+.366},.008,.005,steel,5);
    a.beam({0.,-2.641,z+.366},{0.,-2.555,z+.411},.005,.004,ink,5);
    if(gear){
        for(double r:{1.,-1.}){
            a.beam({r*.042,-4.43,.061},{r*.036,-4.462,-.077},.034,.017,light,6);
            a.beam({r*.067,.022,-.271},{r*.063,.125,-.427},.069,.029,light,7);
        }
        if(trainer){
            // The small nose roller sits clear of the ground when resting on the tail.
            a.beam({0,2.54,-.313},{0,2.91,-.322},.067,.061,mark,8,true);
            a.wheel({0,2.778,-.363},.079,.034,8);
        }
    }else{
        a.beam({0,-.141,-.323},{0,.348,-.361},.007,.006,trim,4);
        a.beam({0.,-4.482,.053},{0.,-4.458,-.021},.026,.017,steel,5);
        a.wheel({0.,-4.458,-.008},.059,.019,8);
    }
}

inline void empennage(Shape a,int level,double s,Paint mark,bool trainer,bool school){
    Paint base=trainer&&!school?mark:snow,other=trainer&&!school?snow:mark;
    if(!level){
        a.face({s*.041,-3.47,.167},{s*.034,-4.036,1.166},{s*.012,-4.57,1.21},{s*.015,-4.71,.023},base,{s,0,0});
        a.face({s*.006,-3.976,1.151},{s*1.432,-4.183,1.148},{s*1.471,-4.501,1.148},{s*.008,-4.556,1.15},snow,{0,0,1});
        return;
    }
    struct Rib{double z,le,axis,te,w;};
    constexpr Rib ribs[]={
        {.058,-3.218,-4.366,-4.689,.059},{.151,-3.445,-4.37,-4.71,.066},
        {.247,-3.582,-4.367,-4.707,.06},{.731,-3.864,-4.355,-4.631,.045},
        {.918,-3.946,-4.35,-4.605,.041},{1.05,-4.003,-4.348,-4.583,.036},
        {1.137,-4.043,-4.345,-4.563,.033},{1.188,-4.086,-4.344,-4.542,.025}
    };
    auto v=[&](int i,int k,double side){
        auto r=ribs[i];
        constexpr double w[]={0.,.747,1.,.644,.57,.148};
        double y=k==0?r.le:k==1?r.le+.13*(r.axis-r.le):k==2?r.le+.46*(r.axis-r.le):
                 k==3?r.axis+.006:k==4?r.axis-.005:r.te;
        return V{side*w[k]*r.w,y,r.z};
    };
    for(int i=0;i<7;){
        int next=level<2&&(i==0||i==5)?i+2:i+1;
        for(int k=0;k<5;){
            int j=level<2&&(k==0||k==3)?k+2:k+1;
            Paint c=k==3&&j==4?trim:i==4?other:base;
            a.face(v(i,k,s),v(i,j,s),v(next,j,s),v(next,k,s),c,{s,0,0});
            k=j;
        }
        if(s>0&&level>1)a.face(v(i,5,-1),v(i,5,1),v(next,5,1),v(next,5,-1),base,{0,-1,0});
        i=next;
    }
    if(s>0&&level>1){
        a.tri(v(7,0,1),v(7,1,1),v(7,1,-1),base,{0,0,1});
        for(int k=1;k<5;k++)a.face(v(7,k,1),v(7,k+1,1),v(7,k+1,-1),v(7,k,-1),base,{0,0,1});
    }
    // Thin symmetric stabiliser, elevator seal and rounded tip.
    struct Plane{double x,le,c;};
    constexpr Plane t[]={{0.,-3.932,.672},{.24,-3.981,.606},{1.339,-4.138,.38},
                          {1.441,-4.176,.327},{1.47,-4.213,.257}};
    constexpr double u[]={0,.078,.324,.687,.713,1.,.713,.687,.324,.078,0.};
    constexpr double z[]={0,.036,.049,.028,.026,0.,-.026,-.028,-.049,-.036,0.};
    auto p=[&](int i,int j){
        auto r=t[i];return V{s*r.x,r.le-r.c*u[j],1.157+z[j]*r.c};
    };
    if(level<2){
        for(double side:{-1.,1.}){
            int k=side>0?2:8;
            a.face(p(0,0),p(4,0),p(4,k),p(0,k),snow,{0,0,side});
            a.face(p(0,k),p(4,k),p(4,5),p(0,5),snow,{0,0,side});
        }
    }else for(int i=0;i<4;i++)for(int j=0;j<10;j++){
        Paint c=j==3||j==6?trim:trainer&&i>=3?mark:snow;
        a.face(p(i,j),p(i+1,j),p(i+1,j+1),p(i,j+1),c,{0,0,j<5?1.:-1.});
        if(i==3)a.tri({s*1.48,-4.322,1.157},p(4,j),p(4,j+1),c,{s,0,0});
    }
}
template<class Location> void fitting(Shape a,double s,Location at,int i,bool trainer){
    // Stowed brake cover lies flush between two samples of the upper skin.
    if(!i||(trainer&&i==1)){
        auto p=[&](double x,double c){
            double z=.074-(c-.362)*(.013/.188)+.0026;
            return at(i,c,z)*(1.-x)+at(i+1,c,z)*x;
        };
        const double start=i?0.:.381,end=i?.128:trainer?1.:.895;
        for(auto strip:{.418,.478})a.face(p(start,strip),p(end,strip),p(end,strip+.009),p(start,strip+.009),trim,{0,0,1});
        a.face(p(start,.427),p(end,.427),p(end,.478),p(start,.478),light,{0,0,1});
    }
    if(i==0){
        auto root=[&](double chord,double h){
            V q=at(0,chord,h);q.x=s*(trainer?.354:.313);return q;
        };
        V first=root(.073,.041),mid=root(.34,.076),back=root(.79,.028);
        a.beam(first,mid,.022,.027,cream,6);
        a.beam(mid,back,.027,.014,cream,6);
        a.beam(back,root(.98,.004),.014,.004,cream,5);
    }else if(i==2||i==3){
        a.beam(at(i,.78,.032),at(i,1.,.004),.005,.004,trim,4);
    }
}
} // namespace clubglider

