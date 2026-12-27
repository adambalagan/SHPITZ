#include "Editor.h"
using namespace juce;

const Theme& themeOf (int index)
{
    static const auto list = []
    {
        std::vector<Theme> v;
        for (auto& s : shpitz::themes()) { auto c = [&s] (int i) { return Colour (0xff000000u | s.c[i]); }; v.push_back ({ s.name, c (0), c (1), c (2), c (3), c (4), c (5), c (6), c (7), c (8), c (9), c (10), c (11), c (12), c (13), c (14), c (15), c (16), c (17), c (18) }); }
        return v;
    }();
    return list[(size_t) jlimit (0, 3, index)];
}

Font uiFont (float size, bool bold)
{
   #if JUCE_LINUX
    const char* face = "Liberation Sans";
   #else
    const char* face = "Tahoma";
   #endif
    return Font (FontOptions (face, size + 1.5f, bold ? Font::bold : Font::plain));
}

void bevel (Graphics& g, Rectangle<int> r, const Theme& t, bool sunken)
{
    auto edge = [&] (Colour tl, Colour br)
    {
        g.setColour (tl); g.fillRect (r.getX(), r.getY(), r.getWidth(), 1); g.fillRect (r.getX(), r.getY(), 1, r.getHeight());
        g.setColour (br); g.fillRect (r.getX(), r.getBottom() - 1, r.getWidth(), 1); g.fillRect (r.getRight() - 1, r.getY(), 1, r.getHeight());
        r = r.reduced (1);
    };
    if (sunken) { edge (t.lo, t.hi); edge (t.dk, t.lt); } else { edge (t.hi, t.dk); edge (t.lt, t.lo); }
}
static void button (Graphics& g, Rectangle<int> r, const Theme& t, bool on)
{
    g.setColour (on ? t.onBg : t.face); g.fillRect (r); bevel (g, r, t, on);
    g.setColour (on ? t.onTx : t.tx); g.setFont (uiFont (14, on));
}
static void frame (Graphics& g, Rectangle<int> r, const Theme& t) { g.setColour (t.t1); g.drawRect (r, 2); }

// 11 x 13 pixel padlock with an outline, so it reads on any background
void padlock (Graphics& g, int x, int y, const Theme& t)
{
    g.setColour (Colours::black); g.fillRect (x, y + 5, 11, 8); g.fillRect (x + 1, y + 1, 9, 5); g.fillRect (x + 2, y, 7, 1);
    g.setColour (Colour (0xffffd800)); g.fillRect (x + 1, y + 6, 9, 6); g.fillRect (x + 2, y + 1, 7, 2); g.fillRect (x + 2, y + 2, 2, 4); g.fillRect (x + 7, y + 2, 2, 4);
    g.setColour (t.face); g.fillRect (x + 4, y + 3, 3, 2);
    g.setColour (Colours::black); g.fillRect (x + 5, y + 8, 1, 3);
}

// ------------------------------------------------------------------ menus
void Look::drawPopupMenuBackground (Graphics& g, int w, int h) { g.fillAll (t->face); bevel (g, { 0, 0, w, h }, *t, false); }
void Look::getIdealPopupMenuItemSize (const String& s, bool sep, int, int& w, int& h) { h = sep ? 8 : 25; w = GlyphArrangement::getStringWidthInt (uiFont(), s) + 56; }
void Look::drawPopupMenuItem (Graphics& g, const Rectangle<int>& r, bool sep, bool active, bool hot, bool ticked, bool, const String& text, const String&, const Drawable*, const Colour*)
{
    if (sep) { g.setColour (t->lo); g.fillRect (r.getX() + 3, r.getCentreY(), r.getWidth() - 6, 1); g.setColour (t->hi); g.fillRect (r.getX() + 3, r.getCentreY() + 1, r.getWidth() - 6, 1); return; }
    if (hot && active) { g.setColour (t->t1); g.fillRect (r); }
    g.setColour (active ? (hot ? t->tt : t->tx) : t->lo); g.setFont (uiFont());
    if (ticked) { Path p; const float x = (float) r.getX() + 8, y = (float) r.getCentreY(); p.startNewSubPath (x, y); p.lineTo (x + 4, y + 4); p.lineTo (x + 11, y - 5); g.strokePath (p, PathStrokeType (2)); }
    g.drawText (text, r.withTrimmedLeft (28), Justification::centredLeft);
}

// ------------------------------------------------------------------ controls
Control::Control (Main& mm, const String& i) : m (mm), id (i), par (*mm.p.apvts.getParameter (i)), att (par, [this] (float) { repaint(); }) {}
bool Control::locked() const { return m.p.isLocked (id); }
float Control::value() const { return par.convertFrom0to1 (par.getValue()); }
void Control::mouseDown (const MouseEvent& e)
{
    // isCommandDown is Cmd on a Mac and Ctrl on Windows
    ignoring = e.mods.isCommandDown() || e.mods.isPopupMenu();
    if (e.mods.isCommandDown()) m.toggleLock (id);
    else if (! ignoring) press (e);
}
void Control::mouseEnter (const MouseEvent&) { m.hint = Main::lockKey() + (locked() ? " to unlock " : " to lock ") + m.nameOf (id); m.refresh(); }
void Control::mouseExit (const MouseEvent&) { m.hint = {}; m.refresh(); }

