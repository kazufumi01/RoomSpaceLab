#pragma once
#include "RoomModel.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace roomspace
{

class Engine
{
public:
    static constexpr int kMaxTaps = 256;
    static constexpr int kFdnLines = 16;
    static constexpr int kMaxModes = 16;

    struct AnalysisResult
    {
        std::vector<ReflectionPath> paths;
        std::vector<RoomMode> modes;
        std::array<float, kNumBands> t60Bands{};
        float volumeM3 = 0.0f;
        float directDistM = 0.0f;
        float directArrivalMs = 0.0f;
        float t60At1k = 0.5f;
    };

    static float interpolateBands(const std::array<float, kNumBands>& vals, float freq)
    {
        if (freq <= kBandFreqs[0]) return vals[0];
        if (freq >= kBandFreqs[kNumBands - 1]) return vals[kNumBands - 1];
        for (int i = 0; i < kNumBands - 1; ++i)
        {
            if (freq <= kBandFreqs[(size_t)i + 1])
            {
                const float u = std::log(freq / kBandFreqs[(size_t)i]) / std::log(kBandFreqs[(size_t)i + 1] / kBandFreqs[(size_t)i]);
                return vals[(size_t)i] + u * (vals[(size_t)i + 1] - vals[(size_t)i]);
            }
        }
        return vals[kNumBands - 1];
    }

    static float airAbsorptionM(float freq)
    {
        static constexpr std::array<float, kNumBands> kAirM = {
            0.00008f, 0.00018f, 0.00045f, 0.0010f, 0.0022f, 0.0058f, 0.018f, 0.055f
        };
        return interpolateBands(kAirM, freq);
    }

    static float clutterAbsorptionArea(const RoomScene& scene, float floorArea, float freq)
    {
        const float c = std::clamp(scene.clutterPct * 0.01f, 0.0f, 1.0f);
        if (c <= 0.001f) return 0.0f;
        const float clampedF = std::clamp(freq, 125.0f, 8000.0f);
        const float a = std::clamp(0.12f + 0.20f * std::log2(clampedF / 250.0f), 0.05f, 0.75f);
        return c * 0.50f * floorArea * a;
    }

    static float computePhysicalT60(const RoomScene& scene, float freq)
    {
        const float x = scene.dimX, y = scene.dimY, z = scene.dimZ;
        const float floorArea = x * y * (scene.shape == RoomShape::LShaped ? 0.811f : 1.0f);
        const std::array<float, 6> areas = { x * y, x * y, y * z, y * z, x * z, x * z };
        float aeq = 0.0f;
        float totalArea = 0.0f;
        for (int i = 0; i < 6; ++i)
        {
            const auto& sp = getMaterialSpec(scene.surfaces[(size_t)i]);
            aeq += areas[(size_t)i] * interpolateBands(sp.alpha, freq);
            totalArea += areas[(size_t)i];
        }
        for (const auto& obj : scene.objects)
        {
            const auto& osp = getObjectSpec(obj.type);
            const float alpha = interpolateBands(osp.alpha, freq);
            if (obj.wallMounted)
            {
                const auto& wsp = getMaterialSpec(scene.surfaces[(size_t)obj.wall]);
                const float wallAlpha = interpolateBands(wsp.alpha, freq);
                aeq += obj.w * obj.h * (alpha - wallAlpha);
            }
            else
            {
                aeq += 2.0f * (obj.w * obj.d + obj.w * obj.h + obj.d * obj.h) * alpha;
            }
        }
        aeq += clutterAbsorptionArea(scene, floorArea, freq);
        totalArea = std::max(1.0f, totalArea);
        const float abar = std::clamp(aeq / totalArea, 0.005f, 0.95f);
        const float vol = x * y * z * (scene.shape == RoomShape::LShaped ? 0.811f : 1.0f);
        const float airTerm = 4.0f * airAbsorptionM(freq) * vol;
        const float denom = -totalArea * std::log(1.0f - abar) + airTerm;
        const float t60 = 0.161f * vol / std::max(0.05f, denom);
        return std::clamp(t60, 0.08f, 12.0f);
    }

    static float computeT60(const RoomScene& scene, float freq)
    {
        const float phys = computePhysicalT60(scene, freq);
        if (!scene.manualDecay) return phys;
        const float phys1k = std::max(0.08f, computePhysicalT60(scene, 1000.0f));
        const float scale = std::clamp(scene.targetDecaySec, 0.15f, 8.0f) / phys1k;
        return std::clamp(phys * scale, 0.08f, 12.0f);
    }

    static std::vector<RoomMode> computeModes(const RoomScene& scene, const std::array<float, 3>& recPos)
    {
        const float c = 343.0f;
        const float maxD = std::max({ scene.dimX, scene.dimY, scene.dimZ });
        const int maxIdx = std::min(16, (int)std::ceil(scene.modeLimitHz * 2.0f * maxD / c) + 2);
        auto basis = [](int n, float pos, float L) -> float {
            return std::sqrt((n == 0 ? 1.0f : 2.0f) / L) * std::cos(3.14159265f * (float)n * pos / L);
        };
        std::vector<RoomMode> modes;
        for (int nx = 0; nx <= maxIdx; ++nx)
        {
            for (int ny = 0; ny <= maxIdx; ++ny)
            {
                for (int nz = 0; nz <= maxIdx; ++nz)
                {
                    if (nx == 0 && ny == 0 && nz == 0) continue;
                    const float fx = (float)nx / scene.dimX;
                    const float fy = (float)ny / scene.dimY;
                    const float fz = (float)nz / scene.dimZ;
                    const float f = 0.5f * c * std::sqrt(fx * fx + fy * fy + fz * fz);
                    if (f > scene.modeLimitHz) continue;
                    RoomMode m;
                    m.nx = nx; m.ny = ny; m.nz = nz;
                    m.frequencyHz = f;
                    m.residue = basis(nx, scene.srcX, scene.dimX) * basis(ny, scene.srcY, scene.dimY) * basis(nz, scene.srcZ, scene.dimZ)
                              * basis(nx, recPos[0], scene.dimX) * basis(ny, recPos[1], scene.dimY) * basis(nz, recPos[2], scene.dimZ);
                    m.t60Sec = computeT60(scene, f);
                    modes.push_back(m);
                }
            }
        }
        std::sort(modes.begin(), modes.end(), [](const RoomMode& a, const RoomMode& b) {
            return a.frequencyHz < b.frequencyHz;
        });
        return modes;
    }

    static AnalysisResult computeAnalysis(const RoomScene& rawScene)
    {
        RoomScene scene = rawScene;
        clampScene(scene);
        AnalysisResult res;
        const float c = 343.0f;
        res.volumeM3 = scene.dimX * scene.dimY * scene.dimZ * (scene.shape == RoomShape::LShaped ? 0.811f : 1.0f);
        const float dx = scene.srcX - scene.micX;
        const float dy = scene.srcY - scene.micY;
        const float dz = scene.srcZ - scene.micZ;
        res.directDistM = std::sqrt(dx * dx + dy * dy + dz * dz);
        res.directArrivalMs = (res.directDistM / c) * 1000.0f;
        for (int b = 0; b < kNumBands; ++b)
            res.t60Bands[(size_t)b] = computeT60(scene, kBandFreqs[(size_t)b]);
        res.t60At1k = computeT60(scene, 1000.0f);

        auto extPaths = calculatePathsInternal(scene, { scene.micX, scene.micY, scene.micZ });
        res.paths.reserve(extPaths.size());
        for (const auto& ep : extPaths) res.paths.push_back(ep.base);
        res.modes = computeModes(scene, { scene.micX, scene.micY, scene.micZ });
        return res;
    }

    void prepare(double sampleRate, int /*maxBlockSize*/)
    {
        sr = std::max(8000.0, sampleRate);
        const int histLen = (int)std::ceil(sr * 2.5) + 4096;
        for (int ch = 0; ch < 2; ++ch)
        {
            history[ch].assign((size_t)histLen, 0.0f);
            for (int slot = 0; slot < 2; ++slot)
            {
                erLowState[slot][ch] = 0.0f;
                erHighState[slot][ch] = 0.0f;
                erOutLpState[slot][ch] = 0.0f;
            }
            for (int m = 0; m < kMaxModes; ++m)
                modeState[ch][m] = { 0.0f, 0.0f };
        }
        writePos = 0;
        erFadeStep = 1.0f / std::max(1.0f, (float)(0.015 * sr)); // 15 ms clickless crossfade
        erFade = 1.0f;
        erActiveSlot = 0;
        hasAppliedScene = false;

        static constexpr std::array<int, kFdnLines> kBaseDelays48k = {
            863, 1019, 1187, 1361, 1543, 1733, 1931, 2137,
            2351, 2579, 2819, 3067, 3323, 3593, 3877, 4177
        };
        const double ratio = sr / 48000.0;
        for (int i = 0; i < kFdnLines; ++i)
        {
            fdnDelayLen[i] = std::max(64, (int)std::round((double)kBaseDelays48k[(size_t)i] * ratio));
            const int maxModPad = std::max(16, (int)std::ceil((double)fdnDelayLen[i] * 0.005) + 8);
            for (int ch = 0; ch < 2; ++ch)
            {
                fdnBuf[ch][i].assign((size_t)(fdnDelayLen[i] + maxModPad), 0.0f);
                fdnPos[ch][i] = 0;
                fdnBandState[ch][i].fill(0.0f);
            }
            lfoPhase[i] = (float)i * 0.39f;
            lfoInc[i] = (float)(2.0 * 3.14159265 * (0.21 + 0.025 * (double)i) / sr);
        }

        // Dense, flat-amplitude build-up FIR buffer (up to 50 ms)
        const int buMax = std::max(128, (int)std::ceil(0.050 * sr) + 16);
        for (int ch = 0; ch < 2; ++ch)
        {
            buBuf[ch].assign((size_t)buMax, 0.0f);
            buPos[ch] = 0;
        }

        static constexpr std::array<int, 2> kApDelays48kL = { 113, 337 };
        static constexpr std::array<int, 2> kApDelays48kR = { 149, 389 };
        for (int s = 0; s < 2; ++s)
        {
            apLen[0][s] = std::max(8, (int)std::round((double)kApDelays48kL[(size_t)s] * ratio));
            apLen[1][s] = std::max(8, (int)std::round((double)kApDelays48kR[(size_t)s] * ratio));
            for (int ch = 0; ch < 2; ++ch)
            {
                apBuf[ch][s].assign((size_t)apLen[ch][s], 0.0f);
                apPos[ch][s] = 0;
            }
        }

        // 5-band FDN crossover (180, 600, 1800, 5500 Hz) & ER crossover (300, 3500 Hz)
        static constexpr std::array<float, 4> kFdnCutoffs = { 180.0f, 600.0f, 1800.0f, 5500.0f };
        for (int b = 0; b < 4; ++b)
            fdnBandA[(size_t)b] = std::clamp((float)(1.0 - std::exp(-2.0 * 3.14159265 * (double)kFdnCutoffs[(size_t)b] / sr)), 0.002f, 0.92f);
        fdnLowA  = std::clamp((float)(1.0 - std::exp(-2.0 * 3.14159265 * 300.0 / sr)), 0.005f, 0.5f);
        fdnHighA = std::clamp((float)(1.0 - std::exp(-2.0 * 3.14159265 * 3500.0 / sr)), 0.05f, 0.90f);
        erAirLpA = std::clamp((float)(1.0 - std::exp(-2.0 * 3.14159265 * 14000.0 / sr)), 0.1f, 0.96f);

        applyScene(currentScene);
        hasAppliedScene = false;
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill(history[ch].begin(), history[ch].end(), 0.0f);
            for (int slot = 0; slot < 2; ++slot)
            {
                erLowState[slot][ch] = 0.0f;
                erHighState[slot][ch] = 0.0f;
                erOutLpState[slot][ch] = 0.0f;
            }
            for (int m = 0; m < kMaxModes; ++m)
                modeState[ch][m] = { 0.0f, 0.0f };
            for (int i = 0; i < kFdnLines; ++i)
            {
                std::fill(fdnBuf[ch][i].begin(), fdnBuf[ch][i].end(), 0.0f);
                fdnPos[ch][i] = 0;
                fdnBandState[ch][i].fill(0.0f);
            }
            std::fill(buBuf[ch].begin(), buBuf[ch].end(), 0.0f);
            buPos[ch] = 0;
            for (int s = 0; s < 2; ++s)
            {
                std::fill(apBuf[ch][s].begin(), apBuf[ch][s].end(), 0.0f);
                apPos[ch][s] = 0;
            }
        }
        writePos = 0;
    }

    void setScene(const RoomScene& s)
    {
        RoomScene clamped = s;
        clampScene(clamped);
        currentScene = clamped;
        applyScene(clamped);
    }

    void processStereo(float* left, float* right, int numSamples, bool isMonoInput = false)
    {
        if (numSamples <= 0 || history[0].empty()) return;
        const int histLen = (int)history[0].size();
        const float mix = std::clamp(currentScene.mixPct * 0.01f, 0.0f, 1.0f);
        const float outGain = std::pow(10.0f, std::clamp(currentScene.outputDb, -24.0f, 12.0f) / 20.0f);
        const float apGain = std::clamp(currentScene.diffusionPct * 0.01f, 0.0f, 1.0f) * 0.62f;
        const int preDelaySamples = std::clamp((int)std::round(currentScene.preDelayMs * 0.001 * sr), 0, histLen - 4);

        auto evalErSlot = [&](int slot, int ch) -> float {
            float sumLow = 0.0f, sumMid = 0.0f, sumHigh = 0.0f;
            const auto& tapList = erSlots[(size_t)slot].taps[(size_t)ch];
            const int count = erSlots[(size_t)slot].tapCount[(size_t)ch];
            for (int k = 0; k < count; ++k)
            {
                const auto& t = tapList[(size_t)k];
                const float d = t.delaySamples;
                const int i0 = (int)d;
                const float frac = d - (float)i0;
                int r0 = writePos - i0;
                if (r0 < 0) r0 += histLen;
                int r1 = r0 - 1;
                if (r1 < 0) r1 += histLen;
                const float s0 = (history[0][(size_t)r0] + history[1][(size_t)r0]) * 0.5f;
                const float s1 = (history[0][(size_t)r1] + history[1][(size_t)r1]) * 0.5f;
                const float val = s0 + frac * (s1 - s0);
                sumLow  += val * t.gainLow;
                sumMid  += val * t.gainMid;
                sumHigh += val * t.gainHigh;
            }
            // 3-band reconstruction: Low (<300Hz), Mid (300-3500Hz), High (>3500Hz)
            erLowState[slot][ch]  += fdnLowA  * (sumLow  - erLowState[slot][ch]);
            erHighState[slot][ch] += fdnHighA * (sumMid  - erHighState[slot][ch]);
            const float bandLow  = erLowState[slot][ch];
            const float bandMid  = erHighState[slot][ch] - erLowState[slot][ch] * 0.35f;
            const float bandHigh = sumHigh - erHighState[slot][ch] * 0.55f;
            const float combined = bandLow + bandMid + bandHigh * 0.85f;
            erOutLpState[slot][ch] += erAirLpA * (combined - erOutLpState[slot][ch]);
            return erOutLpState[slot][ch];
        };

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = std::clamp(left[i], -8.0f, 8.0f);
            const float inR = isMonoInput ? inL : std::clamp(right[i], -8.0f, 8.0f);

            history[0][(size_t)writePos] = inL;
            history[1][(size_t)writePos] = inR;

            float erSum[2] = { 0.0f, 0.0f };
            if (erFade >= 0.9999f)
            {
                erSum[0] = evalErSlot(erActiveSlot, 0);
                erSum[1] = evalErSlot(erActiveSlot, 1);
            }
            else
            {
                const int prevSlot = 1 - erActiveSlot;
                const float wNew = erFade;
                const float wOld = 1.0f - erFade;
                erSum[0] = evalErSlot(prevSlot, 0) * wOld + evalErSlot(erActiveSlot, 0) * wNew;
                erSum[1] = evalErSlot(prevSlot, 1) * wOld + evalErSlot(erActiveSlot, 1) * wNew;
                erFade = std::min(1.0f, erFade + erFadeStep);
            }

            // Low-frequency modal resonator bank (parallel subtle room resonance)
            float modalOut[2] = { 0.0f, 0.0f };
            int pdPos = writePos - preDelaySamples;
            if (pdPos < 0) pdPos += histLen;

            for (int ch = 0; ch < 2; ++ch)
            {
                const float mIn = history[ch][(size_t)pdPos];
                float mSum = 0.0f;
                for (int m = 0; m < activeModeCount; ++m)
                {
                    const auto& mc = modes[(size_t)m];
                    auto& ms = modeState[ch][(size_t)m];
                    const float y = mc.gain[ch] * mIn + mc.a1 * ms.y1 + mc.a2 * ms.y2;
                    ms.y2 = ms.y1;
                    ms.y1 = y;
                    mSum += y;
                }
                modalOut[ch] = std::clamp(mSum, -1.5f, 1.5f);
            }

            // Pre-delayed stereo feed -> dense build-up FIR -> 2-stage allpass -> 16-line 5-band Hadamard FDN
            float tailOut[2] = { 0.0f, 0.0f };
            for (int ch = 0; ch < 2; ++ch)
            {
                const float rawFeed = history[ch][(size_t)pdPos] * 0.22f + erSum[ch] * 0.30f;
                const int buSz = (int)buBuf[ch].size();
                buBuf[ch][(size_t)buPos[ch]] = rawFeed;
                float x = 0.0f;
                for (int bt = 0; bt < kBuTaps; ++bt)
                {
                    int bIdx = buPos[ch] - buTaps[(size_t)ch][(size_t)bt].delay;
                    if (bIdx < 0) bIdx += buSz;
                    x += buBuf[ch][(size_t)bIdx] * buTaps[(size_t)ch][(size_t)bt].weight;
                }
                buPos[ch] = (buPos[ch] + 1 >= buSz) ? 0 : (buPos[ch] + 1);

                for (int s = 0; s < 2; ++s)
                {
                    const int pos = apPos[ch][s];
                    const float bufOut = apBuf[ch][s][(size_t)pos];
                    const float apIn = x + apGain * bufOut;
                    apBuf[ch][s][(size_t)pos] = apIn;
                    x = bufOut - apGain * apIn;
                    apPos[ch][s] = (pos + 1 >= apLen[ch][s]) ? 0 : (pos + 1);
                }

                std::array<float, kFdnLines> readVals{};
                for (int l = 0; l < kFdnLines; ++l)
                {
                    const int bufSz = (int)fdnBuf[ch][l].size();
                    const float baseD = (float)fdnDelayLen[l];
                    const float modOffset = (baseD * 0.0022f) * std::sin(lfoPhase[l] + (float)ch * 1.57f);
                    const float readD = std::clamp(baseD + modOffset, 4.0f, (float)(bufSz - 3));
                    const int d0 = (int)readD;
                    const float frac = readD - (float)d0;
                    int idx0 = fdnPos[ch][l] - d0;
                    if (idx0 < 0) idx0 += bufSz;
                    int idx1 = idx0 - 1;
                    if (idx1 < 0) idx1 += bufSz;
                    const float raw = fdnBuf[ch][l][(size_t)idx0] + frac * (fdnBuf[ch][l][(size_t)idx1] - fdnBuf[ch][l][(size_t)idx0]);

                    // 5-band decay filter inside each FDN line
                    auto& bs = fdnBandState[ch][l];
                    bs[0] += fdnBandA[0] * (raw - bs[0]);
                    bs[1] += fdnBandA[1] * (raw - bs[1]);
                    bs[2] += fdnBandA[2] * (raw - bs[2]);
                    bs[3] += fdnBandA[3] * (raw - bs[3]);
                    const float damped = bs[0] * fdnBandGains[0][l]
                                       + (bs[1] - bs[0]) * fdnBandGains[1][l]
                                       + (bs[2] - bs[1]) * fdnBandGains[2][l]
                                       + (bs[3] - bs[2]) * fdnBandGains[3][l]
                                       + (raw   - bs[3]) * fdnBandGains[4][l];

                    readVals[(size_t)l] = damped;
                    const float signOut = ((l & 1) == 0) ? 1.0f : ((ch == 0) ? 1.0f : -1.0f);
                    tailOut[ch] += raw * signOut;
                }

                hadamard16(readVals);

                for (int l = 0; l < kFdnLines; ++l)
                {
                    const int bufSz = (int)fdnBuf[ch][l].size();
                    const int pos = fdnPos[ch][l];
                    const float injectSign = ((l & 2) == 0) ? 0.25f : -0.25f;
                    const float nextVal = readVals[(size_t)l] + x * injectSign;
                    fdnBuf[ch][l][(size_t)pos] = std::clamp(nextVal, -4.0f, 4.0f);
                    fdnPos[ch][l] = (pos + 1 >= bufSz) ? 0 : (pos + 1);
                }
                tailOut[ch] *= 0.11f;
            }

            // Mic-spacing-linked stereo correlation (IACC) shaping on late tail
            const float tailMid  = 0.5f * (tailOut[0] + tailOut[1]);
            const float tailSide = 0.5f * (tailOut[0] - tailOut[1]) * tailWidthGain;
            tailOut[0] = tailMid + tailSide;
            tailOut[1] = tailMid - tailSide;

            for (int l = 0; l < kFdnLines; ++l)
            {
                lfoPhase[l] += lfoInc[l];
                if (lfoPhase[l] > 6.2831853f) lfoPhase[l] -= 6.2831853f;
            }

            float wetL = erSum[0] * 0.65f + tailOut[0] + modalOut[0];
            float wetR = erSum[1] * 0.65f + tailOut[1] + modalOut[1];

            const float outL = (inL * (1.0f - mix) + wetL * mix) * outGain;
            const float outR = (inR * (1.0f - mix) + wetR * mix) * outGain;
            left[i] = std::isfinite(outL) ? outL : 0.0f;
            if (!isMonoInput) right[i] = std::isfinite(outR) ? outR : 0.0f;

            writePos = (writePos + 1 >= histLen) ? 0 : (writePos + 1);
        }
    }

    void renderIR(double sampleRate, double seconds, const RoomScene& scene, std::vector<float>& outL, std::vector<float>& outR)
    {
        Engine tmp;
        tmp.prepare(sampleRate, 512);
        RoomScene irScene = scene;
        irScene.mixPct = 100.0f;
        irScene.outputDb = 0.0f;
        tmp.setScene(irScene);

        const int totalSamples = std::max(1, (int)std::round(sampleRate * seconds));
        outL.assign((size_t)totalSamples, 0.0f);
        outR.assign((size_t)totalSamples, 0.0f);
        outL[0] = 1.0f;
        outR[0] = 1.0f;

        constexpr int kBlock = 512;
        for (int offset = 0; offset < totalSamples; offset += kBlock)
        {
            const int n = std::min(kBlock, totalSamples - offset);
            tmp.processStereo(outL.data() + offset, outR.data() + offset, n, false);
        }
    }

