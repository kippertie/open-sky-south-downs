// Inside ridge::Roof::draw, one elevation at a time. Coordinates are
// metres along that wall, out of its face and above Ordnance Datum.
auto endPoint=[&](float u,float outward,float h0){
    return pt(normal*(x+outward),middle+normal*u,h0);
};
auto endStrip=[&](float l,float r,float bottom,float top,float outward,Vec3 c){
    quad(m,endPoint(l,outward,bottom),endPoint(r,outward,bottom),
           endPoint(r,outward,top),endPoint(l,outward,top),c);
};
float trimChoice=grain(key+421);
Vec3 endTrim=surround==1?Vec3{145,91,69}:surround==3?Vec3{196,189,162}:
             trimChoice<.19f?Vec3{79,93,85}:trimChoice<.32f?Vec3{127,111,92}:Vec3{216,212,197};
if(gable&&h.fit&&(domestic||hall)&&!crossWing&&extent>1.88f){
    // End brick courses and individual painted timber. Suppress these
    // on shared walls and where the slope would leave no headroom.
    if(primary&&surround){
        Vec3 c=surround==2?Vec3{83,64,49}:endTrim;
        float w=surround==2?.149f:.237f;
        for(float sign:{-1.f,1.f}){
            float u=(extent-.5f*w-.017f)*sign;
            endStrip(u-.5f*w,u+.5f*w,lowest-.48f,eave-.124f,.046f,c);
        }
        if(height>4.39f&&surround==2&&levels>1){
            for(int level=1;level<levels;++level){
                float top=eave-level*pitch;
                endStrip(-extent,extent,top-.077f,top+.062f,.063f,c);
            }
        }
    }
    float roll=grain(key+1126+side);
    if(!transverse&&!endHip&&!reed&&rise>1.36f&&extent>2.26f&&roll<(primary?.62f:.205f)){
        bool loft=rise>1.91f&&roll<.36f&&height>3.16f;
        float hw=loft?.295f+.176f*grain(key+1942):.189f;
        float a=eave+.159f,b=a+(loft?std::min(.973f,rise*.394f):.286f);
        if(loft){
            endStrip(-hw-.066f,hw+.066f,a-.051f,b+.069f,.063f,endTrim);
            endStrip(-hw,hw,a,b,.116f,{100,110,114});
            opening(m,glassTag(h,grain(key+1207)<.52f?Sash:Casement,0,207+side));
            endStrip(-hw-.096f,hw+.096f,a-.083f,a,.139f,endTrim);
        }else{
            endStrip(-hw,hw,a,b,.067f,{60,56,49});
            for(int j=0;j<3;j++)endStrip(-hw-.012f,hw+.012f,a+.082f*j,a+.082f*j+.03f,.104f,endTrim);
        }
    }
}
