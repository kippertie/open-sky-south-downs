// Included at the front doorway only. A rear entrance must never put
// another hood on the street side. All returns fit inside this frontage.
{
    float i=axis;
    float style=grain(key+598u+47u*house);
    float clear=eave-top;
    float width=std::min(.94f,x-std::abs(i)-.045f);
    float projection=.62f+.352f*grain(key+2199u);
    auto edge=[&](float dx,float dy,float v){return pt(i+dx,front-dy,top+v);};
    Vec3 paint=grain(key+918)<.28f?Vec3{111,100,83}:Vec3{198,192,177};
    Vec3 lead=scaled(tile,.879f);
    // Small enclosed lobbies in the lee of the same canopy. Leave
    // both jambs clear of a tight neighbour or a projecting window.
    const bool lobby=h.fit&&!reed&&!h.endAccess()&&clear>1.12f&&width>.836f&&
        top-bottom>2.01f&&extent/bays>1.048f&&grain(key+38171u)<(h.row()?.129f:.174f);
    if(lobby){
        float hw=width-.097f;
        float apron=projection-.029f;
        float foot=bottom-top-.31f;
        float band=-1.367f,head=.056f;
        auto low=[&](float a,float b,float dist,float z0,float z1,Vec3 c){
            quad(m,edge(a,dist,z0),edge(b,dist,z0),edge(b,dist,z1),edge(a,dist,z1),c);
        };
        Vec3 frame=grain(key+38172u)<.25f?Vec3{73,82,73}:paint;
        for(float s:{-1.f,1.f}){
            float a=s*hw;
            auto side=[&](float start,float end,float lo,float hi,Vec3 c,float proud){
                if(s>0)std::swap(start,end);
                float u=a+s*proud;
                quad(m,edge(u,start,lo),edge(u,end,lo),edge(u,end,hi),edge(u,start,hi),c);
            };
            side(.008f,apron,foot,band,wall,0);
            side(.015f,apron,band,head,frame,0);
            side(.146f,apron-.12f,band+.114f,-.06f,{106,121,128},.060f);
            opening(m,glassTag(h,Casement,0,s>0?227:228));
            float left=std::min(a,s*.49f),right=std::max(a,s*.49f);
            low(left,right,apron,foot,band,wall);
            low(left,right,apron,band,head,frame);
            // Thin vertical sidelights and a solid transom. Unlike a house
            // window these slivers have too little space for extra bars.
            Vec3 light=scaled(glass,.93f);
            float x0=left+.062f,x1=right-.062f;
            low(x0,x1,apron+.047f,band+.078f,-.286f,light);
            low(x0,x1,apron+.047f,-.231f,-.046f,scaled(light,1.16f));
            side(.118f,apron-.093f,-.302f,-.247f,frame,.097f);
        }
        low(-.489f,.489f,apron,foot,head,frame);
        low(-.459f,.459f,apron+.067f,bottom-top,-.027f,glass);
        fitDoor(m,doorTag(key,house,false,false),glass);
        low(-width,width,projection,.046f,.182f,scaled(frame,.82f));
        if(style<.46f){
            float ridge=.416f;
            auto l=edge(-width,projection,.182f),r=edge(width,projection,.182f);
            auto g=edge(0.f,projection,ridge),t=edge(0.f,.015f,ridge);
            triangle(m,l,r,g,frame);
            quad(m,l,g,t,edge(-width,.015f,.182f),lead);
            quad(m,g,r,edge(width,.015f,.182f),t,lead);
        }else{
            quad(m,edge(-width,projection,.182f),edge(width,projection,.182f),
                 edge(width,-.028f,.47f),edge(-width,-.028f,.47f),lead);
            for(float s:{-1.f,1.f}){
                auto a=edge(s*hw,.018f,.05f),b=edge(s*hw,apron,.05f);
                auto c=edge(s*hw,apron,.183f),d=edge(s*hw,.018f,.46f);
                if(s>0)quad(m,b,a,d,c,frame);
                else quad(m,a,b,c,d,frame);
            }
        }
    }else if(pick<.68f&&width>.72f&&clear>.44f&&!reed){
        float jog=width-.137f;
        float peak=.399f+.158f*grain(key+1902u);
        if(style<.34f&&clear>.78f){
            Vec3 l=edge(-width,projection,.127f),r=edge(width,projection,.127f);
            auto crest=edge(0.f,projection,peak),back=edge(0.f,-.03f,peak);
            quad(m,l,crest,back,edge(-width,-.03f,.127f),lead);
            quad(m,crest,r,edge(width,-.03f,.127f),back,lead);
            triangle(m,l,r,crest,scaled(paint,.90f),.64f,.64f,1.f);
            for(float side:{-1.f,1.f}){
                float a=side*width;
                auto end=edge(a,projection,.06f),p=edge(a,projection,.127f);
                auto q=edge(a,-.03f,.127f),d0=edge(a,-.03f,.06f);
                if(side>0.f)quad(m,end,d0,q,p,paint);
                else quad(m,d0,end,p,q,paint);
            }
        }else{
            auto l=edge(-width,projection,.158f),r=edge(width,projection,.158f);
            float lift=style>.84f?.209f:.389f;
            if(style>.84f)lead={96,98,93};
            quad(m,l,r,edge(width,-.031f,lift),edge(-width,-.031f,lift),lead);
            quad(m,edge(-width,projection,.054f),edge(width,projection,.054f),r,l,paint);
        }
        for(float dx:{-jog,jog}){
            if(pick<.194f&&width>.829f)
                prism(i+dx,front-projection+.123f,.066f,.064f,bottom-.21f,top+.147f,paint,wall,false);
            else{
                float l=dx-.059f,r=dx+.059f;
                quad(m,edge(l,.27f,-.283f),edge(r,.27f,-.283f),edge(r,projection-.093f,.103f),
                     edge(l,projection-.093f,.103f),paint,.7f);
                quad(m,edge(l,.207f,-.314f),edge(r,.207f,-.314f),edge(r,.207f,.183f),
                     edge(l,.207f,.183f),scaled(paint,.91f));
            }
        }
    }else if(width>.615f&&clear>.587f&&!reed&&surround!=2){
        // A shallow segmental head with an upper light above the door.
        bool brick=finish==Brick||surround==1;
        Vec3 stone=brick?Vec3{144,80,60}:Vec3{190,183,166};
        float hw=.567f;
        auto span=[&](float u,float height){return edge(u,.167f,height+.225f*(1.f-u*u/(hw*hw)));};
        if(style<.68f){
            for(int j=0;j<5;j++){
                float a=hw*(.4f*j-1.f),b=a+.4f*hw;
                auto l=span(a,.054f),r=span(b,.054f);
                quad(m,l,r,span(b,.171f),span(a,.171f),scaled(stone,.84f+.26f*grain(key+1501+j)));
                triangle(m,edge(0.f,.15f,.049f),r,l,{80,91,90});
            }
        }else{
            quad(m,edge(-hw,.16f,.04f),edge(hw,.16f,.04f),edge(hw,.16f,.196f),
                   edge(-hw,.16f,.196f),stone);
        }
    }
}
