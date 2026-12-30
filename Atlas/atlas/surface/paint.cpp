// One pass over a padded pane. All randomness anchored to world
// coordinates. Slopes from the bare-earth survey remain in the renderer.
#include "paint.hpp"
#include "profiles.hpp"
#include "walks.hpp"
using namespace fields;
extern "C" void paint(const Source* source,U *target,U *opacity){
    const Source &a=*source;
    int n=a.n,m=a.step;
    for(int j=0;j<n;++j)for(int i=0;i<n;++i){
        int u=j*n+i;
        int land=a.use[u],lane=a.road[u],air=a.aero[u];
        I wear=a.walks[u];
        int trackMat=wear&15;
        float trackCover=((wear>>4)&255)/255.f;
        // Original minor ways remain a fallback over the core and other
        // areas without a detailed walking survey. Avoid a second outline.
        if((wear&0x8000)&&(lane==1||lane==2))lane=0;
        int cls=a.survey[u]&7;
        bool measured=a.survey[u]&8;
        const float x=a.e+(i+.5f)*m,y=a.b+(j+.5f)*m;
        bool inside=(i>16&&j>16&&i+17<n&&j+17<n);
        int mowing=air-16;if(mowing>=0)air=2;
        bool forest=land>=16&&land<=18;
        bool deck=air>=3&&air!=7;
        bool yard=land==23||land==24||land==25||land==26;
        bool support=land==31||a.roof[u]!=0;
        bool river=land==30||lane==9||lane==10;
        bool sea=cls==0&&!land&&!a.fields[u]&&!air&&!lane&&!support&&a.height[u]<5;
        if(sea){
            RGB c=mix(pixel(a.photo,u),{62,89,94},.77f);
            target[u*3]=channel(c.r);target[u*3+1]=channel(c.g);target[u*3+2]=channel(c.b);
            opacity[u]=3;continue;
        }
        float coverage=a.fineWeight();
        float f=random((uint32_t(int32_t(x))*254771u)^(uint32_t(int32_t(y))*100003u))-.5f;
        float t=noise(x+117.2f,y-541.3f,4.62f),s=noise(x-1341.f,y+82.f,12.73f);
        float b=noise(x+235.2f,y-61.6f,34.51f);
        float d=noise(x-713.f,y+199.8f,93.27f);
        float fleck=1.31f*t+.73f*s+.42f*b+1.39f*f;
        RGB orig=pixel(a.photo,u);
        RGB rgb=inside?a.seasonal(u,orig):orig;
        float lum=rgb.lum(),green=rgb.g-rgb.r;
        float gold=smooth(-16,25,-green);
        float h=.2f*(a.height[u]-1),median=.2f*(a.median[u]-1);
        float z=std::min(h,median+std::max(1.8f,.49f*median));
        float cliff=smooth(21.f,90.f,float(a.steep[u]));
        bool blurred=a.height[u]==0;
        bool building=support&&(!measured||h>=1.87f||a.roof[u]!=0);
        if(land==31&&measured&&!a.roof[u]&&h<2.15f)building=false;
        bool hedge=lane==8;
        bool road=lane>=1&&lane<=7;
        bool privateAccess=lane>=15&&lane<=18;
        bool pavement=road||lane==14||privateAccess;
        float relief=0.f;
        U kind=0;
        if(!building){
            if(!measured&&z>1.f)z=std::max(0.f,z+4.53f*t+1.77f*f+1.f*b);
            if(forest&&blurred)z=std::max(1.8f,12.f+7.f*s+7.35f*t+4.44f*f);
            if(hedge&&z<1.6f)z=1.77f+.64f*s+.48f*t;
            if((land==14||land==12)&&blurred&&b+.23f*s+t>.06f)z=2.31f+1.35f*t;
            if(river||deck||(air&&z<7.5f&&!forest)||(yard&&z<5.15f)||
               (land==5&&!forest&&green<8.f)||(land==6&&z<4.5f)||
               (cliff>.87f&&!forest)||(lane==11&&!forest)||land==21||
               (pavement&&(!measured||h<5.5f)))z=0;
            // Opaque port cranes and stacks, standing vehicles and broad
            // flat industrial surfaces must not seed rows of false trees.
            if((land==4||land==5||yard||deck)&&green<6.f&&z>0)z=0;
            if(land==26)z=0;
            if(trackMat>=7&&trackCover>.43f&&(!measured||h<4.35f))z=0;
            if(z<1.29f)z=0;
            if(median<.5f&&h<3.15f&&!forest&&!hedge&&measured)z=0;
        }
        // A modest reduction in saturation keeps grass plausible under
        // high insolation while keeping bare ground and chalk distinct.
        float bias=smooth(0.f,53.f,std::abs(green));
        rgb=mix(rgb,{lum*.974f,lum*1.012f,lum*.88f},.072f+.175f*bias);
        rgb=rgb- RGB{1,1,1}*(.21f*std::max(0.f,lum-172.f));
        if(a.fields[u]&&!building&&!river&&z<1.38f&&air==0&&!yard)
            rgb=a.furrows(u,x,y,rgb,f,t,b,kind);
        rgb=rgb+(.66f+.0046f*lum)*(3.83f*f+4.45f*t+3.33f*s+2.3f*b);
        float albedo=std::clamp((lum-124.f)*.31f,-21.f,20.f);
        auto coat=[&](RGB v,float k,U label){
            rgb=mix(rgb,v,k);
            kind=label;
        };
        switch(land){
        case 3: // Garden patches, drives and infill among residential roofs.
            if(!a.fields[u]&&!lane&&!building&&!river){
                float lawn=sat(.53f+.26f*t+.33f*s+green*.023f);
                RGB palette=mix({144,138,124},{91,112,68},lawn);
                float weight=.455f;
                if(a.gardens[u]){
                    const auto &g=a.plan[a.gardens[u]-1];
                    float px=x-a.e+a.dx-g.x,py=y-a.b+a.dy-g.y;
                    float aa=px*g.c+py*g.s,bb=py*g.c-px*g.s;
                    float along=std::abs(aa)-.5f*g.l,back=std::abs(bb)-.5f*g.w;
                    uint32_t seed=uint32_t(int32_t(g.x+a.e-a.dx))*8651u+uint32_t(int32_t(g.y+a.b-a.dy))*18061u;
                    float mood=random(seed+3321u);
                    float near=1.f-smooth(5.f,14.5f,back);
                    float plot=near*(1.f-smooth(0.f,2.82f,along));
                    float fresh=sat(.55f*mood+.35f*lawn+.09f*s+.14f);
                    RGB grass=mix({143,144,93},{86,112,59},fresh)+fleck*5.f;
                    float rim=(1.f-smooth(.22f,1.17f,std::abs(along-.12f)))*smooth(0.f,1.25f,back);
                    // A boundary between differently maintained lawns is
                    // a change in the material, never a new collision.
                    grass=grass+(-rim*(8.f+7.f*mood)*coverage);
                    float path=std::max(0.f,1.f-std::abs(aa-(mood-.5f)*g.l*.66f));
                    float paving=path*smooth(8.5f,4.f,back)*.47f;
                    if(mood>.67f)paving=std::max(paving,smooth(3.5f,1.f,back)*smooth(.25f,-.95f,along)*.61f);
                    grass=mix(grass,{147,135,116},paving);
                    palette=mix(palette,grass,.41f+.56f*plot);
                    weight=.64f+.148f*plot;
                }
                coat(palette+albedo*.81f+fleck*7.2f,weight,1);
            }break;
        case 4:coat(RGB{137,134,126}+albedo+fleck*4.8f,.55f,2);break;
        case 5:coat(RGB{132,131,127}+albedo+fleck*6.8f,.78f,2);break;
        case 6:coat(RGB{107,100,89}+albedo+fleck*5.4f,.53f,2);break;
        case 7:coat(RGB{147,137,111}+albedo+fleck*5.4f,.37f,2);break;
        case 8:case 9:case 10:case 22:{
            float lawn=land==22?.54f:land==9?.29f:.24f;
            coat(RGB{105,128,72}+albedo+fleck*5.4f,lawn,1);
            break;}
        case 11:{
            float line=cycle((x-.26f*y)/5.4f)-.5f;
            coat(RGB{109,109,71}+albedo+fleck*12.f+line*23.f,.47f,1);break;}
        case 12:case 14:case 13:{
            float cover=smooth(-.35f,.42f,b+s*.52f+t*.81f+.15f*d);
            float mature=smooth(-.18f,.29f,s+.57f*d);
            RGB gorse=mix({95,105,57},{100,83,63},mature);
            RGB heather=mix(gorse,{115,84,93},.43f*smooth(.09f,.36f,d+.41f*s));
            coat(mix({117,119,78},land==13?heather:gorse,cover)+albedo+fleck*8.f,land==12?.18f:.4f,1);
            break;}
        case 15:coat(RGB{101,111,75}+albedo+fleck*7.3f,.44f,1);break;
        case 16:case 17:case 18:
            if(z<=0)coat(RGB{65,81,50}+albedo*.45f+fleck*5.f,.60f,1);
            break;
        case 19:case 20:coat(RGB{151,137,108}+albedo+fleck*7.5f,.43f,7);break;
        case 21:coat(RGB{133,132,121}+albedo*1.53f+fleck*8.4f,.57f,7);break;
        case 23:case 25:coat(RGB{122,121,116}+albedo+fleck*9.4f,.72f,2);break;
        case 24:coat(RGB{150,146,130}+albedo+fleck*7.2f,.61f,2);break;
        case 26:{
            float panel=smooth(.05f,.28f,cycle(y/5.5f))*smooth(1.f,.87f,cycle(y/5.5f));
            coat(mix({84,94,67},{65,74,91},panel)+fleck*3.f,.84f,11);break;}
        case 27:case 28:case 29:{
            float seaweed=smooth(.22f,.63f,b+t+.4f*s);
            RGB shore=land==27?RGB{189,172,133}:land==29?RGB{154,148,133}:RGB{127,119,96};
            if(land==28)shore=mix(shore,{101,100,77},seaweed);
            coat(shore+albedo+fleck*7.f,.7f,4);break;}
        default:break;
        }
        if(cliff>.05f&&!forest&&!building&&!air&&!yard&&land!=30){
            float chalk=smooth(144000.f,90000.f,y)*smooth(327000.f,390000.f,x)*smooth(145.f,201.f,lum+41.f);
            RGB stone=mix({107,104,92},{213,209,193},chalk);
            coat(stone+albedo+fleck*11.6f,.63f*cliff,7);
        }
        if(air&&!building&&!river&&!forest&&z<1.31f){
            if(air==1||air==2||air==7){
                float dry=sat(.39f+.72f*gold-.58f+.37f*b+.49f*d);
                float mixed=smooth(29.f,115.f,lum);
                RGB meadow=mix({108,133,72},{152,144,86},dry);
                // Keep actual parched and damp patches on the field.
                float tint=air==7?.83f:air==2?.67f:.24f+.22f*mixed;
                if(mowing>=0){
                    float theta=mowing*.0245436926f;
                    float field=x*std::cos(theta)+y*std::sin(theta);
                    float across=y*std::cos(theta)-x*std::sin(theta);
                    float nap=std::sin(across*.734f+s*.164f);
                    float bright=nap*4.37f+noise(field*.116f,across,3.42f)*7.5f;
                    meadow=meadow+RGB{3.f,4.5f,2.f}+bright;
                }
                coat(meadow+albedo*.67f+fleck*4.35f,tint,air==2?9:5);
            }else{
                RGB paved=air==8?RGB{216,216,203}:air==6?RGB{151,143,126}:
                          air==5?RGB{148,147,137}:air==4?RGB{96,95,92}:RGB{132,131,126};
                coat(paved+albedo*.67f+fleck*5.25f,.87f,6);
            }
        }
        if(river&&!building){
            bool thin=lane==10||lane==9;
            RGB water=thin?RGB{64,81,73}:RGB{62,88,89};
            coat(water+albedo*.31f+fleck*2.8f,thin?.59f:.74f,thin?15:3);
        }
        if(lane==12&&!building)coat(RGB{108,102,91}+fleck*6.f,.55f*coverage,14);
        if(lane==13&&!building)rgb=rgb- RGB{1,1,1}*(7.45f*coverage);
        if(pavement&&!building&&!river&&air!=2&&air!=4&&air!=8){
            bool track=lane<3;
            RGB path=lane==1?RGB{148,137,100}:RGB{144,132,101};
            RGB road=lane==3?RGB{114,112,106}:lane==6?RGB{111,111,110}:RGB{102,102,99};
            float density=lane==1?.41f*coverage:lane==2?.58f*coverage:lane==3?.73f:lane==14?.48f:.83f;
            if(privateAccess){
                RGB grit=lane==16?RGB{119,115,110}:lane==17?RGB{148,137,118}:
                          lane==18?RGB{116,102,83}:RGB{133,125,111};
                coat(grit+albedo*.41f+fleck*5.75f,.67f*coverage,2);
            }else if(lane==7)coat(RGB{85,79,72}+albedo*.38f+fleck*8.5f,.81f,12);
            else coat((track?path:road)+albedo*.43f+fleck*5.7f,density,track?14:2);
        }
        if(trackMat&&!building&&!river&&!air&&!pavement&&lane!=7&&lane!=11&&z<1.06f&&
           land!=26&&land!=27&&land!=28&&land!=29&&land!=31){
            rgb=travel(rgb,trackMat,trackCover,lum,gold,f,t,s,kind);
        }
        if(building){
            rgb=a.top(u,x,y,t,f,relief);
            if(!measured||h>2)relief=mix(relief,std::max(0.f,h),measured?.47f:.08f);
        }else if(z>0.f){
            float shade=0;
            if(inside){
                float d1=float(a.height[u+n])-float(a.height[u-n]);
                float d2=float(a.height[u-1])-float(a.height[u+1]);
                shade=std::clamp(.012f*(d1+.54f*d2),-.165f,.16f);
            }
            float conifer=land==18?.95f:land==17?.04f:smooth(.01f,.71f,.57f*d+.58f*b+s*.43f+y*.00000034f);
            float bright=sat(.51f+.65f*s+.41f*b+.57f*t+.17f*f);
            RGB leaf=mix(mix({49,69,41},{85,109,55},bright),mix({44,57,43},{65,86,53},bright),conifer);
            float light=.97f+shade+std::clamp((z-median)*.022f,-.127f,.104f);
            float body=smooth(1.f,3.4f,z);
            RGB crown=leaf*light+std::clamp(.32f*(orig.lum()-72.f),-7.f,14.f)+fleck*6.f;
            rgb=mix(rgb,crown,.62f+.33f*body);
            relief=z;
        }
        if(relief>0)kind=U(16+std::min(239,int(std::round(relief*5.f))));
        target[u*3]=channel(rgb.r);target[u*3+1]=channel(rgb.g);target[u*3+2]=channel(rgb.b);
        opacity[u]=kind;
    }
}
