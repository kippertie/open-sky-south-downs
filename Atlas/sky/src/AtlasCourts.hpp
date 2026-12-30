#pragma once
// Small parking areas cannot be sampled reliably on a five metre grid.
// Visit each connected group of the registered two metre parking mask once.
// Old cars own their five metre slot, even if the vehicle is absent today.
inline void Designer::pads(){
    if(t.groundUse.empty()||t.core)return;
    constexpr int stride=reach::side;
    auto start=std::find(t.groundUse.begin(),t.groundUse.end(),10);
    if(start==t.groundUse.end())return;
    const int cap=entry.tier==3?16:entry.tier==2?12:7;
    std::vector<uint8_t> seen(reach::texels,0);
    std::vector<int> stack;
    auto xy=[&](int i){return XY{float(t.x+2*(i%stride)-7),float(t.y+2*(i/stride)-7)};};
    auto parking=[&](XY p){return t.plotKind(t.cell(p.x,p.y))==10;};
    for(int j=int(start-t.groundUse.begin());j<reach::texels&&count.pads<cap&&dst.size()+600<limit;++j){
        if(seen[j]||t.groundUse[j]!=10)continue;
        stack.clear();stack.push_back(j);seen[j]=1;
        bool edge=false;
        for(size_t k=0;k<stack.size();++k){
            int i=stack[k];
            if(!inside(xy(i),3.1f))edge=true;
            for(int step:{-1,1,-stride,stride}){
                int n=i+step;
                if(n<0||n>=reach::texels||seen[n]||t.groundUse[n]!=10)continue;
                if(std::abs(n%stride-i%stride)>1)continue;
                stack.push_back(n);seen[n]=1;
            }
        }
        if(edge||stack.size()<4||stack.size()>48)continue;
        // Subtract a local origin before accumulating distant BNG points.
        XY p{},origin=xy(j);
        bool old=false;
        for(int i:stack){
            XY q=xy(i);p=p+(q-origin);
            int col=2+int((q.x-t.x)/5),row=2+int((q.y-t.y)/5);
            if((t.source[3*reach::texels+124*row+col]&192)==64)old=true;
        }
        p=origin+p*(1.f/stack.size());
        if(old||!parking(p)||airside(p)||!inside(p,4.f)||!free(p,true,true))continue;
        float xx=0,yy=0,xy0=0;
        for(int i:stack){XY q=xy(i)-p;xx+=q.x*q.x;yy+=q.y*q.y;xy0+=q.x*q.y;}
        float angle=.5f*std::atan2(2*xy0,xx-yy);
        XY major{std::cos(angle),std::sin(angle)};
        uint32_t key=grove::hashAt(int(p.x*4),int(p.y*4));
        // Seek a visible exit on the closest side. Do not bridge a path,
        // use a railway as a road, touch a house, or cross a parcel wall.
        float best=11.2f,from=0,until=0,hw=0;
        XY line{};
        for(XY f:{major.left(),major,major.left()*-1.f,major*-1.f}){
            float edge=.1f;
            while(edge<9.5f&&parking(p+f*edge))edge+=.215f;
            float span=approach(t,p,f);
            if(span>edge+7.9f||span>best||span<edge-.2f||!inside(p+f*span,1.7f))continue;
            float width=0;
            for(float v:{1.35f,1.16f}){
                bool ok=true;
                float step=std::max(.5f,edge-.59f);
                for(float d=step;d<span-.61f&&ok;d+=.48f){
                    auto q=p+f*d;
                    if(airside(q)||xcfootways::pathNear(t,entry,q,v+.09f)){ok=false;break;}
                    for(float s:{0.f,-v,v}){
                        auto z=q+f.left()*s;
                        if(std::abs(ground(z)-ground(p))>.24f+d*.115f||!inside(z,1.45f)){ok=false;break;}
                        int lane=road(t,z);
                        if((lane==104||lane==44||lane==225||lane==210)||(!free(z,true,true)&&
                             !(lane>81&&d>=span-1.52f))||cover(z)>6){ok=false;break;}
                    }
                }
                if(ok){width=v;break;}
            }
            if(width>0){
                best=span;line=f;from=std::max(0.f,edge-1.25f);
                until=std::max(from,span-.23f);hw=width;
            }
        }
        // Centre the vehicle within the observed rectangle. Its entire
        // footprint and all four wheel contacts must stay on paving.
        if(grain(key+221)<.79f&&count.stalls<cap/2+1){
            int prior=count.cars;
            for(XY f:{major,major.left(),XY{1,0},XY{0,1}}){
                if(prior<count.cars)break;
                for(float d:{0.f,1.29f,-1.29f}){
                    XY q=p+f.left()*d;
                    if(!parking(q+f*2.39f)||!parking(q-f*2.39f))continue;
                    park(q,f,key,true);
                    if(prior<count.cars)break;
                }
            }
        }
        if(until>from+.57f){
            Vec3 brick{.521f,.438f,.369f},stone{.476f,.463f,.421f};
            auto finish=ridge::scaled(grain(key)<.66f?stone:brick,.91f+.16f*grain(key+132));
            strip(dst,t,land,p+line*from,line,hw,until-from,9,finish,.045f);
            reserve(p+line*from,line,hw,until-from,true);
            ++count.aprons;
        }
        ++count.pads;
    }
    carLimit+=std::min(5,count.stalls);
}
