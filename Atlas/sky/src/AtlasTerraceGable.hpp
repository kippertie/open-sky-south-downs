// A measured pitch across the frontage of an attached house. Rotate
// the roof in its own plane. The entrance, adjoining wall flags and
// garden stay in the original plot frame. Cap the overhang at a party
// wall to leave the neighbour's ridge and eaves unobstructed.
auto transverseRoof=[&](bool trimOnly){
    const float sideOver=std::min(over,.25f);
    const float endOver=std::min(sideOver,.168f);
    float peak=eave+rise;
    Vec3 edge=grain(key+51)<.64f?Vec3{209,203,188}:Vec3{74,72,68};
    // The gable faces the street and the opposite garden.
    for(float f:{-1.f,1.f}){
        float l=f*x,r=-l,d=f*y,top=f*(y+endOver);
        if(!trimOnly){
            triangle(m,pt(l,d,eave),pt(r,d,eave),pt(0,d,peak),wall);
            continue;
        }
        for(float sign:{-1.f,1.f}){
            float ex=h.party(sign)?.009f:sideOver;
            float u=sign*(x+ex),v=eave-ex*rise/x;
            auto a=pt(u,top,v),b=pt(0,top,peak);
            if(sign*f<0)std::swap(a,b);
            auto a0=a,b0=b;a0.z-=.144f;b0.z-=.144f;
            quad(m,a0,b0,b,a,edge);
            auto aa=a0,bb=b0;
            aa.x-=h.u.left().x*f*endOver;aa.y-=h.u.left().y*f*endOver;
            bb.x-=h.u.left().x*f*endOver;bb.y-=h.u.left().y*f*endOver;
            quad(m,b0,a0,aa,bb,scaled(edge,.62f));
        }
        if(rise>1.54f&&x>2.3f&&grain(key+(f>0?786:563))<.56f){
            float hw=std::min(.51f,.143f*x),bottom=eave+.092f;
            float cap=bottom+std::min(.948f,.423f*rise);
            auto band=[&](float w,float depth,float low,float high,Vec3 tint){
                quad(m,pt(f*w,f*(y+depth),low),pt(-f*w,f*(y+depth),low),
                       pt(-f*w,f*(y+depth),high),pt(f*w,f*(y+depth),high),tint);
            };
            band(hw+.059f,.067f,bottom-.064f,cap+.064f,edge);
            band(hw,.119f,bottom,cap,{115,128,132});
            opening(m,glassTag(h,Casement,0,219+(f>0)));
        }
    }
    for(float sign:{-1.f,1.f}){
        float ex=h.party(sign)?.009f:sideOver;
        float side=sign*(x+ex),a=-sign*(y+endOver),b=-a;
        float edgeZ=eave-ex*rise/x;
        if(!trimOnly){
            quad(m,pt(side,a,edgeZ),pt(side,b,edgeZ),pt(0,b,peak),pt(0,a,peak),
                 scaled(tile,1.f-sign*planeWear(h)));
            continue;
        }
        if(!h.party(sign)){
            quad(m,pt(side,a,edgeZ-.145f),pt(side,b,edgeZ-.145f),
                 pt(side,b,edgeZ),pt(side,a,edgeZ),edge);
            const float gutter=side+sign*.041f;
            quad(m,pt(gutter,a,edgeZ-.10f),pt(gutter,b,edgeZ-.10f),
                 pt(gutter,b,edgeZ-.021f),pt(gutter,a,edgeZ-.021f),{67,65,59});
        }
        float n=sign*.115f,hp=peak+.026f-.115f*rise/x;
        quad(m,pt(n,a,hp),pt(n,b,hp),pt(0,b,peak+.088f),pt(0,a,peak+.088f),scaled(tile,1.14f));
    }
};
