#pragma once

#include "DSP.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

namespace bal
{
//==============================================================================
//  Un "target": curva media de referencia + margen de variación ("zona objetivo")
//==============================================================================
struct TargetData
{
    juce::String name = "No target";
    bool valid = false;
    int numFiles = 0;
    std::array<float, kBands> mean {}, spread {};            // curva fina (dB relativos) y desviación entre referencias
    std::array<float, 4> bandMean {}, bandSpread {};         // las 4 regiones del medidor Broad
    bool hasCrest = false;
    float crestMean = 0.f, crestSpread = 0.f;                // crest factor de los graves (dB)

    std::unique_ptr<juce::XmlElement> toXml() const
    {
        auto x = std::make_unique<juce::XmlElement> ("BalanceTarget");
        x->setAttribute ("name", name);
        x->setAttribute ("numFiles", numFiles);
        x->setAttribute ("hasCrest", hasCrest ? 1 : 0);
        x->setAttribute ("crestMean", (double) crestMean);
        x->setAttribute ("crestSpread", (double) crestSpread);
        auto join = [] (const float* v, int n) { juce::StringArray s; for (int i = 0; i < n; ++i) s.add (juce::String (v[i], 3)); return s.joinIntoString (","); };
        x->setAttribute ("curve", join (mean.data(), kBands));
        x->setAttribute ("spread", join (spread.data(), kBands));
        x->setAttribute ("bands", join (bandMean.data(), 4));
        x->setAttribute ("bandSpread", join (bandSpread.data(), 4));
        return x;
    }

    static bool fromXml (const juce::XmlElement& x, TargetData& out)
    {
        if (! x.hasTagName ("BalanceTarget")) return false;
        auto parse = [] (const juce::String& s, float* dst, int n)
        {
            const auto t = juce::StringArray::fromTokens (s, ",", "");
            if (t.size() != n) return false;
            for (int i = 0; i < n; ++i) dst[i] = t[i].getFloatValue();
            return true;
        };
        TargetData t;
        t.name = x.getStringAttribute ("name", "Target");
        t.numFiles = x.getIntAttribute ("numFiles");
        t.hasCrest = x.getIntAttribute ("hasCrest") != 0;
        t.crestMean = (float) x.getDoubleAttribute ("crestMean");
        t.crestSpread = (float) x.getDoubleAttribute ("crestSpread");
        if (! parse (x.getStringAttribute ("curve"), t.mean.data(), kBands)) return false;
        if (! parse (x.getStringAttribute ("spread"), t.spread.data(), kBands)) return false;
        if (! parse (x.getStringAttribute ("bands"), t.bandMean.data(), 4)) return false;
        if (! parse (x.getStringAttribute ("bandSpread"), t.bandSpread.data(), 4)) return false;
        t.valid = true;
        out = t;
        return true;
    }
};

// Curvas genéricas matemáticas (NO medidas de música real): sirven de punto de partida
inline TargetData makeGeneric (const juce::String& name, double slopeDbPerOctave, float spreadDb)
{
    double E[kBands];
    for (int k = 0; k < kBands; ++k) E[k] = std::pow (10.0, slopeDbPerOctave * std::log2 (bandCenter (k) / 1000.0) / 10.0);
    TargetData t;
    t.name = name;  t.valid = true;
    relativeCurve (E, t.mean.data());
    relativeBands4 (E, t.bandMean.data());
    t.spread.fill (spreadDb);  t.bandSpread.fill (spreadDb);
    return t;
}

inline std::vector<TargetData> genericTargets()
{
    return { makeGeneric ("Generic: flat per octave (pink)", 0.0, 3.f),
             makeGeneric ("Generic: bright (-0.5 dB/oct)", -0.5, 3.f),
             makeGeneric ("Generic: typical tilt (-1.5 dB/oct)", -1.5, 3.f),
             makeGeneric ("Generic: warm (-2.5 dB/oct)", -2.5, 3.f) };
}

//==============================================================================
//  Análisis de un archivo de referencia (misma función de análisis que el medidor en vivo)
//==============================================================================
struct RefResult
{
    bool ok = false;
    juce::String file;
    std::array<float, kBands> curve {};
    std::array<float, 4> bands {};
    bool hasCrest = false;
    float crest = 0.f;
};

inline RefResult analyseFile (const juce::File& f, juce::AudioFormatManager& fm, const std::atomic<bool>* cancel = nullptr)
{
    RefResult res;
    res.file = f.getFileName();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr || reader->numChannels < 1 || reader->lengthInSamples < (juce::int64) kFftSize * 2) return res;

