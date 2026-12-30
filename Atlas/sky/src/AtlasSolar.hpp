#pragma once
// Within namespace ridge. Fit one mapped array, or a modest inferred
// rectangle around a mapped point, to a single pitched facet. The same
// solution is used in the two geometry layers and on the distant surface.
struct PanelFootprint {
    float a=0,b=0,c=1,s=0,l=0,w=0;
    bool good()const{return l>.79f&&w>.51f;}
    static PanelFootprint fit(const House& h,float rise,float hip){
        auto &d=h.survey;
        if(!d.solar()||h.covering==3||!(h.use==0||h.use==7))return {};
        const float x=h.l*.5f,y=h.w*.5f;
        if(x<1.42f||y<1.34f)return {};
        bool flat=rise<.001f;
        float sign=std::abs(int(d.b))>2?(d.b<0?-1.f:1.f):
                   (std::abs(h.u.x)>.001f?(h.u.x<0?1.f:-1.f):(h.u.y<0?1.f:-1.f));
        // Leave room below the ridge for pots and flashings. A gable
        // stack occupies a different position when reversed for a street.
        float inner=flat?-y+.19f:std::min(.775f,y*.295f),outer=y-.19f;
        float ax=.1f*d.a,by=.1f*d.b*sign;
        if(d.buildingOnly()||(!flat&&std::abs(d.b)<=2))by=(inner+outer)*.5f;
        float c=1.f,s=0.f,length,span;
        if(d.outline()){
            float r=d.angle*.01745329252f;
            c=h.u.x*std::cos(r)+h.u.y*std::sin(r);
            s=h.u.x*std::sin(r)-h.u.y*std::cos(r);
            length=.1f*d.l;span=.1f*d.w;
        }else{
            float foreshorten=1.f/std::hypot(1.f,rise/y);
            length=std::clamp(std::floor((x-.24f)*1.79f),2.f,5.f)*1.016f;
            span=(outer-inner>foreshorten*3.33f?3.22f:1.61f)*foreshorten;
        }
        float du=.5f*(std::abs(c)*length+std::abs(s)*span);
        float dv=.5f*(std::abs(s)*length+std::abs(c)*span);
        float k=std::min(1.f,(outer-inner)*.5f/dv);
        by=std::clamp(by,inner+k*dv-.00001f,outer-k*dv+.00001f);
        float available=x-.19f-std::min(hip,y*.73f)*(1.f-(by-k*dv)/y);
        k=std::min(k,available/du);
        if(k<.47f)return {};
        ax=std::clamp(ax,-available+k*du-.00001f,available-k*du+.00001f);
        return {ax,by*sign,c,s,k*length,k*span};
    }
    void draw(const House& h,Mesh& m,float plate,float rise,uint32_t seed,bool detail)const{
        if(!good())return;
        auto panel=[&](float left,float right,float top,float bottom,float dz,Vec3 colour){
            auto pos=[&](float x,float y){
                float u=a+c*x-s*y,v=b+s*x+c*y;
                auto p=h.p+h.u*u+h.u.left()*v;
                return Vec3{p.x,p.y,plate+rise*(1.f-std::abs(v)*2.f/h.w)+dz};
            };
            quad(m,pos(left,top),pos(right,top),pos(right,bottom),pos(left,bottom),colour);
        };
        float tone=grain(seed+490);
        Vec3 cells=tone<.39f?Vec3{43,52,60}:tone<.78f?Vec3{44,58,74}:Vec3{49,66,89};
        if(!detail){
            panel(-l*.5f,l*.5f,-w*.5f,w*.5f,.062f,scaled(cells,1.17f));return;
        }
        int nx=std::clamp(int(l*std::hypot(1.f,2.f*rise*s/h.w)/1.045f+.5f),1,16);
        int ny=std::clamp(int(w*std::hypot(1.f,2.f*rise*c/h.w)/1.62f+.5f),1,7);
        float dx=l/nx,dy=w/ny;
        for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
            float x=-l*.5f+i*dx,y=-w*.5f+j*dy;
            float exposure=.9f+.17f*grain(seed+500+j*17+i);
            panel(x+.019f,x+dx-.019f,y+.019f,y+dy-.019f,.115f,scaled(cells,exposure));
        }
        // Aluminium perimeter and fine supports are drawn at close range.
        for(float r:{-1.f,1.f}){
            float i=r*l*.5f,j=r*w*.5f;
            panel(i-.032f,i+.032f,-w*.5f,w*.5f,.099f,{98,105,109});
            panel(-l*.5f,l*.5f,j-.034f,j+.034f,.098f,{119,123,120});
        }
    }
};