String Knob::text() const
{
    return par.getCurrentValueAsText();
}
void Knob::paint (Graphics& g)
{
    const auto& t = m.t(); const float cx = (float) getWidth() / 2, r = 22.0f, cy = r + 10;
    g.setColour (t.tx);
    for (int i = 0; i <= 10; ++i) { const float a = degreesToRadians (-135.0f + 27.0f * (float) i), s = std::sin (a), c = -std::cos (a); g.drawLine (cx + s * (r + 4), cy + c * (r + 4), cx + s * (r + 9), cy + c * (r + 9), 1.6f); }
    g.setColour (t.lo); g.fillEllipse (cx - r + 1, cy - r + 1, r * 2 + 2, r * 2 + 2);
    g.setColour (t.dk); g.fillEllipse (cx - r - 1, cy - r - 1, r * 2 + 2, r * 2 + 2);
    g.setGradientFill (ColourGradient (t.hi, cx - r * 0.7f, cy - r * 0.7f, t.lo, cx + r * 0.7f, cy + r * 0.7f, false)); g.fillEllipse (cx - r, cy - r, r * 2, r * 2);
    g.setColour (t.face); g.fillEllipse (cx - r + 2, cy - r + 2, r * 2 - 4, r * 2 - 4);
    const float a = degreesToRadians (-135.0f + 270.0f * norm()), s = std::sin (a), c = -std::cos (a);
    g.setColour (t.tx); g.drawLine (cx + s * r * 0.28f, cy + c * r * 0.28f, cx + s * r * 0.82f, cy + c * r * 0.82f, 3);

    const int y = (int) (cy + r + 9);
    g.setFont (uiFont()); g.drawText (label, 0, y, getWidth(), 17, Justification::centred);
    Rectangle<int> box (getWidth() / 2 - 34, y + 18, 68, 21);
    g.setColour (locked() ? t.t1 : t.fd); g.fillRect (box); bevel (g, box, t, true);
    g.setColour (locked() ? t.tt : t.ft); g.setFont (uiFont (13, locked())); g.drawText (text(), box, Justification::centred);
    if (locked()) padlock (g, (int) (cx + r) - 1, 1, t);
}
void Knob::press (const MouseEvent& e) { at = norm(); last = e.position; dragging = true; att.beginGesture(); }
void Knob::mouseDrag (const MouseEvent& e)
{
    if (! dragging) return;
    at = jlimit (0.0f, 1.0f, at + ((last.y - e.position.y) + (e.position.x - last.x)) / (e.mods.isShiftDown() ? 900.0f : 200.0f)); last = e.position;
    att.setValueAsPartOfGesture (par.convertFrom0to1 (at));
}
void Knob::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; att.endGesture(); } }
void Knob::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isCommandDown()) att.setValueAsCompleteGesture (par.convertFrom0to1 (par.getDefaultValue())); }
void Control::scrollChoice (float d)
{
    if ((d > 0) != (scrollSum > 0)) scrollSum = 0;
    scrollSum += d;
    if (std::abs (scrollSum) < 0.1f) return;       // a mouse notch is about 0.2, trackpads send many tiny steps
    const int n = par.getNumSteps() - 1, now = roundToInt (value()), next = jlimit (0, n, now + (scrollSum > 0 ? 1 : -1)); scrollSum = 0;
    if (next != now) { att.setValueAsCompleteGesture ((float) next); m.refresh(); }
}
void Knob::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const float d = scrolled (w);
    if (dragging || d == 0) return;
    att.setValueAsCompleteGesture (par.convertFrom0to1 (jlimit (0.0f, 1.0f, norm() + d * (e.mods.isShiftDown() ? 0.03f : 0.15f))));
}
void Seg::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { scrollChoice (scrolled (w)); }
// over the graphs: scroll moves the first setting, Shift + scroll the second
static void nudge (RangedAudioParameter& q, float d) { q.beginChangeGesture(); q.setValueNotifyingHost (jlimit (0.0f, 1.0f, q.getValue() + d)); q.endChangeGesture(); }
void Seg::paint (Graphics& g)
{
    const auto& t = m.t(); const int sel = (int) value(); int x = 0;
    for (int i = 0; i < labels.size(); ++i)
    {
        Rectangle<int> r (x, 3, w[(size_t) i], getHeight() - 6); button (g, r, t, i == sel);
        g.drawText (labels[i], r, Justification::centred);
        x += r.getWidth() + 3;
    }
    if (locked()) { frame (g, { 0, 1, x - 1, getHeight() - 2 }, t); padlock (g, x + 1, 0, t); }
}
void Seg::press (const MouseEvent& e)
{
    int x = 0;
    for (size_t i = 0; i < w.size(); ++i) { if (e.x >= x && e.x < x + w[i] + 3) { att.setValueAsCompleteGesture ((float) i); m.refresh(); return; } x += w[i] + 3; }
}
void Toggle::paint (Graphics& g)
{
    const auto& t = m.t(); auto r = getLocalBounds(); button (g, r, t, value() > 0.5f);
    g.drawText (label, locked() ? r.withTrimmedLeft (16) : r, Justification::centred);
    if (locked()) { frame (g, r, t); padlock (g, 6, getHeight() / 2 - 7, t); }
}
void Toggle::press (const MouseEvent&) { att.setValueAsCompleteGesture (value() > 0.5f ? 0.0f : 1.0f); m.refresh(); }

void Push::paint (Graphics& g)
{
    button (g, getLocalBounds(), m.t(), down || lit);
    if (big) g.setFont (uiFont (20, true));
    g.drawText (label, getLocalBounds(), Justification::centred);
}

// ------------------------------------------------------------------ screens
static void padlockNote (Graphics& g, Rectangle<int> r, const Theme& t, bool a, bool b, const String& an, const String& bn)
{
    if (! a && ! b) return;
    padlock (g, r.getRight() - 16, r.getY() + 4, t); g.setColour (Colours::white); g.setFont (uiFont (12));
    g.drawText (a && b ? an + ", " + bn : a ? an : bn, r.getRight() - 150, r.getY() + 4, 129, 14, Justification::centredRight);
}
static void handle (Graphics& g, int cx, int cy, const Theme& t)
{
    g.setColour (Colours::white); g.fillRect (cx - 9, cy - 9, 18, 18); g.setColour (Colours::black); g.fillRect (cx - 7, cy - 7, 16, 16); g.setColour (t.ed); g.fillRect (cx - 7, cy - 7, 14, 14);
}

