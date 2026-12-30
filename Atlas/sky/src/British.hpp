#pragma once
// Flight and weather calculations retain SI. Convert only at instrument,
// human control and export boundaries. Horizontal map coordinates stay metric.
namespace british {
constexpr double knots(double mps){return mps*(3600./1852.);}
constexpr double mps(double kt){return kt*(1852./3600.);}
constexpr double feet(double m){return m/.3048;}
constexpr double metres(double ft){return ft*.3048;}
constexpr double km(double m){return m*.001;}
constexpr double kmh(double mps){return mps*3.6;}
constexpr double hPa(double pascals){return pascals*.01;}
}
