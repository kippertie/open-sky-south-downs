#pragma once
// Included in ridge::streets. Fit grade along the road, independently
// of the triangles across it. With the existing uncut terrain the low
// shoulder needs fill. Retain a small amount of natural crossfall.
struct Grading {
    struct Station {
        float run,low,deck,fade,ceiling;
        bool fixed;
    };
    struct Section {
        float from,to;
        const Station& a;
        const Station& b;
        // Mitered ends are generally oblique to the centreline. Measure
        // station between those two lines so both sides meet the next
        // segment at the same elevation.
        float station(float d,float side,float start,float end)const{
            float l=from+side*start,r=to+side*end;
            float t=sat((d-l)/std::max(.01f,r-l));
            return from+(to-from)*t;
        }
        float elevation(float raw,float along,float weight=1.f)const{
            float t=sat((along-a.run)/(b.run-a.run));
            float z=a.deck+(b.deck-a.deck)*t;
            float fade=a.fade+(b.fade-a.fade)*t;
            return raw+std::clamp(z-raw,0.f,15.f)*fade*weight;
        }
    };
    std::vector<std::vector<Station>> sections;
    Grading(const Land& land,const Map& map,const Data& data):sections(map.points.size()){
        std::vector<bool> junction(map.points.size());
        for(const auto& c:data.cells)for(auto s:c.roads){
            if(s.start)junction[s.i]=true;
            if(s.stop)junction[s.i+1]=true;
        }
        // A simplified through-road may have lost the node shared by
        // an arriving side road. Project nearby ends back onto its axis.
        std::vector<std::vector<XY>> ends(cols*rows);
        for(const auto& w:map.ways)if(w.kind>=Lane&&w.kind<=Dual){
            for(size_t i:{w.first,w.end-1})ends[cellOf(map.points[i])].push_back(map.points[i]);
        }
        for(const auto& w:map.ways){
            if(w.kind<Lane||w.kind>Dual)continue;
            std::vector<Station> line;
            std::vector<size_t> offsets;
            float distance=0;
            float r=.5f*w.width;
            // Include each actual bend. Extra stations control crests and
            // sags within long segments even on the 30 or 60 m mesh.
            for(size_t i=w.first;i<w.end;i++){
                XY p=map.points[i];
                offsets.push_back(line.size());
                auto sample=[&](XY mid,XY n,float run,bool fixed){
                    auto ground=[&](XY p){return float(RoadGrade::ground(land,p.x,p.y));};
                    float l=ground(mid-n*r),m=ground(mid),h=ground(mid+n*r);
                    float hi=std::max({l,m,h}),lo=std::min({l,m,h});
                    // About one percent crossfall on a simple side slope.
                    float z=std::max(m,hi-.011f*w.width);
                    // The 30/60 m mesh can cut through a narrow ridge
                    // under the road. Permit extra support only if the
                    // finer source elevations also show higher ground.
                    float source=float(land.height(mid.x,mid.y));
                    float ceiling=std::max(hi+4.5f,std::min(hi+12.f,source+.5f));
                    line.push_back({run,lo,z,1.f,ceiling,fixed});
                };
                sample(p,side(map,w,i),distance,i==w.first||i+1==w.end||junction[i]);
                if(i+1==w.end)break;
                XY delta=map.points[i+1]-p;
                float length=delta.length();
                if(length<.01f)continue;
                XY axis=delta*(1.f/length);
                std::vector<float> gaps;
                int a=cellOf(p),b=cellOf(p+delta);
                for(int y=std::max(0,std::min(a/cols,b/cols)-1);y<=std::min(rows-1,std::max(a/cols,b/cols)+1);++y)
                    for(int x=std::max(0,std::min(a%cols,b%cols)-1);x<=std::min(cols-1,std::max(a%cols,b%cols)+1);++x)
                        for(auto q:ends[x+y*cols]){
                            float d=axis.dot(q-p);
                            if(d>.8f&&d<length-.8f&&std::abs(axis.left().dot(q-p))<1.35f)gaps.push_back(d);
                        }
                std::sort(gaps.begin(),gaps.end());
                gaps.push_back(length);
                float last=0;
                for(float end:gaps){
                    if(end-last<.55f&&end!=length)continue;
                    int count=std::max(1,int(std::ceil((end-last)/7.5f)));
                    for(int j=1;j<=count;j++){
                        if(j==count&&end==length)continue;
                        float d=last+(end-last)*j/count;
                        sample(p+axis*d,axis.left(),distance+d,j==count);
                    }
                    last=end;
                }
                distance+=length;
            }
            // Keep the original surface where arms of a junction meet,
            // then introduce the roadbed with a smooth, metre-based ramp.
            float last=0;
            for(auto& p:line){
                if(p.fixed){last=p.run;p.fade=0;}
                else p.fade=p.run-last;
            }
            last=distance;
            for(auto it=line.rbegin();it!=line.rend();++it){
                auto& p=*it;
                if(p.fixed)last=p.run;
                else p.fade=std::min(p.fade,last-p.run);
            }
            // On a cutting or over a sunken crossing, the coarse DTM can
            // lose the road completely. Carry the high bank forward and
            // backward at a limiting gradient, then round out the joins.
            float limit=w.kind>=Main?.085f:w.kind==Road?.12f:.16f;
            auto support=[&](Station& a,const Station& b){
                float base=b.deck-limit*std::abs(a.run-b.run);
                a.deck=std::max(a.deck,std::min(base,a.ceiling));
            };
            for(size_t j=1;j<line.size();j++)support(line[j],line[j-1]);
            for(size_t j=line.size()-1;j>0;j--)support(line[j-1],line[j]);
            // Constrained smoothing. The interpolation weights preserve
            // constant gradients even where OSM node spacing varies.
            std::vector<float> smooth(line.size());
            for(int pass=0;pass<8;pass++){
                for(size_t k=1;k+1<line.size();k++){
                    const auto &a=line[k-1],&p=line[k],&b=line[k+1];
                    float t=(p.run-a.run)/std::max(.01f,b.run-a.run);
                    float mid=a.deck+t*(b.deck-a.deck);
                    smooth[k]=p.deck+std::clamp((mid-p.deck)*.73f,pass==7?-.025f:0.f,.30f);
                }
                for(size_t k=1;k+1<line.size();k++)line[k].deck=smooth[k];
            }
            for(auto& p:line){
                // Feather back into shallow terrain. Avoid adding a ramp
                // simply because of a few millimetres of DEM variation.
                float ramp=15.f+std::min(20.f,std::max(0.f,p.deck-p.low-.3f)*9.f);
                p.fade=sat((p.fade-4.f)/ramp)*sat((p.deck-p.low-.003f)/.029f);
                p.fade=p.fade*p.fade*(3-2*p.fade);
                p.deck=std::min(p.deck,p.ceiling+.25f);
            }
            for(size_t i=w.first;i+1<w.end;i++){
                if(data.wayOf[i]==map.ways.size())continue;
                size_t a=offsets[i-w.first],b=offsets[i-w.first+1];
                auto& result=sections[i];
                for(size_t k=a;k<=b;k++){
                    if(k>a&&k<b&&!line[k-1].fade&&!line[k].fade&&!line[k+1].fade)continue;
                    result.push_back(line[k]);
                    result.back().run-=line[a].run;
                }
                result.back().run=(map.points[i+1]-map.points[i]).length();
            }
        }
    }
    template<class F>void split(size_t i,float lo,float hi,F emit)const{
        const auto& stations=sections[i];
        for(size_t j=1;j<stations.size();j++){
            auto &a=stations[j-1],&b=stations[j];
            float l=std::max(lo,a.run),r=std::min(hi,b.run);
            if(r-l>.001f)emit(Section{l,r,a,b});
        }
    }
};
