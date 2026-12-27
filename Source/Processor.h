#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include <set>

class ShpitzProcessor : public juce::AudioProcessor
{
public:
    ShpitzProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "SHPITZ"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the window (message thread)
    void loadPatch (int index);
    void resetSound();
    bool patchEdited() const;
    bool isLocked (const juce::String& id) const { return locks.count (id) > 0; }
    void setLocked (const juce::String& id, bool);
    void unlockAll();
    const std::set<juce::String>& lockedIds() const { return locks; }
    float value (int i) const { return raw[(size_t) i]->load(); }
    std::array<float, shpitz::count> values() const { std::array<float, shpitz::count> v; for (int i = 0; i < shpitz::count; ++i) v[(size_t) i] = value (i); return v; }
    int numBands() const { return 1 + juce::roundToInt (value (shpitz::bands)); }

    juce::AudioProcessorValueTreeState apvts;
    int patch = 0, colour = 0, width = 600, band = 0; float seconds = 2;       // band = the one on the knobs, seconds = the time across the analyzer
    std::atomic<bool> hasSide { false };
    shpitz::Engine engine;

    // the last second or so of output for the spectrum, and a longer history of peaks for the analyzer
    static constexpr int ringSize = 16384, histSize = 16384, histStep = 32;
    std::array<std::atomic<float>, ringSize> ring {};
    struct Slice { std::atomic<float> in { 0 }, out { 0 }; };
    std::array<Slice, histSize> hist {};
    std::atomic<int> ringPos { 0 }, histPos { 0 };
    std::atomic<float> peakIn { 0 }, peakOut { 0 };

private:
    void applyPatch (int index);
    void setParam (int i, float plain);
    void readParams() { for (int i = 0; i < shpitz::count; ++i) engine.v[(size_t) i] = value (i); }
    void saveExtras();
    std::array<std::atomic<float>*, shpitz::count> raw {};
    std::set<juce::String> locks;
    float histIn = 0, histOut = 0; int histN = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ShpitzProcessor)
};
juce::String textFor (const shpitz::Param&, float value);
