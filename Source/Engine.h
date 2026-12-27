#pragma once
#include "Spec.h"
#include <algorithm>
#include <array>
#include <atomic>

// The whole sound: up to four bands, each with its own transient shaper.
//
// How a band finds a hit: it follows its level in dB and compares it with a slower copy of itself. The gap opens at a hit and
// closes again, at a rate set by Speed. Because it is a gap and not a level, quiet and loud playing are treated the same.
namespace shpitz
{
constexpr double pi = 3.14159265358979323846;
constexpr double boostDb = 15, cutDb = 24, floorDb = -70;       // the most a band can be turned up or down

struct Amounts { double attack = 0, pump = 0, sustain = 0, speed = 50; };       // -100 to 100, 0 to 100, -100 to 100, 0 to 100

inline Amounts amountsFor (const float* v, int b)               // big knob plus the band's own knob
{
    auto add = [v, b] (int all, int one, double lo) { return std::min (100.0, std::max (lo, (double) v[all] + v[inBand (b, one)])); };
    return { add (attack, bAttack, -100), add (pump, bPump, 0), add (sustain, bSustain, -100), add (speed, bSpeed, 0) };
}
inline double hitMs (double speedPercent) { return 60 * std::pow (2.0 / 60, speedPercent / 100); }       // 60 ms down to 2 ms
inline double rangeDb (double sensitivity) { return 24 * std::pow (0.25, sensitivity / 100); }           // how big a jump counts as a full hit

// Three gaps (0 to 1) become one gain in dB. fast is the hit itself, mid outlasts it, slow marks where the sustain begins.
inline double shapeDb (const Amounts& a, double fast, double mid, double slow)
{
    const double hit = a.attack * (a.attack > 0 ? boostDb : cutDb) * fast;
    const double dip = -a.pump * cutDb * std::min (1.0, std::max (0.0, mid - fast) * 1.55);
    const double tail = a.sustain * (a.sustain > 0 ? boostDb : cutDb) * (1 - slow);
    return (hit + dip + tail) / 100;
}
constexpr double midTimes = 6, slowTimes = 2.5, ignoreDb = 1;
inline double gap (double g, double range) { return std::min (1.0, std::max (0.0, (g - ignoreDb) / range)); }
// The gain t milliseconds after a clean hit, for drawing
inline double curveDb (const Amounts& a, double sensitivity, double t)
{
    const double r = rangeDb (sensitivity), ms = hitMs (a.speed);
    auto g = [&] (double times) { return gap ((r + ignoreDb) * std::exp (-t / (ms * times)), r); };
    return t < 0 ? 0 : shapeDb (a, g (1), g (midTimes), g (slowTimes));
}

// Split points in order and never closer than a third of an octave, whatever the knobs say
inline void splitsFor (const float* v, double* f)
{
    double lo = 40; for (int i = 0; i < 3; ++i) { f[i] = std::min (16000.0, std::max (lo, (double) v[x1 + i])); lo = f[i] * 1.26; }
}

// ------------------------------------------------------------------ splitting
struct Section      // state variable filter, 12 dB per octave
{
    double s1 = 0, s2 = 0, lp = 0, hp = 0, ap = 0;
    void run (double x, double g, double d)
    {
        constexpr double k = 1.41421356237309505;
        hp = (x - (g + k) * s1 - s2) * d; const double bp = g * hp + s1; s1 = g * hp + bp; lp = g * bp + s2; s2 = g * bp + lp;
        ap = x - 2 * k * bp;
    }
};
// 24 dB per octave splits that add back up flat. Every band passes the same phase shift, so they stay in time with each other.
struct Splitter
{
    std::array<Section, 3> first, low, high; std::array<std::array<Section, 3>, 3> even;
    void run (double x, int n, const double* g, const double* d, double* y)
    {
        for (int i = 0; i < n - 1; ++i)
        {
            const auto k = (size_t) i;
            first[k].run (x, g[i], d[i]); low[k].run (first[k].lp, g[i], d[i]); high[k].run (first[k].hp, g[i], d[i]);
            for (int j = 0; j < i; ++j) { auto& e = even[(size_t) j][k]; e.run (y[j], g[i], d[i]); y[j] = e.ap; }
            y[i] = low[k].lp; x = high[k].hp;
        }
        y[n - 1] = x;
    }
};

// ------------------------------------------------------------------ finding hits
struct Detector
{
    std::array<double, 8> box {}; int at = 0, n = 0; double held = floorDb, now = 0, peak = 0, a = floorDb, b = floorDb, c = floorDb;
    struct Rates { int step = 1; double fast = 0, mid = 0, slow = 0, fall = 0, range = 12; };
    void settle() { a = b = c = held; }
    // The held peak covers half a wave of the lowest note in the band, so a steady tone reads as perfectly steady.
    void run (double x, const Rates& r, bool learn, double* g)
    {
        now = std::max (now, x);
        if (x > peak) { peak = x; held = toDb (peak); }
        if (++n >= r.step)
        {
            n = 0; box[(size_t) at] = now; at = (at + 1) & 7; now = 0;
            double m = 0; for (auto v : box) m = std::max (m, v);
            if (m != peak) { peak = m; held = toDb (peak); }
        }
        if (learn) settle();
        auto follow = [&] (double& s, double k) { s += (held - s) * (held > s ? k : r.fall); s = std::max (s, held - r.range - ignoreDb); return gap (held - s, r.range); };
        g[0] = follow (a, r.fast); g[1] = follow (b, r.mid); g[2] = follow (c, r.slow);
    }
    static double toDb (double x) { return x > 3.2e-4 ? 20 * std::log10 (x) : floorDb; }
};

struct Smooth { double v = 0, k = 1; void time (double sec, double sr) { k = 1 - std::exp (-1 / (sec * sr)); } double to (double x) { return v += (x - v) * k; } };

// ------------------------------------------------------------------ engine
class Engine
{
public:
    std::array<float, count> v {};
    std::array<std::atomic<float>, 4> shownDb {};               // what each band is doing right now

