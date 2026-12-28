#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP.h"
#include "Params.h"
#include "Target.h"

class BalanceProcessor : public juce::AudioProcessor
{
public:
    BalanceProcessor();
    ~BalanceProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "LARGARTIXA SOUNDLAB BALANCE"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    // ---- medición en vivo (el audio escribe, la interfaz lee) ----
    std::array<std::atomic<float>, bal::kBands> liveE {};     // energía por banda
    std::atomic<int>   liveFrames { 0 };                       // fotogramas de análisis acumulados
    std::atomic<float> liveCrest { 0.f };
    std::atomic<bool>  liveCrestValid { false };
    std::atomic<int>   soloBand { 0 };                         // 0 = apagado, 1..4
    std::atomic<bool>  resetRequest { false };

    // ---- target actual ----
    bal::TargetData getTarget() const { const juce::ScopedLock sl (lock); return target; }
    void setTarget (const bal::TargetData& t, bool saveToLibrary);
    std::atomic<int> targetVersion { 0 };                      // sube cuando cambia el target
    std::atomic<int> libraryVersion { 0 };                     // sube cuando se guarda uno nuevo en la biblioteca

    // ---- creación de targets a partir de archivos ----
    void startAnalysis (const juce::Array<juce::File>& files, const juce::String& name);
    bool isAnalysing() const { return job != nullptr && job->isThreadRunning(); }
    int analysisDone() const { return job != nullptr ? job->processed.load() : 0; }
    int analysisTotal() const { return job != nullptr ? job->total() : 0; }
    juce::String getMessage() const { const juce::ScopedLock sl (lock); return message; }

private:
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    bal::BandAnalyzer analyzer;
    bal::CrestMeter crest;
    bal::BandSolo solo;

    mutable juce::CriticalSection lock;
    bal::TargetData target;
    juce::String message;
    std::unique_ptr<bal::AnalysisJob> job;
    std::shared_ptr<std::atomic<bool>> alive { std::make_shared<std::atomic<bool>> (true) };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BalanceProcessor)
};
