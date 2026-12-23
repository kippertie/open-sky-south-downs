// All visible dogs share the same stance, wrist, hock and paw timing. The
// skeleton is solved in path space before building the coat and pads.
void pathDog(double stride,double seconds,int id,bool detailed){
    auto p=pathmotion::trot(stride,seconds);
    auto local=[](Axis x){return airside::point(x);};
    static constexpr P coats[]={{.249f,.168f,.112f},{.68f,.49f,.28f},{.159f,.174f,.191f},{.39f,.278f,.205f}};
    const P fur=coats[id%4],shadow=fur*.766f,noseCol{.077f,.058f,.05f};
    const P bib=id%4==2?P{.791f,.763f,.667f}:fur;
    const P collar=id%3?P{.63f,.168f,.094f}:P{.113f,.346f,.338f};
    const auto pelvis=local(p.hip),chest=local(p.withers),head=local(p.head);
    double a=stride*tau;
    // Preserve the silhouette, the leg articulations and the frame clock
    // when zooming out. Omit only subpixel anatomy on the low-poly mesh.
    if(!detailed){
        rod(pelvis+P{0,-.049f,0},chest+P{0,.073f,-.026f},.102f,.119f,fur,6);
        rod(chest+P{0,.008f,-.052f},head,.115f,.069f,bib);
        rod(head+P{0,-.073f,.007f},head+P{0,.077f,-.002f},.085f,.079f,fur);
        P snout=head+P{0,.159f,-.043f};
        rod(head+P{0,.026f,-.016f},snout,.065f,.037f,fur);
        rod(snout,snout+P{0,.034f,.003f},.033f,.018f,noseCol,4);
        for(int j=0;j<2;j++){
            float s=j?1.f:-1.f;
            rod(head+P{.067f*s,.003f,.057f},head+P{.098f*s,-.061f,-.075f},.039f,.019f,shadow,4);
            for(int f=0;f<2;f++){
                const auto& leg=p.leg[j][f];
                P socket=local(leg.root),knee=local(leg.joint),ankle=local(leg.ankle),pad=local(leg.pad);
                rod(socket+(socket-knee)*.32f,knee,f?.054f:.063f,.034f,fur,4);
                rod(knee,ankle,.034f,.020f,fur,4);
                rod(ankle,pad,.022f,.018f,fur,4);
                P toe{0,.047f*float(cos(leg.tip)),-.047f*float(sin(leg.tip))};
                rod(pad-toe*.72f,pad+toe*1.18f,.024f,.021f,fur,4);
            }
        }
        P end=pelvis+P{.161f*float(sin(3.86*seconds-1.36)),-.420f,.010f+.044f*float(cos(2.6*seconds+1.7))};
        P mid=(pelvis+end)*.5f+P{0,-.045f,.094f};
        rod(pelvis+P{0,-.045f,.065f},mid,.041f,.023f,fur,4);
        rod(mid,end,.025f,.007f,fur,4);
        return;
    }
    // The flanks tuck up just in front of the rear legs. A less cylindrical
    // ribcage also makes it possible to see which leg is carrying the weight.
    auto ellipsoid=[&](P start,P end,float width,float depth,P colour){
        P axis=norm(end-start),side=norm(cross(axis,std::abs(axis.z)>.94f?P{0,1,0}:up)),other=cross(axis,side);
        const auto d=end-start;
        const float radius=.5f*sqrtf(d.x*d.x+d.y*d.y+d.z*d.z);
        auto at=[&](int i,int j){
            float theta=tau*i/12.,b=(j-4)*float(tau/16.);
            float x=cosf(theta)*cosf(b),y=sinf(theta)*cosf(b),z=sinf(b);
            auto h=side*(width*x)+other*(depth*y)+axis*(radius*z);
            auto n=norm(side*(x/width)+other*(y/depth)+axis*(z/radius));
            v((start+end)*.5f+h,n,colour);
        };
        for(int j=0;j<8;++j)for(int i=0;i<12;i++){
            if(j){at(i,j);at(i+1,j);at(i,j+1);}
            if(j<7){at(i,j+1);at(i+1,j);at(i+1,j+1);}
        }
    };
    P back=pelvis+P{0,-.107f,.011f},brisket=chest+P{0,.104f,-.061f};
    ellipsoid(back,brisket,.101f,.097f,fur);
    ellipsoid(pelvis+P{0,-.111f,.001f},pelvis+P{0,.149f,.002f},.105f,.107f,fur);
    ellipsoid(pelvis+P{0,.086f,-.001f},chest+P{0,.143f,-.039f},.112f,.136f,fur);
    ellipsoid(pelvis+P{0,-.078f,.070f},chest+P{0,.064f,.060f},.079f,.051f,fur);
    P neck=chest*.39f+head*.61f;
    ellipsoid(chest+P{0,-.033f,-.089f},head+P{0,.042f,.023f},.093f,.111f,bib);
    rod(neck,neck*.79f+head*.21f,.098f,.095f,collar,14);
    ellipsoid(head+P{0,-.113f,.003f},head+P{0,.106f,0},.085f,.092f,fur);
    P snout=head+P{head.x*.42f,.164f,-.043f+.007f*float(sin(seconds*2.37))};
    rod(head+P{0,.023f,-.008f},snout,.064f,.033f,fur,12);
    oval(snout,{.034f,.025f,.027f},noseCol,12);
    rod(head+P{0,.012f,-.051f},snout+P{0,-.014f,-.019f},.045f,.022f,shadow,10);
    for(int j=0;j<2;j++){
        float s=j?1.f:-1.f;
        P eye=head+P{s*.054f,.069f,.019f};
        oval(eye,{.013f,.014f,.011f},noseCol,10);
        oval(eye+P{.009f*s,.006f,.006f},{.0035f,.0035f,.0035f},P{.69f,.63f,.56f});
        P ear=head+P{.069f*s,-.002f,.062f};
        P end=head+P{.106f*s,-.072f+.012f*float(sin(2.*a-.91)), -.084f+.016f*float(sin(2.*a-.72))};
        ellipsoid(ear,end,.028f,.043f,shadow);
        for(int f=0;f<2;f++){
            auto& leg=p.leg[j][f];
            P socket=local(leg.root),b=local(leg.joint),c=local(leg.ankle),pad=local(leg.pad);
            P colour=s<0?fur:fur*.855f;
            P origin=f?chest+P{.070f*s,-.046f,.066f}:pelvis+P{.073f*s,-.025f,.044f};
            ellipsoid(origin,socket+(socket-origin)*.38f,f?.049f:.056f,f?.066f:.078f,colour);
            P muscle=socket+(socket-b)*.474f;
            ellipsoid(muscle,b+(b-socket)*.16f,f?.045f:.058f,f?.059f:.066f,colour);
            rod(socket,b,f?.052f:.066f,f?.032f:.035f,colour,10);
            oval(b,{.034f,.037f,.034f},colour,10);
            rod(b,c,.034f,.020f,colour,10);
            ellipsoid(b+(b-c)*.17f,b*.28f+c*.72f,f?.034f:.038f,f?.038f:.046f,colour);
            oval(c,{.022f,.025f,.025f},colour,9);
            if(!f){
                P spur=c+(c-pad)*.25f;
                rod(c,spur,.021f,.014f,colour,8);
                rod(spur,(b+c)*.5f,.014f,.024f,colour,8);
            }
            rod(c,pad,.019f,.018f,colour,10);
            float pitch=float(leg.tip);
            P toe{0,.045f*cosf(pitch),-.045f*sinf(pitch)};
            ellipsoid(pad-toe*.83f,pad+toe*1.28f,.028f,.025f,colour);
            for(float side:{-1.f,1.f})
                oval(pad+toe*.70f+P{side*.011f,0,-.003f},{.015f,.018f,.018f},colour*.93f,8);
        }
    }
    // The tail follows the pelvis with a delayed lateral wave.
    P root=pelvis+P{0,-.058f,.064f};
    for(int i=1;i<=9;i++){
        float u=i/9.f;
        float wave=float(sin(3.86*seconds+.42-1.78*u));
        P q=pelvis+P{.161f*u*u*wave,-.058f-.387f*u+.042f*wave*wave*u*u,
                  .064f+.141f*u-.195f*u*u+.044f*u*float(cos(2.6*seconds+1.7*u))+.012f*u*float(cos(2.*a-3.*u))};
        rod(root,q,.042f-.032f*u,.03845f-.032f*u,fur,10);
        float endR=.03845f-.032f*u;
        oval(q,{endR,endR,endR},fur,8);
        root=q;
    }
}