static void legend (Graphics& g, Rectangle<int> r, const Theme& t, std::initializer_list<std::pair<const char*, Colour>> words)
{
    int x = r.getX() + 7; g.setFont (uiFont (12));
    for (auto& [s, c] : words) { const int w = GlyphArrangement::getStringWidthInt (uiFont (12), s) + 4; g.setColour (Colours::black.withAlpha (0.6f)); g.fillRect (x - 3, r.getY() + 3, w + 4, 15); g.setColour (c); g.drawText (s, x, r.getY() + 3, w, 15, Justification::centredLeft); x += w + 10; }
    ignoreUnused (t);
}

void Scope::mouseEnter (const MouseEvent&) { m.hint = "Scroll to see more or less time"; m.refresh(); }
void Scope::mouseExit (const MouseEvent&) { m.hint = {}; m.refresh(); }
void Scope::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { m.p.seconds = jlimit (0.25f, 8.0f, m.p.seconds * std::exp2 (Control::scrolled (w) * -2.0f)); repaint(); }
void Scope::paint (Graphics& g)
{
    const auto& t = m.t(); auto all = getLocalBounds(); g.fillAll (Colours::black); bevel (g, all, t, true); auto r = all.reduced (3); g.reduceClipRegion (r);
    g.setColour (t.grid); for (int x = r.getX() + 20; x < r.getRight(); x += 20) g.fillRect (x, r.getY(), 1, r.getHeight()); for (int y = r.getCentreY() % 20; y < r.getBottom(); y += 20) g.fillRect (r.getX(), y, r.getWidth(), 1);
    constexpr int N = ShpitzProcessor::histSize; const double sr = m.p.getSampleRate() > 0 ? m.p.getSampleRate() : 44100;
    const double span = jmin (N - 64.0, m.p.seconds * sr / ShpitzProcessor::histStep), per = jmax (1.0, span / r.getWidth()); const int pos = m.p.histPos;
    // whole groups of slices, so the picture scrolls instead of shimmering
    const int group = jmax (1, roundToInt (per)); const int columns = jmin (r.getWidth(), N / group - 2); const float step = (float) (r.getWidth() / jmax (1.0, span / group));
    const int newest = pos / group * group; const float mid = (float) r.getCentreY(), half = (float) r.getHeight() / 2;
    Path before; std::vector<float> ys; std::vector<float> xs;
    for (int c = 0; c < columns; ++c)
    {
        const float x = (float) r.getRight() - step * (float) (c + 1); if (x < (float) r.getX() - step) break;
        float in = 0, out = 0; for (int i = 1; i <= group; ++i) { auto& h = m.p.hist[(size_t) ((newest - c * group - i + 2 * N) & (N - 1))]; in = jmax (in, h.in.load (std::memory_order_relaxed)); out = jmax (out, h.out.load (std::memory_order_relaxed)); }
        const float oy = jmin (1.0f, out) * half; g.setColour (out > 1.0005f ? Colours::red : t.scr); g.fillRect (x, mid - jmax (0.5f, oy), jmax (1.0f, step), jmax (1.0f, oy * 2));
        xs.push_back (x + step / 2); ys.push_back (jmin (1.0f, in) * (half - 1));
    }
    if (! xs.empty()) for (int side = -1; side <= 1; side += 2) for (size_t i = 0; i < xs.size(); ++i) { const Point<float> q (xs[i], mid + (float) side * ys[i]); i == 0 ? before.startNewSubPath (q) : before.lineTo (q); }
    g.setColour (t.ed); g.strokePath (before, PathStrokeType (1.4f));
    legend (g, r, t, { { "In", t.ed }, { "Out", t.scr } });
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRect (r.getRight() - 40, r.getY() + 3, 37, 15);
    g.setColour (Colours::white); g.setFont (uiFont (12)); g.drawText (String (m.p.seconds, m.p.seconds < 1 ? 2 : 1) + " s", r.getRight() - 60, r.getY() + 3, 54, 15, Justification::centredRight);
}

// ---- bands
static constexpr double fLo = 20, fHi = 20000;
static float gainY (Rectangle<int> r, float db) { return (float) r.getCentreY() - jlimit (-1.0f, 1.0f, db / 24) * ((float) r.getHeight() / 2 - 12); }
static String shortHz (double f) { return f < 1000 ? String (roundToInt (f)) : String (f / 1000, f < 9950 ? 1 : 0) + "k"; }

