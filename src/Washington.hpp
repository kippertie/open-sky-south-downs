#pragma once
// Inside ridge::streets. These are indices in the same local map
// extract as the A24 journeys. Each sign faces inbound traffic. Road
// arrows and give-way markings hug the profiled surface of each arm.
inline void washington(Scene& s,const Map& map,const GroundLight& sun){
    if(map.ways.size()<=10359)return;
    constexpr int entry[]={10162,10315,10293,10359};
    constexpr int ring[]={10279,10349,10348,10345,10322,10324,10323,10356};
    for(int i:entry){
        auto& w=map.ways[i];
        if(w.kind<Main||w.kind>Dual)return;
        auto p=map.points[w.end-1];
        if(std::hypot(p.x-10034.f,p.y-5436.f)>64.f)return;
    }
    int first=int(s.world.size());
    auto deck=[&](XY p){return float(s.traffic.grade.height(s.land,p.x,p.y));};
    auto stroke=[&](XY a,XY b,float width,float brightness){
        if((b-a).length()<.045f)return;
        XY n=(b-a).left()*(.5f*width/(b-a).length());
        XY pts[]={a-n,b-n,b+n,a+n};
        traceStrip(s,pts,0,0,23700,8700,[&](XY p,float,float,float){
            Vec3 c=scaled({.865f,.858f,.793f},brightness*(.29f+.71f*sun.at(p)));
            s.world.push_back({{p.x,p.y,deck(p)+.068f},{12.f,0.f,6.f},c,1.75f});
        });
    };
    auto distance=[&](XY p){
        float gap=1.e5f;
        for(int i:ring){
            auto& w=map.ways[i];
            for(size_t j=w.first;j+1<w.end;++j){
                auto a=map.points[j],v=map.points[j+1]-a;
                auto delta=p-a;
                gap=std::min(gap,(delta-v*sat(delta.dot(v)/std::max(.0001f,v.dot(v)))).length());
            }
        }
        return gap;
    };
    for(int i:entry){
        auto& w=map.ways[i];
        // Walk back up the actual link to meet the curved edge at every
        // lateral ordinate, including oblique merges from the side roads.
        auto at=[&](float d,float lateral){
            size_t j=w.end-1;
            for(;;){
                XY a=map.points[j],v=map.points[j-1]-a;
                float length=std::max(.01f,v.length());
                if(d<=length||j<=w.first+1)return a+v*(d/length)+v.left()*(lateral/length);
                d-=length;--j;
            }
        };
        auto mouth=[&](float lateral){
            float d=0;
            while(d<22.f&&distance(at(d,lateral))<4.35f)d+=.16f;
            return d;
        };
        float half=w.width*.5f-.23f;
        for(int j=0;j<7;++j){
            float a=half*(2.f*(j+.06f)/7.f-1.f),b=half*(2.f*(j+.72f)/7.f-1.f);
            stroke(at(mouth(a),a),at(mouth(b),b),.216f,.92f-.13f*grain(i+21*j));
        }
        // Two lanes, white shaft with a short taper to the arrow.
        float d=mouth(.2f)+9.95f;
        for(int side:{-1,1}){
            const float y=side*half*.51f;
            auto tip=at(d,y);
            stroke(tip,at(d+4.05f,y),.166f,.84f);
            for(float sign:{-.48f,.48f}){
                stroke(tip,at(d+1.63f,y+sign),.143f,.87f);
                stroke(at(d+.41f,y),at(d+1.56f,y+sign*.49f),.12f,.81f);
            }
        }
        auto point=at(0.f,0);
        XY inward=XY{10034.f,5435.f}-point;
        inward=inward*(1.f/inward.length());
        XY position=point+inward*6.05f;
        float z=landZ(s.land,position);
        XY across=inward.left();
        auto pt=[&](float x,float h,float y=0.f){
            auto v=position+across*x+inward*y;
            return Vec3{v.x,v.y,z+h};
        };
        auto panel=[&](float x,float h,float w,float height,float y,Vec3 c){
            quad(s.world,pt(x+w,h,y),pt(x-w,h,y),pt(x-w,h+height,y),pt(x+w,h+height,y),c);
        };
        for(float x:{-.91f,.91f})panel(x,-.16f,.047f,1.47f,.03f,{101,108,101});
        panel(0,.58f,1.374f,.863f,0,{36,42,45});
        for(float x:{-.98f,-.24f,.51f}){
            for(float dy:{-.365f,.365f}){
                auto a=pt(-x,1.012f,-.022f),b=pt(-x-.26f,1.012f,-.022f);
                auto c=pt(-x-.625f,1.012f+dy,-.022f),d=pt(-x-.365f,1.012f+dy,-.022f);
                if(dy>0)quad(s.world,a,b,c,d,{227,226,217});else quad(s.world,d,c,b,a,{227,226,217});
            }
        }
        // Blue direction plate, offset left of the chevrons.
        float mid=1.953f;
        panel(mid,-.08f,.046f,1.524f,0,{128,126,120});
        for(int j=0;j<14;++j){
            float a=j*.448799f,b=a+.448799f;
            triangle(s.world,pt(mid,1.218f,-.048f),pt(mid+.404f*cosf(b),1.218f+.404f*sinf(b),-.048f),
                    pt(mid+.404f*cosf(a),1.218f+.404f*sinf(a),-.048f),{32,84,131});
        }
        panel(mid-.056f,1.164f,.205f,.111f,-.072f,{240,237,222});
        triangle(s.world,pt(mid+.282f,1.218f,-.077f),pt(mid+.045f,1.029f,-.077f),
                 pt(mid+.045f,1.409f,-.077f),{240,237,222});
    }
    // Keep lane paint readable through the arcs without adding lines
    // across the splitter openings.
    float along=0;
    for(int id:ring){
        auto& w=map.ways[id];
        for(size_t j=w.first;j+1<w.end;++j){
            XY p=map.points[j],q=map.points[j+1];
            float len=(q-p).length();
            if(len<.15f)continue;
            for(float t=std::floor(along/5.f)*5.f-along;t<len;t+=5.f){
                float a=std::max(0.f,t),b=std::min(len,t+1.52f);
                if(b>a+.095f)stroke(p+(q-p)*(a/len),p+(q-p)*(b/len),.129f,.73f+.16f*grain(j));
            }
            along+=len;
        }
    }
    finish(s,cellOf({10034.f,5436.f}),first,530.f,245.f);
}