    BandAnalyzer an;   an.prepare (reader->sampleRate, BandAnalyzer::Mode::Average);
    CrestMeter cm;     cm.prepare (reader->sampleRate, CrestMeter::Mode::Average);
    constexpr int blk = 32768;
    juce::AudioBuffer<float> buf (2, blk);
    const juce::int64 limit = juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 60.0 * 20.0));   // máx. 20 minutos

    for (juce::int64 pos = 0; pos < limit; pos += blk)
    {
        if (cancel != nullptr && cancel->load()) return res;
        const int n = (int) juce::jmin ((juce::int64) blk, limit - pos);
        buf.clear();
        reader->read (&buf, 0, n, pos, true, reader->numChannels > 1);
        if (reader->numChannels == 1) buf.copyFrom (1, 0, buf, 0, 0, n);
        an.process (buf.getReadPointer (0), buf.getReadPointer (1), n);
        cm.process (buf.getReadPointer (0), buf.getReadPointer (1), n);
    }
    if (an.getFrames() < 4) return res;                       // casi todo silencio

    double E[kBands];
    an.getEnergies (E);
    relativeCurve (E, res.curve.data());
    relativeBands4 (E, res.bands.data());
    res.hasCrest = cm.hasValue();
    res.crest = (float) cm.getValue();
    res.ok = true;
    return res;
}

// Varias referencias -> media y desviación (la "zona" típica)
inline TargetData combineResults (const std::vector<RefResult>& all, const juce::String& name)
{
    std::vector<const RefResult*> ok;
    for (auto& r : all) if (r.ok) ok.push_back (&r);
    TargetData t;
    t.name = name;
    if (ok.empty()) return t;

    const double n = (double) ok.size();
    auto stats = [&] (auto getter, float& mean, float& sd)
    {
        double m = 0.0;
        for (auto* r : ok) m += getter (*r);
        m /= n;
        double v = 0.0;
        for (auto* r : ok) { const double d = getter (*r) - m; v += d * d; }
        mean = (float) m;  sd = (float) std::sqrt (v / n);
    };
    for (int k = 0; k < kBands; ++k) stats ([k] (const RefResult& r) { return (double) r.curve[(size_t) k]; }, t.mean[(size_t) k], t.spread[(size_t) k]);
    for (int i = 0; i < 4; ++i)      stats ([i] (const RefResult& r) { return (double) r.bands[(size_t) i]; }, t.bandMean[(size_t) i], t.bandSpread[(size_t) i]);

    std::vector<const RefResult*> withCrest;
    for (auto* r : ok) if (r->hasCrest) withCrest.push_back (r);
    if (! withCrest.empty())
    {
        double m = 0.0;
        for (auto* r : withCrest) m += r->crest;
        m /= (double) withCrest.size();
        double v = 0.0;
        for (auto* r : withCrest) v += (r->crest - m) * (r->crest - m);
        t.hasCrest = true;  t.crestMean = (float) m;  t.crestSpread = (float) std::sqrt (v / (double) withCrest.size());
    }
    t.valid = true;
    t.numFiles = (int) ok.size();
    return t;
}

//==============================================================================
//  Hilo que analiza las referencias en segundo plano
//==============================================================================
class AnalysisJob : public juce::Thread
{
public:
    using Done = std::function<void (TargetData, int failed)>;

    AnalysisJob (juce::Array<juce::File> f, juce::String targetName, std::shared_ptr<std::atomic<bool>> aliveFlag, Done cb)
        : juce::Thread ("Balance analysis"), files (std::move (f)), name (std::move (targetName)), alive (std::move (aliveFlag)), done (std::move (cb)) {}

    std::atomic<int> processed { 0 };
    int total() const { return files.size(); }

    void run() override
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::vector<RefResult> results;
        int failed = 0;
        for (auto& f : files)
        {
            if (threadShouldExit()) return;
            auto r = analyseFile (f, fm, nullptr);
            if (! r.ok) ++failed;
            results.push_back (std::move (r));
            ++processed;
        }
        auto target = combineResults (results, name);
        auto flag = alive;
        auto cb = done;
        juce::MessageManager::callAsync ([flag, cb, target, failed]() mutable { if (flag->load()) cb (std::move (target), failed); });
    }

private:
    juce::Array<juce::File> files;
    juce::String name;
    std::shared_ptr<std::atomic<bool>> alive;
    Done done;
};

//==============================================================================
//  Biblioteca de targets del usuario: Documentos/LARGARTIXA SOUNDLAB/Balance Targets/*.lbt
//==============================================================================
inline juce::File libraryDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                 .getChildFile ("LARGARTIXA SOUNDLAB").getChildFile ("Balance Targets");
    d.createDirectory();
    return d;
}

inline juce::Array<juce::File> listLibrary()
{
    auto files = libraryDir().findChildFiles (juce::File::findFiles, false, "*.lbt");
    files.sort();
    return files;
}

inline bool saveTarget (const TargetData& t, juce::File* savedTo = nullptr)
{
    if (! t.valid) return false;
    auto f = libraryDir().getChildFile (juce::File::createLegalFileName (t.name) + ".lbt");
    auto xml = t.toXml();
    const bool ok = xml != nullptr && f.replaceWithText (xml->toString());
    if (ok && savedTo != nullptr) *savedTo = f;
    return ok;
}

inline bool loadTarget (const juce::File& f, TargetData& out)
{
    if (auto xml = juce::XmlDocument::parse (f))
        return TargetData::fromXml (*xml, out);
    return false;
}

} // namespace bal
