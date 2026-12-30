// Low commercial and public ranges. A single long roof in a rural
// courtyard is often a workplace. Work with its actual extent, pitch,
// single floor and approach. Avoid giving it a domestic sash at every bay.
// This is inferred architectural dressing. No fabricated house divisions.
if(hall&&!flats&&!h.survey.trade()&&!(h.fit&4)&&
   (h.fabric==16||institutions)&&levels==1&&height>=2.28f&&h.l>=15.75f){
    const bool steep=rise>=.185f*h.w;
    const bool lowLights=steep&&!institutions;
    const bool broad=!steep&&(h.w>12.f||h.l>=31.5f)&&!institutions;
    const bool service=broad&&(rear||(!primary&&gable&&extent>4.75f));
    const unsigned faceKey=key+1753u*side;
    const float choice=grain(key+4733u);
    const float line=grain(key+4737u);
    const Vec3 metal=choice<.331f?Vec3{69,85,82}:choice<.623f?Vec3{94,104,107}:Vec3{132,135,131};
    const Vec3 stone=finish==Brick||finish==Flint?Vec3{154,124,103}:Vec3{174,167,150};
    const Vec3 white=lowLights&&choice>.39f?Vec3{194,189,171}:metal;
    const Vec3 doorTone=choice<.29f?Vec3{76,90,96}:choice<.59f?Vec3{74,87,76}:
                        choice<.71f?Vec3{114,76,67}:Vec3{88,91,91};
    const int frame=lowLights?(choice>.39f?0:1):choice>.34f?6:7;
    const int spacing=std::clamp(int(2.f*extent/(broad?5.76f:lowLights?3.79f:3.347f)+.52f),1,32);
    // Keep the public entrance aligned with the path used by the street
    // planner, even when the service doors have a different module.
    const bool front=primary&&!h.noStep;
    const int slots=front?bays:spacing;
    const int entry=front?doorBay(h,1,0,slots):-1;
    const float module=2.f*extent/slots;
    const int group=lowLights?int(3.f+2.99f*line):int(2.f+2.99f*line);
    const int pivot=int(grain(faceKey+82u)*group);
    const float fascia=eave-(lowLights?.213f:.297f);
    if(!gable){
        faceBand(-extent,extent,.155f,fascia,eave-.061f,scaled(metal,.833f));
        if(!lowLights)faceBand(-extent,extent,.123f,fascia-.079f,fascia,white);
    }
    // Short courses and intermediate downpipes. Long panels retain a
    // coherent ground datum on an incline rather than a blind stripe.
    for(int i=0;i<slots;++i){
        const float centre=(i+.5f)*module-extent;
        const float half=module*.5f;
        float grade=baseAt(faceWork(centre,.021f,z));
        const float head=std::min(eave-.416f,grade+(institutions?2.61f:lowLights?2.267f:2.49f));
        float clearance=fascia-grade;
        if(clearance<1.42f)continue;
        const int cell=(i+pivot)/group;
        const int slot=(i+pivot)%group;
        uint32_t local=faceKey+7813u*cell;
        float sel=grain(local+877u);
        if(i&&slot==0&&module>2.07f){
            float at=centre-half;
            if(!lowLights||sel<.29f){
                const float b=lowLights?.169f:std::min(.174f,module*.053f);
                faceBand(at-b,at+b,.167f,grade-.57f,fascia,lowLights?stone:scaled(wall,.796f));
            }
            if(!gable&&(cell%2==0||sel>.441f))
                faceBand(at-.079f,at+.064f,.245f,grade-.36f,fascia+.057f,scaled(metal,.684f));
        }
        if(institutions||(!steep&&!service)){
            float base=grade+std::min(clearance*.179f,.718f);
            faceBand(centre-half,centre+half,.067f,grade-.47f,base,scaled(wall,.821f));
        }
        const bool passage=i==entry;
        const bool gate=(service&&half>1.75f&&slot==0&&clearance>2.223f&&sel>.22f)||
                (lowLights&&!gable&&slots>=5&&slot==0&&sel>.386f&&std::abs(i-entry)>1&&half>1.564f);
        if(passage||gate){
            float top=std::min(fascia-.164f,grade+(gate?(lowLights?2.71f:3.344f):2.216f));
            if(top<grade+1.581f)continue;
            float w=std::min(half-.226f,gate?(lowLights?1.274f:1.819f):.573f);
            if(w<.29f)continue;
            float l=centre-w,r=centre+w;
            faceBand(l-.134f,r+.134f,.183f,grade-.34f,top+.133f,white);
            if(gate&&lowLights){
                // A pair of boarded leaves with an inset glazed fanlight.
                faceBand(l,r,.238f,grade-.296f,top,scaled(doorTone,.74f+.32f*sel));
                for(int j=1;j<8;++j){
                    float u=l+w*.25f*j;
                    faceBand(u-.03f,u+.029f,.299f,grade-.114f,top,scaled(doorTone,j==4?.422f:.846f));
                }
                if(top>grade+2.26f){
                    for(int j:{-1,1}){
                        float u=centre+j*.5f*w;
                        faceBand(u-.39f*w,u+.39f*w,.363f,top-.606f,top-.116f,{104,121,124});
                        opening(m,2048|Casement|(frame<<4));
                    }
                }
            }else{
                faceBand(l,r,.238f,grade-.28f,top,gate?metal:doorTone);
                opening(m,gate?Shutter:Door);
            }
            if(passage&&!gate&&half>1.251f){
                float span=std::min(half-.17f,1.29f);
                if(!lowLights&&fascia-top>.243f){
                    float edge=top+.228f;
                    float out=institutions?1.15f:.77f;
                    faceBand(centre-span,centre+span,out,edge-.146f,edge,metal);
                    quad(m,faceWork(centre-span,out,edge),faceWork(centre+span,out,edge),
                        faceWork(centre+span,.025f,edge),faceWork(centre-span,.025f,edge),stone);
                }
                if(span>w+.58f)for(float d:{-1.f,1.f}){
                    float a=centre+d*(w+.322f);
                    faceBand(a-.168f,a+.168f,.14f,grade+.584f,top,{102,113,117});
                    opening(m,2048|Casement|(frame<<4));
                }
            }
            continue;
        }
        // A service elevation needs stretches of solid wall. Runs of
        // teaching rooms use paired lights under a common hood. Group
        // variation is tied to the room, not independent pane noise.
        if((service&&(sel<.61f||slot>1))||
           (lowLights&&slots>=4&&slot==group-1&&sel>.44f)||
           (!institutions&&gable&&!primary&&sel<.289f))continue;
        const bool narrow=lowLights&&(gable||sel<.442f);
        float width=narrow?.614f:lowLights?.867f:service?1.32f:
                    institutions?half-.256f:half-.328f;
        float w=std::min(half-.214f,std::min(width,1.839f));
        float sill=grade+(service?1.73f:lowLights?.815f:institutions?.811f:.929f);
        float top=service?std::min(eave-.62f,grade+2.777f):head;
        if(w<.304f||top<sill+.541f)continue;
        float l=centre-w,r=centre+w;
        int veil=sel<.33f?0:sel<.83f?2:3;
        float drop=.73f*grain(local+7753u)+.27f*grain(faceKey+i*985u+181u);
        int pattern=lowLights&&choice<.47f?Sash:Casement;
        faceBand(l,r,.181f,sill,top,scaled({124,137,136},.82f+.36f*drop));
        opening(m,2048|pattern|(frame<<4)|(veil<<7)|(int(3.99f*drop)<<9));
        faceBand(l-.089f,r+.089f,.247f,sill-.128f,sill-.012f,lowLights?stone:white);
        if(lowLights||institutions)
            faceBand(l-.112f,r+.112f,.214f,top+.005f,top+.149f,lowLights?scaled(stone,.773f):metal);
    }
    continue;
}