BandView::BandView (Main& mm) : m (mm) {}
RangedAudioParameter& BandView::par (int index) const { return *m.p.apvts.getParameter (shpitz::params()[(size_t) index].id); }
float BandView::toX (double hz) const { const auto r = area(); return (float) r.getX() + (float) r.getWidth() * (float) (std::log (hz / fLo) / std::log (fHi / fLo)); }
double BandView::toHz (float x) const { const auto r = area(); return fLo * std::pow (fHi / fLo, (x - (float) r.getX()) / (float) r.getWidth()); }
int BandView::splitAt (Point<int> at) const
{
    double f[3]; shpitz::splitsFor (m.p.values().data(), f); int best = -1; float d = 9;
    for (int i = 0; i < m.p.numBands() - 1; ++i) if (const float q = std::abs (toX (f[i]) - (float) at.x); q < d) { d = q; best = i; }
    return best;
}
int BandView::bandAt (Point<int> at) const
{
    double f[3]; shpitz::splitsFor (m.p.values().data(), f); int b = 0;
    while (b < m.p.numBands() - 1 && (float) at.x > toX (f[b])) ++b;
    return b;
}
void BandView::mouseMove (const MouseEvent& e)
{
    const int s = splitAt (e.getPosition()), b = bandAt (e.getPosition()); setMouseCursor (s >= 0 ? MouseCursor::LeftRightResizeCursor : MouseCursor::UpDownResizeCursor);
    const auto& q = shpitz::params()[(size_t) (s >= 0 ? shpitz::x1 + s : shpitz::inBand (b, shpitz::bLevel))];
    m.hint = Main::lockKey() + (m.p.isLocked (q.id) ? " to unlock " : " to lock ") + (s >= 0 ? m.nameOf (q.id) : String (shpitz::bandName (b, m.p.numBands())) + " level"); m.refresh();
}
void BandView::mouseExit (const MouseEvent&) { m.hint = {}; m.refresh(); }
void BandView::mouseDown (const MouseEvent& e)
{
    held = nullptr; if (e.mods.isPopupMenu() && ! e.mods.isCommandDown()) return;
    heldSplit = splitAt (e.getPosition()); const int b = bandAt (e.getPosition()), index = heldSplit >= 0 ? shpitz::x1 + heldSplit : shpitz::inBand (b, shpitz::bLevel);
    if (heldSplit < 0) m.selectBand (b);
    if (e.mods.isCommandDown()) return m.toggleLock (shpitz::params()[(size_t) index].id);
    held = &par (index); held->beginChangeGesture();
    // the square doesn't jump to the mouse: a click only picks the band
    grab = heldSplit >= 0 ? toX (m.p.value (index)) - e.position.x : gainY (area(), m.p.value (index)) - e.position.y;
}
void BandView::mouseDrag (const MouseEvent& e)
{
    if (held == nullptr || (heldSplit < 0 && std::abs (e.getDistanceFromDragStartY()) < 3)) return;
    float v;
    if (heldSplit >= 0)
    {
        double f[3]; shpitz::splitsFor (m.p.values().data(), f);          // stops at its neighbors
        const double lo = heldSplit > 0 ? f[heldSplit - 1] * 1.26 : 40, hi = heldSplit < m.p.numBands() - 2 ? f[heldSplit + 1] / 1.26 : 16000;
        v = (float) jlimit (lo, jmax (lo, hi), toHz (e.position.x + grab));
    }
    else { const auto r = area(); v = jlimit (-24.0f, 12.0f, ((float) r.getCentreY() - e.position.y - grab) / ((float) r.getHeight() / 2 - 12) * 24); if (std::abs (v) < 0.5f) v = 0; }
    held->setValueNotifyingHost (held->convertTo0to1 (v)); repaint();
}
void BandView::mouseUp (const MouseEvent&) { if (held != nullptr) held->endChangeGesture(); held = nullptr; }
void BandView::mouseDoubleClick (const MouseEvent& e)
{
    if (e.mods.isCommandDown()) return;
    const int s = splitAt (e.getPosition()); auto& q = par (s >= 0 ? shpitz::x1 + s : shpitz::inBand (bandAt (e.getPosition()), shpitz::bLevel)); nudge (q, q.getDefaultValue() - q.getValue());
}
void BandView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const float d = Control::scrolled (w) * 0.15f; if (held != nullptr || d == 0) return;
    const int s = splitAt (e.getPosition()), b = bandAt (e.getPosition());
    if (s >= 0) return nudge (par (shpitz::x1 + s), d * 0.4f);
    m.selectBand (b); nudge (par (shpitz::inBand (b, e.mods.isShiftDown() ? shpitz::bAttack : shpitz::bLevel)), d);
}
void BandView::paint (Graphics& g)
{
    const auto& t = m.t(); g.fillAll (Colours::black); bevel (g, getLocalBounds(), t, true); const auto r = area(); g.reduceClipRegion (r);
    g.setColour (t.grid); for (double f : { 50., 100., 200., 500., 1000., 2000., 5000., 10000. }) g.fillRect ((int) toX (f), r.getY(), 1, r.getHeight()); for (float db : { 12.f, 0.f, -12.f }) g.fillRect (r.getX(), (int) gainY (r, db), r.getWidth(), 1);
    const int n = m.p.numBands(), sel = jmin (m.p.band, n - 1); double f[3]; shpitz::splitsFor (m.p.values().data(), f);
    auto left = [&] (int b) { return b == 0 ? (float) r.getX() : toX (f[b - 1]); }; auto right = [&] (int b) { return b == n - 1 ? (float) r.getRight() : toX (f[b]); };
    if (n > 1) { g.setColour (t.ec.withAlpha (0.13f)); g.fillRect (left (sel), (float) r.getY(), right (sel) - left (sel), (float) r.getHeight()); }

    constexpr int N = ShpitzProcessor::ringSize, F = 4096; const double sr = m.p.getSampleRate() > 0 ? m.p.getSampleRate() : 44100; data.fill (0); const int pos = m.p.ringPos;
    for (int i = 0; i < F; ++i) data[(size_t) i] = m.p.ring[(size_t) ((pos + N - F + i) & (N - 1))].load (std::memory_order_relaxed) * (0.5f - 0.5f * std::cos (MathConstants<float>::twoPi * (float) i / F));
    fft.performFrequencyOnlyForwardTransform (data.data(), true);
    for (size_t i = 0; i < level.size(); ++i) level[i] = jmax (jlimit (0.0f, 1.0f, (Decibels::gainToDecibels (data[i] / (F / 4)) + 78) / 78), level[i] * 0.86f);
    for (int x = 0; x < r.getWidth(); x += 5)
    {
        const double a = toHz ((float) (r.getX() + x)) / sr * F, b = toHz ((float) (r.getX() + x + 5)) / sr * F; float v = 0; if (a >= F / 2 - 1) break;
        if (b - a < 1) { const int i = (int) ((a + b) / 2); const float q = (float) ((a + b) / 2 - i); v = level[(size_t) i] * (1 - q) + level[(size_t) jmin (F / 2 - 1, i + 1)] * q; }
        else for (int i = (int) a; i <= jmin (F / 2 - 1, (int) b); ++i) v = jmax (v, level[(size_t) i]);
        const float h = v * (float) r.getHeight() * 0.9f; g.setColour (t.ef); if (h > 1) g.fillRect ((float) (r.getX() + x), (float) r.getBottom() - h, 4.0f, h);
    }
    bool solo = false; for (int b = 0; b < n; ++b) solo = solo || m.p.value (shpitz::inBand (b, shpitz::bSolo)) > 0.5f;
    for (int b = 0; b < n; ++b)
    {
        const float a = left (b), z = right (b), cx = (a + z) / 2; const bool off = m.p.value (shpitz::inBand (b, shpitz::bMute)) > 0.5f || (solo && m.p.value (shpitz::inBand (b, shpitz::bSolo)) < 0.5f);
        if (off) { g.setColour (Colours::black.withAlpha (0.65f)); g.fillRect (a, (float) r.getY(), z - a, (float) r.getHeight()); }
        // the square is the band's level; the thick line moves away from it as hits are shaped
        const float set = m.p.value (shpitz::inBand (b, shpitz::bLevel)), y0 = gainY (r, set), y = gainY (r, set + (off ? 0.0f : m.p.engine.shownDb[(size_t) b].load()));
        g.setColour (t.ec.withAlpha (0.28f)); g.fillRect (a + 2, jmin (y, y0), z - a - 4, std::abs (y - y0)); g.setColour (t.ec); g.fillRect (a + 2, y - 1.5f, z - a - 4, 3.0f);
        const auto name = String (shpitz::bandName (b, n)); g.setFont (uiFont (12, b == sel)); g.setColour (Colours::white);
        if (z - a > (float) GlyphArrangement::getStringWidthInt (uiFont (12, true), name) + 6) g.drawText (off ? name + " (off)" : name, (int) a, r.getY() + 2, (int) (z - a), 15, Justification::centred);
        handle (g, (int) cx, (int) y0, t);
        if (m.p.isLocked ("l" + String (b + 1))) padlock (g, (int) cx + 12, (int) y0 - 6, t);
    }
    for (int i = 0; i < n - 1; ++i)
    {
        const float x = toX (f[i]); g.setColour (Colours::white); g.fillRect (x - 1, (float) r.getY(), 2.0f, (float) r.getHeight());
        const auto s = shortHz (f[i]); const int w = GlyphArrangement::getStringWidthInt (uiFont (12), s) + 10; Rectangle<int> tag ((int) x - w / 2, r.getBottom() - 18, w, 16);
        g.setColour (Colours::white); g.fillRect (tag); g.setColour (Colours::black); g.setFont (uiFont (12)); g.drawText (s, tag, Justification::centred);
        if (m.p.isLocked ("x" + String (i + 1))) padlock (g, tag.getRight() + 2, tag.getY() + 1, t);
    }
}

