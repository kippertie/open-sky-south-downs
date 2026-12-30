#pragma once
// Included inside ridge::Roof. Surveyed wall and roof materials take
// precedence. Else choose a local stock and a separate refurbishment per
// building. Nothing here is a claim to know the colour of a given house.
int roofLanes(const House& h)const{
    if(h.runs)return h.runs;
    if((h.style>>3)!=0||h.w<12.8f)return 1;
    if(h.use==2&&!(h.fit&8))return std::clamp(int(h.w/5.3f+.55f),2,5);
    if(h.use!=1||h.w<18.4f||h.fabric==15||!rise||rise>=2.3f)return 1;
    return std::clamp(int(h.w/11.2f+.55f),2,5);
}
float laneRise(const House& h,int lanes)const{
    if(h.runs||lanes==1)return rise;
    return std::min(1.85f,.5f*h.w/lanes*(h.use==2?.41f:.28f));
}
float planeWear(const House& h)const{
    if((h.use!=0&&h.use!=7)||h.survey.tile()||reed||rise<.5f)return 0.f;
    // A repair belongs to the same physical slope even when a building
    // is turned round to put its primary door on the street.
    float flip=std::abs(h.u.x)>.63f?h.u.x:h.u.y;
    float delta=grain(key+3721)-.5f;
    float factor=grain(key+3381)<.117f?.184f:.062f;
    return (flip<0?-factor:factor)*delta;
}
int lights(const House& h)const{
    if(h.w<5.6f||h.l<12.f||h.covering==3||h.use==2)return 0;
    if(!(h.use==1||h.use==8||h.fabric==15))return 0;
    if(cover!=Zinc&&cover!=Tar)return 0;
    if(grain(key+664)<(h.fabric==15||h.survey.units()?.16f:.34f))return 0;
    return std::clamp(int(h.l/(6.2f+3.1f*grain(key+665))+.5f),1,19);
}
bool mobile(const House& h)const{
    int kind=h.survey.accommodation();
    return kind==1||kind==4||(!kind&&h.l>=6.43f&&h.l>h.w*1.73f);
}
void fitted(const House& h){
    bool home=h.use==0||h.use==7;
    bool painted=false;
    if(h.plate){
        height=.1f*h.plate;
        if(h.fit&8)rise=.1f*h.crown;
    }
    int floors=h.style&7;
    if((home||h.use==3)&&!(h.fit&4)&&floors>=2&&h.plate&&h.covering!=3&&rise>.89f){
        // An asymmetric pitch or a steep rear extension can pull the
        // fitted eave too low for the recorded windows. Borrow only what
        // fits under the surveyed peak and retain a roof at the top.
        float available=std::min(rise*.49f,rise-.78f);
        float floorHeight=home?(floors==2?2.18f:2.245f):2.45f;
        float correction=std::clamp(floorHeight*floors-height,0.f,available);
        rise-=correction;height+=correction;
    }
    if(!rise||h.row()||h.surveyedPitch()||h.fit&4)hip=0.f;
    if(h.row()&&!h.plate&&home){
        // Two halves of one developer's roof have a common baseline
        // unless we can actually measure the step up the hill.
        height=(floors?2.59f*floors:h.fabric==4?2.72f:5.16f)+grain(h.family*109u+8)*.51f;
        rise=std::min(4.3f,h.w*(.265f+.11f*grain(h.family*109u+71)));
    }
    float e=h.p.x*.001f+502,n=h.p.y*.001f+108;
    uint32_t district=uint32_t(int(e*7.4f))*6353u+uint32_t(int(n*7.4f))*2377597u;
    auto local=[&](float x,float y,float a,float b){
        auto dx=(e-x)/a,dy=(n-y)/b;
        return sat((1.17f-dx*dx-dy*dy)*2.4f);
    };
    float purbeck=std::max(local(395,81,14,7.8f),local(393,78,19,5));
    float cotswold=std::max({local(402,220,21,45),local(417,230,18,18),local(381,179,15,23)});
    float dark=std::max({local(283,347,64,60),local(263,300,24,65),local(300,493,77,91),
                         local(358,411,64,47),local(237,558,118,150),local(297,782,221,207)});
    float upland=std::max({local(305,235,30,33),local(290,261,39,51),local(257,252,37,33),
                          local(290,193,26,23),local(277,333,51,53)});
    float stone=std::max({purbeck,cotswold,dark,.66f*upland,local(184,61,66,50)});
    uint32_t stock=h.row()?uint32_t(h.family)*82361u:district;
    float a=grain((grain(key+209)<.65f?stock:key)+107);
    float b=grain((grain(key+200)<.79f?stock:key)+93);
    float d=grain(key+117),wash=grain(key+683);
    if(home){
        // Neighbouring roofs are usually related in hue. The house key
        // controls replacements, weathering and individually painted fronts.
        float slate=std::max(local(248,362,53,30),local(275,373,42,26));
        if(b<.26f+.53f*stone+.176f*slate+.196f*upland){
            cover=Slate;tile={78,82,86};
            if(slate>.55f)tile=grain(stock+93)<.54f?Vec3{79,80,88}:Vec3{77,81,85};
            if(b<.64f*purbeck){tile={121,116,103};cover=Clay;}
            if(b<.67f*cotswold){tile={122,116,99};cover=Clay;}
        }else if(b<.68f){
            cover=Clay;tile=b<.43f?Vec3{126,83,67}:Vec3{105,80,70};
        }else{
            cover=b<.91f?Pantile:Clay;
            tile=b<.78f?Vec3{106,92,83}:b<.91f?Vec3{83,76,70}:Vec3{109,83,69};
        }
        painted=grain(key+207)<(h.row()?.23f:.13f)||a<.12f;
        if(!painted){
            if(a<.17f+stone*.76f){
                finish=Flint;
                wall=cotswold>.46f?Vec3{187,169,132}:purbeck>.43f?Vec3{174,163,141}:
                     dark>.5f?Vec3{137,133,121}:upland>.6f?Vec3{149,129,113}:Vec3{159,152,139};
            }else{
                finish=Brick;
                wall=a>.83f?Vec3{163,128,105}:a>.57f?Vec3{149,103,82}:
                     a>.36f?Vec3{138,97,84}:Vec3{157,135,111};
            }
        }
    }
    if(h.use==3){
        // Several adjoining wings of one civic building should retain
        // a common facing across a roof step or a courtyard. Long flat
        // commercial decks have a weathering layer of their own.
        float batch=grain(uint32_t(h.family)*493u+5u);
        float chill=std::max(dark,local(248,362,53,30));
        bool metal=h.fabric==15||(!rise&&h.l*h.w>680.f&&h.fabric!=17&&height<13.5f);
        if(metal){
            wall=batch<.53f?Vec3{144,145,139}:Vec3{160,162,159};finish=Zinc;
            tile=batch<.61f?Vec3{134,139,138}:Vec3{118,120,118};cover=Zinc;
        }else{
            if(batch<.095f+.89f*stone){
                finish=Flint;wall=cotswold>.59f?Vec3{180,164,135}:chill>.46f?
                    Vec3{131,130,125}:Vec3{158,150,139};
            }else if(batch<.74f){
                finish=Brick;wall=batch<.47f?Vec3{147,103,82}:Vec3{134,102,91};
            }else{
                finish=Render;wall={189,184,169};
            }
            if(!rise){tile={104,103,98};cover=Tar;}
            else if(batch<.37f+.62f*chill){
                cover=Slate;tile=chill>.52f?Vec3{78,81,86}:Vec3{85,84,81};
            }else{
                tile=batch>.84f?Vec3{119,86,71}:Vec3{98,82,77};cover=Clay;
            }
        }
        tile=scaled(tile,.943f+.107f*d);wall=scaled(wall,.964f+.068f*grain(key+487));
    }
    if(h.use==1||h.use==8||h.fabric==15){
        float stock=grain(uint32_t(h.family)*3631u+11u);
        bool works=h.fabric==15||(h.survey.units()&&h.l>=38.f);
        bool old=!works&&h.w<14.25f&&rise>.89f&&height<6.2f&&
                 (rise>.197f*h.w||stock<.157f+.34f*stone);
        hip=0.f;cladding=-1;
        if(old){
            if(stock<.24f+.64f*stone){
                finish=Flint;
                wall=cotswold>.5f?Vec3{166,152,125}:dark>.45f?
                    Vec3{127,125,116}:Vec3{153,146,129};
            }else if(stock<.69f){
                finish=Brick;wall={138,97,79};
            }else{
                finish=Boards;wall=stock<.85f?Vec3{97,86,71}:Vec3{69,66,60};
            }
            cover=b<.18f?Zinc:b<.63f+.31f*dark?Slate:Clay;
            tile=cover==Zinc?Vec3{115,116,108}:cover==Slate?Vec3{85,85,82}:Vec3{112,83,71};
        }else{
            finish=works||stock>.28f?Zinc:Boards;
            wall=works?(stock<.21f?Vec3{93,110,119}:stock<.52f?Vec3{130,142,145}:
                stock>.85f?Vec3{98,109,99}:Vec3{166,166,154}):
                (stock<.22f?Vec3{94,84,70}:stock<.48f?Vec3{88,99,77}:
                 stock<.79f?Vec3{112,116,102}:Vec3{135,132,113});
            cover=(!rise&&stock>.81f)?Tar:Zinc;
            tile=cover==Tar?Vec3{96,96,93}:works?
                   (stock>.39f?Vec3{143,147,144}:Vec3{116,123,128}):
                   stock<.29f?Vec3{101,105,97}:stock<.49f?Vec3{89,97,87}:
                   stock<.89f?Vec3{128,128,119}:Vec3{120,96,81};
        }
        wall=scaled(wall,.931f+.116f*d);
        tile=scaled(tile,.89f+.207f*grain(key+415));
    }
    if(h.use==5){
        bool garage=h.fabric==12||(h.fabric<2&&h.l>4.75f&&h.w>=2.8f&&h.w<=8.05f);
        bool added=h.fit&4;
        // Small garages on an estate tend to share wall materials.
        // Timber sheds have their own paint and faded felt colours.
        float state=grain(key+998);
        float stock=grain(district+840);
        if(garage||added){
            if(stock<.34f+stone*.31f){
                finish=stone>.44f?Flint:Render;
                wall=finish==Flint?Vec3{158,149,132}:Vec3{185,181,167};
            }else{
                finish=Brick;
                wall=stock>.78f?Vec3{152,119,94}:Vec3{134,97,80};
            }
        }else{
            finish=state<.26f?Boards:Shiplap;
            wall=state<.22f?Vec3{93,103,84}:state<.38f?Vec3{97,94,81}:
                 state<.84f?Vec3{124,98,76}:Vec3{130,128,109};
        }
        if(!h.plate&&!(h.fit&8))height=garage?2.18f+.52f*state:2.01f+.44f*state;
        if(!(h.fit&8)&&!(h.style>>3)&&!h.covering&&!added&&
           ((garage&&grain(key+842)<.56f)||!garage)){
            rise=std::min(.32f*h.w,garage?1.54f:.71f)*(.66f+.32f*state);
        }
        if(rise>.12f&&garage){
            cover=stock<.38f?Slate:Clay;
            tile=cover==Slate?Vec3{87,90,93}:Vec3{119,86,70};
        }else{
            cover=state<.12f?Zinc:Tar;
            tile=state<.12f?Vec3{142,144,135}:state<.39f?Vec3{86,99,86}:Vec3{91,89,85};
        }
        tile=scaled(tile,.85f+.25f*state);wall=scaled(wall,.85f+.224f*grain(key+713));
    }
    if(h.use==6){
        // Holiday structures retain the plan's surveyed height where
        // it is plausible. A lone return from the canopy above a 3 m
        // wide caravan is a poor reason to turn it into a tower.
        bool van=mobile(h),wood=h.survey.accommodation()==2;
        float same=grain(district+1741);
        float group=grain((grain(key+788)<.648f?district:key)+1447);
        float age=grain(key+8326);
        cladding=-1;hip=0.f;
        if(van){
            finish=Shiplap;
            wall=group<.38f?Vec3{205,202,183}:group<.59f?Vec3{182,190,177}:
                 group<.76f?Vec3{182,177,154}:group<.903f?Vec3{193,195,191}:Vec3{150,168,153};
            float stock=grain((age<.31f?key:district)+3351);
            tile=stock<.29f?Vec3{104,113,112}:stock<.47f?Vec3{107,127,114}:
                 stock<.83f?Vec3{170,173,164}:Vec3{194,190,176};
            cover=stock<.29f?Tar:Zinc;
            // Common shallow pitches, and older flat roofs among them.
            float cap=std::min(.84f,.154f*h.w);
            bool level=(h.style>>3)==1||(!rise&&same<.21f&&age<.73f);
            float peak=height+rise;
            if(!h.plate||peak<2.31f||peak>4.64f)peak=2.86f+.34f*same+.285f*age;
            rise=level?0.f:std::min(cap,std::max(.245f,.53f*rise+h.w*(.044f+.039f*age)));
            height=std::clamp(peak-rise,2.38f,3.54f);
        }else{
            finish=wood||group<.37f?Shiplap:group<.6f?Brick:Render;
            wall=finish==Brick?Vec3{156,112,90}:finish==Render?
                 (d<.63f?Vec3{213,210,192}:Vec3{191,182,154}):wood?
                 (group<.48f?Vec3{133,101,75}:group<.75f?Vec3{105,91,79}:Vec3{111,124,105}):
                 (d<.22f?Vec3{164,185,184}:d<.41f?Vec3{161,169,145}:Vec3{199,195,177});
            cover=same<.16f&&!wood?Clay:same<.57f?Slate:Tar;
            tile=cover==Clay?Vec3{132,90,74}:cover==Slate?Vec3{91,94,94}:
                  wood&&age<.46f?Vec3{83,99,88}:Vec3{105,105,97};
            if(!h.plate||height+rise>6.54f){
                height=2.41f+same*.29f+.23f*age;
                rise=(h.style>>3)==1?0.f:std::clamp(h.w*(.139f+.083f*same),.51f,1.81f);
            }else{
                height=std::max(height,2.23f);
                if(!rise)cover=Tar;
            }
        }
        wall=scaled(wall,.915f+.151f*grain(key+741));
        tile=scaled(tile,.87f+.243f*age);
    }
    if(home){
        // Give traditional centre streets a local palette without carrying
        // it into every newer estate. Adjoining buildings often share the
        // roof covering. They have separate refurbishment and paint rolls.
        Hamlet cue=Hamlet::near(h.p);
        int w=cue.walls,r=cue.roofs;
        float localRoll=grain((h.row()?stock:key)+658);
        float familySkin=grain((h.row()&&grain(key+891)<.63f?stock:key)+7296);
        float place=cue.influence;
        float old=(!rise||h.l*h.w>265.f||h.fabric==8)?.47f:1.f;
        if(!h.covering&&rise&&r&&localRoll<old*place){
            bool peg=r&Hamlet::KentPegTile;
            float plain=(r&(Hamlet::PlainClayTile|Hamlet::KentPegTile))?(peg?1.04f:.91f):0.f;
            float natural=(r&Hamlet::NaturalSlate)?(w&Hamlet::Flint?.62f:1.4f):0.f;
            float flag=(r&Hamlet::StoneSlate)?(cotswold>.35f?2.24f:.39f):0.f;
            float pantile=(r&Hamlet::Pantile)?.72f:0.f;
            float sel=grain((h.row()?stock:key)+2296)*(plain+natural+flag+pantile);
            if(sel<natural){
                cover=Slate;
                tile=b<.42f?Vec3{75,78,84}:b<.68f?Vec3{85,88,90}:Vec3{84,84,83};
            }else if(sel<natural+flag){
                cover=Slate;
                tile=cotswold>.35f?Vec3{121,114,98}:Vec3{108,105,98};
            }else if(sel<natural+flag+plain){
                cover=Clay;
                tile=b<.29f?Vec3{108,78,69}:b>.77f?Vec3{135,88,69}:Vec3{119,82,66};
                if(peg)tile=scaled(tile,.921f);
            }else if(pantile){
                cover=Pantile;tile=b>.53f?Vec3{128,85,64}:Vec3{102,85,77};
            }
        }
        if(w&&grain(key+2156)<place*old){
            if(!h.facing){
                float exposed=(w&Hamlet::Flint)?.8f:0.f;
                float red=(w&Hamlet::Brick)?1.f:0.f;
                float light=(w&(Hamlet::Limewash|Hamlet::Render))?.53f:0.f;
                float cut=(w&Hamlet::CotswoldLimestone)?2.3f:(w&Hamlet::Sandstone)?1.17f:
                          (w&(Hamlet::LocalStone|Hamlet::Limestone|Hamlet::PurbeckStone))?.85f:0.f;
                float pick=familySkin*(exposed+red+light+cut);
                // Keep the original annual repair/paint draw for a small
                // fraction of both rows and detached homes.
                painted=grain(key+2157)<(h.row()?.142f:.074f);
                if(pick<exposed){
                    wall=grain(key+268)<.52f?Vec3{145,141,135}:Vec3{164,157,142};
                    if((w&Hamlet::ChalkClunch)&&familySkin<.119f)wall={184,176,154};
                    finish=Flint;
                }else if(pick<exposed+cut){
                    finish=Flint;
                    wall=(w&Hamlet::CotswoldLimestone)?Vec3{184,168,137}:
                          (w&Hamlet::Sandstone)?Vec3{151,127,111}:
                          purbeck>.34f?Vec3{172,161,144}:dark>.35f?Vec3{132,128,120}:Vec3{165,152,131};
                }else if(pick<exposed+cut+red){
                    finish=Brick;
                    wall=a<.42f?Vec3{142,89,71}:a>.71f?Vec3{159,113,85}:Vec3{132,89,78};
                }else if(light)painted=true;
            }
            if(w&Hamlet::TileHanging)cladding=grain(key+299)<.29f?Clay:-1;
            if(w&Hamlet::Weatherboard&&grain(key+197)<.18f)cladding=Shiplap;
            if(w&Hamlet::TimberFrame&&height>4.28f&&rise>1.36f&&
               grain(key+560)<.114f&&!h.facing&&h.l<=15.f)surround=2;
        }
        if(!h.facing&&surround==2){painted=true;cladding=-1;}
        bool masonry=h.facing==2||(!h.facing&&!painted&&finish==Flint);
        if((masonry||surround==2)&&cladding==Render)cladding=-1;
        if(masonry&&rise>.8f){
            bool dressed=(w&Hamlet::Flint)&&grain(key+2084)<std::min(.875f,place+.27f);
            if(dressed)surround=1;
            else if((dark>.52f||cotswold>.52f||purbeck>.5f)&&grain(key+2087)<.37f)surround=3;
        }
    }
    switch(h.facing){
        case 1:finish=Brick;wall={148,104,84};break;
        case 2:finish=Flint;wall=cotswold>.4f?Vec3{188,168,136}:Vec3{164,156,139};break;
        case 4:finish=Boards;wall={105,97,84};break;
        case 5:finish=Zinc;wall={142,142,135};break;
        case 6:finish=Panes;wall={124,143,148};break;
    }
    if((painted&&!h.facing)||h.facing==3){
        static constexpr Vec3 limewash[]={{219,210,188},{206,205,195},{220,219,213},{178,189,181},
          {201,182,165},{210,199,174},{219,217,202},{184,189,191},{201,199,190}};
        wall=limewash[size_t(wash*std::size(limewash))];finish=Render;
    }
    if(h.facing)cladding=-1;
    switch(h.covering){
        case 1:tile={82,86,90};cover=Slate;break;
        case 2:tile={119,88,74};cover=Clay;break;
        case 3:{
            // A weathered straw covering goes grey-brown. Bright newly
            // re-dressed roofs should be the occasional exception.
            float age=grain(key+3083);
            tile=age<.11f?Vec3{152,128,88}:age<.36f?Vec3{125,111,87}:
                 age>.76f?Vec3{96,90,79}:Vec3{110,101,83};
            cover=Clay;cladding=-1;
            reed=home&&!h.frontGable()&&!(h.fit&4)&&h.l>=4.6f&&h.l<33.f&&h.w>=3.45f&&h.w<15.5f&&
                 (h.style>>3)!=1&&(rise>.54f||height>=5.f);
            if(reed){
                // Preserve the measured total. The shoulder samples fall
                // well above the wall plate on a steep thatched slope.
                float total=height+rise;
                rise=std::min(total-2.84f,std::max(rise,std::min(h.w*.421f,4.66f)));
                height=total-rise;
                if(hip>0.f)hip=std::min(h.l*.294f,.349f*h.w);
            }
            break;
        }
        case 4:tile={76,74,72};cover=Tar;break;
        case 5:tile={137,139,134};cover=Zinc;break;
        case 6:tile={156,171,168};cover=Panes;break;
        default:if(!rise&&home){tile={89,87,83};cover=Tar;}
    }
    // Surface-specific observations only. A named colour is interpreted
    // in the palette compiler. Preserve recorded material and the subtle
    // texture on an explicitly painted brick or stone house.
    auto paint=[](const uint8_t *c){return Vec3{float(c[0]),float(c[1]),float(c[2])};};
    if(h.survey.colour()){
        wall=paint(h.survey.wall);
        cladding=-1;
        if(!h.facing){
            if(std::min({wall.x,wall.y,wall.z})>174.f||wall.y>wall.x+13.f||wall.z>wall.y+9.f)finish=Render;
            if(wall.x>wall.y+30.f&&wall.z+28.f<wall.x&&wall.x<174.f)finish=Brick;
            if(surround==2)surround=0;
        }
    }
    if(h.survey.tile()){
        tile=paint(h.survey.roof);
        if(!h.covering&&rise>.2f){
            if(tile.x-tile.z>19.f)cover=Clay;
            else if(tile.x<107.f&&tile.z>=tile.x-7.f)cover=Slate;
        }
    }
    // Some houses have since had just one roof plane renewed. Keep most
    // changes subtle enough to read as wear from circuit height.
    if(home||h.covering)tile=scaled(tile,1.f+(h.survey.tile()?.084f:.23f)*(d-.5f));
    if(home||h.facing)wall=scaled(wall,1.f+(h.survey.colour()?.055f:.142f)*(grain(key+487)-.52f));
}
