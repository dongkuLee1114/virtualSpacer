//------------------------------------------------------------------------
// Virtualspacer2 - Processor
//------------------------------------------------------------------------

#pragma once

#include "public.sdk/source/vst/vstaudioeffect.h"
#include "parameters.h"
#include <cmath>
#include <cstring>

namespace MyCompanyName {

    class Virtualspacer2Processor : public Steinberg::Vst::AudioEffect
    {
    public:
        Virtualspacer2Processor();
        ~Virtualspacer2Processor() SMTG_OVERRIDE;

        static Steinberg::FUnknown* createInstance(void* /*context*/)
        {
            return (Steinberg::Vst::IAudioProcessor*)new Virtualspacer2Processor;
        }

        // AudioEffect
        Steinberg::tresult PLUGIN_API initialize(Steinberg::FUnknown* context) SMTG_OVERRIDE;
        Steinberg::tresult PLUGIN_API terminate() SMTG_OVERRIDE;
        Steinberg::tresult PLUGIN_API setActive(Steinberg::TBool state) SMTG_OVERRIDE;
        Steinberg::tresult PLUGIN_API setupProcessing(Steinberg::Vst::ProcessSetup& newSetup) SMTG_OVERRIDE;
        Steinberg::tresult PLUGIN_API canProcessSampleSize(Steinberg::int32 symbolicSampleSize) SMTG_OVERRIDE;
        Steinberg::tresult PLUGIN_API process(Steinberg::Vst::ProcessData& data) SMTG_OVERRIDE;
        Steinberg::tresult PLUGIN_API setState(Steinberg::IBStream* state) SMTG_OVERRIDE;
        Steinberg::tresult PLUGIN_API getState(Steinberg::IBStream* state) SMTG_OVERRIDE;

    protected:
        // ----- Constants -----
        static constexpr int kMaxPreDelaySamples = 48000;    // ~1s @ 48k
        static constexpr int kMaxDelaySamples = 131072;   // 넉넉히

        // ----- Simple Schroeder-style Comb -----
        struct Comb
        {
            float buffer[kMaxDelaySamples]{};
            int   size = 1;
            int   index = 0;

            float feedback = 0.7f;
            float filterStore = 0.f; // HF damping용

            void reset(int newSize, float fb)
            {
                if (newSize < 1) newSize = 1;
                if (newSize > kMaxDelaySamples) newSize = kMaxDelaySamples;
                size = newSize;
                index = 0;
                feedback = fb;
                filterStore = 0.f;
                std::memset(buffer, 0, sizeof(buffer));
            }

            // damp: 0..1 (클수록 더 어둡게)
            float process(float input, float damp)
            {
                float output = buffer[index];

                // 1-pole LP in feedback path (classic Schroeder/Freeverb 스타일)
                filterStore = output + damp * (filterStore - output);

                buffer[index] = input + filterStore * feedback;

                if (++index >= size)
                    index = 0;

                return output;
            }
        };

        // ----- Simple Allpass for diffusion -----
        struct Allpass
        {
            float buffer[8192]{};
            int   size = 1;
            int   index = 0;
            float feedback = 0.5f;

            void reset(int newSize, float fb)
            {
                if (newSize < 1) newSize = 1;
                if (newSize > 8192) newSize = 8192;
                size = newSize;
                index = 0;
                feedback = fb;
                std::memset(buffer, 0, sizeof(buffer));
            }

            float process(float x)
            {
                float y = buffer[index];
                float out = -x + y;
                buffer[index] = x + y * feedback;

                if (++index >= size)
                    index = 0;

                return out;
            }
        };

        // ----- Parameters (0..1 normalized) -----
        double sampleRate = 44100.0;

        float roomSize = 0.5f;
        float decay = 0.2f;   // normalized, mapping in process()
        float preDelay = 0.0f;
        float lowCut = 0.0f;
        float highCut = 0.0f;
        float stereoWidth = 0.0f;
        float earlyLate = 0.5f;
        float mix = 0.5f;

        // ----- Pre-delay -----
        float preDelayBufL[kMaxPreDelaySamples]{};
        float preDelayBufR[kMaxPreDelaySamples]{};
        int   preWriteIndexL = 0;
        int   preWriteIndexR = 0;

        // ----- Input HPF / LPF state -----
        float hp_xL = 0.f, hp_yL = 0.f;
        float hp_xR = 0.f, hp_yR = 0.f;
        float lp_yL = 0.f, lp_yR = 0.f;

        // ----- Early reflections: 간단히 allpass output 섞는 쪽으로 처리 -----
        // 별도 딜레이 라인 안 쓰고 input diffuser output을 early로 활용.

        // ----- Input diffusion allpass (stereo) -----
        Allpass inApL1, inApL2;
        Allpass inApR1, inApR2;

        // ----- Late combs (L/R 각각 4개) -----
        static constexpr int kNumCombs = 6;
        Comb combL[kNumCombs];
        Comb combR[kNumCombs];

        // ----- Output diffusion allpass (L/R 각각 2개) -----
        Allpass outApL1, outApL2;
        Allpass outApR1, outApR2;

        // ----- Tail-wide LPF for subtle HF softening -----
        float tailLP_L = 0.f;
        float tailLP_R = 0.f;

        // ----- Helpers -----
        void resetState();
        void updateReverbDelays(); // comb/allpass 길이 & fb 세팅
        float processPreDelay(float in, float* buf, int& wIndex, int delaySamples);
    };

} // namespace MyCompanyName
