#pragma once
#include <juce_dsp/juce_dsp.h>
#include <vector>
#include <cmath>
#include <algorithm>

// Spectral noise reducer for one audio channel.
// STFT (1024 point, 75% overlap, sqrt-Hann windows) with decision-directed
// Wiener-style gain, frequency/time smoothing, and either a learned noise
// profile or an adaptive noise-floor tracker.
class NoiseReducerChannel
{
public:
    static constexpr int fftOrder = 10;
    static constexpr int fftSize  = 1 << fftOrder;
    static constexpr int hopSize  = fftSize / 4;
    static constexpr int numBins  = fftSize / 2 + 1;
    static constexpr int latency  = fftSize;

    NoiseReducerChannel() : fft (fftOrder)
    {
        window.resize ((size_t) fftSize);
        for (int n = 0; n < fftSize; ++n)
            window[(size_t) n] = std::sqrt (0.5f * (1.0f - std::cos (2.0f * juce::MathConstants<float>::pi * (float) n / (float) fftSize)));

        fftData.assign ((size_t) fftSize * 2, 0.0f);
        reset();
    }

    void reset()
    {
        inBuf.assign ((size_t) fftSize, 0.0f);
        outBuf.assign ((size_t) fftSize, 0.0f);
        pos = 0;
        hopCounter = 0;
        smoothPow.assign ((size_t) numBins, 0.0f);
        track.assign ((size_t) numBins, 0.0f);
        prevGain.assign ((size_t) numBins, 1.0f);
        prevPost.assign ((size_t) numBins, 1.0f);
        gain.assign ((size_t) numBins, 1.0f);
        gainSm.assign ((size_t) numBins, 1.0f);
        trackInit = false;
    }

    // --- noise profile learning -------------------------------------------
    void startLearning()
    {
        learnSum.assign ((size_t) numBins, 0.0);
        learnCount = 0;
        learning = true;
    }

    void stopLearning()
    {
        if (! learning) return;
        learning = false;
        if (learnCount >= 8)
        {
            profile.resize ((size_t) numBins);
            for (int k = 0; k < numBins; ++k)
                profile[(size_t) k] = (float) (learnSum[(size_t) k] / (double) learnCount);
            hasProfile = true;
        }
    }

    void clearProfile() { hasProfile = false; profile.clear(); }
    bool isLearning() const { return learning; }
    bool hasLearnedProfile() const { return hasProfile; }

    // --- processing ---------------------------------------------------------
    // reductionDb: maximum attenuation (0..40). sensitivity: noise estimate scale.
    void process (float* data, int numSamples, float reductionDb, float sensitivity, bool listenRemoved)
    {
        floorGain = std::pow (10.0f, -reductionDb / 20.0f);
        sens = sensitivity;
        listen = listenRemoved;

        for (int i = 0; i < numSamples; ++i)
        {
            inBuf[(size_t) pos] = data[i];
            data[i] = outBuf[(size_t) pos];
            outBuf[(size_t) pos] = 0.0f;
            pos = (pos + 1) % fftSize;

            if (++hopCounter >= hopSize)
            {
                hopCounter = 0;
                processFrame();
            }
        }
    }

private:
    void processFrame()
    {
        // oldest sample is at 'pos'
        for (int n = 0; n < fftSize; ++n)
            fftData[(size_t) n] = inBuf[(size_t) ((pos + n) % fftSize)] * window[(size_t) n];
        std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

        fft.performRealOnlyForwardTransform (fftData.data(), true);

        const float eps = 1.0e-12f;
        const float a = 0.97f;

        for (int k = 0; k < numBins; ++k)
        {
            const float re = fftData[(size_t) (2 * k)];
            const float im = fftData[(size_t) (2 * k + 1)];
            const float p  = re * re + im * im;

            auto& sp = smoothPow[(size_t) k];
            sp = 0.6f * sp + 0.4f * p;

            auto& tr = track[(size_t) k];
            if (! trackInit) tr = sp;
            if (sp < tr) tr = 0.85f * tr + 0.15f * sp;
            else         tr *= 1.0025f;

            if (learning)
            {
                learnSum[(size_t) k] += (double) p;
                gain[(size_t) k] = 1.0f;
                continue;
            }

            float noise;
            if (hasProfile) noise = profile[(size_t) k] * sens;
            else            noise = tr * 1.8f * sens;
            noise = std::max (noise, eps);

            const float post = p / noise;
            float xi = a * prevGain[(size_t) k] * prevGain[(size_t) k] * prevPost[(size_t) k]
                     + (1.0f - a) * std::max (post - 1.0f, 0.0f);
            xi = std::max (xi, 0.0032f);

            float g = xi / (1.0f + xi);
            g = std::max (g, floorGain);

            prevGain[(size_t) k] = g;
            prevPost[(size_t) k] = post;
            gain[(size_t) k] = g;
        }
        trackInit = true;
        if (learning) ++learnCount;

        // smooth gains across frequency to reduce "musical noise"
        for (int k = 0; k < numBins; ++k)
        {
            const float l = gain[(size_t) std::max (k - 1, 0)];
            const float r = gain[(size_t) std::min (k + 1, numBins - 1)];
            gainSm[(size_t) k] = 0.25f * l + 0.5f * gain[(size_t) k] + 0.25f * r;
        }

        for (int k = 0; k < numBins; ++k)
        {
            float g = gainSm[(size_t) k];
            if (listen) g = 1.0f - g;
            fftData[(size_t) (2 * k)]     *= g;
            fftData[(size_t) (2 * k + 1)] *= g;
        }

        fft.performRealOnlyInverseTransform (fftData.data());

        // overlap-add; Hann^2 windows at 75% overlap sum to 2.0
        const float norm = 0.5f * ifftScale;
        for (int n = 0; n < fftSize; ++n)
        {
            const size_t idx = (size_t) ((pos + n) % fftSize);
            outBuf[idx] += fftData[(size_t) n] * window[(size_t) n] * norm;
        }
    }

    juce::dsp::FFT fft;
    std::vector<float> window, fftData, inBuf, outBuf;
    std::vector<float> smoothPow, track, prevGain, prevPost, gain, gainSm, profile;
    std::vector<double> learnSum;
    int pos = 0, hopCounter = 0, learnCount = 0;
    bool trackInit = false, learning = false, hasProfile = false, listen = false;
    float floorGain = 0.2f, sens = 1.5f;
    float ifftScale = 1.0f;

public:
    void setIfftScale (float s) { ifftScale = s; }
};
