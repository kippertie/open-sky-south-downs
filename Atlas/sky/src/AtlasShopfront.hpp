// Ground-floor public-facing premises. Scenery estimates for colour
// and furnishing are based on the mapped use. No names or text textures.
// Opening positions follow the same elevation as the door and upper bays.
bool premise=primary&&h.survey.trade()&&!h.noStep&&extent>1.67f;
if(premise){
    auto face=[&](float along,float depth,float height){
        if(gable)return endPoint(along,depth,height);
        return pt(-along*normal,middle+normal*(half+depth),height);
    };
    int kind=h.survey.trade();
    bool inn=kind==Survey::Pub||kind==Survey::Hotel||kind==Survey::Bar;
    bool food=kind==Survey::Cafe||kind==Survey::Restaurant||kind==Survey::Bakery||
              kind==Survey::Grocer||kind==Survey::Takeaway;
    bool red=kind==Survey::Butcher||kind==Survey::PostOffice;
    bool bank=kind==Survey::Bank;
    auto pick=[&](int s){return grain(key+71377u*s);};
    // Leave a practical minimum ground-floor height below the first
    // upstairs sash, including when the street slopes down one end.
    int door=doorBay(h,1,0,bays);
    float module=2.f*extent/bays;
    float at=-extent+(door+.5f)*module;
    float pavement=baseAt(face(at,.16f,0));
    float ceiling=eave-.215f;
    if(levels>1)ceiling=std::min(ceiling,eave-(levels-2)*pitch-1.96f);
    float height=std::min(pavement+(inn?2.74f:bank?2.91f:2.67f),ceiling-.098f);
    if(height<pavement+1.983f||module<1.47f)premise=false;
    if(premise){
        Vec3 greens[]={{43,67,60},{65,90,78},{70,79,69},{46,69,75}};
        Vec3 timber[]={{79,52,44},{66,56,49},{126,91,70},{109,89,67}};
        Vec3 maroon[]={{131,59,50},{105,50,44},{144,61,52},{102,59,53}};
        Vec3 blues[]={{71,88,103},{71,84,90},{60,78,99},{62,79,86}};
        Vec3 pale[]={{185,175,155},{207,196,172},{175,180,162},{152,159,145}};
        int c=std::min(3,int(pick(7)*4));
        Vec3 paint=bank?blues[c]:red?maroon[c]:kind==Survey::Pharmacy?greens[1]:
                   inn?(pick(12)<.41f?greens[c]:pick(12)<.72f?timber[c]:maroon[c]):
                   food?(pick(11)<.39f?greens[c]:pick(11)<.69f?pale[c]:maroon[c]):
                   pick(9)<.24f?pale[c]:pick(9)<.53f?blues[c]:pick(9)<.81f?greens[c]:timber[c];
        Vec3 line=scaled(paint,1.19f),shade=scaled(paint,.71f),gold{184,152,93};
        Vec3 cream{208,201,181},lead{82,85,84};
        auto rect=[&](float l,float r,float d,float low,float high,Vec3 colour,float ao=1.f){
            if(high<=low+.025f||r<=l+.027f)return;
            quad(m,face(l,d,low),face(r,d,low),face(r,d,high),face(l,d,high),colour,ao);
        };
        auto shelf=[&](float l,float r,float in,float out,float top,Vec3 colour){
            quad(m,face(l,out,top),face(r,out,top),face(r,in,top),face(l,in,top),colour);
        };
        float band=std::min(.44f,std::max(.215f,height-pavement-2.127f));
        if(inn)band*=.74f;
        float head=height-band;
        float reach=extent-.108f;
        // Timber fascia with panelling, projecting cornice and water table.
        rect(-reach,reach,.164f,head,height,paint,.883f);
        rect(-reach,reach,.212f,height-.066f,height+.014f,line);
        shelf(-reach,reach,.027f,.217f,height+.014f,lead);
        rect(-reach,reach,.19f,head-.055f,head+.029f,shade);
        // A thin painted line, independent of the applied cornice.
        if(!bank&&pick(43)<.59f)
            rect(-reach+.14f,reach-.14f,.21f,head+.069f,head+.11f,inn?gold:cream);
        bool blind=!inn&&!bank&&height>pavement+2.52f&&pick(36)<(food?.635f:.218f);
        int entrance=std::clamp(door,0,bays-1);
        for(int i=0;i<bays;++i){
            float mid=-extent+(i+.5f)*module;
            float ground=baseAt(face(mid,.14f,0));
            float halfWidth=std::min(.48f*module-.074f,inn?.967f:1.83f);
            float l=mid-halfWidth,r=mid+halfWidth;
            bool doorHere=i==entrance;
            if(doorHere){
                float w=std::min(halfWidth-.052f,bank?.775f:.57f);
                l=mid-w;r=mid+w;
            }
            Vec3 frame=inn&&pick(60)>.66f?cream:paint;
            if(head-ground<1.14f)continue;
            float sill=doorHere?ground-.193f:ground+(inn?.721f:bank?.608f:.373f);
            float top=head-.104f;
            if(top<sill+.405f)continue;
            float trim=std::min(.114f,module*.5f-halfWidth);
            // Deep painted jambs, timber kick plates and a recessed door.
            if(!inn)rect(mid-module*.492f,mid+module*.492f,.103f,ground-.48f,head,paint,.839f);
            for(float j:{l-trim,r}){
                rect(j,j+trim,.196f,ground-.35f,head+.014f,frame,.779f);
                rect(j-.029f,j+trim+.029f,.213f,head-.218f,head-.107f,line);
            }
            Vec3 tint=doorHere?scaled(paint,1.31f):scaled(Vec3{113,126,130},.84f+.286f*pick(80+i));
            rect(l,r,.144f,sill,top,tint);
            opening(m,doorHere?Door:inn?Sash:Casement);
            if(levels==1&&eave-height>1.42f&&height-ground>2.33f&&module>1.92f){
                // High single-storey retail units often have an upper
                // bank of fixed lights. Respect an explicit floor count.
                float halfLight=std::min(.903f,module*.297f);
                float high=eave-.316f;
                float low=std::max(height+.318f,high-1.163f);
                if(high-low>.638f){
                    float a=mid-halfLight,b=mid+halfLight;
                    rect(a-.069f,b+.069f,.081f,low-.085f,high+.074f,frame);
                    rect(a,b,.102f,low,high,{105,115,120});
                    opening(m,inn?Sash:Casement);
                    rect(a-.088f,b+.088f,.146f,low-.107f,low-.034f,scaled(frame,1.19f));
                }
            }
            if(doorHere){
                rect(l-.04f,r+.04f,.211f,top,head-.024f,line);
                shelf(l-.078f,r+.078f,.03f,.318f,ground+.091f,{161,156,139});
                rect(l-.078f,r+.078f,.316f,ground-.13f,ground+.09f,{127,119,99});
                if(inn||bank){
                    rect(l-.22f,r+.22f,.394f,head-.074f,head+.041f,frame);
                    shelf(l-.22f,r+.22f,.139f,.398f,head+.044f,lead);
                }
                continue;
            }
            rect(l-.068f,r+.068f,.212f,sill-.103f,sill,frame);
            shelf(l-.068f,r+.068f,.102f,.217f,sill,scaled(frame,1.14f));
            rect(l-.065f,r+.065f,.201f,top,head-.019f,line);
            if(!inn&&!bank){
                rect(l+.031f,r-.031f,.129f,ground+.046f,sill-.111f,shade);
                int panels=halfWidth>.95f?2:1;
                for(int k=0;k<panels;++k){
                    float a=l+2.f*halfWidth*k/panels,b=a+2.f*halfWidth/panels;
                    rect(a+.066f,b-.066f,.163f,ground+.086f,sill-.15f,line);
                }
            }
            if(blind&&height-ground>2.47f){
                float width=std::min(module*.456f,1.804f);
                int spans=(food&&pick(39)<.73f)?std::clamp(int(width*4.5f),3,9):1;
                float depth=.76f+pick(72)*.395f;
                for(int j=0;j<spans;++j){
                    float a=mid+width*(2.f*j/spans-1.f),b=a+2.f*width/spans;
                    Vec3 cloth=j%2?cream:scaled(paint,1.22f);
                    quad(m,face(a,depth,height-.21f),face(b,depth,height-.21f),
                        face(b,.211f,height-.021f),face(a,.211f,height-.021f),cloth);
                    rect(a,b,depth,height-.334f,height-.206f,scaled(cloth,.93f));
                }
            }
        }
        if(height>pavement+2.428f&&extent>1.94f&&(inn||kind==Survey::PostOffice||
                   kind==Survey::Pharmacy||kind==Survey::Bakery||pick(77)<.243f)){
            // A projecting double-faced hanging sign. A neutral lozenge
            // reads in silhouette without lettering or brand artwork.
            float b=at>0?-1.f:1.f;
            float q=b*(reach-.39f);
            auto board=[&](float a,float d0,float d1,float low,float high,Vec3 colour){
                float s=a<0?-1.f:1.f;
                auto l=face(q+a,d0,low),r=face(q+a,d1,low);
                auto p=face(q+a,d1,high),t0=face(q+a,d0,high);
                if(s<0)quad(m,l,r,p,t0,colour);
                else quad(m,r,l,t0,p,colour);
            };
            float btm=height-.281f,top=height+.532f;
            for(float sign:{-1.f,1.f}){
                board(.031f*sign,.09f,1.15f,top+.06f,top+.116f,{55,54,51});
                board(.041f*sign,.373f,1.067f,btm,top,shade);
                board(.068f*sign,.42f,1.021f,btm+.06f,top-.066f,line);
                board(.092f*sign,.522f,.92f,btm+.18f,top-.173f,inn?gold:cream);
                for(float j:{.46f,.92f})
                    board(.025f*sign,j,j+.054f,top-.03f,top+.078f,{62,61,52});
            }
        }
        if(bank&&extent>3.f){
            // Projecting pale end piers on larger banks.
            for(float u:{-reach,reach-.201f})
                rect(u,u+.204f,.224f,pavement-.286f,height-.02f,{172,166,151},.76f);
        }
    }
}
