#pragma once

struct Flight;

// Synthetic SD-18 envelope. State travels with the airframe, including
// both the irreversible damage index and the reversible elastic response.
struct Structure {
    enum Cause { None, Speed, Overload, Flutter, Flap, Gear, Controls };
    static constexpr double clean=275./3.6, manoeuvre=190./3.6, gearSpeed=205./3.6;
    double vne=clean, vmax=clean; // indicated, m/s
    double gMax=5.3, gMin=-2.65;
    double load=0,damage=0,flutter=0,mode=0;
    double root[2]={}; // left and right net bending, Nm, positive tips up
    double modeRate=0, twist=0, twistRate=0, meanG=1;
    // Additional symmetric tip bending in metres and scaled torsion.
    static double shape(double t){return t*t*(2.8*t-1.8);}
    void update(const Flight&,const double bending[2],double rollAcceleration,double h);
    Cause warning=None,failure=None;
    static const char *label(Cause cause){
        switch(cause){
            case Speed:return "Overspeed";
            case Overload:return "Structural overload";
            case Flutter:return "Flutter";
            case Flap:return "Flap overspeed";
            case Gear:return "Gear overspeed";
            case Controls:return "Control overload";
            default:return "";
        }
    }
};
