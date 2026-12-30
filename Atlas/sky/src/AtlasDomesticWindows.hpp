// The opening coordinates are in the actual wall's frame. Keep the
// measured fit and plan, including the tee end and any shared wall.
if(h.fit&&domestic&&!h.survey.trade()){
    if(door){
        uint32_t family=key+uint32_t(house)*39119u;
        bool pair=backDoor&&extent/bays>1.228f&&top-bottom>1.88f&&grain(family+7627u)<.465f;
        int tag=doorTag(key,house,backDoor,pair);
        fitDoor(m,tag,glass);
        if(pair){
            float width=std::min(.964f,extent/bays-.311f);
            auto v=m.end()-6;
            v[0].p=v[3].p=faceWork(axis-width,.142f,bottom);
            v[1].p=faceWork(axis+width,.142f,bottom);
            v[2].p=v[4].p=faceWork(axis+width,.142f,top);
            v[5].p=faceWork(axis-width,.142f,top);
            faceBand(axis-width-.075f,axis+width+.075f,.167f,top,top+.111f,{190,182,162});
        }else if(backDoor){
            float season=grain(family+9218u);
            bool canopy=!gable&&!crossWing&&top+.343f<eave&&extent/bays>.87f&&
                     top-bottom>1.928f&&season<.246f;
            Vec3 lintel=season<.39f?Vec3{155,149,131}:scaled(wall,.735f+.311f*grain(family+5794u));
            faceBand(a-.076f,b+.076f,.141f,top,top+.106f,lintel);
            if(canopy){
                // A shallow tiled or slate rain hood with a painted fascia.
                float radius=.713f,far=.612f+.17f*grain(family+8817u);
                float l=axis-radius,r=axis+radius;
                Vec3 lip=season<.126f?Vec3{157,150,133}:Vec3{85,80,73};
                Vec3 canopyTop=grain(family+6346u)<.471f?Vec3{122,77,54}:Vec3{73,78,79};
                auto lt=faceWork(l,.072f,top+.327f),rt=faceWork(r,.072f,top+.327f);
                auto lo=faceWork(l,far,top+.152f),ro=faceWork(r,far,top+.152f);
                quad(m,lo,ro,rt,lt,canopyTop);
                faceBand(l,r,far,top+.056f,top+.152f,lip);
                for(float u:{l,r}){
                    auto near=faceWork(u,.072f,top+.066f);
                    auto outer=faceWork(u,far,top+.056f);
                    auto high=faceWork(u,far,top+.152f);
                    auto inner=faceWork(u,.072f,top+.327f);
                    if(u==l)quad(m,outer,near,inner,high,scaled(lip,.87f));
                    else quad(m,near,outer,high,inner,scaled(lip,.87f));
                }
            }
        }
        if(!backDoor&&!gable&&extent/bays>.967f&&top-bottom>1.981f&&grain(key+7822)<.392f){
            // A porch lamp stays outside the painted jamb and to the
            // room side of the door. Exclude narrow returns to a bay.
            float sign=i<run/2?1.f:-1.f;
            float u=axis+sign*.782f;
            if(std::abs(u)<extent-.22f){
                Vec3 fitting=grain(key+3463u)<.76f?Vec3{49,52,50}:Vec3{123,109,79};
                faceBand(u-.087f,u+.087f,.284f,top-.383f,top-.143f,fitting);
                faceBand(u-.063f,u+.063f,.372f,top-.343f,top-.187f,{190,182,159});
            }
        }
    }else if((primary||rear)&&!dressed&&(!gable||primary)&&!crossWing&&
             extent/bays>half+.209f&&top+.194f<eave&&grain(key+91317u)<(h.row()?.496f:.35f)){
        // End-on red brick or a pale cast lintel. The run belongs to
        // the house, even across two or three stepped openings.
        float style=grain(key+12374u);
        bool brick=finish==Brick&&style<.68f;
        Vec3 colour=brick?scaled(wall,style<.31f?.783f:1.157f):
                        style<.73f?Vec3{165,155,131}:Vec3{196,191,180};
        float rise=brick?.189f:.158f;
        faceBand(a-.125f,b+.125f,.138f,top+.017f,top+rise,colour);
        if(n==levels-1&&style>.715f&&bottom>baseAt(point(axis,0.f))+.665f)
            faceBand(a-.074f,b+.074f,.129f,bottom-.092f,bottom,scaled(colour,.891f));
    }
}
