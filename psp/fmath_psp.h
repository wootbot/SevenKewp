// PSP: the FPU has no doubles, every double operation is a software call (sin or cos of a
// double ~23 us, of a float under 1 us). Forced into every C++ file of the client
// (Makefile.client.psp), this makes sin( float ) and the others pick the float overloads.
// Game time stays double where the code declares it so.
#pragma once
#ifdef __cplusplus
#include <cmath>
using std::sin;
using std::cos;
using std::tan;
using std::asin;
using std::acos;
using std::atan;
using std::atan2;
using std::sqrt;
using std::pow;
using std::fabs;
using std::floor;
using std::ceil;
using std::fmod;
using std::exp;
using std::log;
#endif
