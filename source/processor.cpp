//------------------------------------------------------------------------
// Virtualspacer2 - Processor
//------------------------------------------------------------------------

#include "processor.h"
#include "cids.h"

#include "base/source/fstreamer.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace MyCompanyName {

    Virtualspacer2Processor::Virtualspacer2Processor()
    {
        setControllerClass(kVirtualspacer2ControllerUID);
    }

    Virtualspacer2Processor::~Virtualspacer2Processor() {}

    //------------------------------------------------------------------------
    tresult PLUGIN_API Virtualspacer2Processor::initialize(FUnknown* context)
    {
        tresult r = AudioEffect::initialize(context);
        if (r != kResultOk)
            return r;

        addAudioInput(STR16("Stereo In"), SpeakerArr::kStereo);
        addAudioOutput(STR16("Stereo Out"), SpeakerArr::kStereo);

        resetState();
        return kResultOk;
    }

    //------------------------------------------------------------------------
    tresult PLUGIN_API Virtualspacer2Processor::terminate()
    {
        return AudioEffect::terminate();
    }

    //------------------------------------------------------------------------
    tresult PLUGIN_API Virtualspacer2Processor::setActive(TBool state)
    {
        if (state)
            resetState();
        return AudioEffect::setActive(state);
    }

    //------------------------------------------------------------------------
    tresult PLUGIN_API Virtualspacer2Processor::setupProcessing(ProcessSetup& newSetup)
    {
        tresult r = AudioEffect::setupProcessing(newSetup);
        if (r != kResultOk)
            return r;

        sampleRate = newSetup.sampleRate > 0.0 ? newSetup.sampleRate : 44100.0;
        resetState();
        return kResultOk;
    }

    //------------------------------------------------------------------------
    tresult PLUGIN_API Virtualspacer2Processor::canProcessSampleSize(int32 symbolicSampleSize)
    {
        if (symbolicSampleSize == kSample32)
            return kResultTrue;
        return kResultFalse;
    }

    //------------------------------------------------------------------------
    void Virtualspacer2Processor::resetState()
    {
        // Pre-delay
        preWriteIndexL = preWriteIndexR = 0;
        std::memset(preDelayBufL, 0, sizeof(preDelayBufL));
        std::memset(preDelayBufR, 0, sizeof(preDelayBufR));

        // Filters
        hp_xL = hp_yL = hp_xR = hp_yR = 0.f;
        lp_yL = lp_yR = 0.f;

        // Tail LP
        tailLP_L = tailLP_R = 0.f;

        // Rebuild network
        updateReverbDelays();
    }

    //------------------------------------------------------------------------
    void Virtualspacer2Processor::updateReverbDelays()
    {
        const float sr = (sampleRate > 0.0) ? static_cast<float>(sampleRate) : 44100.f;

        // RoomSize 0..1 -> scale 0.8 ~ 1.5
        const float scale = 0.8f + roomSize * 0.7f;

        auto msToSmp = [sr](float ms) -> int
            {
                int n = static_cast<int>((ms * 0.001f) * sr + 0.5f);
                if (n < 64) n = 64;
                if (n > kMaxDelaySamples - 4) n = kMaxDelaySamples - 4;
                return n;
            };

        // ----- Input diffusion allpass -----
        inApL1.reset(msToSmp(8.3f), 0.78f);
        inApL2.reset(msToSmp(13.7f), 0.76f);
        inApR1.reset(msToSmp(9.7f), 0.79f);
        inApR2.reset(msToSmp(15.1f), 0.75f);

        // ----- Comb delays (기본 값: 약 30~60ms 부근, 서로 다른 값) -----
        // 서로 소수 비정수 비율
        const float combBaseL[kNumCombs] = {31.1f, 47.3f, 55.7f, 68.9f, 83.3f, 97.9f};
        const float combBaseR[kNumCombs] = {33.7f, 43.9f, 60.1f, 72.7f, 89.6f, 104.9f};

        // 피드백은 process()에서 decay 기반으로 계산하므로 여기선 길이만 설정.
        for (int i = 0; i < kNumCombs; ++i)
        {
            combL[i].reset(msToSmp(combBaseL[i] * scale), 0.7f);
            combR[i].reset(msToSmp(combBaseR[i] * scale), 0.7f);
        }

        // ----- Output diffusion allpass (late 후단, 부드럽게) -----
        outApL1.reset(msToSmp(11.3f), 0.65f);
        outApL2.reset(msToSmp(19.7f), 0.65f);
        outApR1.reset(msToSmp(12.7f), 0.65f);
        outApR2.reset(msToSmp(21.1f), 0.65f);
    }

    //------------------------------------------------------------------------
    float Virtualspacer2Processor::processPreDelay(float in, float* buf, int& wIndex, int delaySamples)
    {
        if (delaySamples <= 0)
            return in;

        if (delaySamples >= kMaxPreDelaySamples)
            delaySamples = kMaxPreDelaySamples - 1;

        int readIndex = wIndex - delaySamples;
        if (readIndex < 0)
            readIndex += kMaxPreDelaySamples;

        float out = buf[readIndex];
        buf[wIndex] = in;

        if (++wIndex >= kMaxPreDelaySamples)
            wIndex = 0;

        return out;
    }

    //------------------------------------------------------------------------
    tresult PLUGIN_API Virtualspacer2Processor::process(ProcessData& data)
    {
        // --- 1) Handle parameter changes ---
        if (data.inputParameterChanges)
        {
            int32 count = data.inputParameterChanges->getParameterCount();
            for (int32 i = 0; i < count; ++i)
            {
                if (auto* q = data.inputParameterChanges->getParameterData(i))
                {
                    ParamValue value;
                    int32 offset;
                    int32 numPoints = q->getPointCount();
                    if (numPoints <= 0)
                        continue;
                    if (q->getPoint(numPoints - 1, offset, value) != kResultTrue)
                        continue;

                    float v = static_cast<float>(value);

                    switch (q->getParameterId())
                    {
                    case kParamRoomSize:    roomSize = v; updateReverbDelays(); break;
                    case kParamDecay:       decay = v; break;
                    case kParamPreDelay:    preDelay = v; break;
                    case kParamLowCut:      lowCut = v; break;
                    case kParamHighCut:     highCut = v; break;
                    case kParamStereoWidth: stereoWidth = v; break;
                    case kParamEarlyLate:   earlyLate = v; break;
                    case kParamMix:         mix = v; break;
                    default: break;
                    }
                }
            }
        }

        // --- 2) Basic checks ---
        if (data.numInputs < 1 || data.numOutputs < 1)
            return kResultOk;
        if (data.inputs[0].numChannels < 1 || data.outputs[0].numChannels < 1)
            return kResultOk;

        const int32 numSamples = data.numSamples;
        if (numSamples <= 0)
            return kResultOk;

        float* inL = data.inputs[0].channelBuffers32[0];
        float* inR = (data.inputs[0].numChannels > 1)
            ? data.inputs[0].channelBuffers32[1]
            : data.inputs[0].channelBuffers32[0];

        float* outL = data.outputs[0].channelBuffers32[0];
        float* outR = (data.outputs[0].numChannels > 1)
            ? data.outputs[0].channelBuffers32[1]
            : data.outputs[0].channelBuffers32[0];

        const float sr = (sampleRate > 0.0) ? static_cast<float>(sampleRate) : 44100.f;
        const float dt = 1.f / sr;

        // --- 3) Map parameters ---

        // Decay (0..1) -> 0.4 ~ 12초 (곡선)
        float dNorm = decay;
        dNorm *= dNorm;
        const float decayTime = 0.4f + dNorm * 11.6f;

        // PreDelay: 0..1 -> 0~200ms
        int preDelaySamples = static_cast<int>(preDelay * 0.2f * sr + 0.5f);
        if (preDelaySamples < 0) preDelaySamples = 0;
        if (preDelaySamples >= kMaxPreDelaySamples)
            preDelaySamples = kMaxPreDelaySamples - 1;

        // LowCut: 20~500Hz
        float hpFreq = 20.f + lowCut * 480.f;
        if (hpFreq < 20.f) hpFreq = 20.f;

        // HighCut: 3k~20k
        float lpFreq = 20000.f - highCut * 17000.f;
        if (lpFreq < 3000.f)  lpFreq = 3000.f;
        if (lpFreq > 20000.f) lpFreq = 20000.f;

        // HPF coeff
        const float hpRC = 1.f / (2.f * 3.14159265f * hpFreq);
        const float hpAlpha = hpRC / (hpRC + dt);

        // LPF coeff
        const float lpRC = 1.f / (2.f * 3.14159265f * lpFreq);
        const float lpAlpha = dt / (lpRC + dt);

        // Stereo Width: 0..1 -> 0.0~2.0 (0.5일 때 기본값 1.0)
        float widthNorm = stereoWidth;         // 0..1 (UI에서는 0~100%)
        float widthScale;
        if (widthNorm <= 0.5f)
            widthScale = widthNorm * 2.0f;     // 0~1까지 점점 모노
        else
            widthScale = 1.0f + (widthNorm - 0.5f) * 2.0f;  // 1~2까지 확장

        // Early/Late
        const float earlyAmt = 1.f - earlyLate;
        const float lateAmt = earlyLate;

        // Dry/Wet (equal-power)
        const float wet = std::sinf(mix * 1.57079633f);
        const float dry = std::cosf(mix * 1.57079633f);

        // Comb feedback from RT60 (짧은 comb에도 Q 과하지 않게 튜닝)
        auto fbFromRT60 = [decayTime, sr](int delaySamples) -> float
            {
                if (decayTime <= 0.01f || delaySamples <= 1)
                    return 0.f;

                float delaySec = static_cast<float>(delaySamples) / sr;

                float fb = std::pow(0.001f, delaySec / decayTime); // -60dB in decayTime

                // 짧은 딜레이일수록 Q 낮추기 (메탈릭 억제)
                if (delaySec < 0.030f)       fb *= 0.85f;
                else if (delaySec < 0.050f)  fb *= 0.90f;
                else if (delaySec < 0.080f)  fb *= 0.95f;

                fb *= 0.98f;

                if (fb > 0.9990f) fb = 0.9990f;
                if (fb < 0.0f)    fb = 0.0f;
                return fb;
            };

        float combDamp = 0.5f + highCut * 0.3f; // 0.5~0.8: 제법 강한 HF damping

        // 피드백 업데이트
        for (int i = 0; i < kNumCombs; ++i)
        {
            combL[i].feedback = fbFromRT60(combL[i].size);
            combR[i].feedback = fbFromRT60(combR[i].size);
        }

        // Tail LPF (아주 소프트하게 전체 테일 다듬기)
        float tailCut = 8000.f - highCut * 3000.f; // 5k~8k
        if (tailCut < 4000.f) tailCut = 4000.f;
        float tailRC = 1.f / (2.f * 3.14159265f * tailCut);
        float tailA = dt / (tailRC + dt);

        // --- 4) Sample loop ---
        for (int32 n = 0; n < numSamples; ++n)
        {
            float L = inL[n];
            float R = inR[n];

            // (1) Pre-delay
            float pdL = processPreDelay(L, preDelayBufL, preWriteIndexL, preDelaySamples);
            float pdR = processPreDelay(R, preDelayBufR, preWriteIndexR, preDelaySamples);

            // (2) Input HPF
            float hpOutL = hpAlpha * (hp_yL + pdL - hp_xL);
            hp_xL = pdL; hp_yL = hpOutL;
            float hpOutR = hpAlpha * (hp_yR + pdR - hp_xR);
            hp_xR = pdR; hp_yR = hpOutR;

            // (3) Input LPF
            lp_yL += lpAlpha * (hpOutL - lp_yL);
            lp_yR += lpAlpha * (hpOutR - lp_yR);

            // (4) Input diffusion allpass
            float diffL = inApL2.process(inApL1.process(lp_yL));
            float diffR = inApR2.process(inApR1.process(lp_yR));

            // (5) Early: 디퓨전 출력 자체를 살짝 섞어서 공간의 "벽" 느낌
            float earlyL = diffL * 0.5f;
            float earlyR = diffR * 0.5f;

            // (6) Late: 4 comb per channel
            float sumCombL = 0.f;
            float sumCombR = 0.f;
            for (int i = 0; i < kNumCombs; ++i)
            {
                sumCombL += combL[i].process(diffL, combDamp);
                sumCombR += combR[i].process(diffR, combDamp);
            }
            sumCombL *= (1.f / static_cast<float>(kNumCombs));
            sumCombR *= (1.f / static_cast<float>(kNumCombs));

            // (7) Output diffusion allpass (late를 더 부드럽게)
            float lateL = outApL2.process(outApL1.process(sumCombL));
            float lateR = outApR2.process(outApR1.process(sumCombR));

            // (8) Tail HF 살짝 정리 (부드러운 LPF, 메탈릭 제거용)
            tailLP_L += tailA * (lateL - tailLP_L);
            tailLP_R += tailA * (lateR - tailLP_R);

            lateL = tailLP_L;
            lateR = tailLP_R;

            // (9) Early/Late mix
            float wetL = earlyL * earlyAmt + lateL * lateAmt;
            float wetR = earlyR * earlyAmt + lateR * lateAmt;

            // (10) Stereo width (Mid/Side)
            float mid = 0.5f * (wetL + wetR);
            float side = 0.5f * (wetL - wetR);
            side *= widthScale;

            wetL = mid + side;
            wetR = mid - side;

            // (11) Dry/Wet
            outL[n] = dry * L + wet * wetL;
            outR[n] = dry * R + wet * wetR;
        }

        return kResultOk;
    }

    //------------------------------------------------------------------------
    tresult PLUGIN_API Virtualspacer2Processor::setState(IBStream* state)
    {
        if (!state)
            return kResultFalse;

        IBStreamer s(state, kLittleEndian);
        s.readFloat(roomSize);
        s.readFloat(decay);
        s.readFloat(preDelay);
        s.readFloat(lowCut);
        s.readFloat(highCut);
        s.readFloat(stereoWidth);
        s.readFloat(earlyLate);
        s.readFloat(mix);

        updateReverbDelays();
        return kResultOk;
    }

    //------------------------------------------------------------------------
    tresult PLUGIN_API Virtualspacer2Processor::getState(IBStream* state)
    {
        if (!state)
            return kResultFalse;

        IBStreamer s(state, kLittleEndian);
        s.writeFloat(roomSize);
        s.writeFloat(decay);
        s.writeFloat(preDelay);
        s.writeFloat(lowCut);
        s.writeFloat(highCut);
        s.writeFloat(stereoWidth);
        s.writeFloat(earlyLate);
        s.writeFloat(mix);
        return kResultOk;
    }

    //------------------------------------------------------------------------
} // namespace MyCompanyName
