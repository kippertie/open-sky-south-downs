// Surface builders used by Body's canine geometry. Keep shared edges
// coincident even when a coat marking crosses the triangle diagonal.
struct DogFur {
    P dark,light;
    float edge=1.f; // positive light patch, negative dark surroundings
};
struct DogVertex {
    P p,n;
    DogFur fur;
};
void furVertex(const DogVertex& a,bool light){
    v(a.p,a.n,light?a.fur.light:a.fur.dark);
}
void furTriangle(const DogVertex& a,const DogVertex& b,const DogVertex& c,bool sharp){
    if(!sharp){
        for(const auto& p:{a,b,c}){
            const double u=std::clamp(.5+p.fur.edge*.89,0.,1.);
            v(p.p,p.n,trailfit::mix(p.fur.dark,p.fur.light,u));
        }
        return;
    }
    const bool l0=a.fur.edge>=0.f,l1=b.fur.edge>=0.f,l2=c.fur.edge>=0.f;
    if(l0==l1&&l0==l2){furVertex(a,l0);furVertex(b,l0);furVertex(c,l0);return;}
    const DogVertex triangle[]={a,b,c};
    auto crossing=[](const DogVertex& a,const DogVertex& b){
        const float t=a.fur.edge/(a.fur.edge-b.fur.edge);
        return DogVertex{a.p+(b.p-a.p)*t,norm(a.n+(b.n-a.n)*t),
            {trailfit::mix(a.fur.dark,b.fur.dark,t),trailfit::mix(a.fur.light,b.fur.light,t),0.f}};
    };
    for(bool cut:{false,true}){
        DogVertex side[4];int count=0;
        for(int i=0;i<3;++i){
            const auto& p=triangle[i];
            const auto& q=triangle[(i+1)%3];
            if((p.fur.edge>=0.f)==cut)side[count++]=p;
            if((p.fur.edge>=0.f)!=(q.fur.edge>=0.f))side[count++]=crossing(p,q);
        }
        for(int i=1;i+1<count;++i){
            const P n=cross(side[i].p-side[0].p,side[i+1].p-side[0].p);
            if(n.x*n.x+n.y*n.y+n.z*n.z<1.e-18f)continue;
            furVertex(side[0],cut);furVertex(side[i],cut);furVertex(side[i+1],cut);
        }
    }
}
struct DogRing {float y,z,xRadius,zRadius;};
template<size_t N,class Paint>
void dogSurface(P origin,const DogRing (&levels)[N],int lod,Paint pigment){
    const int sides=lod==2?14:lod?7:5;
    const int span=lod==2?2:1;
    constexpr int maxSides=14;
    const bool precise=lod==2;
    struct Ring {float y,z,rx,rz,zT,xT,dT;};
    auto sample=[&](int k,double t){
        const auto l=levels[k],r=levels[k+1],p=levels[std::max(0,k-1)],q=levels[std::min(k+2,int(N)-1)];
        const double distance=std::max(.001,double(r.y-l.y));
        auto curve=[&](float a,float b,float prev,float next){
            const double l0=(b-prev)*distance/std::max(.001,double(r.y-p.y)),
                         l1=(next-a)*distance/std::max(.001,double(q.y-l.y));
            const double c=l0+2.*(a-b)+l1,d=3.*(b-a)-2.*l0-l1;
            return std::pair{float(a+t*(l0+t*(d+t*c))),float((l0+t*(2.*d+3.*c*t))/distance)};
        };
        const auto z=curve(l.z,r.z,p.z,q.z),rx=curve(l.xRadius,r.xRadius,p.xRadius,q.xRadius),
                   rz=curve(l.zRadius,r.zRadius,p.zRadius,q.zRadius);
        return Ring{float(l.y+distance*t),z.first,std::max(.0004f,rx.first),std::max(.0004f,rz.first),
                    z.second,rx.second,rz.second};
    };
    std::array<DogVertex,maxSides> old,next;
    float cosine[maxSides],sine[maxSides];
    for(int i=0;i<sides;++i){
        const double u=i*tau/sides;
        cosine[i]=float(cos(u));sine[i]=float(sin(u));
    }
    auto set=[&](auto& row,Ring b){
        const float along=(b.y-levels[0].y)/(levels[N-1].y-levels[0].y);
        for(int i=0;i<sides;++i){
            const float a=cosine[i],u=sine[i];
            const P normal=norm({a*b.rz,-b.rx*u*(b.zT+b.dT*u)-b.rz*b.xT*a*a,u*b.rx});
            const auto p=P{b.rx*a,b.y,b.z+b.rz*u};
            row[i]={origin+p,normal,pigment(i*tau/sides,along,p)};
        }
    };
    const auto first=sample(0,0.),last=sample(int(N)-2,1.);
    set(old,first);
    const auto cap=[&](const auto& ring,Ring section,bool front){
        const P n{0,front?1.f:-1.f,0};
        for(int i=0;i<sides;++i){
            const int j=(i+1)%sides;
            auto a=ring[i],b=ring[j];
            a.n=b.n=n;
            const P local{0,section.y,section.z};
            DogVertex c{origin+local,n,pigment((i+.5)*tau/sides,front?1.f:0.f,local)};
            if(front)furTriangle(c,b,a,precise);
            else furTriangle(c,a,b,precise);
        }
    };
    cap(old,first,false);
    for(int k=0;k<int(N)-1;++k)for(int j=1;j<=span;++j){
        set(next,sample(k,double(j)/span));
        for(int i=0;i<sides;++i){
            const int q=(i+1)%sides;
            furTriangle(old[i],next[i],old[q],precise);
            furTriangle(old[q],next[i],next[q],precise);
        }
        old=next;
    }
    cap(old,last,true);
}

