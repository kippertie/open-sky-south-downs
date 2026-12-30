#pragma once
#include "Airframe.hpp"
#include "GrobGeometry.hpp"

// A single discretisation and unsteady-flow solver. Resolve the planform
// once at dispatch. Each type has its own geometry, arms and control spans.
namespace aero {
template<bool touring> struct Planform {
    static constexpr double area=touring?grob::area:ship::area;
    static constexpr double halfSpan=touring?grob::halfSpan:ship::halfSpan;
    static constexpr double aileronStart=touring?grob::aileronStart:ship::aileronStart;
    static constexpr double aileronEnd=touring?grob::aileronEnd:ship::aileronEnd;
    static constexpr double flapStart=touring?aileronStart:ship::flapStart;
    static constexpr double brakeStart=touring?grob::brakeStart:ship::brakeStart;
    static constexpr double brakeEnd=touring?grob::brakeEnd:ship::brakeEnd;
    static constexpr double wingHinge=touring?grob::wingHinge:ship::wingHinge;
    static constexpr double tailSpan=touring?grob::tailSpan:ship::tailSpan;
    static constexpr double tailHeight=touring?grob::tailHeight:ship::tailHeight;
    static constexpr double tailArm=touring?grob::tailArm:ship::tailArm;
    static constexpr double tailHinge=touring?grob::tailHinge:ship::tailHinge;
    static constexpr double finHinge=touring?grob::finHinge:ship::finHinge;
    static constexpr double finBottom=touring?grob::finBottom:ship::finBottom;
    static constexpr auto height=touring?grob::height:ship::height;
    static constexpr auto quarter=touring?grob::quarter:ship::quarter;
    static constexpr auto chord=touring?grob::chord:ship::chord;
    static constexpr auto flexShape=touring?grob::flexShape:ship::flexShape;
    static constexpr auto incidence=touring?grob::incidence:ship::incidence;
    static constexpr auto finChord=touring?grob::finChord:ship::finChord;
    static constexpr auto finQuarter=touring?grob::finQuarter:ship::finQuarter;
    static constexpr auto tailChord=touring?grob::tailChord:ship::tailChord;
    static constexpr auto tailQuarter=touring?grob::tailQuarter:ship::tailQuarter;
};
}
