// Included in ridge::Roof::draw. The near pass adds openings, posts,
// plinths and rooflights to the same walls and roof lanes as the shell.
// The short end of a barn often has better access than the long face.
if(h.use==1||h.use==8||h.fabric==15){
    bool works=h.fabric==15||h.survey.units();
    float stops[16];
    int openings=0;
    if(h.survey.units())for(int i=0;i<16;i++)
        if(h.survey.units()&(1u<<i))stops[openings++]=h.l*((i+.5f)/16.f-.5f);
    bool old=!works&&(finish==Flint||finish==Brick||cover==Clay||cover==Slate);
    Vec3 trim=old?Vec3{100,91,75}:scaled(wall,.72f);
    float roll=grain(key+201);
    Vec3 paint=old?(roll<.34f?Vec3{102,97,84}:Vec3{69,79,70}):
             roll<.25f?Vec3{81,98,108}:roll<.46f?Vec3{86,100,82}:
             roll<.64f?Vec3{115,86,73}:roll<.88f?Vec3{127,133,128}:Vec3{158,158,145};
    // Polycarbonate sheets shed water down each actual slope. The
    // valley between adjacent sheds is left clear.
    int count=lights(h);
    float lane=y/sheds;
    float peak=laneRise(h,sheds);
    float bayWidth=h.l/std::max(1,count);
    for(int row=0;row<sheds;row++){
        float axis=-y+lane*(2*row+1);
        if(sheds>1||(!over&&peak>.01f)){
            for(float sign:{-1.f,1.f}){
                float u=sign*x,d=axis+sign*.132f;
                float shoulder=eave+peak+.027f-.132f*peak/lane;
                quad(m,pt(u,d,shoulder),pt(-u,d,shoulder),
                       pt(-u,axis,eave+peak+.117f),pt(u,axis,eave+peak+.117f),scaled(tile,1.16f));
            }
        }
        for(int j=0;j<count;j++){
            float centre=-x+bayWidth*(j+.5f);
            for(float sign:{-1.f,1.f}){
                float start=lane*.185f,end=lane*.768f;
                auto down=[&](float du,float dv,float lift){
                    return pt(centre+sign*du,axis+sign*dv,eave+peak*(1.f-dv/lane)+lift);
                };
                float scale=std::min(.684f,.11f*bayWidth);
                float repair=grain(key+531u+row*133u+j);
                Vec3 light=repair>.94f?Vec3{133,141,132}:Vec3{168,177,168};
                float k=lane>4.25f?.92f:.85f;
                Vec3 grey=scaled(light,.83f+.23f*repair);
                quad(m,down(-scale,start,.05f),down(scale,start,.05f),
                     down(scale,end,.05f),down(-scale,end,.05f),scaled(grey,.71f));
                for(int band=0;band<2;band++){
                    float a=start+.5f*(end-start)*band+.053f,b=a+.5f*(end-start)-.099f;
                    float w=scale*k;
                    quad(m,down(-w,a,.076f),down(w,a,.076f),down(w,b,.076f),down(-w,b,.076f),
                        scaled(grey,band==1?.934f:1.f));
                }
            }
        }
    }
    if(h.w<3.16f||h.l<3.36f||height<1.84f)return;
    bool openFront=!works&&!old&&grain(key+419)<.261f;
    bool across=h.l>19.f&&h.w>5.1f;
    int main=across||openings?0:(grain(key+411)>.5f?1:3);
    bool small=h.l<10.3f||h.w<4.46f;
    for(int face=0;face<4;face++){
        bool end=face&1;
        float side=face<2?1.f:-1.f;
        float radius=end?x:y,extent=end?y:x;
        bool front=face==main;
        auto point=[&](float a,float out,float level){
            float b=radius+out;
            return end?pt(side*b,side*a,level):pt(side*a,-side*b,level);
        };
        auto ground=[&](float u){
            Vec3 p=point(u,0,0);
            return sample(XY{p.x,p.y});
        };
        auto sheet=[&](float a,float b,float depth,float low,float high,Vec3 tone){
            quad(m,point(a,depth,low),point(b,depth,low),point(b,depth,high),point(a,depth,high),tone);
        };
        float lip=(!end&&sheds==1&&over>.01f?edgeHeight:eave);
        if(!rise||sheds>1||!end){
            sheet(-extent,extent,.077f,lip-.19f,lip+.021f,trim);
            if(!rise)sheet(-extent,extent,.082f,lip-.041f,lip+.065f,scaled(trim,1.34f));
        }
        int bays=std::clamp(int(extent*2.f/(openFront?4.77f:old?6.85f:works?9.55f:7.95f)+.34f),1,end?6:14);
        bool grouped=openings&&front;
        if(grouped)bays=openings;
        float interval=extent*2.f/bays;
        int gate=std::clamp(int(grain(key+426+face*65)*bays),0,bays-1);
        bool punched=front||(!small&&end&&face==1&&grain(key+298)<.49f);
        for(int j=0;j<bays;j++){
            float left=-extent+j*interval,right=left+interval,c=left+.5f*interval;
            if(grouped){
                if(j)left=.5f*(stops[j-1]+stops[j]);
                right=j+1==bays?extent:.5f*(stops[j]+stops[j+1]);
                float margin=std::min(2.52f,(right-left)*.397f);
                c=std::clamp(stops[j],left+margin,right-margin);
            }
            float step=right-left;
            uint32_t seed=key+face*2047u+j*349u;
            float bed=ground(c),bottom=bed-.18f;
            float open=lip-bed;
            if(!old){
                // Poured concrete or a short masonry retaining wall,
                // stepped on rising ground with each structural bay.
                float sill=std::min(lip-.49f,bed+(works?.89f:.67f));
                Vec3 plinth=works&&roll<.45f?Vec3{131,99,82}:Vec3{124,119,105};
                sheet(left,right,.042f,lowest-1.53f,sill,scaled(plinth,.94f+grain(seed+453)*.092f));
                sheet(left,left+.131f,.099f,lowest-1.53f,lip-.127f,trim);
                if(j+1==bays)sheet(right-.131f,right,.099f,lowest-1.53f,lip-.127f,trim);
            }
            if(open<1.84f)continue;
            bool access=grouped||(punched&&(j==gate||(front&&(openFront||grain(seed+232)<(works?.65f:old?.16f:.29f)))));
            float upper=std::min(lip-.292f,bed+(works?4.47f:old?3.61f:4.12f));
            if(!access&&!front&&(!end||!h.party(side))&&step>2.44f){
                XY n=end?h.u*side:h.u.left()*(-side);
                feet.patch({h.p+n*radius,n,extent},c,.44f*step,.68f,
                           seed+65541u,false,true,true);
            }
            if(access&&step>2.62f){
                float width=std::min(openFront?step*.455f:step*.332f,works?2.38f:old?1.73f:2.63f);
                if(grouped)width=std::min({width,c-left-.227f,right-c-.227f});
                float a=c-width,b=c+width;
                bool ajar=openFront||grain(seed+445)<(old?.147f:works?.136f:.28f);
                Vec3 shade=scaled(paint,.776f+grain(seed+811)*.347f);
                if(grouped&&grain(seed+139)<.34f)shade=grain(seed+991)<.5f?
                     Vec3{122,139,145}:Vec3{94,108,100};
                sheet(a,b,.093f,bottom,upper,ajar?Vec3{43,42,37}:shade);
                if(!ajar)opening(m,old?Boards:Shutter);
                else{
                    float top=upper-(upper-bottom)*(.19f+grain(seed+715)*.24f);
                    sheet(a,b,.108f,top,upper,scaled(shade,.77f));
                    opening(m,old?Boards:Shutter);
                }
                // Projecting jambs and a boxed head to each roller/sliding door.
                for(float u:{a-.108f,b})sheet(u,u+.108f,.159f,bottom,upper,trim);
                sheet(a-.128f,b+.128f,.195f,upper,upper+.177f,scaled(trim,1.22f));
                quad(m,point(a-.128f,.207f,upper),point(b+.128f,.207f,upper),
                     point(b+.128f,.02f,upper),point(a-.128f,.02f,upper),scaled(trim,.53f));
                if(old&&!ajar)sheet(c-.045f,c+.045f,.159f,bottom,upper,trim);
                if(works&&std::max(right-b,a-left)>1.54f&&open>2.39f){
                    float u=right-b>a-left?b+.896f:a-.896f;
                    sheet(u-.491f,u+.491f,.095f,bottom,bed+2.11f,scaled(paint,.76f));
                    opening(m,Door);
                    sheet(u-.60f,u+.60f,.152f,bed+2.108f,bed+2.234f,trim);
                }
                if(grouped&&open>2.78f){
                    float room=right-b>a-left?a-left:right-b;
                    if(room>=2.17f){
                        float u=right-b>a-left?a-1.137f:b+1.137f;
                        sheet(u-.685f,u+.685f,.085f,bed+1.153f,bed+2.223f,{85,101,108});
                        opening(m,Casement);
                    }
                }
            }else if(old){
                if(step>2.5f&&open>2.52f){
                    for(float u:{c-.186f*step,c+.186f*step})
                        sheet(u-.086f,u+.086f,.062f,lip-1.555f,lip-.68f,{55,53,47});
                }
            }else if(works&&step>3.5f&&open>2.77f&&grain(seed+17)<.72f){
                // High window band, separated by mullions. Keep the head
                // level across the windows even when the ground rises.
                int n=std::clamp(int(step*.55f),2,6);
                float high=std::min(lip-.557f,bed+4.65f);
                for(int k=0;k<n;k++){
                    float u=c+(.675f*step)*((k+.5f)/n-.5f),w=.316f*step/n;
                    sheet(u-w,u+w,.064f,high-.912f,high,{89,104,111});
                    opening(m,Casement);
                }
            }else if(!small&&open>3.1f){
                sheet(left+.42f,right-.42f,.071f,lip-.83f,lip-.46f,scaled(trim,.63f));
                opening(m,Shutter);
            }
        }
        if(end&&peak>.884f&&h.w>5.4f){
            for(int k=0;k<sheds;k++){
                float c=-y+lane*(k*2+1),w=std::min(.66f,lane*.23f);
                sheet(c-w,c+w,.077f,eave+.11f,eave+std::min(.765f,peak*.54f),scaled(trim,.65f));
                opening(m,Shutter);
            }
        }
    }
    return;
}
