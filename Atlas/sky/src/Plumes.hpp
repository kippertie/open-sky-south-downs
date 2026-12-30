#pragma once
// Camera space, in metres. Shared with the instanced, depth-tested
// billboards in Slope.metal. One bounded inline upload per frame.
namespace plumes {
struct Puff {
    float x,y,z,r;
    float red,green,blue,opacity;
    float phase,stretch;
};
struct Field {
    static constexpr int capacity=96;
    Puff p[capacity]{};
    int count=0;
};
static_assert(sizeof(Puff)==40 && sizeof(Field)<=4096);
}
