#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

// A direct Metal frame stores one transformed vertex per Manus point.
// The two runs are relative to the exterior mesh or third cockpit section.
// All other vertices stay in their original triangle order.
namespace cockpit {
struct HandRanges {
    struct Span {
        size_t first,count;
        bool mirrored;
    };
    Span spans[2]{};
    unsigned used=0;
    struct Exterior {
        size_t first=0,count=0;
        bool portrait=false;
    } exterior;
    bool indexExterior=false;
};
// One immutable copy of the model's faces in each winding order.
std::vector<uint16_t> handIndices();
}
