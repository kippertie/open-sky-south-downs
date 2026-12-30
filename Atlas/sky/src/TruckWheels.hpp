// Turn a steel rim inside a rounded tyre. A steering hub stands proud of
// the wheel. Drive wheels have a dished centre and an inboard twin.
void commercialWheel(const Axle& a,bool steer=false,double wall=0.){
    const int facets=quality(6,8,12,16);
    const double r=a.r,seat=r<.39?.211:r<.46?.253:.293;
    constexpr P asphalt{23,26,29},silver{184,186,182},oxide{91,96,96};
    for(double sign:{-1.,1.}){
        auto at=[&](double t,double radius,double off){
            return V{a.x+std::sin(t)*radius,sign*(a.face+off),r-std::cos(t)*radius};
        };
        auto disk=[&](double radius,double y,P c,float m,int n){
            V v=at(0.,radius,y);if(sign>0)n=-n;
            for(int k=1;k<std::abs(n)-1;k++)
                tri(v,at(2.*M_PI*k/n,radius,y),at(2.*M_PI*(k+1)/n,radius,y),c,m);
        };
        if(!lod){
            // The furthest bodies are closed solids. Keep the wheel as
            // a six-sided patch on the outside of the wall at this scale.
            const double face=std::max(.0,wall+.012-a.face);
            disk(r,face,tyre,blacktop,6);
            if(steer||a.twin)polygon(at(-.707,r,face),at(.707,r,face),
                                at(.707,r,-a.tread),at(-.707,r,-a.tread),tyre,blacktop);
            continue;
        }
        // Only the visible lower tread is needed on smaller versions.
        auto bandAt=[&](double ra,double ya,double rb,double yb,P c,float material,
                      bool all=true,int slices=0){
            auto n=slices?slices:facets;
            const double step=2.*M_PI/n;
            for(int i=0;i<n;i++){
                if(!all&&i>=n/4+1&&i<n-(n/4+1))continue;
                double t=step*i,u=step*(i+1);
                if(sign<0)std::swap(t,u);
                polygon(at(t,ra,ya),at(t,rb,yb),at(u,rb,yb),at(u,ra,ya),c,material);
            }
        };
        if(lod==1){
            disk(r,.0,tyre,blacktop,8);
            disk(seat,.008,rail,steel,8);
            bandAt(r,-a.tread,r,-.006,tyre,blacktop,false);
            continue;
        }
        double depth=a.tread;
        auto bevel=[&](double t,double v){
            double theta=t*2.*M_PI;
            double rad=v*M_PI*.5;
            V q=at(theta,r-.035+.035*std::cos(rad),-.045+.045*std::sin(rad));
            V N{std::sin(theta)*std::cos(rad),sign*std::sin(rad),-std::cos(theta)*std::cos(rad)};
            return Point{q,N};
        };
        surface(bevel,facets,1,rubber,blacktop);
        bandAt(r,-depth,r,-.045,tyre,blacktop,false);
        bandAt(r-.035,0,seat,-.011,tyre,blacktop);
        if(lod==2){
            disk(seat,-.009,steer?tin:rail,steel,12);
            disk(seat*.448,.006,steer?oxide:hubTone,steel,8);
            continue;
        }
        if(a.twin){
            double inside=-2.019*depth;
            bandAt(r,inside,r,-depth-.022,tyre,blacktop,false,12);
            bandAt(r,-depth-.022,seat,-depth-.02,asphalt,blacktop,false,12);
        }
        // Recess, rolled flange, bead rib and central boss. The lug ring
        // and small ventilation slots are confined to the closest version.
        bandAt(seat-.001,.012,seat*.914,.017,silver,steel);
        bandAt(seat+.006,-.016,seat,.012,oxide,steel,true,12);
        double offset=steer?.031:a.twin?-.079:-.037;
        bandAt(seat*.914,.017,seat*.817,offset,rail,steel);
        disk(seat*.826,offset,steer?tin:rail,steel,facets);
        bandAt(seat*.456,offset,seat*.358,offset+.036,oxide,steel,true,10);
        disk(seat*.358,offset+.038,steer?tin:hubTone,steel,10);
        const auto fasteners=parts.size();
        for(int i=0;i<8;i++){
            double z=2.*M_PI*i/8;
            double y=offset+.003;
            polygon(at(z-.124,seat*.63,y),at(z-.087,seat*.789,y),at(z+.087,seat*.789,y),
                    at(z+.124,seat*.63,y),asphalt,blacktop);
            double b=z+.385;
            tri(at(b-.14,seat*.497,y),at(b+.14,seat*.497,y),
                at(b,seat*.581,y+.009),bump,steel);
        }
        if(hubs)hubs->remember(fasteners,parts.size(),a,steer);
    }
    if(lod>=2){
        double left=a.face-a.tread*(a.twin?1.98:1.);
        rod({a.x,-left,a.r},{a.x,left,a.r},.126,coal,blacktop,5);
        if(lod==3&&!steer)box({a.x,0.,a.r},{.16,.224,.166},bump,blacktop,true);
    }
}

