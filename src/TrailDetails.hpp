#pragma once
// Internal to ridge, included after the gate helpers in Pasture.hpp.
// These are OSM nodes, independent of the optional OS OpenMap cover mask.
struct TrailItem { int type; XY p,along; int way; };
inline std::vector<TrailItem> readTrails(const std::string& root){
    std::ifstream file(root+"/TrailDetails.txt");
    int count=0;std::string key;
    if(!(file>>key>>count)||key!="SDT1"||count<0||count>4096)return {};
    std::vector<TrailItem> items(count);
    for(auto& a:items){
        if(!(file>>a.type>>a.p.x>>a.p.y>>a.along.x>>a.along.y>>a.way)||
            a.type<1||a.type>5||a.way<1||a.way>3||!(a.p.x>10&&a.p.x<23990&&a.p.y>10&&a.p.y<8990)||
            !(std::abs(a.along.dot(a.along)-1)<.001f))return {};
    }
    return items;
}
inline void trailFurniture(Scene& s, std::vector<Opening>& inferred,const std::vector<TrailItem>& items,
                           std::vector<Opening>& reserved,const GroundLight& sun){
    // Drop an inferred crossing if there is a tagged alternative nearby.
    // Leave the other inferred sites intact for areas with patchy coverage.
    inferred.erase(std::remove_if(inferred.begin(),inferred.end(),[&](const Opening& a){
        for(auto &m:items)if(m.type<=3&&(a.p-m.p).length()<7.f)return true;
        return false;
    }),inferred.end());
    reserved=inferred;
    std::vector<std::vector<TrailItem>> bins(cols*rows);
    for(auto &m:items)bins[cellOf(m.p)].push_back(m);
    int tally[6]={};
    for(int cell=0;cell<cols*rows;cell++){
        int first=int(s.world.size());
        for(auto m:bins[cell]){
            const auto p=m.p, up=m.along;
            XY side{up.y,-up.x};
            float half=m.type==1?(m.way==3?1.85f:m.way==2?1.12f:.78f):.76f;
            if(m.type<=3){
                if(nearGate(p,reserved,.25f))continue;
                reserved.push_back({p,side,half});
            }
            ++tally[m.type];
            // x across path, y along. Each support is buried in its own
            // terrain facet. Upper rails interpolate the ground at each end.
            const float z=landZ(s.land,p);
            auto base=[&](float x,float y){return landZ(s.land,p+side*x+up*y)-z;};
            auto point=[&](float x,float y,float h){
                auto q=p+side*x+up*y;return Vec3{q.x,q.y,z+h};
            };
            auto box=[&](float x,float y,float x2,float y2,float h,float top,Vec3 c,float slope=0){
                Vec3 a=point(x,y,h),b=point(x2,y,h+slope),d=point(x,y2,h),e=point(x,y,top),
                     f=point(x2,y,top+slope),g=point(x2,y2,top+slope),j=point(x2,y2,h+slope),l=point(x,y2,top);
                quad(s.world,a,b,f,e,c,.8f);quad(s.world,b,j,g,f,c,.8f);
                quad(s.world,j,d,l,g,c,.8f);quad(s.world,d,a,e,l,c,.8f);
                quad(s.world,e,f,g,l,scaled(c,1.09f));quad(s.world,d,j,b,a,scaled(c,.72f));
            };
            Vec3 oak=scaled({142,121,92},.84f+.25f*grain(uint32_t(p.x*27+p.y*563)));
            Vec3 zinc{145,150,144}, timber{176,153,113};
            auto post=[&](float x,float y,float high,float r){
                float h=base(x,y);box(x-r,y-r,x+r,y+r,h-.14f,h+high,oak);
                XY q=p+side*x+up*y;
                if(locality(q))drape(s,sun,q,q+XY{-1.92f*high,1.18f*high},
                    {-.524f,-.852f},{-.524f,-.852f},0,r,.53f,.45f,true);
            };
            if(m.type==4){
                post(0,0,2.35f,.075f);
                // A fingerpost follows the local way. No invented place names.
                for(int i=0;i<2;i++){
                    float a=i?-.88f:.06f,h=i?1.81f:2.07f;
                    box(-.039f,a,.039f,a+.82f,h,h+.18f,timber);
                    float end=i?a+.08f:a+.64f;
                    box(-.05f,end,.05f,end+.09f,h+.04f,h+.13f,{206,181,67});
                }
            }else if(m.type==5){
                for(float y:{-.63f,.63f}){
                    post(-.18f,y,.46f,.065f);post(.18f,y,.88f,.065f);
                }
                for(float x:{-.24f,-.08f,.08f})box(x,-.88f,x+.14f,.88f,.46f,.525f,timber);
                for(float h:{.59f,.77f})box(.07f,-.88f,.11f,.88f,h,h+.143f,timber);
            }else if(m.type==2){
                post(-half,0,1.34f,.077f);post(half,0,1.08f,.077f);
                for(float h:{.42f,.74f,.96f})
                    box(-half+.07f,-.042f,half-.07f,.042f,h,h+.082f,oak);
                for(float dir:{-1.f,1.f}){
                    float y=dir*.39f;post(0,y,.34f,.066f);
                    box(-.43f,y-.13f,.43f,y+.13f,.34f,.42f,timber);
                }
            }else{
                for(float x:{-half,half})post(x,0,1.31f,.082f);
                // Open the leaf along the verge. Moving figures use the
                // centreline, so a closed gate would cut through their legs.
                float len=1.88f*half;
                float fall=base(-half,len)-base(-half,0);
                float lift=base(-half,0)+std::max(0.f,fall);
                auto metal=m.type==1&&m.way==3;
                Vec3 c=metal?zinc:timber;
                box(-half-.05f,len-.055f,-half+.05f,len+.055f,lift+.13f,lift+1.21f,c);
                for(float h:{.18f,.474f,.768f,1.062f})
                    box(-half-.032f,.084f,-half+.032f,len-.05f,lift+h,lift+h+.077f,c);
                // Slim diagonal brace from lower hinge to upper latch.
                auto brace=[&](float x,float y,float dz){
                    return point(x-half,y,lift+.185f+.88f*(y/len)+dz);
                };
                auto a=brace(.035f,.075f,0),b=brace(.035f,len-.05f,0),
                     c0=brace(.075f,len-.05f,0),d=brace(.075f,.075f,0);
                auto e=brace(.035f,.075f,.09f),f=brace(.035f,len-.05f,.09f),
                     g=brace(.075f,len-.05f,.09f),j=brace(.075f,.075f,.09f);
                quad(s.world,a,e,f,b,c);quad(s.world,d,c0,g,j,c);
                quad(s.world,e,j,g,f,c);quad(s.world,a,b,c0,d,c);
                if(m.type==3){
                    for(float x:{-half,half}){
                        post(x,-.94f,1.23f,.066f);
                        for(float h:{.46f,.91f})box(x-.045f,-.89f,x+.045f,-.081f,h,h+.1f,oak);
                    }
                    for(float h:{.46f,.91f})box(.14f,-.97f,half-.06f,-.91f,h,h+.10f,oak);
                }
            }
        }
        finish(s,cell,first,195,0);
    }
    fprintf(stderr,"Trail models: %d gates, %d stiles, %d kissing gates, %d fingerposts, %d benches. %zu inferred gates remain.\n",
        tally[1],tally[2],tally[3],tally[4],tally[5],inferred.size());
}
