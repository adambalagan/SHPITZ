// Prints settings, patches and colors from Spec.h for the browser test page.
#include "../Source/Spec.h"
#include <cstdio>
using namespace shpitz;
int main()
{
    std::printf ("{\"params\":["); bool first = true;
    for (auto& p : params())
    {
        std::printf ("%s{\"id\":\"%s\",\"n\":\"%s\",\"lo\":%g,\"hi\":%g,\"d\":%g,\"log\":%d,\"u\":%d,\"k\":%d,\"o\":[", first ? "" : ",", p.id.c_str(), p.name.c_str(), p.lo, p.hi, p.def, p.log, (int) p.unit, (int) p.kind); first = false;
        for (size_t i = 0; i < p.choices.size(); ++i) std::printf ("%s\"%s\"", i ? "," : "", p.choices[i].c_str());
        std::printf ("],\"keep\":%d}", keptByPatches (indexOf (p.id)));
    }
    std::printf ("],\"patches\":["); first = true;
    for (auto& p : patches()) { std::printf ("%s{\"n\":\"%s\",\"v\":{", first ? "" : ",", p.name); first = false; bool f = true; for (auto& [k, v] : p.v) { std::printf ("%s\"%s\":%g", f ? "" : ",", k, v); f = false; } std::printf ("}}"); }
    std::printf ("],\"names\":["); for (int n = 1; n <= 4; ++n) { std::printf ("%s[", n > 1 ? "," : ""); for (int b = 0; b < n; ++b) std::printf ("%s\"%s\"", b ? "," : "", bandName (b, n)); std::printf ("]"); }
    std::printf ("],\"themes\":["); first = true;
    for (auto& t : themes()) { std::printf ("%s{\"n\":\"%s\",\"c\":[", first ? "" : ",", t.name); first = false; for (int i = 0; i < 19; ++i) std::printf ("%s\"#%06x\"", i ? "," : "", t.c[i]); std::printf ("]}"); }
    std::printf ("]}\n");
}
