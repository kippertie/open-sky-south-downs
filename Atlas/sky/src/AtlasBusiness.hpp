// A single commercial or institutional block is not a row of homes.
// Work inside the measured wall. Architectural details are illustrative.
// The very near pass alone gets the piers, sills and entrance canopy.
const bool official=hall&&!flats&&!h.survey.trade()&&!(h.fit&4)&&
        (h.fabric==16||h.fabric==17||(!h.fabric&&height>9.8f))&&
        height>5.35f&&levels>=2&&pitch>=2.43f&&extent>=4.2f;
const bool institutions=h.fabric==17;
// Horizontal runs of joined lights are most common on deep, flat roofs.
// Schools and older brick premises keep their punched openings.
const bool linkedLights=official&&bays>2&&extent/bays>1.31f&&
        ((rise<1.1f&&height>=12.5f&&!institutions)||
         (rise<.92f&&grain(key+6293u)<(institutions?.34f:.72f)));
const int groupSize=grain(key+6295u)>.63f?4:grain(key+6300u)>.34f?3:2;
const int endShift=std::min(bays-1,int(grain(key+6289u)*groupSize));
const int stairBay=(primary||rear)&&bays>=6&&height>=8.5f&&grain(key+6304u)<.76f?
        doorBay(h,1,0,bays):-1;
const Vec3 frameMetal=grain(key+6296u)<.22f?Vec3{81,96,101}:
        grain(key+6297u)<.45f?Vec3{94,98,98}:Vec3{131,132,124};
const Vec3 surroundStone=finish==Brick?Vec3{172,155,133}:Vec3{183,182,171};
auto faceWork=[&](float u,float beyond,float v){
    return gable?pt(normal*(x+beyond),middle+normal*u,v):pt(-u*normal,middle+normal*(half+beyond),v);
};
auto faceBand=[&](float l,float r,float beyond,float lo,float hi,Vec3 colour){
    l=std::max(l,-extent+.018f);r=std::min(r,extent-.018f);
    if(hi-lo<.02f||r-l<.026f)return;
    quad(m,faceWork(l,beyond,lo),faceWork(r,beyond,lo),
        faceWork(r,beyond,hi),faceWork(l,beyond,hi),colour);
};
if(official){
    const float cell=extent*2.f/bays;
    const float top=eave-.19f;
    const float fascia=grain(key+6298u);
    const bool columns=linkedLights||fascia>.54f;
    // A short stone course at each landing and a separately finished
    // roof lip. Anchor every floor to the already-fitted window height.
    if(linkedLights||fascia>.32f){
        const auto trim=linkedLights?scaled(frameMetal,1.078f):surroundStone;
        faceBand(-extent,extent,.095f,top-.081f,top+.046f,trim);
        for(int j=1;j<levels;j++){
            float joist=eave-j*pitch;
            faceBand(-extent,extent,.071f,joist-.168f,joist-.058f,trim);
        }
    }
    if(columns){
        float allowance=std::min(.179f,.051f*cell);
        for(int i=0;i<=bays;i++){
            bool shaft=i==stairBay||i==stairBay+1;
            if(!i||i==bays||(!shaft&&(i+endShift)%groupSize))continue;
            float u=-extent+i*cell;
            float hw=shaft?allowance:allowance*.72f;
            Vec3 colour=shaft||linkedLights?surroundStone:scaled(wall,.798f);
            faceBand(u-hw,u+hw,.251f,lowest-.29f,top-.081f,colour);
            for(int k:{-1,1}){
                float centre=u+k*hw,outer=k>0?.251f:.023f,inner=k>0?.023f:.251f;
                quad(m,faceWork(centre,outer,lowest-.29f),faceWork(centre,inner,lowest-.29f),
                     faceWork(centre,inner,top-.081f),faceWork(centre,outer,top-.081f),scaled(colour,.775f));
            }
        }
    }
    if(stairBay>=0){
        float axis=-extent+(stairBay+.5f)*cell;
        faceBand(axis-.458f*cell,axis+.458f*cell,.088f,lowest-.24f,top-.07f,
                 linkedLights?frameMetal:scaled(wall,.74f));
    }
    // The spandrel ends at every actual pier. Hold it above shop height
    // on retail blocks so no projecting frame runs through a storefront.
    if(linkedLights){
        for(int j=0;j<levels-1;j++){
            float high=eave-.51f-j*pitch;
            float bottom=high-std::min(pitch*.57f,1.63f+.16f*grain(key+184));
            float finish=grain(key+6341u+391u*j);
            faceBand(-extent+.24f,extent-.24f,.076f,bottom-.139f,high+.061f,
                     scaled(frameMetal,.66f+finish*.14f));
            faceBand(-extent+.205f,extent-.205f,.102f,bottom-.151f,bottom-.042f,surroundStone);
        }
    }
}