struct DogJoint {P p;float cross,depth;};
template<size_t N,class Paint>
void dogSkin(const DogJoint (&knots)[N],P lateral,int lod,Paint pigment,int count=0){
    constexpr int maxSides=20,maxRows=40;
    const int sides=count?count:lod==2?9:lod?6:4;
    const int divisions=lod==2&&N==5?2:1;
    const int rows=int(N-1)*divisions+1;
    auto blend=[](float a,float b,float p,float q,float t){
        return a+t*(.44f*(b-p)+t*(3.f*(b-a)-.88f*(b-p)-.44f*(q-a)
            +t*(2.f*(a-b)+.44f*(b-p)+.44f*(q-a))));
    };
    static_assert(N>=2&&2*(N-1)+1u<=maxRows);
    std::array<DogJoint,maxRows> stations;
    for(int row=0;row<rows;++row){
        if(divisions==1){stations[row]=knots[row];continue;}
        const int i=std::min(row/divisions,int(N)-2);
        const float u=float(row-i*divisions)/divisions;
        const auto a=knots[i],b=knots[i+1],p=knots[std::max(0,i-1)],q=knots[std::min(i+2,int(N)-1)];
        const P centre{blend(a.p.x,b.p.x,p.p.x,q.p.x,u),blend(a.p.y,b.p.y,p.p.y,q.p.y,u),
                       blend(a.p.z,b.p.z,p.p.z,q.p.z,u)};
        stations[row]={centre,std::max(.00045f,blend(a.cross,b.cross,p.cross,q.cross,u)),
                       std::max(.00045f,blend(a.depth,b.depth,p.depth,q.depth,u))};
    }
    std::array<std::array<P,maxSides>,maxRows> cloud;
    float ca[maxSides],sa[maxSides];
    for(int i=0;i<sides;i++){ca[i]=float(cos(i*tau/sides));sa[i]=float(sin(i*tau/sides));}
    for(int row=0;row<rows;++row){
        const auto a=stations[row],prior=stations[std::max(row-1,0)],next=stations[std::min(row+1,rows-1)];
        const P tangent=norm(next.p-prior.p);
        const P right=norm(lateral-tangent*(lateral.x*tangent.x+lateral.y*tangent.y+lateral.z*tangent.z));
        const P over=norm(cross(right,tangent));
        for(int i=0;i<sides;++i){
            cloud[row][i]=a.p+right*(a.cross*ca[i])+over*(a.depth*sa[i]);
        }
    }
    std::array<DogVertex,maxSides> old,next;
    auto ring=[&](int j,auto& q){
        for(int i=0;i<sides;++i){
            const auto p=cloud[j][i];
            const P along=cloud[std::min(j+1,rows-1)][i]-cloud[std::max(j-1,0)][i],
                    round=cloud[j][(i+1)%sides]-cloud[j][(i+sides-1)%sides];
            P normal=norm(cross(along,round));
            const P outward=p-stations[j].p;
            if(normal.x*outward.x+normal.y*outward.y+normal.z*outward.z<0.f)normal=normal*(-1.f);
            if constexpr(std::is_invocable_v<Paint,double,double,P,P&>){
                auto fur=pigment(i*tau/sides,double(j)/(rows-1),p,normal);
                q[i]={p,normal,fur};
            }else q[i]={p,normal,pigment(i*tau/sides,double(j)/(rows-1),p)};
        }
    };
    const bool sharp=lod==2;
    auto span=[&](DogVertex a,DogVertex b,DogVertex c){
        const P q=cross(b.p-a.p,c.p-a.p);
        if(q.x*a.n.x+q.y*a.n.y+q.z*a.n.z<0.)std::swap(b,c);
        furTriangle(a,b,c,sharp);
    };
    ring(0,old);
    for(int i=0;i<sides;++i){
        const auto x=old[i],y=old[(i+1)%sides];
        const P n=norm(stations[0].p-stations[1].p);
        const DogVertex cap{stations[0].p,n,x.fur};
        span(cap,{x.p,n,x.fur},{y.p,n,y.fur});
    }
    for(int j=1;j<rows;++j){
        ring(j,next);
        for(int i=0;i<sides;++i){
            const int q=(i+1)%sides;
            span(old[i],next[i],old[q]);
            span(old[q],next[i],next[q]);
        }
        old=next;
    }
    for(int i=0;i<sides;++i){
        const auto x=old[i],y=old[(i+1)%sides];
        const P n=norm(stations[rows-1].p-stations[rows-2].p);
        const DogVertex cap{stations[rows-1].p,n,x.fur};
        span(cap,{x.p,n,x.fur},{y.p,n,y.fur});
    }
}
