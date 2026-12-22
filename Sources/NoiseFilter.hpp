#pragma once
#include <Accelerate/Accelerate.h>
#include <algorithm>
#include <array>
#include <cmath>

// A second view of the microphone signal. The primary recognizer still gets
// unmodified samples so filtering can never erase a wake on that path.
class NoiseFilter {
    static constexpr int hop = 160, size = 512;
    std::array<float,hop> previous{}, tail{};
    std::array<float,2*hop> window{};
    std::array<float,size/2+1> floor{}, gain{};
    FFTSetup setup = vDSP_create_fftsetup(9, kFFTRadix2);
    bool initialized = false;
    float peak = .02f;
public:
    NoiseFilter() {
        gain.fill(1);
        // 20 ms frames, 50% overlap. Squared windows sum to one.
        for (int j=0; j<2*hop; ++j) window[j] = sin(M_PI*(j+.5)/(2*hop));
    }
    NoiseFilter(const NoiseFilter&) = delete;
    ~NoiseFilter() { if (setup) vDSP_destroy_fftsetup(setup); }

    void process(const float *x, float *out) {
        if (!setup) { std::copy_n(x,hop,out); return; }
        float re[size]={}, im[size]={};
        DSPSplitComplex z{re,im};
        for (int j=0; j<hop; ++j) {
            re[j] = window[j]*previous[j];
            re[hop+j] = window[hop+j]*x[j];
            previous[j] = x[j];
        }
        vDSP_fft_zip(setup,&z,1,9,kFFTDirection_Forward);
        float power[size/2+1];
        for (int k=0; k<=size/2; ++k) power[k] = re[k]*re[k]+im[k]*im[k];
        for (int k=0; k<=size/2; ++k) {
            // Track steady noise separately in each frequency band. Limit
            // upward movement to avoid learning the voice as background.
            float p = (power[std::max(0,k-1)]+2*power[k]+power[std::min(size/2,k+1)])*.25f;
            float &noise = floor[k];
            if (!initialized) noise = std::min(p,2e-4f);
            else noise += (p<noise ? .18f : .025f)*(std::min(p,3*noise+1e-8f)-noise);
            float g = std::clamp(1-2.5f*noise/(p+1e-10f),.09f,1.f);
            gain[k] = gain[k]*.45f+g*.55f;
            float h = gain[k]*std::min(1.f,k*.25f);
            re[k] *= h;
            im[k] *= h;
            if (k>0 && k<size/2) { re[size-k]=re[k]; im[size-k]=-im[k]; }
        }
        initialized = true;
        vDSP_fft_zip(setup,&z,1,9,kFFTDirection_Inverse);
        // Immediate attack, slow release, with a 12x limit for distant speech.
        peak = std::max(.06f,peak*.985f);
        for (int j=0; j<hop; ++j) {
            out[j] = tail[j]+window[j]*re[j]/size;
            tail[j] = window[j+hop]*re[j+hop]/size;
            peak = std::max(peak,std::abs(out[j]));
        }
        for (int j=0; j<hop; ++j) out[j] *= .72f/peak;
    }
};