private:
    struct ExtPath
    {
        ReflectionPath base;
        float gainLow = 0.0f, gainMid = 0.0f, gainHigh = 0.0f;
    };

    struct Tap
    {
        float delaySamples = 1.0f;
        float gainLow = 0.0f, gainMid = 0.0f, gainHigh = 0.0f;
    };

    struct ErSlot
    {
        std::array<std::array<Tap, kMaxTaps>, 2> taps{};
        std::array<int, 2> tapCount = { 0, 0 };
    };

    struct ModeResonator
    {
        float a1 = 0.0f, a2 = 0.0f;
        std::array<float, 2> gain = { 0.0f, 0.0f };
    };
    struct ModeState { float y1 = 0.0f, y2 = 0.0f; };

    static void hadamard16(std::array<float, kFdnLines>& v)
    {
        for (int stride = 1; stride < kFdnLines; stride *= 2)
        {
            for (int base = 0; base < kFdnLines; base += 2 * stride)
            {
                for (int j = 0; j < stride; ++j)
                {
                    const float a = v[(size_t)(base + j)];
                    const float b = v[(size_t)(base + j + stride)];
                    v[(size_t)(base + j)] = a + b;
                    v[(size_t)(base + j + stride)] = a - b;
                }
            }
        }
        for (auto& x : v) x *= 0.25f;
    }

    static float imageCoord(float src, float len, int idx)
    {
        return (float)idx * len + ((idx & 1) == 0 ? src : (len - src));
    }

    static float directivityGain(const std::array<float, 3>& ray, float azDeg, float beamWidthDeg)
    {
        if (beamWidthDeg >= 359.5f) return 1.0f;
        const float horiz = std::hypot(ray[0], ray[1]);
        if (horiz < 1e-6f) return 1.0f;
        const float rayAz = std::atan2(ray[0], ray[1]) * 180.0f / 3.14159265f;
        float delta = std::fmod(rayAz - azDeg + 540.0f, 360.0f) - 180.0f;
        const float halfW = std::max(5.0f, beamWidthDeg * 0.5f);
        const float ratio = delta / halfW;
        return std::pow(2.0f, -(ratio * ratio));
    }

    static float foldCoord(float val, float len)
    {
        const float cell = std::floor(val / len);
        const float frac = val / len - cell;
        return (((int)cell & 1) == 0 ? frac : (1.0f - frac)) * len;
    }

    static std::array<float, 3> foldPoint(const std::array<float, 3>& img, const std::array<float, 3>& rec, float t, const std::array<float, 3>& dims)
    {
        return {
            foldCoord(img[0] + (rec[0] - img[0]) * t, dims[0]),
            foldCoord(img[1] + (rec[1] - img[1]) * t, dims[1]),
            foldCoord(img[2] + (rec[2] - img[2]) * t, dims[2])
        };
    }

    static bool segmentHitsObject(std::array<float, 3> a, std::array<float, 3> b, const RoomObject& o)
    {
        const float ang = -o.rotationDeg * 3.14159265f / 180.0f;
        const float cs = std::cos(ang), sn = std::sin(ang);
        auto local = [&](std::array<float, 3> p) -> std::array<float, 3> {
            const float dx = p[0] - o.x, dy = p[1] - o.y;
            return { dx * cs - dy * sn + o.x, dx * sn + dy * cs + o.y, p[2] };
        };
        a = local(a); b = local(b);
        const std::array<float, 3> mn = { o.x - o.w * 0.5f, o.y - o.d * 0.5f, o.z };
        const std::array<float, 3> mx = { o.x + o.w * 0.5f, o.y + o.d * 0.5f, o.z + o.h };
        float lo = 0.0f, hi = 1.0f;
        for (int axis = 0; axis < 3; ++axis)
        {
            const float delta = b[(size_t)axis] - a[(size_t)axis];
            if (std::abs(delta) < 1e-6f)
            {
                if (a[(size_t)axis] < mn[(size_t)axis] || a[(size_t)axis] > mx[(size_t)axis]) return false;
                continue;
            }
            float t0 = (mn[(size_t)axis] - a[(size_t)axis]) / delta;
            float t1 = (mx[(size_t)axis] - a[(size_t)axis]) / delta;
            if (t0 > t1) std::swap(t0, t1);
            lo = std::max(lo, t0);
            hi = std::min(hi, t1);
            if (lo > hi) return false;
        }
        return hi > 1e-4f && lo < 1.0f - 1e-4f;
    }

    static bool pathCrossesNotch(const std::array<float, 3>& img, const std::array<float, 3>& rec, const std::array<float, 3>& dims)
    {
        const float cutX = dims[0] * 0.54f, cutY = dims[1] * 0.59f;
        for (int s = 1; s < 16; ++s)
        {
            const float t = (float)s / 16.0f;
            const auto p = foldPoint(img, rec, t, dims);
            if (p[0] > cutX && p[1] > cutY) return true;
        }
        return false;
    }

    static std::vector<ExtPath> calculatePathsInternal(const RoomScene& scene, const std::array<float, 3>& r)
    {
        const std::array<float, 3> d = { scene.dimX, scene.dimY, scene.dimZ };
        const std::array<float, 3> s = { scene.srcX, scene.srcY, scene.srcZ };
        const float speed = 343.0f;
        const float direct = std::max(0.25f, std::sqrt((s[0]-r[0])*(s[0]-r[0]) + (s[1]-r[1])*(s[1]-r[1]) + (s[2]-r[2])*(s[2]-r[2])));
        const int maxOrder = std::clamp(scene.reflectionOrder, 1, 4);
        const float clutter = std::clamp(scene.clutterPct * 0.01f, 0.0f, 1.0f);

        std::vector<ExtPath> events;
        events.reserve(256);

        struct Crossing { float t; SurfaceId surf; };
        std::vector<Crossing> crosses;
        crosses.reserve(8);

        for (int ix = -maxOrder; ix <= maxOrder; ++ix)
        {
            for (int iy = -maxOrder; iy <= maxOrder; ++iy)
            {
                for (int iz = -maxOrder; iz <= maxOrder; ++iz)
                {
                    const int order = std::abs(ix) + std::abs(iy) + std::abs(iz);
                    if (order > maxOrder) continue;

                    const std::array<float, 3> img = { imageCoord(s[0], d[0], ix), imageCoord(s[1], d[1], iy), imageCoord(s[2], d[2], iz) };
                    const float len = std::max(0.25f, std::sqrt((img[0]-r[0])*(img[0]-r[0]) + (img[1]-r[1])*(img[1]-r[1]) + (img[2]-r[2])*(img[2]-r[2])));

                    crosses.clear();
                    const std::array<std::pair<SurfaceId, SurfaceId>, 3> axisSurf = {{
                        { SurfaceId::West, SurfaceId::East },
                        { SurfaceId::South, SurfaceId::North },
                        { SurfaceId::Floor, SurfaceId::Ceiling }
                    }};
                    for (int axis = 0; axis < 3; ++axis)
                    {
                        const float a = img[(size_t)axis], b = r[(size_t)axis];
                        if (std::abs(b - a) < 1e-6f) continue;
                        const int first = (int)std::floor(std::min(a, b) / d[(size_t)axis]) + 1;
                        const int last  = (int)std::ceil(std::max(a, b) / d[(size_t)axis]) - 1;
                        for (int k = first; k <= last; ++k)
                        {
                            const float t = ((float)k * d[(size_t)axis] - a) / (b - a);
                            if (t > 1e-5f && t < 1.0f - 1e-5f)
                            {
                                const SurfaceId surf = ((k & 1) == 0) ? axisSurf[(size_t)axis].first : axisSurf[(size_t)axis].second;
                                crosses.push_back({ t, surf });
                            }
                        }
                    }
                    if ((int)crosses.size() != order) continue;
                    std::sort(crosses.begin(), crosses.end(), [](const Crossing& a, const Crossing& b) { return a.t > b.t; });

                    float baseGain = std::min(1.0f, direct / len);
                    const float px = (std::abs(ix) % 2 == 0) ? 1.0f : -1.0f;
                    const float py = (std::abs(iy) % 2 == 0) ? 1.0f : -1.0f;
                    const float pz = (std::abs(iz) % 2 == 0) ? 1.0f : -1.0f;
                    const std::array<float, 3> launch = { (r[0]-img[0])*px, (r[1]-img[1])*py, (r[2]-img[2])*pz };
                    const std::array<float, 3> arrival = { img[0]-r[0], img[1]-r[1], img[2]-r[2] };
                    baseGain *= directivityGain(launch, scene.srcAzimuthDeg, scene.srcBeamWidthDeg);
                    baseGain *= directivityGain(arrival, scene.micAzimuthDeg, scene.micBeamWidthDeg);

                    float gLow = baseGain, gMid = baseGain, gHigh = baseGain;

                    ExtPath ep;
                    ep.base.order = order;
                    ep.base.lengthMeters = len;
                    ep.base.timeSec = len / speed + (order > 0 ? scene.preDelayMs * 0.001f : 0.0f);
                    ep.base.imagePos = img;
                    ep.base.numSurfaces = std::min(4, (int)crosses.size());

                    for (int ci = 0; ci < (int)crosses.size(); ++ci)
                    {
                        const auto surf = crosses[(size_t)ci].surf;
                        if (ci < 4) ep.base.surfaces[(size_t)ci] = surf;
                        const auto& sp = getMaterialSpec(scene.surfaces[(size_t)surf]);
                        // Band indices: 1=250Hz(Low), 3=1kHz(Mid), 5=4kHz(High)
                        float aL = sp.alpha[1], aM = sp.alpha[3], aH = sp.alpha[5];
                        float sL = sp.scatter[1], sM = sp.scatter[3], sH = sp.scatter[5];
                        bool opening = false;

                        if (!scene.objects.empty())
                        {
                            const auto hp = foldPoint(img, r, crosses[(size_t)ci].t, d);
                            for (const auto& obj : scene.objects)
                            {
                                if (!obj.wallMounted || obj.wall != surf) continue;
                                const float tol = 0.08f;
                                if (hp[2] >= obj.z - tol && hp[2] <= obj.z + obj.h + tol)
                                {
                                    const bool hitPlane = (surf == SurfaceId::North || surf == SurfaceId::South)
                                        ? (std::abs(hp[0] - obj.x) <= obj.w * 0.5f + tol)
                                        : (std::abs(hp[1] - obj.y) <= obj.d * 0.5f + tol);
                                    if (hitPlane)
                                    {
                                        const auto& osp = getObjectSpec(obj.type);
                                        aL = osp.alpha[1]; aM = osp.alpha[3]; aH = osp.alpha[5];
                                        sL = osp.scatter[1]; sM = osp.scatter[3]; sH = osp.scatter[5];
                                        opening = osp.isOpening;
                                        break;
                                    }
                                }
                            }
                        }

                        gLow  *= std::sqrt(std::max(0.0f, 1.0f - aL) * std::max(0.0f, 1.0f - sL));
                        gMid  *= std::sqrt(std::max(0.0f, 1.0f - aM) * std::max(0.0f, 1.0f - sM));
                        gHigh *= std::sqrt(std::max(0.0f, 1.0f - aH) * std::max(0.0f, 1.0f - sH));
                        if (opening) { gLow *= 0.04f; gMid *= 0.04f; gHigh *= 0.04f; }
                    }

                    // Furniture blocking (3-band)
                    if (!scene.objects.empty())
                    {
                        std::vector<float> breaks;
                        breaks.reserve(crosses.size() + 2);
                        breaks.push_back(0.0f);
                        for (const auto& cr : crosses) breaks.push_back(cr.t);
                        breaks.push_back(1.0f);
                        std::sort(breaks.begin(), breaks.end());

                        for (const auto& obj : scene.objects)
                        {
                            bool blocked = false;
                            for (size_t bi = 0; bi + 1 < breaks.size(); ++bi)
                            {
                                if (segmentHitsObject(foldPoint(img, r, breaks[bi], d), foldPoint(img, r, breaks[bi + 1], d), obj))
                                {
                                    blocked = true; break;
                                }
                            }
                            if (blocked)
                            {
                                const auto& osp = getObjectSpec(obj.type);
                                gLow  *= 0.15f + 0.35f * std::sqrt(std::max(0.0f, 1.0f - osp.alpha[1]) * std::max(0.0f, 1.0f - osp.scatter[1]));
                                gMid  *= 0.10f + 0.22f * std::sqrt(std::max(0.0f, 1.0f - osp.alpha[3]) * std::max(0.0f, 1.0f - osp.scatter[3]));
                                gHigh *= 0.06f + 0.15f * std::sqrt(std::max(0.0f, 1.0f - osp.alpha[5]) * std::max(0.0f, 1.0f - osp.scatter[5]));
                            }
                        }
                    }

                    // Spatial clutter density attenuation
                    float pathDens = 1.0f;
                    if (clutter > 0.005f)
                    {
                        float dSum = 0.0f;
                        for (int sp = 1; sp <= 6; ++sp)
                        {
                            const auto fp = foldPoint(img, r, (float)sp / 7.0f, d);
                            dSum += localDensityFactor(scene, fp[0] / d[0], fp[1] / d[1]);
                        }
                        pathDens = dSum / 6.0f;
                        gLow  *= std::clamp(1.0f - 0.10f * clutter * pathDens, 0.45f, 1.0f);
                        gMid  *= std::clamp(1.0f - 0.25f * clutter * pathDens, 0.28f, 1.0f);
                        gHigh *= std::clamp(1.0f - 0.42f * clutter * pathDens, 0.15f, 1.0f);
                    }

                    if (scene.shape == RoomShape::LShaped && pathCrossesNotch(img, r, d))
                    {
                        gLow *= 0.02f; gMid *= 0.02f; gHigh *= 0.02f;
                    }

                    // Air absorption on High band
                    gHigh *= std::exp(-len / 180.0f);

                    ep.gainLow = gLow; ep.gainMid = gMid; ep.gainHigh = gHigh;
                    ep.base.gain = 0.25f * gLow + 0.50f * gMid + 0.25f * gHigh;
                    events.push_back(ep);
                }
            }
        }

        // Clutter scattering
        if (clutter > 0.005f && !events.empty())
        {
            const uint32_t seedBase = (uint32_t)std::max(1, scene.clutterSeed) * 1103515245U;
            const size_t n0 = events.size();
            std::vector<ExtPath> kids;
            kids.reserve(n0);

            for (size_t i = 0; i < n0; ++i)
            {
                auto& ep = events[i];
                if (ep.base.order == 0) continue;
                const float tMs = ep.base.timeSec * 1000.0f;
                const float s = clutter * 0.55f * std::min(1.0f, (tMs + 4.0f) / 40.0f);
                const float jtMs = clutter * (0.25f + 0.025f * tMs) * hashSigned(seedBase + (uint32_t)i * 3U + 1U);
                const float keep = std::sqrt(std::max(0.05f, 1.0f - s));
                const float gL0 = ep.gainLow, gM0 = ep.gainMid, gH0 = ep.gainHigh;

                ep.base.timeSec = std::max(0.0005f, ep.base.timeSec + jtMs * 0.001f);
                ep.gainLow  = gL0 * keep;
                ep.gainMid  = gM0 * keep;
                ep.gainHigh = gH0 * keep;
                ep.base.gain = 0.25f * ep.gainLow + 0.50f * ep.gainMid + 0.25f * ep.gainHigh;

                if (s > 0.02f && events.size() + kids.size() < (size_t)kMaxTaps)
                {
                    const float h = hashSigned(seedBase + (uint32_t)i * 7U + 13U);
                    ExtPath kid = ep;
                    kid.base.timeSec = ep.base.timeSec + (0.7f + (1.2f + 0.05f * tMs) * (h * 0.5f + 0.5f)) * 0.001f;
                    const float ks = std::sqrt(s * 0.5f) * 0.7f;
                    kid.gainLow  = gL0 * ks;
                    kid.gainMid  = gM0 * ks;
                    kid.gainHigh = gH0 * ks * 0.7f;
                    kid.base.gain = 0.25f * kid.gainLow + 0.50f * kid.gainMid + 0.25f * kid.gainHigh;
                    kids.push_back(kid);
                }
            }
            for (const auto& k : kids)
            {
                if (events.size() >= (size_t)kMaxTaps) break;
                events.push_back(k);
            }
        }

        std::sort(events.begin(), events.end(), [](const ExtPath& a, const ExtPath& b) {
            return a.base.timeSec < b.base.timeSec;
        });
        return events;
    }

    void applyScene(const RoomScene& scene)
    {
        if (sr <= 0.0) return;
        const int histLen = history[0].empty() ? 48000 : (int)history[0].size();
        const float halfSpace = scene.micStereoEnabled ? scene.micSpacing * 0.5f : 0.0f;
        const float azRad = scene.micAzimuthDeg * 3.14159265f / 180.0f;
        const float rx = std::cos(azRad) * halfSpace;
        const float ry = -std::sin(azRad) * halfSpace;

        const std::array<std::array<float, 3>, 2> recPos = {{
            { std::clamp(scene.micX - rx, 0.15f, scene.dimX - 0.15f), std::clamp(scene.micY - ry, 0.15f, scene.dimY - 0.15f), scene.micZ },
            { std::clamp(scene.micX + rx, 0.15f, scene.dimX - 0.15f), std::clamp(scene.micY + ry, 0.15f, scene.dimY - 0.15f), scene.micZ }
        }};

        // Write into active slot on first apply (no crossfade from empty), otherwise crossfade 15ms
        const int targetSlot = !hasAppliedScene ? erActiveSlot : ((erFade < 0.9999f) ? erActiveSlot : (1 - erActiveSlot));
        for (int ch = 0; ch < 2; ++ch)
        {
            auto paths = calculatePathsInternal(scene, recPos[(size_t)ch]);
            int cnt = 0;
            for (const auto& ep : paths)
            {
                if (ep.base.order == 0) continue;
                if (cnt >= kMaxTaps) break;
                const float dSamp = std::clamp(ep.base.timeSec * (float)sr, 1.0f, (float)(histLen - 3));
                erSlots[(size_t)targetSlot].taps[(size_t)ch][(size_t)cnt] = {
                    dSamp,
                    std::clamp(ep.gainLow,  0.0f, 1.0f),
                    std::clamp(ep.gainMid,  0.0f, 1.0f),
                    std::clamp(ep.gainHigh, 0.0f, 1.0f)
                };
                ++cnt;
            }
            erSlots[(size_t)targetSlot].tapCount[(size_t)ch] = cnt;
        }
        if (!hasAppliedScene)
        {
            hasAppliedScene = true;
            erFade = 1.0f;
        }
        else if (targetSlot != erActiveSlot)
        {
            erActiveSlot = targetSlot;
            erFade = 0.0f;
        }

        // Top 16 low-frequency modal resonators
        auto modesL = computeModes(scene, recPos[0]);
        auto modesR = computeModes(scene, recPos[1]);
        struct ModePair { float f, resL, resR, t60, score; };
        std::vector<ModePair> mp;
        const size_t nModes = std::min(modesL.size(), modesR.size());
        mp.reserve(nModes);
        for (size_t i = 0; i < nModes; ++i)
        {
            const float sc = std::abs(modesL[i].residue) + std::abs(modesR[i].residue);
            mp.push_back({ modesL[i].frequencyHz, modesL[i].residue, modesR[i].residue, modesL[i].t60Sec, sc });
        }
        std::sort(mp.begin(), mp.end(), [](const ModePair& a, const ModePair& b) { return a.score > b.score; });
        const int keep = std::min(kMaxModes, (int)mp.size());
        activeModeCount = keep;
        const float pi = 3.14159265f;
        for (int i = 0; i < keep; ++i)
        {
            const auto& m = mp[(size_t)i];
            const float fClamped = std::clamp(m.f, 20.0f, (float)(sr * 0.40));
            const float r = std::clamp((float)std::exp(-6.907755 / (sr * (double)std::max(0.08f, m.t60))), 0.5f, 0.9992f);
            const float w = 2.0f * pi * fClamped / (float)sr;
            modes[(size_t)i].a1 = 2.0f * r * std::cos(w);
            modes[(size_t)i].a2 = -(r * r);
            // Scale by (1 - r) so peak gain stays strictly bounded regardless of T60
            const float norm = (1.0f - r) * 0.22f;
            modes[(size_t)i].gain[0] = std::clamp(m.resL * norm, -0.08f, 0.08f);
            modes[(size_t)i].gain[1] = std::clamp(m.resR * norm, -0.08f, 0.08f);
        }

        static constexpr std::array<float, 5> kFdnBandFreqs = { 125.0f, 400.0f, 1000.0f, 3500.0f, 10000.0f };
        for (int b = 0; b < 5; ++b)
        {
            const float t60 = computeT60(scene, kFdnBandFreqs[(size_t)b]);
            for (int l = 0; l < kFdnLines; ++l)
            {
                const float sec = (float)fdnDelayLen[l] / (float)sr;
                fdnBandGains[(size_t)b][(size_t)l] = std::clamp(std::pow(10.0f, -3.0f * sec / std::max(0.08f, t60)), 0.02f, 0.994f);
            }
        }

        // Dense, flat-amplitude build-up FIR (12-36 ms scaled by room size)
        const float buMs = std::clamp(10.0f + (scene.dimX + scene.dimY) * 0.65f, 12.0f, 38.0f);
        const int buMax = (int)buBuf[0].size() - 2;
        const float amp = 1.0f / std::sqrt((float)kBuTaps);
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int bt = 0; bt < kBuTaps; ++bt)
            {
                const float tFrac = (float)bt / (float)(kBuTaps - 1);
                const float jitter = 0.04f * hashSigned((uint32_t)(ch * 31 + bt * 7 + 19));
                const float ms = std::max(0.5f, buMs * (tFrac + jitter));
                buTaps[(size_t)ch][(size_t)bt].delay = std::clamp((int)std::round(ms * 0.001f * (float)sr), 1, buMax);
                const float sign = ((bt + ch) % 2 == 0) ? 1.0f : -1.0f;
                buTaps[(size_t)ch][(size_t)bt].weight = amp * sign;
            }
        }

        // Stereo correlation (IACC) width from micStereo & micSpacing
        tailWidthGain = scene.micStereoEnabled
            ? std::clamp(0.45f + 0.90f * ((scene.micSpacing - 0.05f) / 0.95f), 0.45f, 1.35f)
            : 0.20f;
    }

    double sr = 48000.0;
    RoomScene currentScene;
    std::array<std::vector<float>, 2> history;
    int writePos = 0;

    std::array<ErSlot, 2> erSlots{};
    int erActiveSlot = 0;
    bool hasAppliedScene = false;
    float erFade = 1.0f, erFadeStep = 0.001f;
    std::array<std::array<float, 2>, 2> erLowState{}, erHighState{}, erOutLpState{};
    float erAirLpA = 0.7f;

    std::array<ModeResonator, kMaxModes> modes{};
    std::array<std::array<ModeState, kMaxModes>, 2> modeState{};
    int activeModeCount = 0;

    static constexpr int kBuTaps = 12;
    struct BuTap { int delay = 1; float weight = 0.0f; };

    std::array<int, kFdnLines> fdnDelayLen{};
    std::array<std::array<float, kFdnLines>, 5> fdnBandGains{};
    std::array<std::array<std::vector<float>, kFdnLines>, 2> fdnBuf;
    std::array<std::array<int, kFdnLines>, 2> fdnPos{};
    std::array<std::array<std::array<float, 4>, kFdnLines>, 2> fdnBandState{};
    std::array<float, 4> fdnBandA{};
    float fdnLowA = 0.04f, fdnHighA = 0.4f;
    std::array<float, kFdnLines> lfoPhase{}, lfoInc{};

    std::array<std::vector<float>, 2> buBuf;
    std::array<int, 2> buPos{};
    std::array<std::array<BuTap, kBuTaps>, 2> buTaps{};
    float tailWidthGain = 0.65f;

    std::array<std::array<std::vector<float>, 2>, 2> apBuf;
    std::array<std::array<int, 2>, 2> apLen{}, apPos{};
};

} // namespace roomspace
