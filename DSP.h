#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace bal
{
//==============================================================================
//  Bandas de análisis: 48 bandas logarítmicas de 20 Hz a 20 kHz (~1/5 de octava)
//  y las 4 regiones del medidor "Broad": Low 20-250 · Low-Mid 250-2k · High-Mid 2k-8k · High 8k-20k
//==============================================================================
inline constexpr int kBands = 48;
inline constexpr int kFftOrder = 14, kFftSize = 1 << kFftOrder, kHop = 4096;
inline constexpr double kFmin = 20.0, kFmax = 20000.0;
inline constexpr float kXover[3] = { 250.f, 2000.f, 8000.f };

inline double bandEdge (int k)   { return kFmin * std::pow (kFmax / kFmin, (double) k / (double) kBands); }
inline double bandCenter (int k) { return std::sqrt (bandEdge (k) * bandEdge (k + 1)); }
inline int regionOfBand (int k)
{
    const double c = bandCenter (k);
    return c < kXover[0] ? 0 : c < kXover[1] ? 1 : c < kXover[2] ? 2 : 3;
}

// Energías por banda -> curva relativa en dB (la media de 100 Hz a 10 kHz queda en 0: solo importa la FORMA, no el volumen)
inline void relativeCurve (const double* E, float* outDb)
{
    double db[kBands], sum = 0.0;
    int cnt = 0;
    for (int k = 0; k < kBands; ++k)
    {
        db[k] = 10.0 * std::log10 (std::max (E[k], 1.0e-20));
        const double c = bandCenter (k);
        if (c >= 100.0 && c <= 10000.0) { sum += db[k]; ++cnt; }
    }
    const double mean = sum / (double) std::max (1, cnt);
    for (int k = 0; k < kBands; ++k) outDb[k] = (float) (db[k] - mean);
}

// Energías por banda -> las 4 regiones del medidor Broad (relativas a la media de las cuatro)
inline void relativeBands4 (const double* E, float* out4)
{
    double reg[4] = { 0, 0, 0, 0 };
    for (int k = 0; k < kBands; ++k) reg[regionOfBand (k)] += E[k];
    double db[4], mean = 0.0;
    for (int i = 0; i < 4; ++i) { db[i] = 10.0 * std::log10 (std::max (reg[i], 1.0e-20)); mean += db[i] * 0.25; }
    for (int i = 0; i < 4; ++i) out4[i] = (float) (db[i] - mean);
}

//==============================================================================
//  Filtros (Linkwitz-Riley 4º orden) para el crest factor de graves y el solo de banda
//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    void design (double sr, double f, bool highpass, double q = 0.70710678)
    {
        f = juce::jlimit (10.0, sr * 0.49, f);
        const double w0 = juce::MathConstants<double>::twoPi * f / sr, cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        if (highpass) { b0 = (1.0 + cw) * 0.5 / a0;  b1 = -(1.0 + cw) / a0; }
        else          { b0 = (1.0 - cw) * 0.5 / a0;  b1 =  (1.0 - cw) / a0; }
        b2 = b0;  a1 = -2.0 * cw / a0;  a2 = (1.0 - alpha) / a0;
    }
    inline float process (float x) noexcept
    {
        const double y = b0 * (double) x + z1;
        z1 = b1 * (double) x - a1 * y + z2;
        z2 = b2 * (double) x - a2 * y;
        return (float) y;
    }
};

struct LR4
{
    Biquad s1, s2;
    void design (double sr, double f, bool highpass)
    {
        s1.design (sr, f, highpass);
        s2.b0 = s1.b0; s2.b1 = s1.b1; s2.b2 = s1.b2; s2.a1 = s1.a1; s2.a2 = s1.a2;
    }
    void reset() { s1.reset(); s2.reset(); }
    inline float process (float x) noexcept { return s2.process (s1.process (x)); }
};

//==============================================================================
//  Analizador de bandas: FFT de 16384 puntos con solape del 75 %, L y R sumados en potencia.
//  Modo Ema = promedio móvil exponencial (en vivo) · modo Average = media de todo el archivo (referencias)
//  Los tramos casi silenciosos (< -70 dBFS) se ignoran, así el análisis se "congela" cuando para la música.
//==============================================================================
class BandAnalyzer
{
public:
    enum class Mode { Ema, Average };

