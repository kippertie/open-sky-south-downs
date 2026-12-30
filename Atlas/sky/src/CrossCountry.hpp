#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

// North-up ground fixes are independent of the two-minute control tape.
// The display can rewind by time without running the optimiser again.
namespace xc {
struct Fix { double time,x,y,z,te; };
struct Score { double metres=0,weighted=0; };
struct FlightLog {
    std::vector<Fix> track;
private:
    // For each end fix keep the best ordered route to it per leg count
    // and start-height band. Retain the actual start altitude, so a finish
    // more than 1000 m below the start can never qualify. A competing route
    // in the same 50 m band may be missed close to that limit.
    struct Route {
        double start;
        Score score;
        int legs;
    };
    struct Row {
        Fix end;
        Score record;
        std::vector<Route> routes;
    };
    std::vector<Row> rows;
    static constexpr double weights[]={1.,1.,1.,1.,.8,.6};
    void optimise(Fix p){
        Row next{p,rows.empty()?Score{}:rows.back().record,{}};
        std::vector<std::array<Route,5>> bands;
        auto band=[](double z){return std::max(0,int(z/50.));};
        for(const auto& row:rows){
            double dx=p.x-row.end.x,dy=p.y-row.end.y;
            double leg=std::sqrt(dx*dx+dy*dy);
            for(auto r:row.routes){
                r.score.metres+=leg;
                r.score.weighted+=weights[r.legs++]*leg;
                if(r.start<=p.z+1000. && r.score.weighted>next.record.weighted)
                    next.record=r.score;
                if(r.legs==6)continue;
                size_t i=band(r.start);
                if(i>=bands.size())bands.resize(i+1);
                auto& old=bands[i][r.legs-1];
                if(r.score.weighted>old.score.weighted)old=r;
            }
        }
        next.routes.push_back({p.z,{},0});
        // A lower start with at least the same score dominates for all
        // future finishes. The six-leg cap never requires dropping history.
        double best[5]={};
        for(auto& group:bands)for(int k=0;k<5;++k){
            auto& r=group[k];
            if(r.score.weighted>best[k]){
                next.routes.push_back(r);
                best[k]=r.score.weighted;
            }
        }
        rows.push_back(std::move(next));
    }
public:
    void add(Fix p,bool final=false){
        track.push_back(p);
        if(final||rows.empty()||p.time-rows.back().end.time>=2.-1e-6)optimise(p);
    }
    Score at(double time)const{
        auto it=std::upper_bound(rows.begin(),rows.end(),time+1e-7,
            [](double t,const Row& row){return t<row.end.time;});
        return it==rows.begin()?Score{}:(it-1)->record;
    }
    void truncate(double time){
        while(!track.empty()&&track.back().time>time+1e-7)track.pop_back();
        while(!rows.empty()&&rows.back().end.time>time+1e-7)rows.pop_back();
    }
    void clear(){track.clear();rows.clear();}
};
}