    Engine() { for (int i = 0; i < count; ++i) v[(size_t) i] = params()[(size_t) i].def; }

    void prepare (double sampleRate)
    {
        sr = sampleRate; for (auto* s : { &sMix, &sOut, &sDiff, &sClip }) s->time (0.01, sr);
        for (auto& b : band) { b.level.time (0.005, sr); b.heard.time (0.005, sr); }
        clear();
    }
    void clear()
    {
        n = wanted(); tick = 0; fade = 1; resting = 0; splitX = {}; splitS = {};
        for (auto& b : band) { b.det = {}; b.gain = { 1, 1 }; }
        sMix.v = v[mix] / 100; sOut.v = lin (v[out]); sDiff.v = v[diff] > 0.5f; sClip.v = v[clip] > 0.5f;
        double f[3]; splitsFor (v.data(), f); for (int i = 0; i < 3; ++i) freq[(size_t) i] = std::log (f[i]);
        control (true); for (auto& b : band) { b.level.v = b.toLevel; b.heard.v = b.toHeard; }
    }

    // sl and sr2 are the sidechain, or null. In and out may be the same memory.
    void process (const float* inL, const float* inR, const float* sideL, const float* sideR, float* outL, float* outR, int num)
    {
        for (int i = 0; i < num; ++i)
        {
            if (tick == 0) control (false);
            tick = (tick + 1) & 15;
            const double x[2] { clean (inL[i]), clean (inR[i]) };
            // changing the number of bands: a very short fade out, rewire, fade in
            if (n != wanted() && resting == 0) { fade -= 1 / (0.004 * sr); if (fade <= 0) { fade = 0; n = wanted(); splitX = {}; splitS = {}; resting = (int) (0.012 * sr); control (true); } }
            else if (resting > 0) --resting;
            else if (fade < 1) fade = std::min (1.0, fade + 1 / (0.004 * sr));

            double y[2][4] {}, s[2][4] {}; const bool sidechain = sideL != nullptr && v[side] > 0.5f, whole = v[trig] > 0.5f, apart = v[stereoLink] > 0.5f;
            for (int c = 0; c < 2; ++c) splitX[(size_t) c].run (x[c], n, g.data(), d.data(), y[c]);
            const double k[2] { sidechain ? clean (sideL[i]) : x[0], sidechain ? clean (sideR[i]) : x[1] };
            if (sidechain && ! whole) for (int c = 0; c < 2; ++c) splitS[(size_t) c].run (k[c], n, g.data(), d.data(), s[c]);

            const double wet = sMix.to (v[mix] / 100), change = sDiff.to (v[diff] > 0.5f); double o[2] {};
            for (int j = 0; j < n; ++j)
            {
                auto& b = band[(size_t) j]; const double level = b.level.to (b.toLevel), heard = b.heard.to (b.toHeard);
                double in[2]; for (int c = 0; c < 2; ++c) in[c] = std::abs (whole ? k[c] : sidechain ? s[c][j] : y[c][j]);
                if (! apart) in[0] = std::max (in[0], in[1]);
                for (int c = 0; c < 2; ++c)
                {
                    if (c == 0 || apart)
                    {
                        auto& det = b.det[(size_t) c]; double gaps[3]; det.run (in[c], b.rates, resting > 0, gaps);
                        const bool opening = gaps[0] > b.lastGap[(size_t) c]; b.lastGap[(size_t) c] = gaps[0];      // a hit is starting: turn down at once, or its first moment slips through
                        double db = shapeDb (b.amount, gaps[0], gaps[1], gaps[2]);
                        if (db > 0) db *= std::min (1.0, std::max (0.0, (det.held - floorDb) / 15));      // never pull up the noise floor
                        if (c == 0) b.db = db;
                        const double to = std::exp (db * 0.11512925464970229); auto& now = b.gain[(size_t) c];
                        now += (to - now) * (to < now && opening ? quick : b.soften);
                    }
                    else { b.gain[1] = b.gain[0]; b.det[1] = b.det[0]; }
                    const double full = 1 + (b.gain[(size_t) c] * level - 1) * wet;
                    o[c] += y[c][j] * heard * (full - change);
                }
            }
            const double vol = sOut.to (lin (v[out])) * fade, cl = sClip.to (v[clip] > 0.5f);
            for (auto& q : o) { q *= vol; if (cl > 1e-4) q += ((v[clipType] > 0.5f ? soft (q) : std::min (1.0, std::max (-1.0, q))) - q) * (cl > 0.999 ? 1 : cl); }
            outL[i] = (float) o[0]; outR[i] = (float) o[1];
        }
        for (int j = 0; j < 4; ++j) shownDb[(size_t) j] = j < n ? (float) band[(size_t) j].db : 0;
    }

private:
    struct Band { std::array<Detector, 2> det; std::array<double, 2> gain { 1, 1 }, lastGap {}; Detector::Rates rates; Amounts amount; Smooth level, heard; double toLevel = 1, toHeard = 1, soften = 1, db = 0; };
    double sr = 44100, fade = 1; int n = 3, tick = 0, resting = 0; double quick = 1;
    std::array<Splitter, 2> splitX, splitS; std::array<double, 3> freq {}, g {}, d {}; std::array<Band, 4> band; Smooth sMix, sOut, sDiff, sClip;

