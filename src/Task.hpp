#pragma once
#include "Turnpoints.hpp"
#include <cmath>
#include <algorithm>

namespace instrument {
// A task stores its own locations. A new CUP revision or a removed personal
// file cannot change the course under a glider already in flight.
struct Task {
    static constexpr size_t capacity=16;
    static constexpr double radius=500.;
    std::vector<Site> points;
    std::vector<double> visits;
    double lastX=0,lastY=0,lastTime=-1.;
    size_t index()const{return points.empty()?0:std::min(visits.size(),points.size()-1);}
    bool active()const{return !points.empty();}
    bool finished()const{return active()&&visits.size()>=points.size();}
    const Site& goal()const{return points[index()];}
    static double distance(const Site& a,const Site& b){return std::hypot(a.x-b.x,a.y-b.y);}
    double length()const{
        double total=0;
        for(size_t i=1;i<points.size();i++)total+=distance(points[i-1],points[i]);
        return total;
    }
    void reset(){visits.clear();lastTime=-1.;}
    void rewind(double time){
        while(!visits.empty()&&visits.back()>time+1e-6)visits.pop_back();
        lastTime=-1.;
    }
    void select(int direction,double time){
        if(!active())return;
        if(direction>0&&index()+1<points.size())visits.push_back(time);
        if(direction<0&&!visits.empty())visits.resize(index()?index()-1:0);
        lastTime=-1.;
    }
    // A swept horizontal cylinder counts even a glancing crossing between
    // fixes. Never join separated flights, replay seeks or time jumps.
    bool advance(double x,double y,double time){
        if(!active())return false;
        if(time<lastTime)rewind(time);
        bool connected=lastTime>=0&&time>lastTime&&time-lastTime<1.0;
        double u=connected?lastX-x:0.,v=connected?lastY-y:0.;
        lastX=x;lastY=y;lastTime=time;
        if(finished())return false;
        double a=goal().x-x,b=goal().y-y;
        double t=std::clamp((a*u+b*v)/std::max(u*u+v*v,1.e-9),0.,1.);
        if(std::hypot(a-t*u,b-t*v)>radius)return false;
        visits.push_back(time);return true;
    }
};
}