// ---- shape of a hit
static constexpr double longest = 500;       // ms across the graph, with more room for the first part
static float shapeX (Rectangle<float> in, double ms) { return in.getX() + in.getWidth() * (float) std::pow (jlimit (0.0, 1.0, ms / longest), 0.45); }
static float shapeY (Rectangle<float> in, double db) { return in.getY() + in.getHeight() * (float) jlimit (0.0, 1.0, (18 - db) / 54); }
static double attackDb (double percent) { return percent / 100 * (percent > 0 ? shpitz::boostDb : shpitz::cutDb); }
ShapeView::ShapeView (Main& mm) : Control (mm, "attack"), speedPar (*mm.p.apvts.getParameter ("speed")) { setMouseCursor (MouseCursor::CrosshairCursor); }
void ShapeView::paint (Graphics& g)
{
    const auto& t = m.t(); g.fillAll (Colours::black); bevel (g, getLocalBounds(), t, true); const auto r = getLocalBounds().reduced (3); g.reduceClipRegion (r); const auto in = r.reduced (11, 6).toFloat();
    g.setColour (t.grid); for (double ms : { 0., 5., 20., 50., 100., 200., 500. }) g.fillRect ((int) shapeX (in, ms), r.getY(), 1, r.getHeight()); for (double db : { 12., 0., -12., -24. }) g.fillRect (r.getX(), (int) shapeY (in, db), r.getWidth(), db == 0 ? 2 : 1);
    const auto v = m.p.values(); const int n = m.p.numBands(), sel = jmin (m.p.band, n - 1);
    for (int k = 0; k < n; ++k)
    {
        const int b = k == n - 1 ? sel : k < sel ? k : k + 1; const auto a = shpitz::amountsFor (v.data(), b); Path p;      // the band on the knobs goes last, on top
        p.startNewSubPath ((float) r.getX(), shapeY (in, 0)); p.lineTo (in.getX(), shapeY (in, 0));
        for (int i = 0; i <= 260; ++i) { const double ms = longest * std::pow (i / 260.0, 1 / 0.45); p.lineTo (shapeX (in, ms), shapeY (in, shpitz::curveDb (a, v[shpitz::sens], ms))); }
        if (b == sel) { Path f (p); f.lineTo (in.getRight(), shapeY (in, 0)); f.closeSubPath(); g.setColour (t.ec.withAlpha (0.16f)); g.fillPath (f); }
        g.setColour (b == sel ? t.ec : t.scr.withAlpha (0.55f)); g.strokePath (p, PathStrokeType (b == sel ? 2.5f : 1.5f));
    }
    g.setColour (Colours::white); g.setFont (uiFont (12)); for (int ms : { 5, 20, 50, 100, 200 }) g.drawText (String (ms) + " ms", (int) shapeX (in, ms) + 4, r.getBottom() - 17, 60, 15, Justification::centredLeft);
    g.drawText ("+12 dB", r.getRight() - 56, (int) shapeY (in, 12) - 15, 50, 15, Justification::centredRight); g.drawText ("-24 dB", r.getRight() - 56, (int) shapeY (in, -24) - 15, 50, 15, Justification::centredRight);
    handle (g, (int) shapeX (in, shpitz::hitMs (v[shpitz::speed])), (int) shapeY (in, attackDb (v[shpitz::attack])), t);
    padlockNote (g, r, t, locked(), m.p.isLocked ("speed"), "Attack", "Speed");
}
void ShapeView::press (const MouseEvent& e) { dragging = true; att.beginGesture(); speedPar.beginChangeGesture(); move (e); }
void ShapeView::move (const MouseEvent& e)
{
    const auto in = getLocalBounds().reduced (14, 9).toFloat(); const double db = 18 - 54 * (e.position.y - in.getY()) / in.getHeight(), ms = longest * std::pow (jlimit (0.0f, 1.0f, (e.position.x - in.getX()) / in.getWidth()), 1 / 0.45);
    float a = (float) jlimit (-100.0, 100.0, db / (db > 0 ? shpitz::boostDb : shpitz::cutDb) * 100); if (std::abs (a) < 3) a = 0;
    att.setValueAsPartOfGesture (a); speedPar.setValueNotifyingHost ((float) jlimit (0.0, 1.0, std::log (jmax (0.01, ms) / 60) / std::log (2.0 / 60))); repaint();
}
void ShapeView::mouseUp (const MouseEvent&) { if (dragging) { dragging = false; att.endGesture(); speedPar.endChangeGesture(); } }
void ShapeView::mouseDoubleClick (const MouseEvent& e) { if (! e.mods.isCommandDown()) for (auto* q : { &par, &speedPar }) nudge (*q, q->getDefaultValue() - q->getValue()); }
void ShapeView::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { const float d = scrolled (w) * 0.15f; if (! dragging && d != 0) nudge (e.mods.isShiftDown() ? speedPar : par, d); }