    int wanted() const { return 1 + std::min (3, std::max (0, (int) std::lround (v[bands]))); }
    static double lin (double db) { return std::pow (10.0, db / 20); }
    static double clean (float x) { return std::isfinite (x) ? (double) x : 0.0; }
    static double soft (double x) { const double a = std::abs (x); return a < 0.7 ? x : std::copysign (0.7 + 0.3 * std::tanh ((a - 0.7) / 0.3), x); }
    double rate (double ms) const { return 1 - std::exp (-1000 / (ms * sr)); }

    void control (bool jump)        // every 16 samples
    {
        double f[3]; splitsFor (v.data(), f);
        for (size_t i = 0; i < 3; ++i)
        {
            const double to = std::log (std::min (f[i], sr * 0.45)); freq[i] = jump ? to : freq[i] + (to - freq[i]) * rate (20.0 / 16);
            g[i] = std::tan (pi * std::exp (freq[i]) / sr); d[i] = 1 / (1 + g[i] * (g[i] + 1.41421356237309505));
        }
        quick = rate (0.05); bool solo = false; for (int j = 0; j < n; ++j) solo = solo || v[(size_t) inBand (j, bSolo)] > 0.5f;
        for (int j = 0; j < n; ++j)
        {
            auto& b = band[(size_t) j]; const auto to = amountsFor (v.data(), j); const double k = jump ? 1 : rate (12.0 / 16);
            for (auto m : { &Amounts::attack, &Amounts::pump, &Amounts::sustain, &Amounts::speed }) b.amount.*m += (to.*m - b.amount.*m) * k;      // knobs glide, so automation doesn't click
            const double lowest = std::max (30.0, j == 0 || v[trig] > 0.5f ? 30.0 : std::exp (freq[(size_t) j - 1])), window = std::max (4.0, 500 / lowest);
            const double ms = std::max (hitMs (b.amount.speed), window * 0.2);
            b.rates.step = std::max (1, (int) std::ceil (window * sr / 7000)); b.rates.range = rangeDb (v[sens]);
            b.rates.fast = rate (ms); b.rates.mid = rate (ms * midTimes); b.rates.slow = rate (ms * slowTimes); b.rates.fall = rate (30);
            b.soften = rate (std::min (1.5, std::max (0.1, ms * 0.05)));
            b.toLevel = lin (v[(size_t) inBand (j, bLevel)]);
            b.toHeard = v[(size_t) inBand (j, bMute)] > 0.5f || (solo && v[(size_t) inBand (j, bSolo)] < 0.5f) ? 0 : 1;
        }
    }
};
} // namespace shpitz
