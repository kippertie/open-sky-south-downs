#pragma once
#include "Core.hpp"
struct Vec3 {
 float x,y,z;
};
struct Vertex {
 Vec3 p; Vec3 n; Vec3 c; float kind; // world, normal, sRGB [0,1], 0 terrain, 1 scenery, 1.0078125 moving airframe, 1.02734375 skin, 1.03125 fabric, 1.125 fine line, 1.25 foliage n.xy = atlas UV, 2 eye-relative solid, 2.015625 bare aircraft paint with clear coat, 3 eye-relative instrument with n.xy as UV, 4 interior / 5 exterior translucent eye-relative canopy, 5.5 neighbouring acrylic, 5.75 propeller arcs
};
// Keep the 40-byte CPU vertex and 24-byte Metal upload. The low bits of
// the tree tag store a quantised flex height in eighths of a metre. They
// become the spare high byte of the packed normal on upload.
inline bool crown(float kind){return kind>=1.25f&&kind<1.3125f;}
inline float crownTag(float lever){return 1.25f+std::clamp(std::round(lever*8.f),0.f,255.f)*(1.f/4096.f);}
inline uint32_t crownLever(float kind){return uint32_t((kind-1.25f)*4096.f);}
using Mesh=std::vector<Vertex>;
