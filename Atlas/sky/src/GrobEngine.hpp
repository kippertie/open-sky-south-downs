#pragma once
#include "GrobGeometry.hpp"
#include <cstddef>

namespace grob {
namespace engine_detail {
constexpr double seaDensity = 1.225;
constexpr double fullTurn = 6.283185307179586;
constexpr double rpmToRadians = fullTurn / 60.;
constexpr double diskArea = fullTurn * diameter * diameter / 8.;
constexpr double diameter4 = diameter * diameter * diameter * diameter;
constexpr double diameter5 = diameter4 * diameter;
constexpr double shaftInertia = 1.06; // Crankshaft plus two wooden blades, kg m².

inline double ramp(double x, double lo, double hi) {
    return clamp01((x - lo) / (hi - lo));
}

inline double approach(double value, double target, double tau, double dt) {
    return lerp(value, target, dt / (tau + dt));
}

inline double move(double value, double target, double distance) {
    return value + std::clamp(target - value, -distance, distance);
}

struct PropStation { double j, ct, cq; };
struct PropLoad { double thrust, torque; };

// HO-V 62 R/L 160 BT: C_T = T/(rho n² D⁴), C_Q = Q/(rho n² D⁵).
// Installed full-power checks are 2700 rpm Fine and 2000 rpm Cruise.
// The flight points constrain the curves through take-off, climb and cruise.
// Beyond those points the maps model stalled blades and then the windmill regime.
constexpr PropStation fineMap[] = {
    // Smooth the fitted low-speed thrust curve through the ground roll.
    // Keep the measured shaft speeds and the same torque absorption.
    {0.,   .1020,  .007885}, {.20,  .0910,  .00730},
    {.30,  .0750,  .00678},  {.382, .0614,  .006353}, {.54,  .0410,  .00564},
    {.69,  .0150,  .00425},  {.80, -.0062,  .00250},
    {.95, -.0300,  .00000},  {1.10,-.0510, -.00360},
    {1.40,-.0820, -.00870}
};
constexpr PropStation cruiseMap[] = {
    {0.,    .1070,  .01330}, {.20,  .0990,  .01150},
    {.521,  .0735,  .00906}, {.695, .0500,  .00889},
    {.77,   .0382,  .00642}, {.90,  .0215,  .00420},
    {1.02, -.0010,  .00212}, {1.14,-.0260,  .00000},
    {1.32, -.0555, -.00450}, {1.50,-.0720, -.00820}
};

template <std::size_t N>
inline PropLoad propSection(const PropStation (&map)[N], double turns,
                            double speed, double rho, double dragArea, double torqueArea) {
    const double wind = speed / diameter;
    const double scale = rho * turns * turns;
    const auto &last = map[N - 1];
    if (wind >= turns * last.j) {
        // Evaluate the high-J extension without dividing by shaft speed.
        // Its limiting axial force and driving torque both scale with q at rest.
        const double cutoff = turns * last.j * diameter;
        const double qBeyond = .5 * rho * (speed * speed - cutoff * cutoff);
        return {scale * diameter4 * last.ct - qBeyond * dragArea,
                scale * diameter5 * last.cq - qBeyond * torqueArea};
    }
    const double j = wind / turns;
    std::size_t i = 1;
    while (j > map[i].j) ++i;
    const auto &a = map[i - 1], &b = map[i];
    const double fraction = (j - a.j) / (b.j - a.j);
    return {scale * diameter4 * lerp(a.ct, b.ct, fraction),
            scale * diameter5 * lerp(a.cq, b.cq, fraction)};
}

inline PropLoad propeller(const Engine &e, double speed, double rho) {
    const double turns = e.rpm / 60.;
    const double q = .5 * rho * speed * speed;
    const PropLoad feathered{-q * .0105, rho * turns * turns * diameter5 * .0011 - q * .0007};
    if (e.feather >= 1.) return feathered;
    auto load = e.coarse >= 1. ? propSection(cruiseMap, turns, speed, rho, .090, .036)
                              : propSection(fineMap, turns, speed, rho, .108, .043);
    if (e.coarse > 0. && e.coarse < 1.) {
        const auto coarse = propSection(cruiseMap, turns, speed, rho, .090, .036);
        load = {lerp(load.thrust, coarse.thrust, e.coarse),
                lerp(load.torque, coarse.torque, e.coarse)};
    }
    const double unfeathered = (1. - e.feather) * (1. - e.feather);
    return {lerp(feathered.thrust, load.thrust, unfeathered),
            lerp(feathered.torque, load.torque, unfeathered)};
}

struct EngineStation { double rpm, torque; };

// Grob 2500 E1 full-load shaft curve. Torque below the published graph
// range (2400–3400 rpm) is estimated from the installed static coarse point.
constexpr EngineStation shaftMap[] = {
    {0.,145.}, {600.,155.}, {800.,161.}, {1200.,171.}, {1600.,179.}, {2000.,190.},
    {2400.,50000. / (2400. * rpmToRadians)}, {2600.,55500. / (2600. * rpmToRadians)},
    {2800.,60000. / (2800. * rpmToRadians)}, {3000.,64000. / (3000. * rpmToRadians)},
    {3200.,67500. / (3200. * rpmToRadians)}, {3400.,70000. / (3400. * rpmToRadians)},
    {4000.,155.}
};

inline double ratedTorque(double rpm) {
    constexpr auto &end = shaftMap[sizeof shaftMap / sizeof *shaftMap - 1];
    if (rpm >= end.rpm) return end.torque;
    std::size_t i = 1;
    while (rpm > shaftMap[i].rpm) ++i;
    const auto &a = shaftMap[i - 1], &b = shaftMap[i];
    return lerp(a.torque, b.torque, (rpm - a.rpm) / (b.rpm - a.rpm));
}

inline double effectiveThrottle(double throttle) {
    return throttle * (1.32 - .32 * throttle);
}

inline double warmDrag(double rpm) {
    return 12. + .0045 * rpm + .00000045 * rpm * rpm;
}

inline double coldFraction(const Engine &e) {
    return 1. - ramp(e.oil, 20., 50.) * ramp(e.head, 70., 120.);
}

inline double shaftTorque(const Engine &e, double opening, double densityRatio, double cold) {
    const double friction = warmDrag(e.rpm);
    const double drag = friction * (1. + .40 * cold) + (1. - opening) * .0024 * e.rpm;
    if (!e.firing) return -drag;
    const double idleAir = 48. * ramp(1250. - e.rpm, 0., 600.);
    const double load = lerp(idleAir, ratedTorque(e.rpm) + friction, opening);
    return load * densityRatio * (1. - .12 * e.heat) * (1. - .12 * cold) - drag;
}

inline double protectedOpening(const Engine &e) {
    // Preserve power inside the published limits. Sustained high RPM or excess
    // temperatures progressively reduce available power in this simulation.
    const double overspeed = ramp(e.rpm, 3375., 3485.);
    const double sustained = ramp(e.over, 300., 360.) * ramp(e.rpm, 3000., 3170.);
    const double thermal = std::max(ramp(e.oil, 120., 152.), ramp(e.head, 250., 285.));
    return effectiveThrottle(e.throttle) * (1. - overspeed) * (1. - .35 * sustained) * (1. - .58 * thermal);
}

struct FuelStation { double rpm, cruiseOpening, cruise, full; };

// Installed consumption in litres per hour. Intermediate anchors follow the
// sea-level coarse cruise table. The 2500 and 3000 rpm full-load points are
// the two aircraft climb entries. The starter has a small priming flow.
constexpr FuelStation fuelMap[] = {
    {600., .23, 3.0, 5.2}, {1200., .34, 4.6, 9.2},
    {1650., .444, 6.8, 12.2}, {1800., .477, 7.0, 13.8},
    {2000., .548, 8.6, 15.1}, {2200., .633, 10.4, 16.5},
    {2400., .723, 13.3, 17.5}, {2500., .771, 15.0, 18.0},
    {2600., .820, 17.0, 20.2}, {2800., .919, 24.0, 24.3},
    {3000., .960, 24.0, 24.0}, {3200., .960, 26.8, 27.5},
    {3400., .960, 29.0, 30.5}
};

inline double fuelFlow(const Engine &e, double opening, double densityRatio) {
    if (!e.firing) return e.cranking ? .60 : 0.;
    const double rpm = std::clamp(e.rpm, 600., 3400.);
    std::size_t i = 1;
    while (rpm > fuelMap[i].rpm) ++i;
    const auto &a = fuelMap[i - 1], &b = fuelMap[i];
    const double t = (rpm - a.rpm) / (b.rpm - a.rpm);
    const double cruiseOpening = lerp(a.cruiseOpening, b.cruiseOpening, t);
    const double cruiseFlow = lerp(a.cruise, b.cruise, t);
    const double fullFlow = lerp(a.full, b.full, t);
    const double idleFlow = 1.65 + .00062 * rpm;
    const double flow = opening < cruiseOpening ? lerp(idleFlow, cruiseFlow, opening / cruiseOpening)
                       : lerp(cruiseFlow, fullFlow, ramp(opening, cruiseOpening, 1.));
    return flow * (.90 + .10 * densityRatio) * (1. - .06 * e.heat);
}

inline void selectPitch(Engine &e, Pitch pitch, double indicated) {
    if (pitch == e.selected) return;
    if (pitch == Pitch::Feather) {
        if (!e.firing && !e.cranking) e.selected = Pitch::Feather;
        return;
    }
    if (e.selected == Pitch::Feather) {
        e.selected = Pitch::Fine; // The return springs always start at the fine stop.
        return;
    }
    if (pitch == Pitch::Fine) {
        if (!e.firing || (e.rpm < 1830. && indicated < 125. / 3.6)) e.selected = Pitch::Fine;
        return;
    }
    const bool slow = indicated < 14.;
    const bool withinRpm = slow ? e.rpm < 2200. : e.rpm >= 1850. && e.rpm <= 2630.;
    if (e.firing && withinRpm && indicated < 142. / 3.6) e.selected = Pitch::Cruise;
}

inline double batteryVoltage(double charge) {
    return 11.65 + 1.07 * charge;
}

inline void updateElectrical(Engine &e, double dt) {
    constexpr double capacityAh = 17.;
    const double battery = batteryVoltage(e.charge);
    if (e.cranking) {
        e.amps = -lerp(134., 74., ramp(e.rpm, 0., 370.)) * (.75 + .25 * e.charge);
        e.volts = battery + .020 * e.amps;
    } else {
        const double busLoad = e.firing ? 5.2 : 1.65;
        const double alternator = 55. * ramp(e.rpm, 730., 1750.);
        const double batteryAcceptance = 23. * (1. - e.charge);
        const double batteryOnline = ramp(e.charge, 0., .035);
        const double balance = alternator - busLoad;
        e.amps = balance < 0. ? balance * batteryOnline : std::min(balance, batteryAcceptance);
        const double busOnline = std::max(batteryOnline, clamp01(alternator / busLoad));
        e.volts = busOnline * lerp(battery + .022 * std::min(0., e.amps), 14.,
                                  ramp(alternator, busLoad * .55, busLoad + 2.5));
    }
    e.charge = clamp01(e.charge + e.amps * dt / (3600. * capacityAh));
}

inline void updateInstruments(Engine &e, double speed, double altitude, double ratio, double dt) {
    const double isa = 1. - 2.25577e-5 * std::clamp(altitude, -500., 11000.);
    const double ambient = std::clamp(288.15 * std::pow(isa, 5.25588) / ratio - 273.15, -70., 45.);
    const double coolingAir = (speed + .52 * e.slipstream) * std::sqrt(ratio);
    const double headCooling = .75 + .018 * coolingAir;
    const double oilCooling = .78 + .009 * coolingAir;
    const double headHeat = e.firing ? 112. + 8.3 * e.litresHour : 0.;
    const double oilHeat = e.firing ? 43. + 2.7 * e.litresHour : 0.;
    e.head = approach(e.head, ambient + headHeat / headCooling, (e.firing ? 100. : 125.) / headCooling, dt);
    e.oil = approach(e.oil, ambient + oilHeat / oilCooling, (e.firing ? 340. : 620.) / oilCooling, dt);
    const double viscosity = std::clamp(1. + .012 * (80. - e.oil), .42, 1.78);
    const double valve = lerp(5.25, 4.85, ramp(e.oil, 40., 65.));
    const double pressure = std::min(valve, viscosity * e.rpm / 610.);
    e.oilBar = approach(e.oilBar, pressure, e.rpm > 200. ? .42 : .65, dt);
}

inline void recordPropeller(Engine &e, PropLoad prop, double speed, double rho) {
    e.thrust = prop.thrust;
    e.torque = prop.torque;
    e.advance = e.rpm > 1. ? speed / ((e.rpm / 60.) * diameter) : 0.;
    // Momentum-theory velocity increment in the developed slipstream.
    const double jet = std::sqrt(speed * speed + 2. * std::max(0., e.thrust) / (rho * diskArea));
    e.slipstream = jet - speed;
}

inline void step(State &s, const Demand &d, double speed, double altitude, double rho, double dt) {
    auto &e = s.engine;
    const double ratio = rho / seaDensity;
    const double cold = coldFraction(e);
    const bool fuel = s.load.litres > 0.;

    e.ignition = d.ignition;
    if (!e.ignition || !fuel || e.rpm < 95.) e.firing = false;
    e.throttle = approach(e.throttle, clamp01(d.throttle), .14, dt);
    e.heat = approach(e.heat, d.heat ? 1. : 0., .46, dt);
    selectPitch(e, d.pitch, speed * std::sqrt(ratio));
    e.coarse = move(e.coarse, e.selected == Pitch::Cruise ? 1. : 0., dt / .66);
    e.feather = move(e.feather, e.selected == Pitch::Feather ? 1. : 0., dt / 1.15);

    const bool canCrank = e.ignition && fuel && e.selected == Pitch::Fine && e.charge > .075;
    if (d.crank != e.cranked) {
        e.cranked = d.crank;
        if (canCrank && !e.firing && e.rpm < 420.) e.startTime = 3.2;
    }
    if (!canCrank || e.firing) e.startTime = 0.;
    e.cranking = e.startTime > 0. && e.feather < .33;
    if (e.ignition && fuel && e.selected != Pitch::Feather && e.feather < .33) {
        const double catchRPM = e.cranking ? lerp(145., 190., cold) : lerp(330., 420., cold);
        if (e.rpm > catchRPM) {
            e.firing = true;
            e.cranking = false;
            e.startTime = 0.;
        }
    }
    e.startTime = std::max(0., e.startTime - dt);
    e.over = std::clamp(e.over + (e.rpm > 3015. ? dt : -.40 * dt), 0., 420.);
    const double opening = protectedOpening(e);
    const double piston = shaftTorque(e, opening, ratio, cold);
    const double starter = e.cranking ? 72. * (.55 + .45 * e.charge) * (1. - ramp(e.rpm, 0., 540.)) : 0.;
    const PropLoad prop = propeller(e, speed, rho);
    const double omega = e.rpm * rpmToRadians;
    const double total = piston + starter - prop.torque;
    // Compression holds a stopped shaft until the starter or prop can turn it.
    // Friction at running speed is already included in the piston map.
    const double breakaway = e.rpm < 2. ? 25. + 4. * cold : 0.;
    const double nextOmega = std::clamp(omega + (total - breakaway) * dt / shaftInertia, 0., 5000. * rpmToRadians);
    e.rpm = nextOmega / rpmToRadians;
    e.azimuth += .5 * (omega + nextOmega) * dt;
    if (e.azimuth >= fullTurn) e.azimuth -= fullTurn * std::floor(e.azimuth / fullTurn);
    e.watts = e.firing ? std::max(0., piston) * nextOmega : 0.;
    recordPropeller(e, prop, speed, rho);
    e.litresHour = fuelFlow(e, opening, ratio);
    s.load.litres = std::max(0., s.load.litres - e.litresHour * dt / 3600.);
    if (e.firing) e.runTime += dt;

    const double heatStress = std::max(ramp(e.oil, 112., 145.), ramp(e.head, 230., 276.));
    const double rough = e.firing ? clamp01(.36 * cold + .48 * heatStress + .42 * ramp(e.rpm, 3375., 3490.)) : 0.;
    e.rough = approach(e.rough, rough, .45, dt);
    updateInstruments(e, speed, altitude, ratio, dt);
    updateElectrical(e, dt);
}
}

// Shaft torque is positive when the propeller absorbs torque, and negative when
// it drives the engine. Thrust is positive forward. Azimuth increases for the
// installed left-hand propeller, counterclockwise looking forward from the seats.
inline void engineStep(State &s, const Demand &d, double trueForward, double altitude, double rho, double dt) {
    if (!std::isfinite(dt) || dt <= 0.) return;
    const double speed = std::max(0., trueForward);
    const double air = std::clamp(rho, .22, 1.65);
    constexpr double maxStep = 1. / 60.;
    while (dt > maxStep) {
        engine_detail::step(s, d, speed, altitude, air, maxStep);
        dt -= maxStep;
    }
    if (dt > 0.) engine_detail::step(s, d, speed, altitude, air, dt);
}

inline void engineInit(State &s, Demand &d, Start mode) {
    using namespace engine_detail;
    s.engine = Engine{};
    auto &e = s.engine;
    const bool cruise = mode == Start::Cruise;
    const bool runway = mode == Start::Runway;
    d.throttle = cruise ? .55385 : 0.;
    d.pitch = mode == Start::Sail ? Pitch::Feather : (cruise ? Pitch::Cruise : Pitch::Fine);
    d.ignition = cruise || runway;
    d.parking = mode == Start::Parked;
    d.heat = false;
    d.crank = 0;
    e.throttle = d.throttle;
    e.ignition = d.ignition;
    // A gliding release starts with the feathered blade visible past the
    // cowling. A shutdown in flight always retains the integrated phase.
    if(mode==Start::Sail)e.azimuth=1.18;
    e.selected = d.pitch;
    e.coarse = cruise ? 1. : 0.;
    e.feather = d.pitch == Pitch::Feather ? 1. : 0.;
    e.firing = e.ignition && s.load.litres > 0.;
    e.rpm = e.firing ? (cruise ? 2200. : 801.) : 0.;
    e.oil = cruise ? 83. : (runway ? 68. : 15.);
    e.head = cruise ? 155. : (runway ? 139. : 15.);
    e.oilBar = e.rpm / 610. * (1. + .012 * (80. - e.oil));
    const double speed = cruise ? 45. : 0.;
    const double opening = effectiveThrottle(e.throttle);
    e.watts = e.firing ? std::max(0., shaftTorque(e, opening, 1., 0.)) * e.rpm * rpmToRadians : 0.;
    e.litresHour = fuelFlow(e, opening, 1.);
    recordPropeller(e, propeller(e, speed, seaDensity), speed, seaDensity);
    updateElectrical(e, 0.);
}
}