    void prepare (double sr, Mode m)
    {
        sampleRate = sr;  mode = m;
        const double df = sr / (double) kFftSize;
        for (int k = 0; k < kBands; ++k)
        {
            const double f0 = bandEdge (k), f1 = bandEdge (k + 1);
            map[(size_t) k].first = std::max (1, (int) std::ceil (f0 / df));
            map[(size_t) k].last  = std::min (kFftSize / 2 - 1, (int) std::ceil (f1 / df) - 1);
            map[(size_t) k].centerBin = std::sqrt (f0 * f1) / df;
            map[(size_t) k].bandwidth = f1 - f0;
        }
        ringL.assign ((size_t) kFftSize, 0.f);  ringR.assign ((size_t) kFftSize, 0.f);
        fftBuf.assign ((size_t) kFftSize * 2, 0.f);
        power.assign ((size_t) kFftSize / 2 + 1, 0.0);
        window.resize ((size_t) kFftSize);
        for (int i = 0; i < kFftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) kFftSize);
        setTimeConstant (6.f);
        reset();
    }

    void setTimeConstant (float seconds)
    {
        alpha = 1.0 - std::exp (-(double) kHop / sampleRate / (double) std::max (0.2f, seconds));
    }

    void reset()
    {
        std::fill (ringL.begin(), ringL.end(), 0.f);  std::fill (ringR.begin(), ringR.end(), 0.f);
        wpos = 0;  filled = 0;  sinceHop = 0;  frames = 0;
        E.fill (0.0);  sumE.fill (0.0);
    }

    void process (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            ringL[(size_t) wpos] = l[i];  ringR[(size_t) wpos] = r[i];
            wpos = (wpos + 1) % kFftSize;
            if (filled < kFftSize) { ++filled; continue; }
            if (++sinceHop >= kHop) { sinceHop = 0; analyseFrame(); }
        }
    }

    int getFrames() const { return frames; }
    void getEnergies (double* out) const
    {
        for (int k = 0; k < kBands; ++k)
            out[k] = mode == Mode::Ema ? E[(size_t) k] : (frames > 0 ? sumE[(size_t) k] / (double) frames : 0.0);
    }

private:
    void analyseFrame()
    {
        std::fill (power.begin(), power.end(), 0.0);
        double ms = 0.0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto& ring = ch == 0 ? ringL : ringR;
            for (int i = 0; i < kFftSize; ++i)
            {
                const float s = ring[(size_t) ((wpos + i) % kFftSize)];
                fftBuf[(size_t) i] = s * window[(size_t) i];
                ms += (double) s * (double) s;
            }
            std::fill (fftBuf.begin() + kFftSize, fftBuf.end(), 0.f);
            fft.performFrequencyOnlyForwardTransform (fftBuf.data());
            for (int b = 0; b <= kFftSize / 2; ++b) power[(size_t) b] += (double) fftBuf[(size_t) b] * (double) fftBuf[(size_t) b];
        }
        if (ms / (2.0 * (double) kFftSize) < 1.0e-7) return;                    // tramo casi en silencio: se ignora

        double band[kBands];
        for (int k = 0; k < kBands; ++k)
        {
            const auto& m = map[(size_t) k];
            double psd;
            if (m.last >= m.first)
            {
                double s = 0.0;
                for (int b = m.first; b <= m.last; ++b) s += power[(size_t) b];
                psd = s / (double) (m.last - m.first + 1);
            }
            else if (m.centerBin < (double) (kFftSize / 2 - 1))                  // banda más estrecha que un bin: se interpola
            {
                const int i0 = (int) m.centerBin;
                const double fr = m.centerBin - (double) i0;
                psd = power[(size_t) i0] * (1.0 - fr) + power[(size_t) i0 + 1] * fr;
            }
            else psd = 1.0e-20;
            band[k] = psd * m.bandwidth;
        }
        for (int k = 0; k < kBands; ++k)
        {
            if (mode == Mode::Ema) E[(size_t) k] = frames == 0 ? band[k] : E[(size_t) k] + alpha * (band[k] - E[(size_t) k]);
            else                   sumE[(size_t) k] += band[k];
        }
        ++frames;
    }

    struct Map { int first = 1, last = 0; double centerBin = 1.0, bandwidth = 1.0; };
    double sampleRate = 44100.0, alpha = 0.05;
    Mode mode = Mode::Ema;
    std::array<Map, kBands> map {};
    std::vector<float> ringL, ringR, fftBuf, window;
    std::vector<double> power;
    juce::dsp::FFT fft { kFftOrder };
    int wpos = 0, filled = 0, sinceHop = 0, frames = 0;
    std::array<double, kBands> E {}, sumE {};
};