// ------------------------------------------------------------------ the window
static const char* tabNames[] { "Bands", "Shape", "Hits", "Patches" };
static const Rectangle<int> tabArea[] { { 15, 386, 74, 40 }, { 89, 386, 74, 40 }, { 163, 386, 62, 40 }, { 225, 386, 80, 40 } };
static const char* menuNames[] { "Patches", "Colors", "Locks" };
static const Rectangle<int> menuArea[] { { 5, 31, 72, 26 }, { 77, 31, 62, 26 }, { 139, 31, 90, 26 } };

static PropertiesFile::Options prefs() { PropertiesFile::Options o; o.applicationName = "SHPITZ"; o.filenameSuffix = ".settings"; o.folderName = "SHPITZ"; o.osxLibrarySubFolder = "Application Support"; return o; }

int savedColour() { return jlimit (0, 3, PropertiesFile (prefs()).getIntValue ("colour", 0)); }

String Main::lockKey()
{
   #if JUCE_MAC
    return "Cmd-click";
   #else
    return "Ctrl-click";
   #endif
}

void Main::Page::paint (Graphics& g)
{
    const auto& t = m.t(); g.fillAll (t.face); bevel (g, getLocalBounds(), t, false);
    g.setColour (t.tx); g.setFont (uiFont()); for (auto& [r, s] : labels) g.drawText (s, r, Justification::centredLeft);
}
void Main::Name::paint (Graphics& g)
{
    const auto& t = m.t(); auto r = getLocalBounds(); g.setColour (t.fd); g.fillRect (r); bevel (g, r, t, true); g.setColour (t.ft); g.setFont (uiFont (18, true));
    g.drawText (String (shpitz::patches()[(size_t) m.p.patch].name) + (m.edited ? " (edited)" : ""), r, Justification::centred);
    Path a; const float x = (float) r.getRight() - 20, y = (float) r.getCentreY(); a.addTriangle (x - 5, y - 2, x + 5, y - 2, x, y + 4); g.fillPath (a);
}
void Main::Name::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    const float d = Control::scrolled (w); if ((d > 0) != (sum > 0)) sum = 0; sum += d;
    if (std::abs (sum) >= 0.1f) { m.stepPatch (sum > 0 ? -1 : 1); sum = 0; }
}
void Main::stepPatch (int by) { const int n = (int) shpitz::patches().size(); p.loadPatch ((p.patch + by + n) % n); refresh(); }

