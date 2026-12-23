#pragma once
// The Pilot uses the same timestamps as the lab, without creating a test
// suite, allocating hardware counters or changing the flight loop.
#if defined(SOUTH_DOWNS_PILOT) && !defined(DOWNS_FLIGHT_TEST) && !defined(DOWNS_BENCHMARK)
#define DOWNS_JOLT_LOG
#endif
#if defined(DOWNS_JOLT_LOG) || defined(DOWNS_FLIGHT_TEST)
#define DOWNS_FRAME_METRICS
#include "FrameRecorder.hpp"
#endif
