#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static NormalisableRange<float> rangeWithCentre (float lo, float hi, float centre, float step = 0.f)
{
    NormalisableRange<float> r (lo, hi, step);
    r.setSkewForCentre (centre);
    return r;
}

AudioProcessorValueTreeState::ParameterLayout BalanceProcessor::createParameterLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::avg, 1 }, "Averaging", rangeWithCentre (1.f, 30.f, 6.f), 6.f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " s"; })
                                        .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("0123456789.").getFloatValue(); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { ids::tol, 1 }, "Tolerance", NormalisableRange<float> (1.f, 6.f, 0.1f), 2.5f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return "+/- " + String (v, 1) + " dB"; })
                                        .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("0123456789.").getFloatValue(); })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ids::view, 1 }, "View", StringArray { "Broad", "Fine" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ids::hold, 1 }, "Hold", false));
    return layout;
}

//==============================================================================
BalanceProcessor::BalanceProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BALANCE", createParameterLayout())
{
    for (auto& e : liveE) e.store (0.f);
    target = bal::genericTargets()[2];                      // punto de partida: inclinación típica (genérica)
}

BalanceProcessor::~BalanceProcessor()
{
    alive->store (false);
    if (job != nullptr) job->stopThread (4000);
}

bool BalanceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet()  == AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void BalanceProcessor::prepareToPlay (double sr, int samplesPerBlock)
{
    analyzer.prepare (sr, bal::BandAnalyzer::Mode::Ema);
    crest.prepare (sr, bal::CrestMeter::Mode::Ema);
    solo.prepare (sr, samplesPerBlock);
}

void BalanceProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0) return;

    if (resetRequest.exchange (false)) { analyzer.reset(); crest.reset(); }

    if (get (ids::hold) < 0.5f)                               // el análisis lee la señal ANTES del solo
    {
        analyzer.setTimeConstant (get (ids::avg));
        crest.setTimeConstant (get (ids::avg));
        analyzer.process (buffer.getReadPointer (0), buffer.getReadPointer (1), n);
        crest.process (buffer.getReadPointer (0), buffer.getReadPointer (1), n);
    }

    double e[bal::kBands];
    analyzer.getEnergies (e);
    for (int k = 0; k < bal::kBands; ++k) liveE[(size_t) k].store ((float) e[k]);
    liveFrames.store (analyzer.getFrames());
    liveCrestValid.store (crest.hasValue());
    liveCrest.store ((float) crest.getValue());

    solo.process (buffer, soloBand.load());                   // sin solo, la señal pasa intacta
}

//==============================================================================
void BalanceProcessor::setTarget (const bal::TargetData& t, bool saveToLibrary)
{
    {
        const ScopedLock sl (lock);
        target = t;
    }
    if (saveToLibrary && bal::saveTarget (t)) libraryVersion.fetch_add (1);
    targetVersion.fetch_add (1);
}

void BalanceProcessor::startAnalysis (const Array<File>& files, const String& name)
{
    if (isAnalysing() || files.isEmpty()) return;
    if (job != nullptr) job->stopThread (2000);
    {
        const ScopedLock sl (lock);
        message = "Analyzing " + String (files.size()) + " file(s)...";
    }
    job = std::make_unique<bal::AnalysisJob> (files, name, alive, [this] (bal::TargetData t, int failed)
    {
        if (t.valid)
        {
            setTarget (t, true);
            const ScopedLock sl (lock);
            message = "Target '" + t.name + "' created from " + String (t.numFiles) + " file(s)"
                      + (failed > 0 ? " (" + String (failed) + " could not be read)" : String()) + " and saved to your library.";
        }
        else
        {
            const ScopedLock sl (lock);
            message = "No file could be analysed (formats: WAV, AIFF, FLAC, OGG, MP3; files must be at least a few seconds long).";
        }
    });
    job->startThread();
}

//==============================================================================
AudioProcessorEditor* BalanceProcessor::createEditor() { return new BalanceEditor (*this); }

void BalanceProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    {
        const ScopedLock sl (lock);
        if (target.valid)
            if (auto xml = target.toXml()) state.setProperty ("target", xml->toString(), nullptr);
    }
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BalanceProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = ValueTree::fromXml (*xml);
            const auto t = state.getProperty ("target").toString();
            apvts.replaceState (state);
            if (t.isNotEmpty())
                if (auto tx = XmlDocument::parse (t))
                {
                    bal::TargetData td;
                    if (bal::TargetData::fromXml (*tx, td)) setTarget (td, false);
                }
        }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BalanceProcessor(); }
