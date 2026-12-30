// The short street-facing wall carries its own details. Do not
// project the long-side porch across a neighbour's party wall.
if(gable&&h.fit&&(domestic||hall)&&!official){
    if(primary||(!rear&&grain(key+310+side)<.235f)){
        float trim=door?.096f:surround?.102f:.062f;
        if(door||primary||surround){
            endStrip(a-trim,b+trim,top,top+trim*1.19f,.117f,endTrim);
            if(!shop&&extent/bays>half+trim){
                endStrip(a-trim,a,bottom,top,.111f,scaled(endTrim,.948f));
                endStrip(b,b+trim,bottom,top,.111f,scaled(endTrim,.909f));
            }
        }
        if(!door&&extent/bays>half+.073f){
            Vec3 stone=finish==Brick?Vec3{157,104,84}:Vec3{191,183,163};
            float l=a-.095f,r=b+.095f;
            quad(m,endPoint(l,.19f,bottom-.032f),endPoint(r,.19f,bottom-.032f),
                   endPoint(r,.043f,bottom),endPoint(l,.043f,bottom),stone);
            endStrip(l,r,bottom-.094f,bottom-.03f,.184f,scaled(stone,.89f));
        }
        if(door&&top+.32f<eave&&extent/bays>.718f&&!reed&&grain(key+598)<.746f){
            float r=std::min(.865f,extent/bays-.052f),d=.37f+.328f*grain(key+1455);
            auto at=[&](float u,float v,float dh){return endPoint(axis+u,v,top+dh);};
            Vec3 cap=grain(key+611)<.49f?Vec3{88,89,85}:scaled(tile,.884f);
            if(grain(key+492)<.52f&&top+.52f<eave){
                auto p=at(-r,d,.157f),q=at(r,d,.157f),c=at(0,d,.469f),b0=at(0,.021f,.469f);
                quad(m,p,c,b0,at(-r,.021f,.157f),cap);
                quad(m,c,q,at(r,.021f,.157f),b0,cap);
                triangle(m,p,q,c,endTrim);
            }else{
                quad(m,at(-r,d,.147f),at(r,d,.147f),at(r,.028f,.302f),at(-r,.028f,.302f),cap);
            }
            endStrip(axis-r,axis+r,top+.054f,top+.158f,d,endTrim);
            for(float v:{-.615f,.615f}){
                quad(m,at(v-.046f,.156f,-.302f),at(v+.046f,.156f,-.302f),
                       at(v+.046f,d-.064f,.082f),at(v-.046f,d-.064f,.082f),scaled(endTrim,.82f));
            }
        }
        if(shop&&top+.24f<eave){
            Vec3 c=grain(key+918)<.5f?Vec3{54,83,76}:Vec3{112,63,56};
            endStrip(a-.07f,b+.07f,top-.036f,top+.243f,.154f,c);
        }
    }
}
