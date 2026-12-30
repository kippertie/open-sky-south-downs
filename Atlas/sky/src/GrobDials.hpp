#pragma once
#include "GrobDialMotion.hpp"
#include "GrobDialStrip.hpp"

namespace grobdials {

// Centre is on the mounting plane, in right-forward-up metres from the
// neutral left eye. The case faces aft and positive rake cants the top
// forwards. Baked paint and solid parts use the ordinary shaded material.
inline void draw(Mesh& m,const Flight& f,Type type,Axis centre,double diameter,double rake=0.){
    constexpr size_t count=size_t(Type::Radio)+1;
    const auto index=size_t(type);
    if(index>=count||!std::isfinite(diameter)||diameter<=0.)return;
    static const auto faces=[]{
        std::array<Mesh,count> result;
        for(size_t i=0;i<count;++i)result[i]=detail::fixedFace(Type(i));
        return result;
    }();
    const double radius=.5*diameter,sr=std::sin(rake),cr=std::cos(rake);
    detail::append(m,faces[index],centre,radius,sr,cr);
    thread_local Mesh moving;
    moving.clear();
    detail::movingFace(moving,f,type);
    detail::append(m,moving,centre,radius,sr,cr);
}

// The two rectangular fittings share the mounting plane and rake convention.
inline void drawEngineStrip(Mesh& m,const Flight& f,Axis centre,double width,double height,double rake=0.){
    if(!std::isfinite(width)||!std::isfinite(height)||width<=0.||height<=0.)return;
    static const Mesh face=detail::engineStripFace();
    const double x=width/detail::stripWidth,y=height/detail::stripHeight;
    detail::appendPlate(m,face,centre,x,y,rake);
    thread_local Mesh hands;
    hands.clear();
    detail::engineStripHands(hands,f);
    detail::appendPlate(m,hands,centre,x,y,rake);
}
inline void drawHourMeter(Mesh& m,const Flight& f,Axis centre,double width,double height,double rake=0.){
    if(!std::isfinite(width)||!std::isfinite(height)||width<=0.||height<=0.)return;
    static const Mesh face=detail::rectangularHourFace();
    const double x=width/detail::meterWidth,y=height/detail::meterHeight;
    detail::appendPlate(m,face,centre,x,y,rake);
    thread_local Mesh digits;
    digits.clear();
    detail::rectangularHourDigits(digits,f);
    detail::appendPlate(m,digits,centre,x,y,rake);
}
}