Main::Main (ShpitzProcessor& pr) : p (pr)
{
    setSize (W, H); look.t = &t(); setLookAndFeel (&look);
    scopeV = add<Scope> (*this, { 15, 66, 570, 104 });
    add<Push> (*this, { 15, 178, 40, 36 }, "<")->onClick = [this] { stepPatch (-1); };
    add<Name> (*this, { 58, 178, 484, 36 });
    add<Push> (*this, { 545, 178, 40, 36 }, ">")->onClick = [this] { stepPatch (1); };

    int x = 22;
    for (auto [id, name] : { std::pair<const char*, const char*> { "attack", "Attack" }, { "pump", "Pump" }, { "sustain", "Sustain" }, { "speed", "Speed" }, { "mix", "Mix" }, { "out", "Output" } })
        { add<Knob> (*this, { x, 222, 80, 104 }, id, name); x += 95; }
    x = 15; for (auto [id, name] : { std::pair<const char*, const char*> { "clip", "Clip at 0 dB" }, { "diff", "Delta" }, { "side", "Sidechain" } }) { add<Toggle> (*this, { x, 332, 149, 44 }, id, name); x += 153; }
    add<Push> (*this, { 475, 332, 110, 44 }, "Reset")->onClick = [this] { p.resetSound(); refresh(); };

    for (auto& pg : pages) { pg = std::make_unique<Page> (*this); pg->setBounds (15, 426, 570, 302); addChildComponent (*pg); }

    auto& e = *pages[0];
    bandV = add<BandView> (e, { 12, 12, 546, 134 });
    for (int b = 0; b < 4; ++b) { bandBtns.push_back (add<Push> (e, { 12, 154, 80, 34 }, "")); bandBtns.back()->onClick = [this, b] { selectBand (b); }; }
    e.labels = { { { 376, 154, 46, 34 }, "Bands" } };
    add<Seg> (e, { 422, 151, 148, 40 }, "bands", StringArray { "1", "2", "3", "4" }, std::vector<int> (4, 30));
    for (int b = 0; b < 4; ++b)
    {
        const String n (b + 1); auto& set = bandKnobs[(size_t) b]; x = 10;
        for (auto [id, name] : { std::pair<const char*, const char*> { "a", "Attack" }, { "p", "Pump" }, { "s", "Sustain" }, { "v", "Speed" }, { "l", "Level" } }) { set.push_back (add<Knob> (e, { x, 194, 80, 104 }, id + n, name)); x += 84; }
        set.push_back (add<Toggle> (e, { 440, 200, 118, 40 }, "solo" + n, "Solo")); set.push_back (add<Toggle> (e, { 440, 246, 118, 40 }, "mute" + n, "Mute"));
    }

    auto& f = *pages[1];
    shapeV = add<ShapeView> (f, { 12, 12, 546, 134 });
    for (int b = 0; b < 4; ++b)
    {
        const String n (b + 1); x = 10;
        bandBtns.push_back (add<Push> (f, { 12, 154, 80, 34 }, "")); bandBtns.back()->onClick = [this, b] { selectBand (b); };
        for (auto [id, name] : { std::pair<const char*, const char*> { "a", "Attack" }, { "p", "Pump" }, { "s", "Sustain" }, { "v", "Speed" } }) { bandKnobs[(size_t) b].push_back (add<Knob> (f, { x, 194, 80, 104 }, id + n, name)); x += 84; }
    }
    f.labels = { { { 366, 206, 196, 18 }, "What one hit does to the" }, { { 366, 224, 196, 18 }, "volume of each band." }, { { 366, 250, 196, 18 }, "Drag the square, or scroll." }, { { 366, 268, 196, 18 }, "Shift + scroll for speed." } };

    auto& s = *pages[2];
    s.labels = { { { 14, 12, 220, 18 }, "Look for hits in" }, { { 14, 92, 220, 18 }, "Left and right" }, { { 14, 172, 220, 18 }, "Clip at 0 dB" }, { { 354, 140, 204, 18 }, "Turn Sensitivity up if soft" }, { { 354, 158, 204, 18 }, "hits get missed." },
                 { { 14, 262, 540, 18 }, "Sidechain finds the hits in another track. Pick that track in your DAW's sidechain menu." } };
    add<Seg> (s, { 14, 30, 310, 44 }, "trig", StringArray { "Each band", "Whole sound" }, std::vector<int> { 120, 120 });
    add<Seg> (s, { 14, 110, 310, 44 }, "link", StringArray { "Together", "Separate" }, std::vector<int> { 120, 120 });
    add<Seg> (s, { 14, 190, 310, 44 }, "clipType", StringArray { "Hard", "Soft" }, std::vector<int> { 120, 120 });
    add<Knob> (s, { 396, 26, 100, 104 }, "sens", "Sensitivity");

    for (int i = 0; i < (int) shpitz::patches().size(); ++i)
    {
        auto* b = add<Push> (*pages[3], { 12 + i % 3 * 183, 12 + i / 3 * 47, 180, 43 }, shpitz::patches()[(size_t) i].name);
        b->onClick = [this, i] { p.loadPatch (i); refresh(); }; patchBtns.push_back (b);
    }
    showTab (0); refresh(); startTimerHz (40);
}
Main::~Main() { setLookAndFeel (nullptr); }

void Main::paint (Graphics& g)
{
    const auto& th = t(); g.fillAll (th.face); bevel (g, getLocalBounds(), th, false);
    g.setGradientFill (ColourGradient (th.t1, 3, 0, th.t2, (float) W - 3, 0, false)); g.fillRect (3, 3, W - 6, 26);
    g.setColour (th.tt); g.setFont (uiFont (14, true)); g.drawText ("SHPITZ", 11, 3, 300, 26, Justification::centredLeft);
    for (int i = 0; i < 3; ++i)
    {
        Rectangle<int> r (W - 77 + i * 24, 6, 22, 20); g.setColour (th.face); g.fillRect (r); bevel (g, r, th, false); g.setColour (th.tx);
        if (i == 0) g.fillRect (r.getX() + 5, r.getBottom() - 7, 8, 2);
        if (i == 1) { g.drawRect (r.getX() + 5, r.getY() + 4, 11, 10); g.fillRect (r.getX() + 5, r.getY() + 5, 11, 1); }
        if (i == 2) { g.drawLine ((float) r.getX() + 6, (float) r.getY() + 5, (float) r.getX() + 15, (float) r.getY() + 14, 2); g.drawLine ((float) r.getX() + 15, (float) r.getY() + 5, (float) r.getX() + 6, (float) r.getY() + 14, 2); }
    }
    const auto count = (int) p.lockedIds().size();
    for (int i = 0; i < 3; ++i)
    {
        const bool hot = menuHover == i; auto r = menuArea[i];
        if (hot) { g.setColour (th.t1); g.fillRect (r); }
        g.setColour (hot ? th.tt : th.tx); g.setFont (uiFont());
        g.drawText (String (menuNames[i]) + (i == 2 && count > 0 ? " (" + String (count) + ")" : String()), r.withTrimmedLeft (8), Justification::centredLeft);
    }
    for (int k = 0; k < 2; ++k) for (int i = 0; i < 4; ++i)
    {
        if ((i == tab) != (k == 1)) continue;
        auto r = i == tab ? tabArea[i].expanded (2, 0).withTrimmedBottom (-2) : tabArea[i].withTrimmedTop (4);
        g.setColour (th.face); g.fillRect (r); g.setColour (th.hi); g.fillRect (r.getX(), r.getY() + 2, 1, r.getHeight() - 2); g.fillRect (r.getX() + 2, r.getY(), r.getWidth() - 4, 1); g.fillRect (r.getX() + 1, r.getY() + 1, 1, 1);
        g.setColour (th.dk); g.fillRect (r.getRight() - 1, r.getY() + 2, 1, r.getHeight() - 2); g.setColour (th.lo); g.fillRect (r.getRight() - 2, r.getY() + 1, 1, r.getHeight() - 1);
        g.setColour (th.tx); g.setFont (uiFont (14, i == tab)); g.drawText (tabNames[i], r, Justification::centred);
    }
    auto cell = [&] (Rectangle<int> r, const String& s) { g.setColour (th.lo); g.fillRect (r.getX(), r.getY(), r.getWidth(), 1); g.fillRect (r.getX(), r.getY(), 1, r.getHeight()); g.setColour (th.hi); g.fillRect (r.getX(), r.getBottom() - 1, r.getWidth(), 1); g.fillRect (r.getRight() - 1, r.getY(), 1, r.getHeight()); g.setColour (th.tx); g.setFont (uiFont()); g.drawText (s, r.reduced (8, 0), Justification::centredLeft); };
    cell ({ 5, 732, 390, 23 }, hint.isNotEmpty() ? hint : "Patch: " + String (shpitz::patches()[(size_t) p.patch].name) + (edited ? " (edited)" : ""));
    cell ({ 398, 732, 197, 23 }, levels);
}
void Main::mouseMove (const MouseEvent& e) { int h = -1; for (int i = 0; i < 3; ++i) if (menuArea[i].contains (e.getPosition())) h = i; if (h != menuHover) { menuHover = h; repaint (0, 28, W, 32); } }
void Main::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 4; ++i) if (tabArea[i].contains (e.getPosition())) return showTab (i);
    for (int i = 0; i < 3; ++i) if (menuArea[i].contains (e.getPosition())) return openMenu (i);
}
void Main::showTab (int i) { tab = i; for (int k = 0; k < 4; ++k) pages[(size_t) k]->setVisible (k == i); refresh(); }
void Main::selectBand (int b) { if (b != p.band) { p.band = b; refresh(); } }

