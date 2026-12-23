#pragma once
// Body, with metres along +Y and heights along +Z. Head and pelvis follow
// a four-beat walk. Feet slide back under load and lift on their return.
inline void hack(Body& b,float t,int seed,bool near,bool portrait){
    const P coat=seed%4==0?P{.61f,.59f,.54f}:seed%4==1?P{.47f,.252f,.15f}:
                 seed%4==2?P{.24f,.147f,.112f}:P{.32f,.175f,.109f};
    const P blaze{.80f,.76f,.66f},mane=seed%4==0?coat*.61f:coat*.38f,leather{.137f,.094f,.066f};
    constexpr P jackets[]={{.23f,.34f,.41f},{.46f,.23f,.21f},{.41f,.46f,.39f},
      {.13f,.17f,.24f},{.26f,.37f,.25f},{.39f,.22f,.31f}};
    const P jacket=jackets[(seed/19)%6],cream{.68f,.60f,.52f},skin{.72f,.52f,.42f};
    const float bob=.024f*std::cos(2*t+.5f),sway=.025f*std::sin(t);
    float back=1.225f+bob;
    b.rod({0,-.91f,back+.01f},{0,-.53f,back+.03f},.15f,.357f,coat,8);
    b.rod({0,-.53f,back+.03f},{0,.39f,back},.357f,.383f,coat*.97f,9);
    b.rod({0,.39f,back},{0,.77f,back+.037f},.383f,.209f,coat,8);
    P poll{sway,.963f,back+.643f+.042f*std::sin(2*t)},muzzle=poll+P{0,.334f,-.441f};
    b.rod({0,.481f,back+.115f},poll,.304f,.154f,coat,9);
    b.rod({0,.39f,back+.361f},poll+P{0,-.105f,.057f},.071f,.055f,mane,6);
    b.rod(poll+P{0,-.092f,.07f},poll,.086f,.148f,coat,7);
    b.rod(poll,muzzle,.148f,.105f,coat,8);
    b.rod(muzzle,muzzle+P{0,.06f,-.076f},.108f,.056f,coat*.75f,7);
    if(seed%3==0)b.rod(poll+P{0,.117f,.048f},muzzle+P{0,.097f,.055f},.039f,.014f,blaze);
    P tail{.102f*std::sin(t),-1.079f,back-.317f};
    b.rod({0,-.78f,back+.206f},tail,.061f,.069f,mane);
    b.rod(tail,tail+P{.13f*std::sin(t-.6f),-.089f,-.513f},.079f,.034f,mane);
    P seat{sway*.45f,-.022f,back+.421f},head=seat+P{0,.091f,.691f};
    b.rod({0,-.32f,back+.258f},{0,.287f,back+.25f},.21f,.198f,leather,7);
    b.rod(seat,seat+P{0,.012f,.14f},.17f,.147f,cream,6);
    b.rod(seat+P{0,.01f,.09f},seat+P{0,.08f,.51f},.155f,.175f,jacket,7);
    if(!near)b.rod(head-P{0,.019f,.232f},head,.079f,.106f,skin,6);
    if(near){
        b.oval({0,-.508f,back+.01f},{.385f,.47f,.383f},coat,10);
        b.oval({0,.419f,back+.029f},{.381f,.398f,.388f},coat,10);
        b.oval(poll,{.155f,.167f,.157f},coat,9);
        b.oval(muzzle+P{0,.034f,-.038f},{.107f,.13f,.091f},coat*.77f);
        b.oval(seat+P{0,.077f,.445f},{.222f,.126f,.106f},jacket);
        auto c=b.character(seed,portrait);
        c.headset=true;
        auto centre=airside::xyz(head);
        c.head(centre-Axis{0,.026,.18},centre-Axis{0,.021,.105},centre,.13*sin(.61*t),-.06);
        b.oval(head+P{0,-.004f,.081f},{.111f,.135f,.091f},dark,10);
        if(seed%3)b.rod(head+P{0,-.091f,.007f},head+P{.018f,-.13f,-.195f},.034f,.018f,mane);
    }
    else b.rod(head-P{0,0,.004f},head+P{0,0,.136f},.127f,.061f,dark,8);
    b.rod(head+P{0,.104f,.011f},head+P{0,.192f,.005f},.056f,.009f,dark);
    for(int side:{-1,1}){
        float d=float(side);
        for(int pair:{-1,1}){
            // Each diagonal follows one quarter of a stride after its partner.
            float phase=t+(side<0?3.14159f:0.f)+(pair<0?1.64f:0.f);
            float rise=0.f;
            float step=Body::gait(phase,.564f,.556f,rise);
            rise*=.136f;
            P hip{.196f*d,.538f*pair,back-.106f};
            P knee{.18f*d,.61f*pair+.51f*step+(pair<0?.115f:-.04f),.682f+rise};
            P hock{.177f*d,.624f*pair+.84f*step+(pair<0?-.108f:.046f),.377f+.81f*rise};
            P foot{.166f*d,.624f*pair+step,.074f+rise};
            b.rod(hip+P{0,0,.18f},knee,.168f,.087f,coat,6);
            b.rod(knee,hock,.091f,.057f,coat*.80f);
            b.rod(hock,foot,.047f,.04f,seed%3&&pair<0?blaze:mane);
            b.rod(foot,foot+P{0,.032f,-.059f},.052f,.069f,dark);
            if(near){
                b.oval(hip,{.174f,.195f,.223f},coat,6);
                b.oval(knee,{.089f,.093f,.10f},coat*.86f,6);
                b.oval(hock,{.061f,.06f,.069f},coat*.8f,6);
                b.oval(foot+P{0,.024f,-.053f},{.07f,.084f,.022f},dark,6);
            }
        }
        b.rod(poll+P{d*.068f,.008f,.082f},poll+P{d*.083f,.042f,.237f},.047f,.005f,coat);
        if(near){
            P eye=poll+P{d*.134f,.079f,-.015f};
            b.rod(eye,eye+P{.015f*d,.008f,.002f},.021f,.017f,dark);
            b.rod(poll+P{d*.142f,0,0},muzzle+P{d*.107f,0,0},.011f,.012f,leather);
        }
        P knee=seat+P{d*.307f,.314f,-.245f},boot=knee+P{d*.031f,-.17f,-.384f};
        b.rod(seat+P{d*.11f,0,0},knee,.108f,.075f,cream);
        b.rod(knee,boot,.071f,.052f,dark);b.rod(boot,boot+P{0,.158f,0},.061f,.048f,dark);
        P elbow=seat+P{d*.21f,.061f,.202f},hand=seat+P{d*.123f,.41f,.227f};
        b.rod(seat+P{d*.148f,.097f,.454f},elbow,.075f,.062f,jacket);
        b.rod(elbow,hand,.068f,.041f,jacket);
        b.rod(hand,hand+P{0,.055f,.023f},.042f,.031f,dark);
        if(near){
            b.oval(knee,{.077f,.079f,.086f},cream);
            b.oval(boot+P{0,.072f,.002f},{.057f,.122f,.062f},dark);
            b.oval(elbow,{.067f,.065f,.07f},jacket,6);
            b.oval(hand,{.042f,.052f,.046f},dark,6);
            b.rod(head+P{d*.099f,.02f,.019f},head+P{d*.062f,.044f,-.11f},.011f,.009f,dark);
            b.rod(poll+P{d*.146f,-.012f,.005f},poll+P{d*.105f,.176f,-.112f},.015f,.013f,leather);
            b.rod(muzzle+P{d*.112f,-.038f,.048f},muzzle+P{0,.117f,.084f},.012f,.011f,leather);
        }
        if(near)b.rod(hand,muzzle+P{d*.099f,-.016f,.01f},.007f,.006f,leather,3);
    }
}
void Life::trail(Mesh& out,Axis feet,Axis direction,double travelled,int variant,bool riding,double range,
                 double visibility,double crossGrade,Axis sun,const Scene* view,double speed){
    P F{float(direction.x),float(direction.y),0},R=cross(F,up);
    if(riding){F.z=float(direction.z);R.z=float(crossGrade);}
    double stature=riding?.975+.039*std::cos(.216*variant):1.017+.089*std::sin(variant*1.5);
    float size=float(stature*visibility);
    Body b{out,airside::point(feet),R*size,F*size,up*size,airside::point(sun)};
    if(riding)hack(b,float(travelled),variant,range<120.,range<43.);
    else{
        auto pace=pathmotion::pace(travelled,speed,stature,variant);
        b.walker(pace,variant,0.f,-.041f,.071f*std::sin(.82*travelled+variant),range,
                 {direction.z,crossGrade},nearby(view,feet));
    }
}

void Life::companion(Mesh& out,Axis feet,Axis heading,double metres,double seconds,int variant,double visibility,
                     double crossGrade,Axis sun,const Scene* view){
    // The map supplies horizontal metres. Elevate the local forward and
    // right axes along the ground without renormalizing their horizontal
    // components. Projecting a new grade into the whole route would
    // change the stride phase when the path crests a hill.
    double scale=.988+.158*std::cos(variant*2.39);
    float size=float(scale*visibility);
    Axis across{heading.y,-heading.x,crossGrade};
    double u=pathmotion::cycle(metres/(pathmotion::canineStride*scale)+variant*.371);
    bool detail=view&&view->detailedTraffic&&resolves(view,feet,37.);
    Body dog{out,airside::point(feet),airside::point(across)*size,airside::point(heading)*size,
             up*size,airside::point(sun)};
    dog.pathDog(u,seconds+variant%53,variant,detail);
}
