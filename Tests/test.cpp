// Processes test sounds, checks them, saves pictures of the window and loads the finished VST3.
#include "../Source/Editor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <iostream>
using namespace juce;
static int fails = 0;
static void check (bool ok, const String& what) { std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl; if (! ok) ++fails; }
using Buf = std::vector<float>;
static double dB (double x) { return 20 * std::log10 (x + 1e-12); }
static bool close (double a, double b, double by) { return std::abs (a - b) <= by; }

struct Rig
{
    // on the heap: Windows gives a program only 1 MB of stack
    std::unique_ptr<ShpitzProcessor> own = std::make_unique<ShpitzProcessor>(); ShpitzProcessor& p = *own; double sr; int bs; Buf l, r;
    Rig (double rate = 48000, int block = 256, bool prepare = true) : sr (rate), bs (block) { p.setRateAndBufferSizeDetails (sr, bs); if (prepare) p.prepareToPlay (sr, bs); }
    Rig& set (const String& id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); return *this; }
    float get (const String& id) { return p.apvts.getRawParameterValue (id)->load(); }
    void again() { p.prepareToPlay (sr, bs); }
    Rig& run (const Buf& x, const Buf* right = nullptr, const Buf* key = nullptr, std::function<void (int)> each = {})
    {
        l.clear(); r.clear(); const int ch = jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
        for (int at = 0, k = 0; at < (int) x.size(); at += bs, ++k)
        {
            if (each) each (k);
            const int n = jmin (bs, (int) x.size() - at); AudioBuffer<float> b (ch, n); b.clear(); MidiBuffer m;
            b.copyFrom (0, 0, x.data() + at, n); if (p.getMainBusNumInputChannels() > 1) b.copyFrom (1, 0, (right ? right : &x)->data() + at, n);
            if (key) for (int c = p.getMainBusNumInputChannels(); c < p.getTotalNumInputChannels(); ++c) b.copyFrom (c, 0, key->data() + at, n);
            p.processBlock (b, m); l.insert (l.end(), b.getReadPointer (0), b.getReadPointer (0) + n); if (p.getMainBusNumOutputChannels() > 1) r.insert (r.end(), b.getReadPointer (1), b.getReadPointer (1) + n);
        }
        return *this;
    }
};
static double peak (const Buf& v, double a = 0, double z = 1e9, double sr = 48000) { double m = 0; for (size_t i = (size_t) (a * sr); i < jmin ((size_t) (z * sr), v.size()); ++i) { if (! std::isfinite (v[i])) return 999; m = jmax (m, (double) std::abs (v[i])); } return m; }
static double rms (const Buf& v, double a, double z, double sr = 48000) { double e = 0; size_t n = 0; for (size_t i = (size_t) (a * sr); i < jmin ((size_t) (z * sr), v.size()); ++i, ++n) e += v[i] * v[i]; return std::sqrt (e / (double) n); }
static Buf sine (double hz, double amp, double start, double len, double sr = 48000) { Buf b ((size_t) (len * sr)); for (size_t i = (size_t) (start * sr); i < b.size(); ++i) b[i] = (float) (amp * std::sin (MathConstants<double>::twoPi * hz * ((double) i / sr - start))); return b; }
static Buf noise (double amp, double len, double sr = 48000) { Random q (7); Buf b ((size_t) (len * sr)); for (auto& x : b) x = (float) (amp * (q.nextFloat() * 2 - 1)); return b; }
static void addHit (Buf& b, double at, double hz, double amp, double tau, double sr = 48000) { for (size_t i = (size_t) (at * sr); i < b.size(); ++i) { const double t = (double) i / sr - at; b[i] += (float) (amp * std::exp (-t / tau) * std::sin (MathConstants<double>::twoPi * hz * t)); } }
static double level (const Buf& v, double hz, double a, double z, double sr = 48000) { double c = 0, s = 0; const size_t i0 = (size_t) (a * sr), n = (size_t) ((z - a) * sr); for (size_t i = 0; i < n; ++i) { const double w = MathConstants<double>::twoPi * hz * (double) i / sr; c += v[i0 + i] * std::cos (w); s += v[i0 + i] * std::sin (w); } return 2 * std::hypot (c, s) / (double) n; }
static double jump (const Buf& v) { double m = 0; for (size_t i = 2; i < v.size(); ++i) m = jmax (m, (double) std::abs (v[i] - 2 * v[i - 1] + v[i - 2])); return m; }
static void shot (Component& e, const File& f) { f.deleteFile(); PNGImageFormat png; FileOutputStream o (f); png.writeImageToStream (e.createComponentSnapshot (e.getLocalBounds()), o); }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const File dir = File::getCurrentWorkingDirectory(); const int count = (int) shpitz::patches().size();
    // ---- patches name real settings and stay in range
    { String bad; for (auto& q : shpitz::patches()) for (auto& [k, v] : q.v) { const int i = shpitz::indexOf (k); if (i < 0 || v < shpitz::params()[(size_t) i].lo || v > shpitz::params()[(size_t) i].hi) bad << q.name << ":" << k << " "; } check (count == 18 && bad.isEmpty() && (int) shpitz::params().size() == shpitz::count, "18 patches, all settings real " + bad); }
    // ---- doing nothing
    {
        const auto x = noise (.3, 1); Rig one; one.set ("bands", 0); one.again(); one.run (x); double d = 0; for (size_t i = 0; i < x.size(); ++i) d = jmax (d, (double) std::abs (one.l[i] - x[i])); check (d < 1e-6, "one band, all at zero: output is the input");
        double worst = 0; for (int n = 1; n < 4; ++n) for (double f : { 40., 150., 700., 2500., 5000., 8000., 15000. }) { Rig q; q.set ("bands", (float) n); q.again(); q.run (sine (f, .3, 0, 1)); worst = jmax (worst, std::abs (dB (level (q.l, f, .5, 1) / .3))); }
        check (worst < 0.02, "two, three and four bands add back up flat, within " + String (worst, 4) + " dB");
    }
    { Rig q; q.set ("bands", 3).set ("solo1", 1); q.again(); q.run (sine (1200, .5, 0, 1)); const double a = dB (level (q.l, 1200, .5, 1) / .5); check (a < -60, "three octaves above the split a soloed low band is " + String (a, 0) + " dB down"); }
    // ---- hits
    for (double f : { 50., 400., 4000. })
    {
        const auto x = sine (f, .1, .3, 1.5); auto at = [&] (const char* id, float v, double a, double z) { Rig q; q.set (id, v); q.again(); q.run (x); Rig flat; flat.again(); flat.run (x); return dB (peak (q.l, a, z) / peak (flat.l, a, z)); };       // against the same sound with nothing turned up
        const double up = at ("attack", 100, .3, .33), dn = at ("attack", -100, .3, .302 + .25 / f), held = at ("attack", 100, 1.2, 1.5); check (up > 9 && up <= 15.1 && dn < -8 && close (held, 0, .05), String (f, 0) + " Hz: Attack moves the hit " + String (up, 1) + " / " + String (dn, 1) + " dB, held part " + String (held, 2));
        const double su = at ("sustain", 100, 1.2, 1.5), sd = at ("sustain", -100, 1.2, 1.5); check (close (su, 15, .1) && close (sd, -24, .1), "    Sustain moves the held part " + String (su, 1) + " / " + String (sd, 1) + " dB");
        const double p0 = at ("pump", 100, .3, .3 + jmax (.002, .3 / f)), p1 = at ("pump", 100, .33, .36), p2 = at ("pump", 100, 1.2, 1.5); check (p0 > -4 && p1 < -10 && close (p2, 0, .1), "    Pump: hit " + String (p0, 1) + ", just after " + String (p1, 1) + ", later " + String (p2, 1) + " dB");
    }
    { Buf q ((size_t) (48000 * 1.5)), z = q; addHit (q, .3, 200, .5, .1); addHit (z, .3, 200, .01, .1); auto gain = [] (const Buf& b, double was) { Rig r; r.set ("attack", 70); r.again(); r.run (b); return dB (peak (r.l) / was); }; const double a = gain (q, peak (q)), b = gain (z, peak (z)); check (close (a, b, .7), "a quiet hit is shaped like a loud one: " + String (a, 1) + " and " + String (b, 1) + " dB"); }
    { auto len = [] (float s) { Rig q; q.set ("attack", 100).set ("speed", s); q.again(); q.run (sine (1000, .1, .3, 1.5)); double t = .3; while (peak (q.l, t, t + .002) > .115) t += .001; return (t - .3) * 1000; }; const double a = len (0), b = len (50), c = len (100); check (a > b * 3 && b > c * 1.5, "Speed 0, 50, 100%: the hit lasts " + String (a, 0) + ", " + String (b, 0) + ", " + String (c, 0) + " ms"); }
    // ---- bands are separate
    {
        Buf x ((size_t) 48000); addHit (x, .3, 60, .3, .15); Buf y = x; Buf hi ((size_t) 48000); addHit (hi, .3, 6000, .1, .05); for (size_t i = 0; i < y.size(); ++i) y[i] += hi[i];
        Rig a, b; for (auto* q : { &a, &b }) { q->again(); } a.run (y); b.set ("a3", 100); b.again(); b.run (y); const double hiUp = dB (level (b.l, 6000, .3, .32) / level (a.l, 6000, .3, .32)), lowUp = dB (level (b.l, 60, .3, .35) / level (a.l, 60, .3, .35)); check (hiUp > 5 && std::abs (lowUp) < .3, "High band attack: 6 kHz " + String (hiUp, 1) + " dB, 60 Hz " + String (lowUp, 2) + " dB");
        Rig c; c.set ("mute3", 1); c.again(); c.run (y); check (dB (level (c.l, 6000, .3, .32) / level (a.l, 6000, .3, .32)) < -20, "Mute"); Rig d; d.set ("l1", -12); d.again(); d.run (y); check (close (dB (level (d.l, 60, .3, .35) / level (a.l, 60, .3, .35)), -12, 1), "band Level");
        Rig e; e.set ("a1", 60).set ("attack", 60); check (close (shpitz::amountsFor (e.p.values().data(), 0).attack, 100, .01), "big and band knobs add up and stop at 100%");
    }
    // ---- mix, change, clip, output
    { const auto x = sine (400, .1, .3, 1); Rig a; a.set ("attack", 100).set ("mix", 0); a.again(); a.run (x); Rig flat; flat.again(); flat.run (x); double d = 0; for (size_t i = 0; i < x.size(); ++i) d = jmax (d, (double) std::abs (a.l[i] - flat.l[i])); check (d < 1e-6, "Mix 0% is dry"); Rig b; b.set ("diff", 1); b.again(); b.run (x); check (peak (b.l) < 1e-6, "Delta is silent when nothing changes"); Rig c; c.set ("diff", 1).set ("attack", 100); c.again(); c.run (x); check (peak (c.l, .3, .35) > .1 && peak (c.l, .7, 1) < 1e-3, "and plays only the hit when Attack is up"); }
    for (int k = 0; k < 2; ++k) { Rig q; q.set ("clip", 1).set ("clipType", (float) k).set ("attack", 100).set ("out", 12); q.again(); q.run (sine (100, .9, .1, 1)); check (peak (q.l) <= 1.0 && peak (q.l) > .98, k ? "soft clip stops at 0 dB" : "hard clip stops at 0 dB"); }
    { Rig q; q.set ("out", -6); q.again(); q.run (sine (400, .5, 0, 1)); check (close (dB (level (q.l, 400, .5, 1) / .5), -6, .05), "Output"); }
    // ---- sidechain, left and right
    {
        const auto x = sine (400, .1, 0, 1.5); Buf key (x.size()); addHit (key, .8, 400, .5, .05);
        Rig q; q.set ("side", 1).set ("attack", 100); q.again(); q.run (x, nullptr, &key); check (dB (peak (q.l, .8, .82) / .1) > 9 && std::abs (dB (peak (q.l, .5, .79) / .1)) < .3, "Sidechain: the hit in the other track moves this one"); q.set ("side", 0); q.again(); q.run (x, nullptr, &key); check (std::abs (dB (peak (q.l, .8, .82) / .1)) < .3, "and does nothing when off");
        const auto hit = sine (400, .1, .8, 1.5); for (int k = 0; k < 2; ++k) { Rig z; z.set ("bands", 0).set ("link", (float) k).set ("attack", 100); z.again(); z.run (x, &hit); const double lUp = dB (peak (z.l, .8, .82) / .1), rUp = dB (peak (z.r, .8, .82) / .1); check (std::abs (lUp) < .3 && (k ? rUp > 9 : rUp < 3), String (k ? "Separate: a hit on the right moves the right only, " : "Together: the louder side decides for both, ") + String (lUp, 1) + " / " + String (rUp, 1)); }
        Rig w; w.set ("trig", 1).set ("a1", -100); w.again(); Buf mixd = sine (60, .1, 0, 1.5); addHit (mixd, .8, 5000, .5, .05); w.run (mixd); const double duck = dB (level (w.l, 60, .8, .8 + 1 / 60.) / .1); Rig v; v.set ("a1", -100); v.again(); v.run (mixd); const double own = dB (level (v.l, 60, .8, .8 + 1 / 60.) / .1); check (duck < -4 && std::abs (own) < 1, "Whole sound: a high hit moves the low band " + String (duck, 1) + " dB, Each band " + String (own, 1));
    }
    // ---- steady, clean, safe
    { Rig q; q.set ("attack", 100).set ("bands", 0); q.again(); q.run (sine (45, .3, 0, 2)); const double f = level (q.l, 45, 1, 2); double h = 0; for (int k = 2; k < 10; ++k) h = jmax (h, level (q.l, 45 * k, 1, 2)); check (dB (h / f) < -90, "a held 45 Hz bass stays clean, strongest harmonic " + String (dB (h / f), 0) + " dB"); }
    { Buf q ((size_t) 48000 * 2); for (double t : { .2, .7, 1.2, 1.7 }) addHit (q, t, 180, .5, .06); double worst = 0; for (double sr : { 44100., 48000., 96000., 192000. }) for (int bs : { 1, 64, 1024 }) { if (bs == 1 && sr > 50000) continue; Buf x ((size_t) (sr * 1)); addHit (x, .2, 180, .5, .06, sr); Rig r (sr, bs); r.p.loadPatch (14); r.again(); r.run (x); Rig s (sr, 256); s.p.loadPatch (14); s.again(); s.run (x); for (size_t i = 0; i < x.size(); ++i) worst = jmax (worst, (double) std::abs (r.l[i] - s.l[i])); } check (worst < 1e-5, "same result at any buffer size, 44.1 to 192 kHz"); }
    {
        const auto x = sine (110, .3, 0, 3); const double base = jump (x); double worst = 0; String s; auto go = [&] (const char* what, std::function<void (Rig&, int)> f) { Rig q; q.again(); q.run (x, nullptr, nullptr, [&] (int k) { f (q, k); }); const double j = jump (Buf (q.l.begin() + 4800, q.l.end())); worst = jmax (worst, j); s << what << " " << String (dB (j), 0) << ", "; };
        go ("bands", [] (Rig& q, int k) { if (k % 40 == 20) q.set ("bands", (float) (k / 40 % 4)); }); go ("mute", [] (Rig& q, int k) { if (k % 40 == 20) q.set ("mute1", (float) (k / 40 % 2)); }); go ("splits", [] (Rig& q, int k) { q.set ("x1", 60 + (float) (k % 60) * 10); }); go ("patches", [] (Rig& q, int k) { if (k % 30 == 15) q.p.loadPatch (k / 30 % 18); }); go ("sustain", [] (Rig& q, int k) { if (k % 40 == 20) q.set ("sustain", (float) (k / 40 % 3) * 50 - 50); });
        check (dB (worst) < -40, "no clicks while turning things (plain tone " + String (dB (base), 0) + " dB): " + s);
    }
    { Rig q; q.set ("attack", 100).set ("sustain", 100).set ("bands", 3); q.again(); Buf x = noise (.5, 1); x[5000] = NAN; x[6000] = INFINITY; q.run (x); check (peak (q.l) < 20, "bad input samples don't break it"); q.run (Buf (48000)); check (peak (q.l, .5) < 1e-6, "silence stays silent"); }
    { Buf x = noise (.0002, 2); Rig q; q.set ("sustain", 100); q.again(); q.run (x); check (dB (rms (q.l, 1, 2) / rms (x, 1, 2)) < 6, "Sustain doesn't pull up the noise floor: " + String (dB (rms (q.l, 1, 2) / rms (x, 1, 2)), 1) + " dB at -74 dB"); }
    { Rig q (48000, 256, false); AudioProcessor::BusesLayout l; l.inputBuses.add (AudioChannelSet::mono()); l.inputBuses.add (AudioChannelSet::disabled()); l.outputBuses.add (AudioChannelSet::mono()); check (q.p.setBusesLayout (l), "mono without a sidechain is accepted"); q.set ("attack", 100); q.again(); q.run (sine (400, .1, .3, 1)); check (dB (peak (q.l) / .1) > 9, "and works"); }
    { Rig q; q.set ("bands", 3).set ("attack", 50); q.again(); const auto x = noise (.3, 10); const auto t0 = Time::getMillisecondCounterHiRes(); q.run (x); std::cout << "      four bands use " << String ((Time::getMillisecondCounterHiRes() - t0) / 100, 2) << "% of one core here" << std::endl; }
    // ---- every patch on a drum loop
    {
        Buf x ((size_t) (48000 * 4)); Random rnd (3); for (int i = 0; i < 16; ++i) { const double t = .1 + i * .235; if (i % 4 == 0) addHit (x, t, 52, .7, .16); if (i % 8 == 4) { addHit (x, t, 190, .3, .07); for (size_t k = (size_t) (t * 48000); k < jmin (x.size(), (size_t) ((t + .3) * 48000)); ++k) x[k] += (float) (.35 * (rnd.nextFloat() * 2 - 1) * std::exp (-((double) k / 48000 - t) / .06)); } addHit (x, t, 8200, .15, .02); }
        String s; bool ok = true; for (int i = 0; i < count; ++i) { Rig q; q.p.loadPatch (i); q.again(); q.run (x); const double pk = dB (peak (q.l) / peak (x)), rm = dB (rms (q.l, 0, 4) / rms (x, 0, 4)); ok = ok && pk < 12 && pk > -12; double d = 0; for (size_t k = 0; k < x.size(); ++k) d = jmax (d, (double) std::abs (q.l[k] - x[k])); s << "\n        " << String (shpitz::patches()[(size_t) i].name).paddedRight (' ', 16) << "peak " << String (pk, 1) << ", loudness " << String (rm, 1); } check (ok, "patches on a drum loop, dB against the original" + s);
    }
    // ---- locks and saving
    {
        Rig r; r.p.loadPatch (1); r.set ("attack", 77); r.p.setLocked ("attack", true); r.set ("clip", 1); r.set ("out", -3); r.p.loadPatch (9);
        check (close (r.get ("attack"), 77, .1) && close (r.get ("pump"), 45, .1) && r.get ("clip") == 1 && close (r.get ("out"), -3, .1), "locked Attack survives a patch change, Pump follows, Clip and Output stay");
        r.p.band = 2; r.p.seconds = 4; MemoryBlock b; r.p.getStateInformation (b); Rig q; q.p.setStateInformation (b.getData(), (int) b.getSize()); check (q.p.isLocked ("attack") && close (q.get ("attack"), 77, .1) && q.p.patch == 9 && q.p.band == 2 && close (q.p.seconds, 4, .01), "patch, locks and values are saved with the project");
        r.p.resetSound(); check (close (r.get ("attack"), 77, .1) && r.get ("clip") == 0 && r.p.patch == 0, "Reset leaves locked controls alone"); check (r.p.apvts.getParameter ("x2")->getCurrentValueAsText() == "2.50 kHz" && r.p.apvts.getParameter ("x2")->getValueForText ("3 kHz") == r.p.apvts.getParameter ("x2")->convertTo0to1 (3000), "text both ways");
    }
    // ---- window
    {
        Buf x ((size_t) (48000 * 4)); Random rnd (3); for (int i = 0; i < 17; ++i) { const double t = .02 + i * .235; if (i % 4 == 0) addHit (x, t, 52, .55, .16); if (i % 8 == 4) { addHit (x, t, 190, .25, .07); for (size_t k = (size_t) (t * 48000); k < jmin (x.size(), (size_t) ((t + .3) * 48000)); ++k) x[k] += (float) (.25 * (rnd.nextFloat() * 2 - 1) * std::exp (-((double) k / 48000 - t) / .06)); } addHit (x, t, 8200, .12, .02); addHit (x, t, 1100, .05, .03); }
        x.resize (184000);
        for (int c = 0; c < 4; ++c)
        {
            Rig r; r.p.colour = c; r.p.loadPatch (std::array<int, 4> { 8, 14, 9, 5 }[(size_t) c]); r.p.band = 1; if (c == 0) { r.p.setLocked ("x1", true); r.p.setLocked ("l2", true); r.set ("l2", 5); r.set ("l3", -6); r.p.setLocked ("attack", true); } if (c == 1) r.set ("clip", 1); if (c == 2) r.p.setLocked ("trig", true);
            r.again(); ShpitzEditor e (r.p); e.main.showTab (c); r.run (x); for (int k = 0; k < 2; ++k) shot (e, dir.getChildFile ("win" + String (c) + ".png"));
        }
        Rig r; r.p.colour = 0; ShpitzEditor e (r.p); e.main.showTab (0);
        auto ev = [] (Component* k, Point<int> at, int mods, Point<int> from) { return MouseEvent (Desktop::getInstance().getMainMouseSource(), at.toFloat(), ModifierKeys (mods), 1, 0, 0, 0, 0, k, k, Time(), from.toFloat(), Time(), 1, at != from); };
        const int left = ModifierKeys::leftButtonModifier, cmd = ModifierKeys::commandModifier | left;
        auto drag = [&] (Point<int> a, Point<int> b, int mods) { auto* k = e.main.getComponentAt (a); const auto p = e.main.getLocalPoint (k, Point<int>()); k->mouseDown (ev (k, a - p, mods, a - p)); if (a != b) k->mouseDrag (ev (k, b - p, mods, a - p)); k->mouseUp (ev (k, b - p, mods, a - p)); };
        auto wheel = [&] (Point<int> a, float d, int mods) { auto* k = e.main.getComponentAt (a); const auto p = e.main.getLocalPoint (k, Point<int>()); MouseWheelDetails w {}; w.deltaY = d; k->mouseWheelMove (ev (k, a - p, mods, a - p), w); };
        const int gx = 15 + 12 + 3, gy = 426 + 12 + 67; auto X = [&] (double hz) { return gx + (int) (540 * std::log (hz / 20) / std::log (1000)); };
        drag ({ X (150), gy }, { X (300), gy }, left); check (close (r.get ("x1"), 300, 15), "dragging a line moves the split, now " + String (r.get ("x1"), 0) + " Hz"); drag ({ X (300), gy }, { X (9000), gy }, left); check (r.get ("x1") < r.get ("x2"), "it stops at the next split"); r.set ("x1", 150);
        drag ({ X (6000), gy }, { X (6000), gy }, left); check (r.p.band == 2 && r.get ("l3") == 0, "a click picks the High band without moving it"); drag ({ X (6000), gy }, { X (6000), gy - 13 }, left); check (close (r.get ("l3"), 6, .1) && r.get ("a3") == 0, "dragging its square up a quarter sets its level to +6 dB and leaves attack alone"); drag ({ X (6000), gy }, { X (6000), gy + 200 }, left); check (close (r.get ("l3"), -24, .1), "it stops at -24 dB");
        drag ({ X (600), gy }, { X (600), gy }, cmd); check (r.p.isLocked ("l2"), "Ctrl-click locks a band's level"); drag ({ X (2500), gy }, { X (2500), gy }, cmd); check (r.p.isLocked ("x2"), "and a split"); drag ({ 62, 260 }, { 62, 260 }, cmd); check (r.p.isLocked ("attack"), "and a knob"); r.p.unlockAll();
        wheel ({ X (60), gy }, .2f, 0); check (r.p.band == 0 && r.get ("l1") > 0, "scroll over a band moves its level"); wheel ({ X (60), gy }, -.2f, ModifierKeys::shiftModifier); check (r.get ("a1") < 0, "Shift + scroll its attack"); wheel ({ 62, 260 }, .2f, 0); check (r.get ("attack") > 0, "scroll moves a knob");
        wheel ({ 300, 196 }, -.2f, 0); check (r.p.patch == 1, "scroll on the name steps through patches"); wheel ({ 300, 110 }, .2f, 0); check (r.p.seconds < 2, "scroll on the analyzer changes the time shown");
        drag ({ 15 + 422 + 3 * 33 + 10, 426 + 171 }, { 15 + 422 + 3 * 33 + 10, 426 + 171 }, left); check (r.p.numBands() == 4, "Bands button"); drag ({ 15 + 12 + 320, 426 + 171 }, { 15 + 12 + 320, 426 + 171 }, left); check (r.p.band == 3, "fourth band button");
        e.main.showTab (1); wheel ({ 300, gy }, .2f, ModifierKeys::shiftModifier); check (r.get ("speed") > 50, "Shift + scroll on the shape changes Speed"); drag ({ 300, gy }, { 300, gy - 40 }, left); check (r.get ("attack") > 50, "dragging on the shape changes Attack");
    }
    if (argc > 1)
    {
        AudioPluginFormatManager fm; fm.addFormat (new VST3PluginFormat()); OwnedArray<PluginDescription> d; fm.getFormat (0)->findAllTypesForFile (d, argv[1]); String err;
        auto plug = d.isEmpty() ? nullptr : fm.createPluginInstance (*d[0], 48000, 256, err); check (plug != nullptr, "built VST3 loads in a host " + err);
        if (plug) { check (! d[0]->isInstrument && plug->getBusCount (true) == 2 && plug->getLatencySamples() == 0, "host sees an effect with a sidechain and no delay"); plug->prepareToPlay (48000, 256); float q = 0; for (int i = 0; i < 100; ++i) { AudioBuffer<float> b (jmax (plug->getTotalNumInputChannels(), plug->getTotalNumOutputChannels()), 256); for (int c = 0; c < b.getNumChannels(); ++c) for (int k = 0; k < 256; ++k) b.setSample (c, k, .5f * std::sin ((float) (i * 256 + k) * .05f)); MidiBuffer m; plug->processBlock (b, m); q = jmax (q, b.getMagnitude (0, 0, 256)); } check (q > .4f && q < .7f, "host hears it, peak " + String (q, 2)); }
    }
    std::cout << (fails ? String (fails) + " FAILED" : String ("ALL PASSED")) << std::endl; return fails;
}
