#pragma once
#include "Eco.h"
#include "Gravador.h"

// Presets do usuario, num arquivo so, iguais em todos os projetos
struct Presets
{
    struct Item { juce::String name; std::map<juce::String, float> v; };
    static constexpr int MAX = 12;
    Presets() { load(); }
    void load();
    bool save() const;
    static juce::File file();
    std::vector<Item> list;
    juce::Time stamp;
};

class GaiaProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    GaiaProcessor();
    ~GaiaProcessor() override { stopTimer(); }
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Gaia"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static const char* const knobIds[5];
    static const char* const headIds[3];
    static const juce::StringArray soundIds, stereoNames, beatNames;
    static constexpr double beats[] = { .25, .5, .75, 1 };

    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }
    double speed() const; // cm/s
    void setParam (const juce::String& id, float value);

    juce::AudioProcessorValueTreeState state;
    juce::SharedResourcePointer<Presets> presets;
    gaia::Eco eco;
    Gravador rec;
    std::atomic<double> bpm { 120 };

    // Ouvir o trecho gravado
    void playTake (juce::AudioBuffer<float>&&);
    void stopTake() { playTake ({}); }
    std::atomic<int> takePos { -1 };

private:
    void timerCallback() override { rec.timer(); }
    juce::AudioBuffer<float> work, take;
    juce::SpinLock takeLock;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GaiaProcessor)
};
