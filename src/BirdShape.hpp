// Included inside Body in Life.cpp. Local metres, scaled to a one-metre
// span. Right/forward/up. The shoulder continues through the chest. The
// hand can fold behind the wrist and a bird can cock its tail in a bank.
void bird(float phase,float effort,float bank,int species,float range,float roll){
    bool buzz=species==1,gull=species==2,kite=species==3,raven=species==4,jack=species==5;
    bool close=range<126.f,middle=range<412.f;
    const P black{.049f,.056f,.068f},silver{.756f,.774f,.787f},cream{.949f,.948f,.91f};
    const P back=gull?silver:kite?P{.56f,.279f,.144f}:buzz?P{.275f,.211f,.149f}:black;
    const P body=gull?cream:back;
    const P hand=gull?P{.093f,.104f,.121f}:kite?P{.128f,.103f,.082f}:buzz?P{.195f,.148f,.097f}:black;
    const P wrist=gull?cream:kite?P{.87f,.794f,.66f}:buzz?P{.61f,.52f,.397f}:black;
    float tailYaw=bank*(kite?.048f:.025f)+roll*.017f;
    float fanned=std::clamp(std::abs(bank)*.86f+std::abs(roll)*.29f,0.f,1.f);
    // Surface thickness at intermediate LOD supplies fractional-pixel wing
    // area when an extended, physical wing is seen exactly edge-on. Width
    // and span stay fixed. This is a visibility approximation in both paths.
    float thick=std::clamp((range-74.f)*.00034f,0.f,.068f);
    float scale=kite?.752f:gull?.882f:.992f;
    float rudder=(kite?.095f:.065f)+fanned*.032f;
    auto tail=[&](float k){
        float length=kite?.204f+.086f*std::abs(k):raven?.272f-.042f*std::abs(k):
                     buzz?.213f-.036f*k*k:gull?.206f-.006f*k*k:.249f-.027f*k*k;
        return P{k*rudder+tailYaw,-length,.008f+bank*.21f*rudder*k+effort*.015f*std::sin(phase-.9f)};
    };
    if(close){
        // Neck and bill face slightly into the turn. Jackdaws have a grey
        // nape. A kite has a paler head and a longer, mobile forked tail.
        P nape=jack?P{.373f,.365f,.36f}:kite?P{.748f,.696f,.613f}:body;
        P face=kite?nape:body;
        P beak=gull?P{.92f,.657f,.159f}:black;
        P breast{0,.041f*scale,0},neck{0,.112f*scale,.014f},head{.017f*bank,.136f*scale,.032f};
        P cere{.023f*bank,.171f*scale,.026f},tip{.029f*bank,(raven?.239f:.218f)*scale,.018f};
        rod({0,-.177f*scale,0},breast,.015f,.061f*scale,body,7);
        rod(breast,neck,.061f*scale,.032f*scale,body,7);
        rod(neck,head,.032f*scale,.039f*scale,nape,6);
        rod(head,cere,.039f*scale,.017f*scale,face);
        rod(cere,tip,.017f*scale,0,beak);
        if(buzz||kite)rod({.028f*bank,.211f*scale,.021f},tip-P{0,0,.009f},.007f,0,hand);
        for(int j=0;j<10;++j){
            float l=.2f*j-1.f,h=l+.2f;
            sheet({l*.028f,-.092f,0},{h*.028f,-.092f,0},tail(h),tail(l),
                body*(1.f-.091f*(j%2)),body);
        }
    }else if(middle){
        rod({0,-.174f,0},{0,.126f*scale,.015f},.031f+thick*.41f,.057f*scale+thick*.63f,body,4);
        rod({0,.126f*scale,.015f},{0,.215f*scale,.017f},.057f*scale+thick*.63f,0,body,4);
        for(float d:{-1.f,1.f})
            sheet({0,-.06f,0},{d*.034f,-.076f,0},tail(d),tail(0),body,body);
    }
    float chord=buzz?1.27f:gull?.89f:kite?.861f:raven?1.04f:1.f;
    for(float d:{-1.f,1.f}){
        // The wrist lags the arm. On recovery, sweep back and fold.
        float angle=(buzz?.229f:gull?.198f:kite?.088f:.123f)+
                    .808f*effort*std::sin(phase)-d*.118f*roll;
        float recover=std::max(0.f,std::cos(phase));
        float tip=angle-(buzz?.154f:gull?.397f:kite?.177f:.238f)
                  -.56f*effort*std::cos(phase-.13f)-d*.087f*roll;
        auto pt=[&](float span,float y,float z){
            float a=std::min(span,.236f),b=span-a;
            float sweep=(gull?.40f:kite?.24f:.049f)+.366f*recover*effort;
            return P{d*(a*std::cos(angle)+b*std::cos(tip)*(1.f-.094f*recover*effort)),
                chord*y+(gull||kite?.15f:.047f)*a-b*sweep,z+a*std::sin(angle)+b*std::sin(tip)};
        };
        P offset{0,0,.013f+thick};
        auto edge=[&](P a,P b){
            sheet(a-offset,b-offset,b+offset,a+offset,back*.93f,back*.93f);
        };
        if(!close){
            P root=pt(0,-.108f,0),lead=pt(0,.076f,0),w=pt(.269f,.081f,.013f),aft=pt(.269f,-.085f,0);
            P a=pt(.49f,.023f,-.012f),b=pt(gull?.446f:.414f,gull?-.044f:-.116f,-.014f);
            sheet(root,lead,w,aft,back,gull?cream:back);
            sheet(aft,w,a,b,gull?back*.84f:hand,wrist);
            if(middle){
                edge(lead,w);edge(w,a);
                if(gull)sheet(pt(.432f,.036f,-.005f),a,b,pt(.419f,-.056f,-.004f),hand,hand);
            }
            continue;
        }
        P prev[3]{};
        for(int j=0;j<=6;j++){
            float t=j/6.f,s=.018f+.292f*t;
            float lead=.069f+.032f*std::sin(3*t)-.02f*t;
            P next[]={pt(s,lead,.008f),pt(s,lead-.065f,.026f),pt(s,-.113f+.037f*t,0)};
            if(j){
                sheet(prev[0],next[0],next[1],prev[1],back*1.11f,gull?cream:back);
                sheet(prev[1],next[1],next[2],prev[2],back*(.86f+.082f*(j%2)),gull?cream:back);
                edge(prev[0],next[0]);
            }
            std::copy(next,next+3,prev);
        }
        for(int j=0;j<9;j++){
            float t=j/8.f,end=gull?.497f-.15f*t:
                .384f+.109f*std::sin(1.1f+2.01f*t);
            float outer=.042f-(gull?.128f:.175f)*t,base=.063f-.132f*t;
            P root=pt(.283f,base,.008f),k=pt(.286f+.53f*(end-.286f),.52f*base+.48f*outer,.005f);
            P b=pt(end,outer,-.013f),v{0,.014f,0};
            sheet(root+v,root-v,k-v,k+v,(gull?silver:hand)*(1+.08f*(j%2)),wrist);
            P tipCol=gull&&j>3?back:hand;
            float width=gull?.51f:.36f;
            sheet(k+v,k-v,b-v*width,b+v*width,tipCol*.89f,tipCol);
        }
    }
}
