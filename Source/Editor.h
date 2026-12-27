#pragma once
#include "Processor.h"
#include <juce_dsp/juce_dsp.h>

struct Theme { const char* name; juce::Colour face, lt, hi, lo, dk, tx, t1, t2, tt, desk, fd, ft, scr, grid, ec, ef, ed, onBg, onTx; };
const Theme& themeOf (int index);

// Classic raised and sunken edges
void bevel (juce::Graphics&, juce::Rectangle<int>, const Theme&, bool sunken);
void padlock (juce::Graphics&, int x, int y, const Theme&);
int savedColour();   // the color picked last, for new copies
juce::Font uiFont (float size = 14, bool bold = false);

class Look : public juce::LookAndFeel_V4
{
public:
    const Theme* t = &themeOf (0);
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>&, bool, bool, bool, bool, bool, const juce::String&, const juce::String&, const juce::Drawable*, const juce::Colour*) override;
    void getIdealPopupMenuItemSize (const juce::String&, bool, int, int&, int&) override;
    juce::Font getPopupMenuFont() override { return uiFont(); }
    int getPopupMenuBorderSize() override { return 4; }
};

class Main;

// Base for anything tied to a parameter: Ctrl-click (Cmd-click on Mac) locks it
class Control : public juce::Component
{
public:
    Control (Main&, const juce::String& id);
    void mouseDown (const juce::MouseEvent&) final;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    virtual void press (const juce::MouseEvent&) {}
    bool locked() const;
    float value() const;                       // plain value
    float norm() const { return par.getValue(); }
    Main& m; juce::String id; juce::RangedAudioParameter& par; juce::ParameterAttachment att;
    bool ignoring = false;
    // scroll distance, the same way up on every mouse and trackpad
    static float scrolled (const juce::MouseWheelDetails& w) { return (std::abs (w.deltaX) > std::abs (w.deltaY) ? -w.deltaX : w.deltaY) * (w.isReversed ? -1.0f : 1.0f); }
    void scrollChoice (float d);               // moves a list of choices one step at a time
    float scrollSum = 0;
};

class Knob : public Control
{
public:
    Knob (Main& mm, const juce::String& i, juce::String l) : Control (mm, i), label (l) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String text() const;
private:
    juce::String label; bool dragging = false; float at = 0; juce::Point<float> last;
};

// A row of buttons for a choice
class Seg : public Control
{
public:
    Seg (Main& mm, const juce::String& i, juce::StringArray l, std::vector<int> widths) : Control (mm, i), labels (l), w (std::move (widths)) {}
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::StringArray labels; std::vector<int> w;
};

class Toggle : public Control
{
public:
    Toggle (Main& mm, const juce::String& i, juce::String l) : Control (mm, i), label (l) {}
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
private:
    juce::String label;
};

class Push : public juce::Component
{
public:
    Push (Main& mm, juce::String l) : m (mm), label (l) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); if (onDown) onDown(); }
    void mouseUp (const juce::MouseEvent& e) override { down = false; repaint(); if (onUp) onUp(); if (onClick && getLocalBounds().contains (e.getPosition())) onClick(); }
    std::function<void()> onDown, onUp, onClick;
    Main& m; juce::String label; bool down = false, lit = false, big = false;
};

// The analyzer: the sound going in (line) over the sound coming out (filled). Scroll for more or less time.
class Scope : public juce::Component
{
public:
    explicit Scope (Main& mm) : m (mm) {}
    void paint (juce::Graphics&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override; void mouseExit (const juce::MouseEvent&) override;
    Main& m;
};

// The bands: drag a line to move a split, drag a square for that band's level, click a band to put it on the knobs
class BandView : public juce::Component
{
public:
    explicit BandView (Main&);
    Main& m;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    juce::Rectangle<int> area() const { return getLocalBounds().reduced (3); }
    float toX (double hz) const; double toHz (float x) const;
    int splitAt (juce::Point<int>) const; int bandAt (juce::Point<int>) const;      // -1 when there is none
    juce::RangedAudioParameter& par (int index) const;
    juce::RangedAudioParameter* held = nullptr; int heldSplit = -1; float grab = 0;
    juce::dsp::FFT fft { 12 }; std::array<float, 8192> data {}; std::array<float, 2048> level {};
};

// What a hit does to the volume of each band over time. Up and down is Attack, left and right Speed.
class ShapeView : public Control
{
public:
    explicit ShapeView (Main&);
    void paint (juce::Graphics&) override;
    void press (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent& e) override { if (dragging) move (e); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    void move (const juce::MouseEvent&);
    juce::RangedAudioParameter& speedPar; bool dragging = false;
};

class Main : public juce::Component, private juce::Timer
{
public:
    explicit Main (ShpitzProcessor&);
    ~Main() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { menuHover = -1; repaint (0, 28, W, 32); }
    const Theme& t() const { return themeOf (p.colour); }
    void setColour (int);
    void selectBand (int);
    void showTab (int);
    void toggleLock (const juce::String& id);
    void openMenu (int);
    void stepPatch (int by);
    void refresh();
    juce::String nameOf (const juce::String& id) const { return p.apvts.getParameter (id)->getName (64); }
    static juce::String lockKey();
    static constexpr int W = 600, H = 760;
    ShpitzProcessor& p; juce::String hint;
private:
    void timerCallback() override;
    struct Page : juce::Component { Page (Main& mm) : m (mm) {} void paint (juce::Graphics&) override; Main& m; std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels; };
    // The patch name between the arrows. Click for the list, scroll to step through.
    struct Name : juce::Component { Name (Main& mm) : m (mm) {} void paint (juce::Graphics&) override; void mouseDown (const juce::MouseEvent&) override { m.openMenu (0); } void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override; Main& m; float sum = 0; };
    template <class C, class... A> C* add (juce::Component& parent, juce::Rectangle<int> r, A&&... a) { auto c = std::make_unique<C> (*this, std::forward<A> (a)...); auto* raw = c.get(); raw->setBounds (r); parent.addAndMakeVisible (raw); kids.push_back (std::move (c)); return raw; }
    Look look; std::vector<std::unique_ptr<juce::Component>> kids; std::array<std::unique_ptr<Page>, 4> pages;
    Scope* scopeV = nullptr; BandView* bandV = nullptr; ShapeView* shapeV = nullptr; std::vector<Push*> patchBtns, bandBtns; std::array<std::vector<juce::Component*>, 4> bandKnobs;
    int tab = 0, menuHover = -1, ticks = 0, bandsShown = 0; bool edited = false; juce::String levels; std::array<float, shpitz::count> seen {};
    juce::String levelText (float peak) const;
};

class ShpitzEditor : public juce::AudioProcessorEditor
{
public:
    explicit ShpitzEditor (ShpitzProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    Main main;
private:
    ShpitzProcessor& p; juce::ComponentBoundsConstrainer limits;
};
