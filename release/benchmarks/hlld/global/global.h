#pragma once
#include <cmath>
#include <cstdint>
#define MHD
using Real = double;
constexpr Real TINY_NUMBER = 1.0e-20;
constexpr Real PRESSURE_UNIT = 1.0;
constexpr Real KB = 1.0;
constexpr Real DE_ETA_1 = 0.001;
constexpr Real DE_ETA_2 = 0.035;
struct Header {};
class Grid3D { public: struct Conserved {}; };
