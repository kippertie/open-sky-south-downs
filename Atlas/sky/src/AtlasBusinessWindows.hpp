// The last quad is an opening in the standard masonry atlas. Adjust
// that quad in place to keep the existing six-vertex cost per light.
if(official){
    // A masonry stair inset can be in front of the usual .065 m opening.
    // Keep the door on the outer face of that inset as well as the light
    // above, including on the secondary faces of a large complex.
    if(door&&i==stairBay){
        auto v=m.end()-6;
        v[0].p=v[3].p=faceWork(a,.151f,bottom);v[1].p=faceWork(b,.151f,bottom);
        v[2].p=v[4].p=faceWork(b,.151f,top);v[5].p=faceWork(a,.151f,top);
    }
    const int unit=(i+endShift)/groupSize;
    const float width=extent/bays;
    const bool stairLight=i==stairBay;
    if(!door){
        const unsigned tenant=key+3767u*unit+331u*side+7321u*n;
        // One set of frames for the block. Blind heights vary between
        // offices with weaker variation within an occupied room.
        float mood=grain(tenant+384u);
        float raised=grain(tenant+17u+i*37u);
        int veil=stairLight?3:mood+.24f*raised<.48f?0:mood>.924f?3:2;
        int drop=int(std::min(3.99f,(.73f*grain(tenant+932u)+.27f*raised)*4.f));
        int frame=grain(key+6324u)<.67f?6:7;
        float pane=std::min(width-.252f,half);
        if(shop)pane=std::min(width-.266f,1.45f);
        else if(linkedLights)
            pane=std::min(stairLight?.919f:1.89f,width-(stairLight?.243f:.204f));
        else if(!gable||extent>5.1f)
            pane=std::min(width-.29f,(institutions?.907f:.816f)+grain(key+761u*unit)*.426f);
        pane=std::max(.323f,std::min(width*.9f,pane));
        if(stairLight&&n+1<levels){
            bottom=std::max(top-pitch+.69f,bottom-.379f);
        }
        float l=axis-pane,r=axis+pane;
        const auto ll=faceWork(l,.163f,bottom),lr=faceWork(r,.163f,bottom),
                   ur=faceWork(r,.163f,top),ul=faceWork(l,.163f,top);
        auto v=m.end()-6;
        v[0].p=v[3].p=ll;v[1].p=lr;v[2].p=v[4].p=ur;v[5].p=ul;
        int shape=stairLight||linkedLights||grain(tenant+73u)<.58f?Casement:Sash;
        opening(m,2048|shape|(frame<<4)|(veil<<7)|(drop<<9));
        if((!linkedLights&&grain(key+86u)>.23f)||stairLight)
            faceBand(l-.114f,r+.114f,.211f,bottom-.145f,bottom-.023f,surroundStone);
        if(!linkedLights&&finish==Brick&&!stairLight&&grain(key+87u)<.69f)
            faceBand(l-.107f,r+.107f,.107f,top+.008f,top+.187f,scaled(wall,.772f));
    }else if(primary&&!gable&&width>1.12f){
        // The street door retains its surveyed axis and grade. Pair it
        // with narrow side glazing and a shallow suspended entrance hood.
        float lintel=std::min(eave-.13f,top+.243f);
        float span=std::min(width-.176f,1.42f);
        float depth=.63f+.438f*grain(key+1914u);
        if(lintel>top+.172f&&span>.87f){
            faceBand(axis-span,axis+span,depth,lintel-.146f,lintel,frameMetal);
            quad(m,faceWork(axis-span,depth,lintel),faceWork(axis+span,depth,lintel),
                   faceWork(axis+span,.021f,lintel),faceWork(axis-span,.021f,lintel),surroundStone);
            for(int j:{-1,1}){
                float l=axis+(j<0?-span+.061f:.55f);
                float r=axis+(j<0?-.55f:span-.061f);
                faceBand(l,r,.146f,bottom+.16f,top,frameMetal);
                if(r-l>.252f){
                    faceBand(l+.084f,r-.084f,.235f,bottom+.526f,top-.063f,{112,126,127});
                    opening(m,2048|Casement|(6<<4));
                }
                float p=axis+j*span;
                faceBand(p-.058f,p+.058f,.164f,bottom,lintel,frameMetal);
            }
        }
    }
}
