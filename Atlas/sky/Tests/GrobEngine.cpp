#include "GrobEngine.hpp"
#include <cassert>
#include <cstdio>

using namespace grob;

namespace {
constexpr double dt = 1. / 120.;
constexpr double seaDensity = 1.225;

struct Bench {
    State state;
    Demand demand;

    explicit Bench(Start mode) { engineInit(state, demand, mode); }
    Engine &engine() { return state.engine; }

    void tick(double speed = 0., double altitude = 0., double rho = seaDensity) {
        engineStep(state, demand, speed, altitude, rho, dt);
    }

    void run(double seconds, double speed = 0., double altitude = 0., double rho = seaDensity) {
        const int steps = static_cast<int>(std::lround(seconds / dt));
        for (int i = 0; i < steps; ++i) tick(speed, altitude, rho);
    }
};

bool near(double value, double expected, double tolerance) {
    return std::abs(value - expected) <= tolerance;
}

Bench atRPM(const Bench &initial, double rpm, double speed) {
    double low = 0., high = 1.;
    Bench result = initial;
    for (int i = 0; i < 18; ++i) {
        result = initial;
        result.demand.throttle = .5 * (low + high);
        result.run(12., speed);
        if (result.engine().rpm < rpm) low = result.demand.throttle;
        else high = result.demand.throttle;
    }
    assert(near(result.engine().rpm, rpm, 2.));
    return result;
}

void print(const char *name, const Engine &e) {
    std::printf("%-20s %6.0f rpm %7.1f N %6.1f kW %5.2f L/h\n",
                name, e.rpm, e.thrust, e.watts / 1000., e.litresHour);
}

void performance() {
    Bench fine(Start::Runway);
    assert(fine.engine().firing && fine.demand.ignition && !fine.demand.parking);
    assert(fine.engine().selected == Pitch::Fine && near(fine.engine().rpm, 800., 12.));
    fine.demand.throttle = 1.;
    fine.run(12.);
    assert(near(fine.engine().rpm, 2700., 100.));
    assert(near(fine.engine().thrust, 1620., 65.));
    assert(fine.engine().oilBar > 3. && fine.engine().oilBar < 5.);
    print("Static Fine", fine.engine());

    Bench heat = fine;
    heat.demand.heat = true;
    heat.run(10.);
    assert(heat.engine().heat > .99);
    assert(near(fine.engine().rpm - heat.engine().rpm, 175., 60.));

    Bench coarse(Start::Runway);
    coarse.demand.pitch = Pitch::Cruise;
    coarse.run(2.);
    assert(coarse.engine().selected == Pitch::Cruise && coarse.engine().coarse == 1.);
    coarse.demand.throttle = 1.;
    coarse.run(12.);
    assert(near(coarse.engine().rpm, 2000., 100.));
    assert(coarse.engine().thrust < fine.engine().thrust);
    print("Static Cruise", coarse.engine());

    fine.run(10., 85. / 3.6);
    print("Fine lift-off", fine.engine());
    // The low-J fit is from runway performance, without an aircraft
    // thrust measurement. Check both the installed curve and energy.
    assert(near(fine.engine().thrust, 1410., 55.));
    fine.run(10., 110. / 3.6);
    print("Fine climb", fine.engine());
    assert(near(fine.engine().rpm, 3000., 55.));
    assert(near(fine.engine().thrust, 1230., 55.));
    assert(near(fine.engine().watts, 64000., 1800.));
    assert(near(fine.engine().litresHour, 24., .5));
    assert(fine.engine().slipstream > 12. && fine.engine().slipstream < 15.);
    assert(fine.engine().torque > 200. && fine.engine().torque < 208.);

    coarse.run(10., 125. / 3.6);
    print("Cruise climb", coarse.engine());
    assert(near(coarse.engine().rpm, 2500., 60.));
    assert(near(coarse.engine().litresHour, 18., .5));

    Bench altitude(Start::Runway);
    altitude.demand.throttle = 1.;
    altitude.run(12., 110. / 3.6, 2000., 1.00645);
    assert(altitude.engine().watts < .83 * fine.engine().watts);
    assert(altitude.engine().thrust < .85 * fine.engine().thrust);

    Bench cruise(Start::Cruise);
    cruise.run(10., 45.);
    print("Cruise start", cruise.engine());
    assert(near(cruise.engine().rpm, 2200., 8.));
    assert(near(cruise.engine().litresHour, 10.4, .1));
    assert(cruise.engine().oilBar > 3. && cruise.engine().oilBar < 5.);
    assert(near(cruise.engine().volts, 14., .2));

    Bench low = atRPM(cruise, 2000., 148. / 3.6);
    print("Cruise 148 km/h", low.engine());
    assert(near(low.engine().thrust, 340., 25.));
    assert(near(low.engine().litresHour, 8.6, .3));
    Bench high = atRPM(cruise, 2400., 176. / 3.6);
    print("Cruise 176 km/h", high.engine());
    assert(near(high.engine().thrust, 500., 25.));
    assert(near(high.engine().litresHour, 13.3, .3));
    assert(high.engine().watts > high.engine().thrust * (176. / 3.6));
    const double fuel = high.state.load.litres;
    high.run(60., 176. / 3.6);
    assert(near(fuel - high.state.load.litres, 13.3 / 60., .010));

    fine.run(12., 60.);
    assert(fine.engine().rpm > 3250. && fine.engine().rpm < 3450.);
    const double peak = fine.engine().watts;
    fine.run(351., 60.);
    assert(fine.engine().over > 300. && fine.engine().watts < .85 * peak);
}

void availablePower() {
    // A lossless actuator disk sets a lower bound on shaft power for
    // a measured thrust, including the induced velocity at zero IAS.
    for(double rho:{1.225,1.00645}) {
        double last=0;
        for(int k=0;k<=140;k+=2){
            // Independent runs so heating and the timed full-power limit
            // do not contaminate the next tunnel speed.
            Bench bench(Start::Runway);
            bench.demand.throttle=1.;
            const double v=k/3.6;
            bench.run(12.,v, rho<1.2?2000.:0.,rho);
            const auto& e=bench.engine();
            const double minimum=e.thrust*(v+.5*e.slipstream);
            assert(e.thrust>0. && minimum>0 && minimum<e.watts);
            if(k)assert(std::abs(e.thrust-last)<55.);
            last=e.thrust;
        }
    }
}

void pitchAndWindmill() {
    Bench fine(Start::Runway);
    fine = atRPM(fine, 2300., 120. / 3.6);
    fine.demand.pitch = Pitch::Cruise;
    fine.tick(120. / 3.6);
    assert(fine.engine().coarse > 0. && fine.engine().coarse < 1.);
    fine.run(8., 120. / 3.6);
    assert(fine.engine().selected == Pitch::Cruise);
    assert(near(fine.engine().rpm, 1800., 75.));

    fine = atRPM(fine, 1400., 110. / 3.6);
    fine.demand.pitch = Pitch::Fine;
    fine.run(8., 110. / 3.6);
    assert(fine.engine().selected == Pitch::Fine && fine.engine().coarse == 0.);
    assert(fine.engine().rpm > 1520.);

    fine.demand.pitch = Pitch::Feather;
    fine.run(2., 115. / 3.6);
    assert(fine.engine().selected == Pitch::Fine && fine.engine().feather == 0.);
    fine.demand.pitch = Pitch::Fine;
    fine.demand.throttle = 0.;
    fine.demand.ignition = false;
    fine.run(17., 115. / 3.6);
    assert(!fine.engine().firing && fine.engine().watts == 0.);
    assert(fine.engine().torque < -15. && fine.engine().litresHour == 0.);
    assert(near(fine.engine().rpm, 986., 45.));
    assert(near(fine.engine().thrust, -136., 12.));
    print("Fine windmill", fine.engine());

    fine.demand.pitch = Pitch::Feather;
    fine.run(18., 115. / 3.6);
    assert(fine.engine().rpm == 0. && fine.engine().feather == 1.);
    assert(near(fine.engine().thrust, -6.56, .4));
    assert(fine.engine().amps < 0. && fine.engine().volts < 13.);
    print("Feathered glide", fine.engine());

    fine.demand.pitch = Pitch::Fine;
    fine.run(3., 120. / 3.6);
    assert(fine.engine().selected == Pitch::Fine && fine.engine().rpm == 0.);
    assert(near(fine.engine().thrust, -73.5, 2.));
    fine.demand.ignition = true;
    ++fine.demand.crank;
    fine.run(.15, 120. / 3.6);
    assert(fine.engine().cranking);
    fine.demand.throttle = .4;
    fine.run(5., 120. / 3.6);
    assert(fine.engine().firing && fine.engine().thrust > 0.);

    Bench sail(Start::Sail);
    assert(!sail.engine().firing && sail.engine().feather == 1.);
    sail.engine().charge = 0.;
    sail.demand.ignition = true;
    sail.demand.pitch = Pitch::Fine;
    sail.run(3., 115. / 3.6);
    assert(sail.engine().rpm == 0. && !sail.engine().firing);
    sail.run(8., 155. / 3.6);
    assert(sail.engine().rpm > 900. && sail.engine().firing && !sail.engine().cranking);
}

void startingAndFuel() {
    Bench parked(Start::Parked);
    assert(parked.demand.parking && parked.demand.pitch == Pitch::Fine);
    assert(!parked.engine().firing && parked.engine().oil < 25.);
    ++parked.demand.crank;
    parked.run(.5);
    assert(parked.engine().rpm == 0. && !parked.engine().cranking);
    parked.demand.ignition = true;
    parked.run(.5);
    assert(parked.engine().rpm == 0.);
    ++parked.demand.crank;
    parked.run(.3);
    assert(parked.engine().cranking && !parked.engine().firing && parked.engine().rpm > 80.);
    assert(parked.engine().volts < 11. && parked.engine().amps < -80.);
    assert(parked.engine().azimuth > 0. && parked.engine().azimuth < 6.28319);
    parked.run(6.);
    assert(parked.engine().firing && !parked.engine().cranking);
    assert(parked.engine().rpm > 600. && parked.engine().rpm < 825.);
    assert(parked.engine().oilBar > 1. && parked.engine().litresHour > 1.);

    parked.demand.throttle = .34;
    parked.run(420.);
    assert(parked.engine().oil > 50. && parked.engine().head > 120.);
    assert(parked.engine().charge > .98 && parked.engine().volts > 13.5);
    assert(parked.engine().rough < .02);

    Bench empty(Start::Runway);
    empty.state.load.litres = .001;
    empty.run(18.);
    assert(empty.state.load.litres == 0. && empty.state.load.fuelMass() > 0.);
    assert(empty.engine().rpm == 0. && !empty.engine().firing && empty.engine().watts == 0.);
    assert(empty.engine().oilBar < .01);
    ++empty.demand.crank;
    empty.run(2.);
    assert(!empty.engine().cranking && empty.engine().rpm == 0.);
}
}

int main() {
    performance();
    availablePower();
    pitchAndWindmill();
    startingAndFuel();
    std::puts("G 109 B propulsion, pitch, starting, electrical and thermal checks passed.");
}
