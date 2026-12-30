#pragma once
#include "Airframe.hpp"
#include "GrobGeometry.hpp"
#include <cstddef>

namespace instrument::grobPolar {

// Clean sea-level polar at 850 kg with stopped, feathered propeller.
// Grob Flight Manual V.6 gives the minimum-sink and best-glide references.
// The strip-model tunnel supplies the faster branch. The shallow shoulder
// below minimum sink is smoothed within 0.03 m/s of the tunnel readings.
struct Sample { double kph, sink; };
inline constexpr Sample clean[] = {
    {74.,1.414}, {80.,1.191}, {85.,1.149}, {90.,1.131}, {95.,1.122},
    {100.,1.113}, {105.,1.102}, {108.,1.100}, {115.,1.140},
    {120.,1.211}, {130.,1.393}, {140.,1.618}, {148.,1.815}, {162.,2.208},
    {176.,2.697}, {190.,3.313}, {205.,4.122}, {220.,5.075}, {240.,6.581}
};
constexpr std::size_t last = sizeof clean / sizeof *clean - 1;
constexpr double minimumSinkEas = 108. / 3.6, bestGlideKph = 115.;

inline double secant(std::size_t i) {
    return (clean[i+1].sink - clean[i].sink) / (clean[i+1].kph - clean[i].kph);
}

inline double tangent(std::size_t i) {
    if (i == 0) return secant(0);
    if (i == last) return secant(last-1);
    // At best glide the tangent is the still-air sink to airspeed ratio.
    if (clean[i].kph == bestGlideKph) return clean[i].sink / bestGlideKph;
    const double left = secant(i-1), right = secant(i);
    if (left * right <= 0.) return 0.;
    const double l = clean[i].kph - clean[i-1].kph, r = clean[i+1].kph - clean[i].kph;
    const double a = 2. * r + l, b = r + 2. * l;
    return (a + b) / (a / left + b / right);
}

inline double drySink(double eas) {
    const double kph = std::clamp(eas * 3.6, clean[0].kph, clean[last].kph);
    std::size_t i = 0;
    while (kph > clean[i+1].kph) ++i;
    const auto &a = clean[i], &b = clean[i+1];
    const double span = b.kph - a.kph, t = (kph - a.kph) / span;
    const double dy = b.sink - a.sink;
    const double m = span * tangent(i), n = span * tangent(i+1);
    return a.sink + t * (m + t * (3. * dy - 2. * m - n + t * (m + n - 2. * dy)));
}

// The input speed is EAS normalized to the 850 kg polar. In the fixed-CL
// approximation, loading and density scale both airspeed and sink equally.
// A 33 degree thermal turn can pass mass divided by cos(bank) as loadMass,
// then multiply the returned sink by 1/cos(bank) for the added drag work.
struct Condition {
    double massScale, tasScale, wet, film;

    Condition(double loadMass, double altitude, double wetness)
        : massScale(std::sqrt(loadMass / grob::gross)),
          tasScale(massScale / std::sqrt(ship::sigma(altitude))),
          wet(std::clamp(wetness,0.,1.)),
          film(.5 * 1.225 * grob::area * ship::wetProfileCd * wet / (grob::gross * grob::g)) {}

    double sink(double referenceEas) const {
        // The strip solver adds this same profile-drag coefficient to wet wings.
        return tasScale * (drySink(referenceEas) + film * referenceEas * referenceEas * referenceEas);
    }

    double slowLimit() const {
        // The manual gives 74 km/h feathered stall and roughly 10 km/h
        // added by contamination or wet wings. Leave a 20 percent margin.
        return 1.20 * (74. + 10. * wet) / 3.6;
    }

    double fastLimit(double altitude) const {
        // Keep the indicated target below the altitude-dependent placard and
        // within the calibrated reference curve at all loading conditions.
        return std::min(clean[last].kph / 3.6, (grob::speedLimit(altitude) - 3. / 3.6) / massScale);
    }
};
}