//==============================================================================
//  Crest factor de los graves (20-250 Hz): relación pico / RMS en ventanas de 2 s.
//  Alto = graves muy dinámicos · bajo = graves muy comprimidos
//==============================================================================
class CrestMeter
{
public:
    enum class Mode { Ema, Average };
    static constexpr double kWindowSec = 2.0;

    void prepare (double sr, Mode m)
    {
        sampleRate = sr;  mode = m;
        lp.design (sr, (double) kXover[0], false);
        winLen = (int) (sr * kWindowSec);
        setTimeConstant (6.f);
        reset();
    }
    void setTimeConstant (float seconds) { alpha = 1.0 - std::exp (-kWindowSec / (double) std::max (0.5f, seconds)); }
    void reset() { lp.reset();  pk = 0.f;  sumSq = 0.0;  count = 0;  windows = 0;  value = 0.0;  sum = 0.0; }

    void process (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float y = lp.process (0.5f * (l[i] + r[i]));
            pk = std::max (pk, std::abs (y));
            sumSq += (double) y * (double) y;
            if (++count >= winLen)
            {
                const double rms = std::sqrt (sumSq / (double) winLen);
                if (rms > 0.00316)                                         // ventana con graves audibles (> -50 dBFS)
                {
                    const double c = 20.0 * std::log10 ((double) pk / rms);
                    if (mode == Mode::Ema) value = windows == 0 ? c : value + alpha * (c - value);
                    else                   sum += c;
                    ++windows;
                }
                pk = 0.f;  sumSq = 0.0;  count = 0;
            }
        }
    }

    bool hasValue() const { return windows > 0; }
    double getValue() const { return mode == Mode::Ema ? value : (windows > 0 ? sum / (double) windows : 0.0); }

private:
    double sampleRate = 44100.0, alpha = 0.3, sumSq = 0.0, value = 0.0, sum = 0.0;
    Mode mode = Mode::Ema;
    LR4 lp;
    float pk = 0.f;
    int winLen = 88200, count = 0, windows = 0;
};

//==============================================================================
//  Solo de banda (mantener pulsado el nombre de la banda): deja pasar solo esa banda
//==============================================================================
class BandSolo
{
public:
    void prepare (double sr, int maxBlock)
    {
        for (auto& ch : chain)
            for (int i = 0; i < 3; ++i)
            {
                ch.hp[i].design (sr, (double) kXover[i], true);
                ch.lp[i].design (sr, (double) kXover[i], false);
            }
        smooth.reset (sr, 0.015);
        smooth.setCurrentAndTargetValue (0.f);
        mix.assign ((size_t) std::max (1, maxBlock), 0.f);
        lastBand = 1;
        reset();
    }
    void reset() { for (auto& ch : chain) for (int i = 0; i < 3; ++i) { ch.hp[i].reset(); ch.lp[i].reset(); } }

    // band: 0 = apagado, 1..4 = banda a escuchar sola (con un fundido corto para no hacer clics)
    void process (juce::AudioBuffer<float>& buf, int band)
    {
        smooth.setTargetValue (band > 0 ? 1.f : 0.f);
        if (band == 0 && ! smooth.isSmoothing()) return;
        if (band > 0) lastBand = band;

        const int n = buf.getNumSamples();
        if ((int) mix.size() < n) mix.assign ((size_t) n, 0.f);
        for (int i = 0; i < n; ++i) mix[(size_t) i] = smooth.getNextValue();

        const int b = lastBand - 1;
        for (int ch = 0; ch < 2; ++ch)
        {
            float* d = buf.getWritePointer (ch);
            auto& c = chain[(size_t) ch];
            for (int i = 0; i < n; ++i)
            {
                float y = d[i];
                if (b > 0) y = c.hp[b - 1].process (y);
                if (b < 3) y = c.lp[b].process (y);
                d[i] += (y - d[i]) * mix[(size_t) i];
            }
        }
    }

private:
    struct Chain { LR4 hp[3], lp[3]; };
    std::array<Chain, 2> chain;
    juce::SmoothedValue<float> smooth;
    std::vector<float> mix;
    int lastBand = 1;
};

} // namespace bal