// Fill only the wall above the circular cut-out. A stepped dark liner
// separates the tyre from the painted wing. Coordinates run left to
// right along the chassis, even when the cab and bed widths differ.
void arch(const Axle& a,double width,double bottom,double upperZ,P c,bool infill=true,
          bool bright=false){
    const int n=quality(4,5,6,10);
    double r=a.r+(a.r<.39?.071:.101);
    double base=std::min(bottom,a.r);
    for(double s:{1.,-1.}){
        double y=s*width;
        auto edge=[&](int i,double b=0.,double lift=0.){
            double v=M_PI*(i/double(n)-.5);
            return V{a.x+(r+b)*std::sin(v),y+s*lift,a.r+(r+b)*std::cos(v)};
        };
        int stride=lod==0?0:n;
        if(!stride){
            if(infill)side(y,a.x-r,a.x+r,base,upperZ,c);
            continue;
        }
        if(!infill&&lod==1)continue;
        for(int i=0;i<stride;i++){
            V p=edge(i),q=edge(i+1);
            if(infill)polygon(p,q,{q.x,y,upperZ},{p.x,y,upperZ},c);
            if(lod>=2){
                auto t=V{0.,-s*std::min(width,.339),.0};
                polygon(p,p+t,q+t,q,coal,blacktop);
                V u=edge(i,.041,.019),v=edge(i+1,.041,.019);
                polygon(edge(i,0,.004),edge(i+1,0,.004),v,u,bright?rimPaint:rubber,bright?paint:blacktop);
                if(!infill&&lod==3)polygon(u,v,v+t,u+t,tyre,blacktop);
            }
        }
        if(lod>=2)for(int i:{0,n}){
            V p=edge(i),q=edge(i,.04,.015);
            p.y+=s*.004;
            if(p.z>base+.003)polygon(p,q,{q.x,q.y,base},{p.x,p.y,base},rubber,blacktop);
        }
        if(lod==3){
            V at=edge(0);
            box({at.x-.046,s*(width-.176),base+.016},{.022,.163,.172},coal,blacktop,true);
        }
    }
}
void skirts(const Chassis& layout,double from,double to,double width,double base,double top,
           P colour,int fromWheel=0,int toWheel=9){
    double x=from;
    for(int i=std::min(toWheel+1,layout.count)-1;i>=fromWheel;i--){
        const auto& a=layout.wheel[i];
        double r=a.r+(a.r<.39?.071:.101);
        if(a.x+r<from||a.x-r>to)continue;
        if(x<a.x-r)for(int s:{-1,1})side(s*width,x,a.x-r,base,top,colour);
        arch(a,width,base,top,colour,true,true);
        x=a.x+r;
    }
    if(x<to)for(int s:{-1,1})side(s*width,x,to,base,top,colour);
}

