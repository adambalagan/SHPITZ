#include "Processor.h"
#include "Editor.h"
using namespace juce;

String textFor (const shpitz::Param& p, float v)
{
    const int n = roundToInt (v);
    switch (p.unit)
    {
        case shpitz::Unit::plusMinus: return (n > 0 ? "+" : "") + String (n) + "%";
        case shpitz::Unit::hz: return v < 1000 ? String (n) + " Hz" : String (v / 1000, v < 9950 ? 2 : 1) + " kHz";
        case shpitz::Unit::db: return (v > 0.04f ? "+" : "") + String (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB";
        default: return String (n) + "%";
    }
}
static AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    for (auto& p : shpitz::params())
    {
        const ParameterID id { p.id, 1 };
        if (p.kind == shpitz::Kind::toggle) { l.add (std::make_unique<AudioParameterBool> (id, p.name, p.def > 0.5f)); continue; }
        if (p.kind == shpitz::Kind::choice) { StringArray s; for (auto& c : p.choices) s.add (c); l.add (std::make_unique<AudioParameterChoice> (id, p.name, s, (int) p.def)); continue; }
        auto range = p.log ? NormalisableRange<float> (p.lo, p.hi, [] (float a, float b, float n) { return a * std::pow (b / a, n); }, [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); })
                           : NormalisableRange<float> (p.lo, p.hi);
        l.add (std::make_unique<AudioParameterFloat> (id, p.name, range, p.def, AudioParameterFloatAttributes().withStringFromValueFunction ([&p] (float v, int) { return textFor (p, v); })
            .withValueFromStringFunction ([&p] (const String& s) { return s.getFloatValue() * (p.unit == shpitz::Unit::hz && s.containsIgnoreCase ("k") ? 1000.0f : 1.0f); })));
    }
    return l;
}

ShpitzProcessor::ShpitzProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true).withInput ("Sidechain", AudioChannelSet::stereo(), true).withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SHPITZ", createLayout())
{
    for (int i = 0; i < shpitz::count; ++i) raw[(size_t) i] = apvts.getRawParameterValue (shpitz::params()[(size_t) i].id);
    colour = savedColour();
}

bool ShpitzProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto ok = [] (const AudioChannelSet& s) { return s == AudioChannelSet::stereo() || s == AudioChannelSet::mono(); };
    const auto out = l.getMainOutputChannelSet(), key = l.getChannelSet (true, 1);
    return ok (out) && l.getMainInputChannelSet() == out && (key.isDisabled() || ok (key));
}

void ShpitzProcessor::prepareToPlay (double sr, int) { readParams(); engine.prepare (sr); }

void ShpitzProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals nd;
    readParams();
    auto mainBus = getBusBuffer (buffer, true, 0); auto out = getBusBuffer (buffer, false, 0);
    const auto key = getBusCount (true) > 1 && getBus (true, 1)->isEnabled() ? getBusBuffer (buffer, true, 1) : AudioBuffer<float>();
    const int total = buffer.getNumSamples(), ch = jmin (mainBus.getNumChannels(), out.getNumChannels());
    hasSide = key.getNumChannels() > 0;
    if (ch == 0) return;

    int rp = ringPos, hp = histPos; float pi = 0, po = 0;
    for (int at = 0; at < total;)
    {
        constexpr int most = 256; const int n = jmin (most, total - at); float a[2][most], o[2][most];
        for (int c = 0; c < 2; ++c) FloatVectorOperations::copy (a[c], mainBus.getReadPointer (jmin (c, ch - 1), at), n);
        const float* kl = hasSide ? key.getReadPointer (0, at) : nullptr; const float* kr = hasSide ? key.getReadPointer (key.getNumChannels() - 1, at) : nullptr;
        engine.process (a[0], a[1], kl, kr, o[0], o[1], n);
        for (int c = 0; c < ch; ++c) FloatVectorOperations::copy (out.getWritePointer (c, at), o[c], n);

        for (int i = 0; i < n; ++i)
        {
            const float x = jmax (std::abs (a[0][i]), std::abs (a[1][i])), y = jmax (std::abs (o[0][i]), std::abs (o[1][i]));
            histIn = jmax (histIn, x); histOut = jmax (histOut, y); pi = jmax (pi, x); po = jmax (po, y);
            ring[(size_t) rp].store (0.5f * (o[0][i] + o[1][i]), std::memory_order_relaxed); rp = (rp + 1) & (ringSize - 1);
            if (++histN >= histStep)
            {
                auto& h = hist[(size_t) hp]; h.in.store (histIn, std::memory_order_relaxed); h.out.store (histOut, std::memory_order_relaxed);
                hp = (hp + 1) & (histSize - 1); histN = 0; histIn = histOut = 0;
            }
        }
        at += n;
    }
    ringPos = rp; histPos = hp;
    peakIn = jmax (peakIn.load(), pi); peakOut = jmax (peakOut.load(), po);
}

