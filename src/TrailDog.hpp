// Near trotting dog, local Y forwards. A diagonal pair plants on
// alternate half cycles. The clock advances by distance travelled,
// including movement relative to the people rather than just their pace.
void trotting(float stride,float time,int id){
    constexpr P coat[]={{.221f,.157f,.109f},{.718f,.494f,.266f},
                        {.16f,.181f,.192f},{.288f,.237f,.196f}};
    P fur=coat[id%4],bib=id%4==2?P{.828f,.783f,.697f}:fur*1.115f;
    float angle=stride*float(tau);
    float bob=.015f*cosf(2.f*angle);
    float hip=.414f-bob,chest=.441f-bob*.79f;
    P pelvis{0,-.188f,hip},shoulder{0,.144f,chest};
    rod(pelvis,shoulder,.113f,.135f,fur,11);
    oval(pelvis,{.118f,.127f,.117f},fur,11);
    oval(shoulder,{.126f,.157f,.168f},fur,11);
    float look=.029f*sinf(time*1.73f+id);
    float sniff=.072f*powf(std::max(0.f,cosf(time*1.211f+id)),4.f);
    P head{look,.33f+.53f*sniff,chest+.139f-sniff+.013f*cosf(2.f*angle-.67f)};
    P neck=shoulder*.39f+head*.61f;
    rod(shoulder,neck,.118f,.093f,bib,11);
    rod(neck,head,.085f,.071f,fur,10);
    P collar=neck*.73f+head*.27f;
    rod(neck,collar,.094f,.088f,(id&1)?P{.133f,.262f,.321f}:P{.587f,.191f,.11f},12);
    oval(head,{.09f,.103f,.089f},fur,12);
    P nose=head+P{look*.65f,.166f,-.038f-.67f*sniff};
    rod(head+P{0,.052f,-.011f},nose,.057f,.034f,bib,10);
    oval(nose,{.037f,.019f,.026f},dark,9);
    for(float s:{-1.f,1.f}){
        oval(head+P{.053f*s,.081f,.016f},{.012f,.014f,.014f},dark);
        P fold=head+P{s*.064f,.005f,.049f};
        P tip=head+P{s*(.11f+.017f*sinf(2*angle)), -.051f,.006f-.069f+.014f*sinf(2*angle-.5f)};
        rod(fold,tip,.038f,.023f,fur*.73f,8);
        for(float pair:{-1.f,1.f}){
            bool front=pair>0;
            P socket=(front?shoulder:pelvis)+P{.068f*s,.026f*pair,0};
            float q=stride+((pair*s>0)?.5f:0.f);
            q-=std::floor(q);
            float sw=std::clamp((q-.47f)/.53f,0.f,1.f);
            float step=sw>0?sw*sw*(3.f-2.f*sw)-.5f:.5f-q/.47f;
            float lift=.095f*4.f*sw*(1.f-sw);
            P paw{.077f*s,socket.y+.3713f*step,.034f+lift};
            P knee=socket*.567f+paw*.433f+P{.005f*s,front?-.052f-lift*.4f:.078f+lift*.4f,-.014f};
            P hock=knee*.27f+paw*.73f+P{0,front?.002f:-.083f,-.004f};
            rod(socket,knee,front?.052f:.076f,.038f,fur,8);
            rod(knee,hock,.039f,.024f,fur,7);
            rod(hock,paw,.024f,.021f,bib,7);
            oval(paw+P{0,.016f,-.006f},{.032f,.053f,.034f},bib,8);
        }
    }
    float wag=sinf(5.08f*time+.831f*id);
    P root=pelvis+P{0,-.056f,.052f};
    for(int i=0;i<5;++i){
        float x=(i+1)*.2f;
        P p=pelvis+P{.216f*x*x*wag,-.056f-.375f*x+.116f*wag*wag*x*x,
                     .052f+.221f*x-.296f*x*x+.056f*x*cosf(2.33f*time)};
        rod(root,p,.046f-.031f*x,.04f-.031f*x,i==4?bib:fur,8);
        root=p;
    }
}
