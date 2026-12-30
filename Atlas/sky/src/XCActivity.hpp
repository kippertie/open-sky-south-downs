#pragma once
// Included inside reach. Sample animation sites once when a page loads.
// Eligibility is stable under reloading, reverse travel and time scrubbing.
// All geometry remains within the owning survey. Nothing is persisted.
inline void activity(Page& t,const Entry& e){
    using ridge::XY;
    unsigned key=fieldwork::hash(unsigned(t.id)*35371u+287u);
    auto noise=[&](unsigned n){return float(fieldwork::fraction(key+n));};
    auto inside=[&](XY p){return p.x>t.x+5&&p.y>t.y+5&&p.x<t.x+595&&p.y<t.y+595;};
    bool strip=airdrome::tile(t.x,t.y);
    auto clear=[&](XY p,bool walking=false){
        if(!inside(p))return false;
        int k=t.cell(p.x,p.y);auto q=t.map[k];
        return (q&255)>153&&!(q>>31)&&((q>>8)&255)<(walking?85:1)&&
            ((q>>16)&255)<(walking?12:4)&&(t.built.empty()||t.built[k].roof==0)&&
            (!strip||(!airdrome::keepClear(p.x,p.y)&&!airdrome::onStand(p.x,p.y)));
    };
    auto grade=[&](XY p,float limit){
        int i=int(p.x-t.x)/10,j=int(p.y-t.y)/10;
        const auto* z=t.z+j*61+i;
        float low=std::min({z[0],z[1],z[61],z[62]}),high=std::max({z[0],z[1],z[61],z[62]});
        return high-low<limit;
    };
    // A grazing group only occupies the interior of one grass parcel.
    if(noise(1)<.083f+.018f*e.tier)for(unsigned i=0;i<19;i++){
        XY p{t.x+52+496*noise(20+i*2),t.y+52+496*noise(21+i*2)};
        auto tag=t.pasture[t.cell(p.x,p.y)];
        if(((tag>>5)&7)!=1||(tag>>8)<14||!clear(p)||!grade(p,1.72f))continue;
        float angle=6.2831853f*noise(61);
        int n=8+int(noise(62)*11);
        for(int j=0;j<n*3&&int(t.grazing.size())<n;j++){
            int r=70+j*6;
            XY q=p+XY{(noise(r)+noise(r+1)-1)*34,(noise(r+2)+noise(r+3)-1)*26};
            auto field=t.pasture[t.cell(q.x,q.y)];
            if((field&255)!=(tag&255)||(field>>8)<7||!clear(q)||!grade(q,1.91f))continue;
            if(xcfootways::near(t,e,q,2.25f))continue;
            bool room=true;
            for(auto h:t.grazing)if(std::hypot(q.x-h.x,q.y-h.y)<3.6f)room=false;
            if(room)t.grazing.push_back({q.x,q.y,angle+(j%4?2.24f:6.28f)*(noise(r+4)-.5f)});
        }
        if(t.grazing.size()>=5)break;
        t.grazing.clear();
    }
    // Require the swept rectangle, including the tool on both turns, to
    // belong to one cut or cultivated parcel of moderate slope.
    if(noise(431)<.14f)for(int k=0;k<42;k++){
        XY p{t.x+125+350*noise(450+k*2),t.y+125+350*noise(451+k*2)};
        auto tag=t.pasture[t.cell(p.x,p.y)];int kind=(tag>>5)&7;
        if((kind!=4&&kind!=5)||(tag>>8)<17||!clear(p)||!grade(p,1.1f))continue;
        float angle=(tag&31)*.0981747704f;
        XY f{std::cos(angle),std::sin(angle)};
        float length=96+81*noise(540+k),radius=6.4f+1.3f*noise(592+k);
        auto good=[&](float len){
            float width=radius+8.f,reach=len*.5f+width;
            for(float s=-reach;s<=reach;s+=1.81f)for(float d=-width;d<=width;d+=1.81f){
                auto q=p+f*s+f.left()*d;
                if(!clear(q)||!grade(q,1.5f))return false;
                auto field=t.pasture[t.cell(q.x,q.y)];
                if((field&255)!=(tag&255)||(field>>8)<3)return false;
            }
            for(float s=-reach;s<=reach;s+=5.f)for(float d=-width;d<=width;d+=5.f)
                if(xcfootways::near(t,e,p+f*s+f.left()*d,4.f))return false;
            return true;
        };
        if(!good(length)){length=88;if(!good(length))continue;}
        t.work.push_back({{p.x,p.y,0},{f.x,f.y,0},radius,length,noise(640),1.93+.86*noise(641),key});
        break;
    }
    if(noise(701)>.191f||!xcfootways::readable(t,e))return;
    // Follow consecutive pieces of the same mapped path. Stop at gaps,
    // water, gates and road crossings. Avoid any jump to a nearby path.
    std::vector<Vec3> line;
    unsigned prev=999,kind=0;
    auto finish=[&](){
        if(line.size()>1&&line.back().z>69&&(t.walk.empty()||t.walk.back().z<line.back().z))t.walk=line;
        line.clear();
    };
    for(unsigned i=0;i<e.footways.size;i+=sizeof(xcfootways::Record)){
        xcfootways::Record s;
        std::memcpy(&s,e.footways.data+i,sizeof(s));
        if(s.kind<21||s.kind>23||s.x>60000||s.y>60000||s.u>60000||s.v>60000)continue;
        XY a{t.x+.01f*s.x,t.y+.01f*s.y},b{t.x+.01f*s.u,t.y+.01f*s.v};
        float len=(b-a).length();if(len<.23f)continue;
        if(!line.empty()&&(s.seed!=prev||s.kind!=kind||std::hypot(a.x-line.back().x,a.y-line.back().y)>.07f))finish();
        prev=s.seed;kind=s.kind;
        bool ok=true;int n=int(std::ceil(len/1.65f));
        for(int k=0;k<=n;k++){
            auto p=a+(b-a)*(float(k)/n);
            if(!clear(p,true)||!grade(p,2.55f)||xcfootways::near(t,e,p,1.21f)){ok=false;break;}
        }
        if(!ok){finish();continue;}
        if(line.empty())line.push_back({a.x,a.y,0});
        line.push_back({b.x,b.y,line.back().z+len});
    }
    finish();
}
