#include "../Source/RoomEngine.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

using namespace roomspace;

static float rms(const std::vector<float>& v, size_t start, size_t end)
{
    double s = 0.0;
    for (size_t i = start; i < end; ++i) s += (double)v[i] * (double)v[i];
    return (float)std::sqrt(s / (double)std::max<size_t>(1, end - start));
}

int main()
{
    // 1. Silence test
    {
        Engine eng;
        eng.prepare(48000.0, 512);
        auto s = makePresetScene(RoomPreset::LivingRoom);
        s.clutterPct = 60.0f;
        s.diffusionPct = 90.0f;
        s.preDelayMs = 35.0f;
        eng.setScene(s);
        std::vector<float> l(4096, 0.0f), r(4096, 0.0f);
        eng.processStereo(l.data(), r.data(), 4096, false);
        for (size_t i = 0; i < l.size(); ++i)
        {
            assert(std::isfinite(l[i]) && std::isfinite(r[i]));
            assert(std::abs(l[i]) < 1e-7f && std::abs(r[i]) < 1e-7f);
        }
        std::cout << "[PASS] Silence test\n";
    }

    // 2. Impulse decay & anti-runaway test across all presets, clutter levels, and sample rates
    const double rates[] = { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 };
    for (double sr : rates)
    {
        for (int pi = 0; pi < (int)RoomPreset::Count; ++pi)
        {
            auto scene = makePresetScene((RoomPreset)pi);
            scene.mixPct = 100.0f;
            scene.reflectionOrder = 4;
            scene.clutterPct = (pi % 2 == 0) ? 0.0f : 80.0f;
            scene.diffusionPct = (pi % 2 == 0) ? 40.0f : 95.0f;
            scene.preDelayMs = (pi % 3 == 0) ? 25.0f : 0.0f;

            Engine eng;
            std::vector<float> irL, irR;
            eng.renderIR(sr, 2.5, scene, irL, irR);

            float peak = 0.0f;
            for (size_t i = 0; i < irL.size(); ++i)
            {
                assert(std::isfinite(irL[i]) && std::isfinite(irR[i]));
                peak = std::max(peak, std::max(std::abs(irL[i]), std::abs(irR[i])));
            }
            assert(peak > 0.01f && peak < 3.0f);

            const size_t n = irL.size();
            const float headRms = rms(irL, 0, n / 5);
            const float tailRms = rms(irL, n - n / 10, n);
            assert(tailRms < headRms * 0.6f);
        }
    }
    std::cout << "[PASS] Impulse & decay test (all presets x 5 sample rates x clutter)\n";

    // 3. Clutter & density distribution physical behavior check
    {
        RoomScene clean = makePresetScene(RoomPreset::Custom);
        clean.clutterPct = 0.0f;
        auto aClean = Engine::computeAnalysis(clean);

        RoomScene cluttered = clean;
        cluttered.clutterPct = 80.0f;
        cluttered.clutterSeed = 4;
        cluttered.biasX = -80.0f;
        cluttered.wallCenter = 70.0f;
        auto aClut = Engine::computeAnalysis(cluttered);

        assert(aClut.t60At1k < aClean.t60At1k);
        assert(aClut.paths.size() >= aClean.paths.size());
        auto dots = generateClutterDots(cluttered);
        assert(!dots.empty());
        float sumNx = 0.0f;
        for (const auto& d : dots) sumNx += d.nx;
        assert(sumNx / (float)dots.size() < 0.45f); // West bias (-80%) shifts dots left
        std::cout << "[PASS] Clutter & density distribution (clean T60=" << aClean.t60At1k
                  << "s -> clutter T60=" << aClut.t60At1k << "s, paths " << aClean.paths.size()
                  << "->" << aClut.paths.size() << ", dots=" << dots.size() << ")\n";
    }

    // 4. Extreme parameter sweep
    {
        Engine eng;
        eng.prepare(48000.0, 256);
        RoomScene s;
        for (int step = 0; step < 24; ++step)
        {
            s.dimX = step % 2 == 0 ? 2.0f : 30.0f;
            s.dimY = step % 2 == 0 ? 2.0f : 40.0f;
            s.dimZ = step % 2 == 0 ? 2.0f : 12.0f;
            s.shape = (step % 3 == 0) ? RoomShape::LShaped : RoomShape::Rect;
            s.reflectionOrder = (step % 4) + 1;
            s.srcX = 0.2f; s.srcY = 0.2f; s.micX = s.dimX - 0.2f; s.micY = s.dimY - 0.2f;
            s.srcBeamWidthDeg = (step % 2 == 0) ? 45.0f : 360.0f;
            s.micBeamWidthDeg = (step % 2 == 0) ? 60.0f : 360.0f;
            s.clutterPct = (float)((step * 17) % 101);
            s.clutterSeed = (step % 16) + 1;
            s.biasX = (step % 2 == 0) ? -100.0f : 100.0f;
            s.biasY = (step % 3 == 0) ? -100.0f : 100.0f;
            s.wallCenter = (step % 4 == 0) ? -100.0f : 100.0f;
            s.preDelayMs = (step % 2 == 0) ? 0.0f : 100.0f;
            s.diffusionPct = (step % 2 == 0) ? 0.0f : 100.0f;
            s.mixPct = (float)((step * 5) % 101);
            eng.setScene(s);

            std::vector<float> l(512, 0.0f), r(512, 0.0f);
            l[0] = 0.5f; r[0] = 0.5f;
            eng.processStereo(l.data(), r.data(), 512, false);
            for (int i = 0; i < 512; ++i)
            {
                assert(std::isfinite(l[i]) && std::isfinite(r[i]));
                assert(std::abs(l[i]) < 4.0f && std::abs(r[i]) < 4.0f);
            }
        }
        std::cout << "[PASS] Extreme parameter sweep\n";
    }

    // 5. Stereo spacing / IACC width check
    {
        Engine eNarrow, eWide;
        auto sNarrow = makePresetScene(RoomPreset::LivingRoom);
        sNarrow.micStereoEnabled = false;
        auto sWide = sNarrow;
        sWide.micStereoEnabled = true;
        sWide.micSpacing = 0.85f;

        std::vector<float> lN, rN, lW, rW;
        eNarrow.renderIR(48000.0, 1.0, sNarrow, lN, rN);
        eWide.renderIR(48000.0, 1.0, sWide, lW, rW);

        double sideN = 0.0, sideW = 0.0;
        for (size_t i = 0; i < lN.size(); ++i)
        {
            const double dN = (double)lN[i] - (double)rN[i];
            const double dW = (double)lW[i] - (double)rW[i];
            sideN += dN * dN;
            sideW += dW * dW;
        }
        assert(sideW > sideN * 1.5);
        std::cout << "[PASS] Stereo spacing / IACC width check\n";
    }

    // 6. Default S/M orientation (S top, M bottom) & manual decay time override
    {
        RoomScene def;
        assert(def.srcY > def.micY);
        def.manualDecay = true;
        def.targetDecaySec = 3.2f;
        const float eff1k = Engine::computeT60(def, 1000.0f);
        assert(std::abs(eff1k - 3.2f) < 0.01f);

        Engine eng;
        std::vector<float> irL, irR;
        eng.renderIR(48000.0, 2.5, def, irL, irR);
        for (float v : irL) assert(std::isfinite(v) && std::abs(v) < 3.0f);
        std::cout << "[PASS] Default orientation & manual decay override (T60@1k=" << eff1k << "s)\n";
    }

    return 0;
}