// ------------------------------------------------------------------ patches and locks
static float patchValue (int index, int i)
{
    const auto& p = shpitz::params()[(size_t) i];
    for (auto& [k, v] : shpitz::patches()[(size_t) index].v) if (p.id == k) return v;
    return p.def;
}
void ShpitzProcessor::setParam (int i, float plain)
{
    const String id (shpitz::params()[(size_t) i].id); if (isLocked (id)) return;
    auto* p = apvts.getParameter (id); const float v = p->convertTo0to1 (plain);
    if (std::abs (v - p->getValue()) > 1e-6f) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
}
void ShpitzProcessor::applyPatch (int index)
{
    for (int i = 0; i < shpitz::count; ++i) if (! shpitz::keptByPatches (i)) setParam (i, patchValue (index, i));
    patch = index; saveExtras();
}
void ShpitzProcessor::loadPatch (int i) { applyPatch (jlimit (0, (int) shpitz::patches().size() - 1, i)); }
void ShpitzProcessor::resetSound()
{
    for (int i = 0; i < shpitz::count; ++i) if (shpitz::keptByPatches (i)) setParam (i, shpitz::params()[(size_t) i].def);
    applyPatch (0);
}
bool ShpitzProcessor::patchEdited() const
{
    for (int i = 0; i < shpitz::count; ++i)
        if (! shpitz::keptByPatches (i)) { auto* p = apvts.getParameter (shpitz::params()[(size_t) i].id); if (std::abs (p->convertTo0to1 (patchValue (patch, i)) - p->getValue()) > 0.002f) return true; }
    return false;
}
void ShpitzProcessor::setLocked (const String& id, bool on) { if (on) locks.insert (id); else locks.erase (id); saveExtras(); }
void ShpitzProcessor::unlockAll() { locks.clear(); saveExtras(); }

// ------------------------------------------------------------------ saving with the project
void ShpitzProcessor::saveExtras()
{
    StringArray l; for (auto& id : locks) l.add (id);
    apvts.state.setProperty ("locks", l.joinIntoString (","), nullptr);
    apvts.state.setProperty ("patch", patch, nullptr);
}
void ShpitzProcessor::getStateInformation (MemoryBlock& out)
{
    saveExtras();
    auto st = apvts.copyState(); st.setProperty ("colour", colour, nullptr); st.setProperty ("width", width, nullptr); st.setProperty ("band", band, nullptr); st.setProperty ("seconds", seconds, nullptr);
    if (auto xml = st.createXml()) copyXmlToBinary (*xml, out);
}
void ShpitzProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    apvts.replaceState (ValueTree::fromXml (*xml));
    auto& s = apvts.state;
    patch = jlimit (0, (int) shpitz::patches().size() - 1, (int) s.getProperty ("patch", 0)); colour = jlimit (0, 3, (int) s.getProperty ("colour", 0));
    width = s.getProperty ("width", 600); band = jlimit (0, 3, (int) s.getProperty ("band", 0)); seconds = jlimit (0.25f, 8.0f, (float) s.getProperty ("seconds", 2.0f));
    locks.clear();
    for (auto& id : StringArray::fromTokens (s.getProperty ("locks").toString(), ",", "")) if (apvts.getParameter (id) != nullptr) locks.insert (id);
}

AudioProcessorEditor* ShpitzProcessor::createEditor() { return new ShpitzEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ShpitzProcessor(); }
