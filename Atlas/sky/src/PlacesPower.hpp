// Included inside equipment. Machine engine covers are built in sections.
// Vary the cooling position and cover profile separately from the cab.
struct Hood { double y,w,base,top; };
template<size_t N>
inline void bonnet(Shape& a,const Hood (&body)[N],const Finish& f,int lod,bool coolerAtBack,
                   bool ducts=true){
    Colour trim=tone(f.guard,.727);
    auto p=[&](int row,int j,double s){
        auto b=body[row];
        double h=b.top-b.base;
        constexpr double w[]={.887,.988,1.,.936,.775,0.};
        constexpr double z[]={0.,.077,.812,.942,.989,1.};
        return V{s*w[j]*b.w,b.y,b.base+z[j]*h};
    };
    for(double side:{-1.,1.}){
        V normal{side,0,0};
        for(int i=0;i<int(N)-1;++i){
            for(int j=0;j<5;){
                int k=!lod?(j==0?2:5):j+1;
                V n=normal+vertical*(j<1?-.718:j==1?0.:j==2?.58:1.);
                if(j>3)n=vertical;
                Colour color=!j&&lod?trim:j==1?f.body:tone(f.body,1.02);
                a.face(p(i,j,side),p(i+1,j,side),p(i+1,k,side),p(i,k,side),color,n);
                j=k;
            }
        }
        if(lod&&ducts){
            for(int i=0;i<int(N)-1;++i){
                auto b=body[i],q=body[i+1];
                if(std::abs(q.y-b.y)<.295)continue;
                auto at=[&](double u,double v,double margin=.012){
                    V r=p(i,1,side)*(1.-v)+p(i,2,side)*v;
                    V s=p(i+1,1,side)*(1.-v)+p(i+1,2,side)*v;
                    return r+(s-r)*u+normal*margin;
                };
                auto panel=[&](double l,double r,double bot,double top,Colour dye,double margin=.012){
                    a.face(at(l,bot,margin),at(r,bot,margin),at(r,top,margin),at(l,top,margin),dye,normal);
                };
                double A=.044,B=.954;
                panel(A,B,.115,.906,trim);
                if(lod>1){
                    int n=std::clamp(int((q.y-b.y)*10.),4,21);
                    for(int c=1;c<n;c++){
                        double x=A+c*(B-A)/n;
                        panel(x-.157/n,x+.157/n,.157,.893,tone(f.steel,.641),.019);
                    }
                    panel(.031,.053,.071,.937,tone(f.body,.959),.022);
                    panel(.955,.978,.071,.937,tone(f.body,.959),.022);
                }
            }
        }
    }
    for(int i:{0,int(N)-1}){
        V outside{0.,(i?1.:-1.),0.};
        bool open=coolerAtBack?i==0:i>0;
        for(int j=0;j<4;j++){
            a.face(p(i,j,-1),p(i,j,1),p(i,j+1,1),p(i,j+1,-1),open&&j==1?trim:f.body,outside);
        }
        a.tri(p(i,4,-1),p(i,4,1),p(i,5,1),f.body,outside);
        if(open&&lod){
            auto b=body[i];double h=b.top-b.base;
            V at{0,b.y+.013*outside.y,b.base+.443*h};
            louvers(a,at,{1,0,0},vertical,outside,f,lod==2?10:5,b.w*1.45,h*.633);
            if(lod>1)for(double s:{-1.,1.}){
                V q=at+V{s*b.w*.651,.033*outside.y,0};
                plate(a,q,{.015,0,0},vertical*(h*.317),f.frame);
            }
        }
    }
}
inline void exhaust(Shape& a,V p,double length,double r,const Finish& f,int lod){
    if(!lod)return;
    V end=p+vertical*length;
    Colour black=tone(f.soot,.631);
    a.beam(p,end,r,r*.92,black,lod>1?8:5);
    if(lod>1){
        a.beam(p,p+vertical*(length*.613),r*1.52,r*1.52,f.steel,8,true);
        for(double t:{.123,.528}){
            V q=p+vertical*(length*t);
            a.beam(q,q+vertical*.023,r*1.59,r*1.59,f.guard,8);
        }
    }
    V tip=end+V{0,-1.64*r,.81*r};
    a.beam(end,tip,.933*r,.887*r,black,lod==2?9:5,true);
    if(lod==2)a.beam(tip,tip+V{0,-.009,.004},r*.781,r*.74,tone(black,.47),8,true);
}
inline void serviceLadder(Shape& a,V foot,V top,V across,int steps,const Finish& f,int lod){
    if(!lod)return;
    for(double s:{-1.,1.}){
        V p=foot+across*s,q=top+across*s;
        a.beam(p,q,.037,.031,f.frame,5);
        if(lod==2)a.beam(q,q+vertical*.54,.027,.025,f.stripe,5);
    }
    for(int i=1;i<=steps;i++){
        V point=foot+(top-foot)*(double(i)/steps);
        a.beam(point-across,point+across,.045,.045,i==steps?f.stripe:f.steel,4);
    }
}
inline void grille(Shape& a,V centre,double width,double h,const Finish& f,int lod){
    V right{1,0,0},u{0.,0.,1.},front{0,1,0};
    double w=width*.5;
    plate(a,centre,right*w,u*(h*.5),tone(f.soot,.53));
    if(!lod)return;
    for(double s:{-1.,1.}){
        V q=centre+u*(s*.501*h);
        a.beam(q-right*w,q+right*w,.031,.031,f.guard,4);
    }
    int count=lod==2?14:6;
    for(int i=1;i<count;++i)plate(a,centre+u*((double(i)/count-.5)*h)+front*.014,
                right*(w*.981),u*(h*.163/count),tone(f.steel,.68));
    if(lod==2){
        for(double k:{-.82,0.,.82})plate(a,centre+right*(k*w)+front*.021,right*.023,u*(h*.5),f.frame);
        plate(a,centre+front*.026+u*(.21*h),right*(w*.23),u*(h*.048),tone(f.steel,1.09));
    }
}

