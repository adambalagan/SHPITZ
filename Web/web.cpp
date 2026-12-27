// The same engine as the plugin, compiled for the browser test page.
#include "../Source/Engine.h"
static shpitz::Engine e; static float in[2][4096], out[2][4096];
extern "C" { void* __cxa_allocate_exception (unsigned long) noexcept { __builtin_trap(); } void __cxa_throw (void*, void*, void (*) (void*)) { __builtin_trap(); } }     // the browser build has no exceptions
#define X(name) extern "C" __attribute__ ((export_name (#name)))
X(init) void init (double sr) { e.prepare (sr); }
X(set) void set (int i, float v) { e.v[(size_t) i] = v; }
X(run) void run (int n) { e.process (in[0], in[1], nullptr, nullptr, out[0], out[1], n); }
X(input) float* input (int c) { return in[c]; }
X(output) float* output (int c) { return out[c]; }
X(gain) float gain (int b) { return e.shownDb[(size_t) b].load(); }
X(curve) double curve (int b, double ms) { return shpitz::curveDb (shpitz::amountsFor (e.v.data(), b), e.v[shpitz::sens], ms); }
X(split) double split (int i) { double f[3]; shpitz::splitsFor (e.v.data(), f); return f[i]; }
