#pragma once
#include <cmath>
#include <string>
#include <vector>

// Every setting, all 18 patches and the four color sets. The plugin and the browser test page both read this file.
// To add a patch, copy a line in patches(). To change a color, edit themes().
namespace shpitz
{
enum Id
{
    attack, pump, sustain, speed, mix, out,                     // the big knobs: they move every band together
    clip, diff, side, clipType, sens, trig, stereoLink,
    bands, x1, x2, x3,                                          // how many bands, and where they split
    firstBand,                                                  // then seven settings for each of the four bands
    perBand = 7, count = firstBand + 4 * perBand
};
enum BandId { bAttack, bPump, bSustain, bSpeed, bLevel, bSolo, bMute };
constexpr int inBand (int band, int which) { return firstBand + band * perBand + which; }

enum class Kind { number, toggle, choice };
enum class Unit { percent, plusMinus, hz, db };
struct Param { std::string id, name; Kind kind; float lo, hi, def; bool log; Unit unit; std::vector<std::string> choices; };

inline const std::vector<Param>& params()
{
    static const auto list = []
    {
        std::vector<Param> p;
        auto num = [&p] (std::string id, std::string name, float lo, float hi, float def, Unit u, bool log = false) { p.push_back ({ id, name, Kind::number, lo, hi, def, log, u, {} }); };
        auto tog = [&p] (std::string id, std::string name) { p.push_back ({ id, name, Kind::toggle, 0, 1, 0, false, Unit::percent, {} }); };
        auto pick = [&p] (std::string id, std::string name, std::vector<std::string> c, float def) { p.push_back ({ id, name, Kind::choice, 0, (float) c.size() - 1, def, false, Unit::percent, c }); };
        num ("attack", "Attack", -100, 100, 0, Unit::plusMinus);
        num ("pump", "Pump", 0, 100, 0, Unit::percent);
        num ("sustain", "Sustain", -100, 100, 0, Unit::plusMinus);
        num ("speed", "Speed", 0, 100, 50, Unit::percent);
        num ("mix", "Mix", 0, 100, 100, Unit::percent);
        num ("out", "Output", -24, 12, 0, Unit::db);
        tog ("clip", "Clip at 0 dB"); tog ("diff", "Delta"); tog ("side", "Sidechain");
        pick ("clipType", "Clip type", { "Hard", "Soft" }, 0);
        num ("sens", "Sensitivity", 0, 100, 50, Unit::percent);
        pick ("trig", "Hits come from", { "Each band", "Whole sound" }, 0);
        pick ("link", "Left and right", { "Together", "Separate" }, 0);
        pick ("bands", "Number of bands", { "1", "2", "3", "4" }, 2);
        num ("x1", "Split 1", 40, 16000, 150, Unit::hz, true);
        num ("x2", "Split 2", 40, 16000, 2500, Unit::hz, true);
        num ("x3", "Split 3", 40, 16000, 8000, Unit::hz, true);
        for (int b = 1; b <= 4; ++b)
        {
            const auto n = std::to_string (b), w = "Band " + n + " ";
            num ("a" + n, w + "attack", -100, 100, 0, Unit::plusMinus);
            num ("p" + n, w + "pump", -100, 100, 0, Unit::plusMinus);
            num ("s" + n, w + "sustain", -100, 100, 0, Unit::plusMinus);
            num ("v" + n, w + "speed", -100, 100, 0, Unit::plusMinus);
            num ("l" + n, w + "level", -24, 12, 0, Unit::db);
            tog ("solo" + n, w + "solo"); tog ("mute" + n, w + "mute");
        }
        return p;
    }();
    return list;
}
inline int indexOf (const std::string& id) { for (int i = 0; i < (int) params().size(); ++i) if (params()[(size_t) i].id == id) return i; return -1; }

// A patch never touches these: they belong to your mix and your track.
inline bool keptByPatches (int i) { return i == out || i == clip || i == clipType || i == diff || i == side || i == stereoLink; }

inline const char* bandName (int band, int howMany)
{
    static const char* n[4][4] { { "Whole sound" }, { "Low", "High" }, { "Low", "Mid", "High" }, { "Low", "Low mid", "High mid", "High" } };
    return n[howMany - 1][band];
}

struct Patch { const char* name; std::vector<std::pair<const char*, float>> v; };
inline const std::vector<Patch>& patches()      // "bands" counts from 0, so 2 means three bands
{
    static const std::vector<Patch> p {
        { "Flat",          {} },
        { "Punch",         { {"attack",45},{"sustain",-10} } },
        { "Tight",         { {"attack",15},{"sustain",-55},{"speed",55} } },
        { "Drum bus",      { {"a1",18},{"a2",30},{"a3",14},{"s2",-15},{"speed",45},{"x1",120},{"x2",3000} } },
        { "Kick weight",   { {"a1",50},{"s1",20},{"v1",-15},{"a2",10},{"s3",-20},{"x1",110} } },
        { "Kick click",    { {"a1",10},{"a2",25},{"a3",65},{"v3",20},{"s2",-20},{"x1",100},{"x2",2200} } },
        { "Snare crack",   { {"a2",55},{"a3",40},{"s2",-20},{"s3",-30},{"speed",60},{"x1",160},{"x2",1800} } },
        { "Hat tamer",     { {"bands",3},{"a4",-55},{"s4",-20},{"v4",10},{"x1",150},{"x2",1500},{"x3",6500} } },
        { "Garage swing",  { {"a1",25},{"s1",-35},{"a2",35},{"s2",-25},{"a3",20},{"s3",-45},{"speed",58},{"x1",130},{"x2",2800} } },
        { "House pump",    { {"pump",45},{"p1",-45},{"a1",20},{"a2",25},{"a3",15},{"speed",30},{"x1",120} } },
        { "Room killer",   { {"sustain",-80},{"s1",30},{"attack",10},{"speed",40} } },
        { "Room lift",     { {"sustain",45},{"s1",-45},{"attack",-10},{"speed",45} } },
        { "Dub space",     { {"s1",-10},{"s2",40},{"s3",65},{"a2",15},{"speed",35},{"x1",180},{"x2",3000} } },
        { "Sub stays put", { {"bands",1},{"a2",45},{"s2",-30},{"x1",120} } },
        { "Break smasher", { {"bands",3},{"attack",50},{"pump",55},{"sustain",25},{"s1",-45},{"p1",-30},{"speed",62},{"x1",140},{"x2",900},{"x3",6000} } },
        { "Soft hands",    { {"attack",-55},{"sustain",15},{"speed",45} } },
        { "Bass pluck",    { {"bands",1},{"a1",15},{"a2",55},{"s2",-40},{"speed",38},{"x1",140} } },
        { "Ghost notes",   { {"attack",20},{"sustain",40},{"s1",-40},{"sens",80},{"speed",55},{"mix",70} } },
    };
    return p;
}

// face, light, highlight, shadow, dark, text, title left, title right, title text, desktop, field, field text, scope, grid, curve, spectrum, handle, pressed, pressed text
struct ThemeSpec { const char* name; unsigned c[19]; };
inline const std::vector<ThemeSpec>& themes()
{
    static const std::vector<ThemeSpec> t {
        { "Teal",      { 0xc0c0c0,0xdfdfdf,0xffffff,0x808080,0x000000,0x000000,0x000080,0x1084d0,0xffffff,0x008080,0xffffff,0x000000,0x2bff2b,0x064f06,0xffff00,0x008080,0xff00ff,0xdfdfdf,0x000000 } },
        { "Hot sauce", { 0xd81414,0xf04a3a,0xff9a80,0x8a0000,0x2a0000,0xffffff,0x000000,0x000000,0xffe100,0xffd800,0xffffff,0x000000,0xffe100,0x5a2a00,0xffe100,0xc22000,0xffffff,0xffe100,0x2a0000 } },
        { "Plum",      { 0xb9a6c4,0xd3c5db,0xf3ebf7,0x745f82,0x22102e,0x22102e,0x4a1466,0xc25ad8,0xffffff,0x3d1c55,0xffffff,0x000000,0xff8af0,0x4a1f55,0xff8af0,0x6a2f9a,0x7dffea,0xe2d8e8,0x22102e } },
        { "Night",     { 0x262826,0x3a3d3a,0x6b706b,0x0e0f0e,0x000000,0x9dff8a,0x0a5a1c,0x12a034,0xeaffea,0x050805,0x000000,0x9dff8a,0x2bff2b,0x0d3a0d,0x2bff2b,0x0c6a22,0xff3b30,0x0a5a1c,0xeaffea } },
    };
    return t;
}
} // namespace shpitz