void Main::openMenu (int which)
{
    PopupMenu menu; const auto ids = std::vector<String> (p.lockedIds().begin(), p.lockedIds().end());
    if (which == 0) for (int i = 0; i < (int) shpitz::patches().size(); ++i) { if (i == 9) menu.addColumnBreak(); menu.addItem (i + 1, shpitz::patches()[(size_t) i].name, true, i == p.patch); }
    if (which == 1) for (int i = 0; i < 4; ++i) menu.addItem (i + 1, themeOf (i).name, true, i == p.colour);
    if (which == 2)
    {
        if (ids.empty()) menu.addItem (900, lockKey() + " a control to lock it", false);
        for (int i = 0; i < (int) ids.size(); ++i) menu.addItem (i + 1, nameOf (ids[(size_t) i]), true, true);
        menu.addSeparator(); menu.addItem (901, "Unlock all", ! ids.empty());
    }
    menuHover = which; repaint();
    menu.setLookAndFeel (&look);
    menu.showMenuAsync (PopupMenu::Options().withParentComponent (this).withTargetScreenArea (localAreaToGlobal (menuArea[which])),
        [safe = SafePointer<Main> (this), which, ids] (int r)
        {
            if (safe == nullptr) return;
            safe->menuHover = -1;
            if (r > 0 && which == 0) safe->p.loadPatch (r - 1);
            if (r > 0 && which == 1) safe->setColour (r - 1);
            if (r > 0 && which == 2) { if (r == 901) safe->p.unlockAll(); else if (r <= (int) ids.size()) safe->p.setLocked (ids[(size_t) r - 1], false); }
            safe->refresh();
        });
}
void Main::setColour (int c)
{
    p.colour = c; look.t = &t();
    PropertiesFile f (prefs()); f.setValue ("colour", c); f.saveIfNeeded();   // new copies open in your last color
    refresh();
}
void Main::toggleLock (const String& id) { p.setLocked (id, ! p.isLocked (id)); hint = nameOf (id) + (p.isLocked (id) ? " is locked. Patches won't change it." : " is unlocked."); refresh(); }
void Main::refresh()
{
    edited = p.patchEdited(); for (int i = 0; i < (int) patchBtns.size(); ++i) patchBtns[(size_t) i]->lit = i == p.patch;
    const int n = p.numBands(), sel = jmin (p.band, n - 1), w = (354 - 3 * (n - 1)) / n; bandsShown = n;
    for (int b = 0; b < 4; ++b)
    {
        for (auto* k : { bandBtns[(size_t) b], bandBtns[(size_t) b + 4] }) { k->setVisible (b < n); k->lit = b == sel; if (b < n) { k->label = shpitz::bandName (b, n); k->setBounds (12 + b * (w + 3), 154, w, 34); } }
        for (auto* c : bandKnobs[(size_t) b]) c->setVisible (b == sel);
    }
    repaint();
}
String Main::levelText (float x) const { return x < 1e-4f ? String ("-inf") : String (Decibels::gainToDecibels (x), 1); }
void Main::timerCallback()
{
    scopeV->repaint();
    if (tab == 0) bandV->repaint();
    if (const auto v = p.values(); v != seen) { seen = v; if (tab == 1) shapeV->repaint(); if (p.numBands() != bandsShown || p.patchEdited() != edited) refresh(); }
    if (++ticks % 10 == 0)
    {
        const auto s = "In " + levelText (p.peakIn.exchange (0)) + "   Out " + levelText (p.peakOut.exchange (0)) + " dB";
        if (s != levels) { levels = s; repaint (398, 732, 197, 23); }
    }
}

ShpitzEditor::ShpitzEditor (ShpitzProcessor& pr) : AudioProcessorEditor (pr), main (pr), p (pr)
{
    const double shape = (double) Main::W / Main::H; const int w = jlimit (420, 1200, p.width);
    addAndMakeVisible (main); setConstrainer (&limits); setResizable (true, true);
    limits.setFixedAspectRatio (shape); limits.setSizeLimits (420, roundToInt (420 / shape), 1200, roundToInt (1200 / shape));
    setSize (w, roundToInt (w / shape));
}
void ShpitzEditor::resized() { main.setTransform (AffineTransform::scale ((float) getWidth() / Main::W, (float) getHeight() / Main::H)); p.width = getWidth(); }
