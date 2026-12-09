#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <cmath>
#include <algorithm>

// Spectral late-reverberation suppressor (Lebart-style).
// The late reverb power in each frequency bin is estimated as a delayed,
// exponentially decayed copy of the observed power. It is then subtracted
// with a floor, smoothed over frequency and time, and applied as a gain.
// Channels share one gain curve so the stereo image does not move.
class DerevCore
{
public:
    static constexpr int maxChannels = 2;

    void prepare (double sampleRate, int numCh)
    {
        fs = sampleRate;
        order = (fs > 60000.0) ? 11 : 10;
        fftSize = 1 << order;
        hop = fftSize / 4;
        numBins = fftSize / 2 + 1;
        channels = juce::jlimit (1, maxChannels, numCh);

        fft = std::make_unique<juce::dsp::FFT> (order);
        window.resize ((size_t) fftSize);
        for (int n = 0; n < fftSize; ++n)
            window[(size_t) n] = std::sqrt (0.5f * (1.0f - std::cos (2.0f * juce::MathConstants<float>::pi * (float) n / (float) fftSize)));

        lateDelayFrames = std::max (2, (int) std::lround (0.045 * fs / hop));
        histLen = lateDelayFrames + 1;
        reset();
    }

    int getLatency() const { return fftSize; }

    void reset()
    {
        for (int c = 0; c < maxChannels; ++c)
        {
            inBuf[c].assign ((size_t) fftSize, 0.0f);
            outBuf[c].assign ((size_t) fftSize, 0.0f);
            spec[c].assign ((size_t) fftSize * 2, 0.0f);
        }
        hist.assign ((size_t) histLen, std::vector<float> ((size_t) numBins, 0.0f));
        histHead = 0; histCount = 0;
        psPrev.assign ((size_t) numBins, 0.0f);
        tail.assign ((size_t) numBins, 0.0f);
        gain.assign ((size_t) numBins, 1.0f);
        gainSm.assign ((size_t) numBins, 1.0f);
        gainPrev.assign ((size_t) numBins, 1.0f);
        pos = 0; hopCounter = 0;
    }

    // amount 0..1, t60 in seconds, listenRemoved = output only what is removed
    void process (float* const* data, int numSamples, float amount, float t60, bool listenRemoved)
    {
        setParams (amount, t60, listenRemoved);
        for (int i = 0; i < numSamples; ++i)
        {
            for (int c = 0; c < channels; ++c)
            {
                inBuf[c][(size_t) pos] = data[c][i];
                data[c][i] = outBuf[c][(size_t) pos];
                outBuf[c][(size_t) pos] = 0.0f;
            }
            pos = (pos + 1) % fftSize;
            if (++hopCounter >= hop) { hopCounter = 0; processFrame(); }
        }
    }

private:
    void setParams (float a, float t60, bool listen)
    {
        a = juce::jlimit (0.0f, 1.0f, a);
        alpha = 1.2f * a;                                   // late-reverb to direct energy ratio assumed
        const float floorDb = 6.0f + 14.0f * a;              // max attenuation 6..20 dB
        floorP = std::pow (10.0f, -floorDb / 10.0f);
        const float hopSec = (float) hop / (float) fs;
        decay = std::pow (10.0f, -6.0f * hopSec / std::max (0.1f, t60));   // tail decay per hop
        listenMode = listen;
        bypass = (a <= 0.0001f);
    }

    void processFrame()
    {
        for (int c = 0; c < channels; ++c)
        {
            auto& s = spec[c];
            for (int n = 0; n < fftSize; ++n)
                s[(size_t) n] = inBuf[c][(size_t) ((pos + n) % fftSize)] * window[(size_t) n];
            std::fill (s.begin() + fftSize, s.end(), 0.0f);
            fft->performRealOnlyForwardTransform (s.data(), true);
        }

        // joint power over channels, lightly smoothed in time
        auto& cur = hist[(size_t) histHead];
        for (int k = 0; k < numBins; ++k)
        {
            float p = 0.0f;
            for (int c = 0; c < channels; ++c)
            {
                const float re = spec[c][(size_t) (2 * k)], im = spec[c][(size_t) (2 * k + 1)];
                p += re * re + im * im;
            }
            p /= (float) channels;
            const float ps = 0.4f * psPrev[(size_t) k] + 0.6f * p;
            psPrev[(size_t) k] = ps;
            cur[(size_t) k] = ps;
        }

        // late reverb estimate = frame from lateDelayFrames ago, decayed
        const bool haveLate = histCount >= lateDelayFrames;
        const auto& old = hist[(size_t) ((histHead + histLen - lateDelayFrames) % histLen)];
        const float eps = 1.0e-12f;

        for (int k = 0; k < numBins; ++k)
        {
            const float ps = cur[(size_t) k];
            float g = 1.0f;
            if (haveLate)
            {
                // tail accumulator: energy that arrived lateDelay ago keeps ringing
                // at the room's decay rate; in steady state it equals alpha * power
                tail[(size_t) k] = decay * tail[(size_t) k] + (1.0f - decay) * alpha * old[(size_t) k];
            }
            if (haveLate && ! bypass)
            {
                const float pl = tail[(size_t) k];
                const float pd = std::max (ps - pl, floorP * ps);
                g = std::sqrt (pd / std::max (ps, eps));
            }
            gain[(size_t) k] = g;
        }

        for (int k = 0; k < numBins; ++k)
        {
            const float l = gain[(size_t) std::max (k - 1, 0)];
            const float r = gain[(size_t) std::min (k + 1, numBins - 1)];
            float g = 0.25f * l + 0.5f * gain[(size_t) k] + 0.25f * r;
            // time smoothing: open fast on onsets, close a little slower on tails
            const float gp = gainPrev[(size_t) k];
            if (g < gp) g = 0.5f * gp + 0.5f * g;
            gainPrev[(size_t) k] = g;
            gainSm[(size_t) k] = g;
        }

        histHead = (histHead + 1) % histLen;
        histCount = std::min (histCount + 1, histLen);

        for (int c = 0; c < channels; ++c)
        {
            auto& s = spec[c];
            for (int k = 0; k < numBins; ++k)
            {
                float g = gainSm[(size_t) k];
                if (listenMode) g = 1.0f - g;
                s[(size_t) (2 * k)] *= g;
                s[(size_t) (2 * k + 1)] *= g;
            }
            fft->performRealOnlyInverseTransform (s.data());
            for (int n = 0; n < fftSize; ++n)
                outBuf[c][(size_t) ((pos + n) % fftSize)] += s[(size_t) n] * window[(size_t) n] * 0.5f;
        }
    }

    double fs = 48000.0;
    int order = 10, fftSize = 1024, hop = 256, numBins = 513, channels = 2;
    int lateDelayFrames = 8, histLen = 9, histHead = 0, histCount = 0;
    int pos = 0, hopCounter = 0;
    float alpha = 1.5f, floorP = 0.05f, decay = 0.3f;
    bool listenMode = false, bypass = false;

    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, inBuf[maxChannels], outBuf[maxChannels], spec[maxChannels];
    std::vector<std::vector<float>> hist;
    std::vector<float> psPrev, gain, gainSm, gainPrev, tail;
};
