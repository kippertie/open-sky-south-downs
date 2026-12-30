#pragma once
// A single garment is lofted over each joint. Adjacent cross-sections
// share positions and normals. Sleeves and trouser legs have different
// ease at the outside of the joint and bunch on the inside of a bend.
namespace launchview {
using namespace airside;
struct Tailor {
    Crew& c;
    Clothes kit;
    bool detailed;
    struct Band {double s,w,d,y=0.,gain=1.;};
    struct Panel {
        V p[44][32];
        int count=0,n=0;
        V at(int row,double t)const{
            double j=(t-std::floor(t))*n;
            int i=std::min(n-1,int(j));
            return mix(p[row][i],p[row][(i+1)%n],j-i);
        }
    };
    static double sq(double v){return v*v;}
    void sew(V from,V to,Paint hue,double width=.0016){
        if((to-from).dot(to-from)<.00000025)return;
        c.a.beam(from,to,width,width,hue,4);
    }
    // s runs from shoulder to elbow to wrist (or hip to knee to ankle).
    // Rotate each ring by the minimum required to follow a bending seam.
    void shape(Panel& cloth,const Limb& l,std::initializer_list<Band> cut,
               Paint hue,int around,int part,int sign=1){
        bool body=part==0;
        const V ab=l.joint-l.root,bc=l.end-l.joint;
        const double tight=1.-std::clamp(.5+.5*ab.unit().dot(bc.unit()),0.,1.);
        V side{1,0,0};
        const Band* band=cut.begin();
        const double seed=kit.style*1.39+part*.74+.826*sign;
        const int n=cloth.n=around,rows=cloth.count=int(cut.size());
        float shade[44][32];
        for(int i=0;i<rows;i++){
            const auto& b=band[i];double s=b.s;
            double d=s-1.,absd=std::abs(d);
            double bend=body?0.:ease(.78,1.22,s);
            V axis=mix(ab,bc,bend).unit();
            if(std::abs(axis.dot(side))>.97)side={0,1,0};
            V normal=axis.cross(side).unit();
            side=normal.cross(axis);
            double radius=.20;
            double easeJoint=std::max(0.,radius-absd);
            V mid=l.root+ab*std::min(s,1.)+bc*std::max(0.,d);
            mid=mid+(bc-ab)*(.13*easeJoint*easeJoint/radius)+normal*b.y;
            double tshift=std::clamp(.6-.57*absd,0.,1.);
            double banding=body?std::exp(-sq((s-.28)/.24)):
                          .33+std::exp(-sq((s-1.68)/.237))+.91*std::exp(-sq((s-.95)/.235));
            for(int j=0;j<n;j++){
                double phi=j*2.*airside::pi/n,x=cos(phi),y=sin(phi);
                if(body){
                    // A broad fitted back and a flatter breast panel.
                    x*=1.+.204*y*y;y*=1.+.143*x*x;
                }
                V radial=side*(b.w*x)+normal*(b.d*y);
                // Roll from the neck of the sleeve into the arm. Ease
                // out the narrowing over the elbow and keep the cuff
                // exactly on the original forearm and wrist.
                if(part==1){
                    const double fit=kit.capRadius()/(kit.fitted()?.075:.083);
                    const double easeIn=.81*ease(.18,1.16,s)+.19*ease(1.16,1.68,s);
                    radial=radial*mix(fit,1.,easeIn);
                }
                double inside=radial.unit().dot((bc-ab).unit());
                double squeeze=body?0.:tshift*std::max(0.,inside)*tight;
                double folds=0.,gather=0.,seam=0.;
                if(i&&i+1<rows&&s<(body?.94:1.859)){
                    double tilt=.92*std::sin(2.*phi+seed*.29)+.74*std::cos(phi*3.+s*5.+seed);
                    double waves=std::sin(s*(body?42.:29.)+tilt+seed);
                    double second=std::sin(s*52.+phi*3.-1.85*tilt+seed);
                    // Compression gathers cloth on one side of a bent
                    // joint. Long folds hang across the shoulders and hips.
                    folds=(waves+.34*second)*(.0027*banding+.0034*squeeze)
                         +.0019*std::sin(6.*phi+seed+.7*std::sin(7.*s+phi));
                    gather=.0024*std::sin(phi*3.+seed+4.*s)*(1.+banding);
                    if(body)folds+=.0021*std::cos(9.*phi+.8*std::sin(8.*s));
                    if(j==0||j==n/2)seam=.0012;
                }
                V p=mid+radial+radial.unit()*(folds-seam)+axis*gather;
                if(!body)p=p-radial*(.55*std::max(0.,inside)*tight*std::exp(-sq(d/.28)));
                cloth.p[i][j]=p;
                double occ=b.gain*(1.+std::clamp(9.*folds-31.*seam,-.138,.085)-.08*squeeze);
                if(body){
                    double underArm=.17*std::exp(-sq((s-.72)/.21))*std::pow(std::abs(x),8);
                    double underChin=.19*std::exp(-sq((s-.955)/.17))*std::max(0.,y);
                    occ*=1.-underArm-underChin;
                }
                shade[i][j]=float(occ);
            }
        }
        Crew::Sample line[2][32];
        for(int i=0;i<rows;i++){
            int a=i&1,q=1-a;
            auto prev=cloth.p[std::max(0,i-1)],next=cloth.p[std::min(i+1,rows-1)];
            auto p=cloth.p[i];
            for(int j=0;j<n;j++){
                V u=p[(j+1)%n]-p[(j+n-1)%n],v=next[j]-prev[j];
                V normal=u.cross(v).unit();
                if(normal.dot(normal)<.5)normal=side;
                line[a][j]={p[j],normal,tone(hue,shade[i][j])};
            }
            if(!i)continue;
            for(int j=0;j<n;j++){
                int k=(j+1)%n;
                c.quad(line[q][j],line[q][k],line[a][k],line[a][j]);
            }
        }
    }
    void jacket(const Pose& p){
        Panel panel;
        V hip=p.hip,chest=p.chest,z=(chest-hip).unit();
        Paint jeans=kit.jeans,top=kit.fleece,trim=tone(top,.51);
        bool fit=kit.fitted();
        double waist=fit?.136:.157,shoulder=fit?.169:.183,ch=fit?.011:0.;
        // Crotch, waistband, and the heavier knit hem over it.
        c.form(hip,chest,{{-.22,.055,.047,jeans},{-.16,.124,.085,tone(jeans,.86)},
            {-.082,.162,.121,jeans},{.029,.169,.131,jeans},{.119,.155,.125,tone(jeans,.78)},
            {.169,.149,.11,trim}}, {1,0,0},detailed?22:14);
        Limb spine{hip,chest,chest+chest-hip,{},{}};
        shape(panel,spine,{
            {.031,.154,.122,0.,.61},{.048,.169,.133,0.,.72},{.083,.171,.135,0.,.77},
            {.113,.171,.134,0.,.75},{.122,.172,.137},{.139,.178,.142},
            {.169,.181,.141},{.206,.173,.136},{.231,.167,.13,.001,.88},
            {.259,.168,.136,.002},{.302,waist+.006,.131,.004},
            {.341,waist+.003,.124,.004},{.38,waist,.121,.004},
            {.414,waist+.002,.123,.002},{.46,waist+.008,.127},
            {.5,waist+.009,.126},{.54,waist+.016,.127+ch},
            {.579,shoulder-.012,.131+ch},{.627,shoulder-.005,.133+ch},
            {.67,shoulder+.001,.134+ch},{.706,shoulder+.006,.132+ch},
            {.747,shoulder+.008,.129},{.782,shoulder+.011,.128},{.824,shoulder+.013,.127,-.005},
            {.869,shoulder+.019,.122,-.008},{.91,shoulder+.014,.113,-.007},
            {.936,shoulder+.009,.105,-.009},{.966,shoulder-.002,.096,-.009},
            {1.,.137,.086,-.006},{1.027,.102,.082,0.,.82},{1.043,.071,.062,0.,.64}
        },top,detailed?28:16,0);
        // Collar sides stand away from the neck at the front.
        auto n=p.neck;
        V axis=(n-chest).unit();
        if(kit.zip()){
            c.form(chest-axis*.021,n,{{0.,.105,.092,top},{.28,.099,.086,top},{.67,.096,.084,top},
                 {.83,.095,.083,tone(top,1.07)},{.875,.094,.081,trim},{.92,.089,.076,trim},
                 {.81,.079,.065,tone(trim,.73)}},{1.,0.,0.},detailed?24:14);
            for(int i=2;i<29;++i){
                auto from=panel.at(i-1,.25),to=panel.at(i,.25);
                sew(from,to,trim,.0031);
                if(detailed)for(double k:{-1.,1.}){
                    V dx{k*.0044,.0007,0.};
                    sew(from+dx,to+dx,tone(top,.76),.00086);
                }
            }
            auto end=panel.at(28,.25)+V{0.,.004,0.};
            c.a.beam(end,end-z*.013,.0042,.0036,steel,6,true);
            c.a.beam(end-z*.012,end-z*.034,.0021,.0023,ink,5,true);
            if(detailed){
                V l=panel.at(18,.162),r=panel.at(19,.23);
                sew(l,r,tone(top,.49),.0034);
                sew(l+z*.005,r+z*.005,tone(top,1.14),.0013);
                c.a.beam(l,l-z*.017,.0026,.0024,steel,5,true);
            }
        }else{
            c.form(chest-axis*.014,n,{{0.,.102,.088,top},{.39,.086,.077,trim},
                {.47,.075,.068,tone(top,.82)},{.498,.071,.064,trim}},{1.,0.,0.},16);
        }
        if(!detailed)return;
        // Pocket openings and two rows of stitching along the raglan seam.
        for(double k:{-1.,1.}){
            auto start=panel.at(6,.25+k*.157);
            for(int i=7;i<=14;i++){
                auto at=panel.at(i,.25+k*(.157-.006*(i-6)));
                sew(start,at,trim,.0036);
                sew(start+z*.005,at+z*.005,tone(top,1.045),.0013);
                start=at;
            }
            for(int j=24;j<29;j++){
                auto at=[&](int i){return panel.at(i,.25+k*(.169-.012*(i-24)));};
                sew(at(j),at(j+1),tone(top,.74),.0018);
            }
        }
    }
    void sleeve(const Limb& l,int side){
        Panel panel;
        Paint top=kit.fleece,trim=tone(top,.73);
        double w=kit.fitted()?.075:.083;
        shape(panel,l,{
            {-.185,.014,.024},{-.149,.048,.051},{-.08,.068,.071},{.014,w,.086},
            {.128,w,.084},{.223,w-.004,.078},{.344,.071,.073},{.442,.069,.072},
            {.502,.069,.071},{.585,.066,.071},{.67,.065,.069},{.757,.065,.068},
            {.81,.064,.066},{.868,.063,.064},{.947,.061,.065},{1.,.062,.066},
            {1.054,.063,.065},{1.111,.065,.067},{1.168,.064,.068},{1.22,.064,.068},
            {1.282,.063,.065},{1.34,.061,.065},{1.397,.06,.063},{1.45,.059,.059},
            {1.532,.054,.057},{1.618,.052,.052},{1.68,.049,.05},{1.723,.051,.051},
            {1.775,.052,.049},{1.813,.048,.046},{1.831,.041,.042,0.,.76},
            {1.846,.043,.042,0.,.8},{1.944,.042,.039,0.,.76},{1.951,.041,.038,0.,.66}
        },top,detailed?16:10,1,side);
        V dir=(l.end-l.joint).unit();
        V a=l.end-dir*.033;
        c.form(a,l.end,{{0.,.036,.034,trim},{.51,.034,.032,tone(c.complexion(),.66)},
                        {1.07,.032,.03,tone(c.complexion(),.9)}},{1,0,0},12);
        if(detailed)for(int i=6;i<28;i++){
            double offset=side>0?0.:.5;
            sew(panel.at(i,offset),panel.at(i+1,offset),tone(top,.78),.0013);
        }
    }
    void shoes(const Limb& leg,int side){
        V ankle=leg.end;
        Frame boot{ankle,.115*side,-leg.toe};
        V heel=boot.at(0.,-.062,-.026),toe=boot.at(0.,.172,-.039);
        const Paint main=kit.fitted()?Paint{93,92,89}:Paint{48,50,54};
        const Paint gum{141,138,127},edge{176,174,161},sole{66,67,65};
        c.form(heel,toe,{{-.096,.028,.038,main},{-.049,.048,.047,main},{.082,.051,.057,main},
              {.291,.055,.064,main},{.409,.056,.05,main},{.576,.054,.042,main},
              {.739,.057,.036,main},{.875,.056,.032,tone(main,.8)},
              {.986,.046,.024,main},{1.05,.021,.017,main},{1.067,.003,.004,main}},boot.r,14);
        V base=boot.at(0.,-.067,-.069),end=boot.at(0.,.183,-.064);
        c.form(base,end,{{-.077,.022,.014,gum},{-.056,.046,.018,gum},{.1,.053,.017,gum},
             {.37,.056,.014,edge},{.516,.055,.013,edge},{.758,.061,.015,edge},
             {.906,.054,.014,gum},{1.02,.035,.011,gum},{1.038,.006,.007,gum}},boot.r,12);
        if(!detailed)return;
        for(int i=0;i<5;i++){
            double y=.009+.017*i,z=.043-.0046*i;
            for(double k:{-1.,1.}){
                V start=boot.at(k*.038,y,z-.023),tip=boot.at(-k*.003,y+.011,z);
                c.a.beam(start,tip,.0028,.0021,tone(edge,.66),5);
                c.a.beam(boot.at(k*.043,y,z-.028),start,.0058,.0054,sole,6,true);
            }
        }
        for(double k:{-1.,1.}){
            V at=boot.at(.054*k,.04,-.04);
            sew(boot.at(.046*k,-.049,-.008),at,tone(main,1.57),.0031);
            sew(at,boot.at(.056*k,.113,-.022),tone(main,1.49),.0031);
            sew(boot.at(.057*k,.085,-.068),boot.at(.057*k,.139,-.067),sole,.0042);
        }
    }
    void jeans(const Limb& l,int side){
        Panel cloth;
        auto colour=kit.jeans;
        double calf=kit.fitted()?.054:.061;
        shape(cloth,l,{
            {-.126,.064,.077},{-.048,.088,.112},{.022,.097,.121},{.105,.101,.116},
            {.171,.096,.107},{.232,.093,.105},{.31,.09,.099},{.389,.087,.096},
            {.507,.081,.09},{.62,.079,.085},{.707,.077,.081},{.773,.076,.08},
            {.842,.073,.078},{.903,.071,.076},{.961,.071,.074},{1.,.070,.074},
            {1.059,.069,.072},{1.126,.069,.076},{1.218,.069,.079},{1.311,.068,.076},
            {1.41,.067,.073},{1.54,.064,.069},{1.642,.062,.068},{1.693,calf,.063},
            {1.737,calf+.002,.068},{1.794,calf,.06},{1.833,calf,.063},
            {1.874,calf+.001,.06},{1.918,calf-.003,.058},{1.948,calf,.059},
            {1.985,calf,.058,0.,.83},{2.002,calf-.002,.057,0.,.74}
        },colour,detailed?16:10,2,side);
        if(detailed){
            double seam=side>0?0.:.5;
            for(int i=3;i<31;i++){
                sew(cloth.at(i,seam),cloth.at(i+1,seam),tone(colour,.65),.0023);
                sew(cloth.at(i,seam+.011),cloth.at(i+1,seam+.011),tone(colour,1.19),.001);
            }
            double s=seam-side*.029;
            for(int i=3;i<7;i++){
                auto at=[&](int k){return cloth.at(k,s-side*.017*(7-k));};
                sew(at(i),at(i+1),tone(colour,.54),.0037);
            }
        }
        shoes(l,side);
    }
};
}
