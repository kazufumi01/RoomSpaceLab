#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "RoomEngine.h"

class AnalysisViewComponent final : public juce::Component
{
public:
    void setAnalysis(const roomspace::Engine::AnalysisResult& res, float limitHz)
    {
        analysis = res;
        modeLimitHz = limitHz;
        repaint();
    }

    void setJapanese(bool ja) { japanese = ja; repaint(); }

    void paint(juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.fillAll(juce::Colour(0xff10171c));
        const float w = (b.getWidth() - 16.0f) / 3.0f;
        const float h = b.getHeight();
        drawCard(g, { 0.0f, 0.0f, w, h }, japanese ? juce::String::fromUTF8("インパルス応答 (ETC)") : juce::String("IMPULSE RESPONSE (ETC)"),
                 [this](juce::Graphics& cg, juce::Rectangle<float> r) { drawEtc(cg, r); });
        drawCard(g, { w + 8.0f, 0.0f, w, h }, japanese ? juce::String::fromUTF8("室内モード") : juce::String("ROOM MODES"),
                 [this](juce::Graphics& cg, juce::Rectangle<float> r) { drawModes(cg, r); });
        drawCard(g, { (w + 8.0f) * 2.0f, 0.0f, w, h }, japanese ? juce::String::fromUTF8("残響時間推定 (T60)") : juce::String("DECAY ESTIMATE (T60)"),
                 [this](juce::Graphics& cg, juce::Rectangle<float> r) { drawDecay(cg, r); });
    }

private:
    template <typename Fn>
    void drawCard(juce::Graphics& g, juce::Rectangle<float> box, const juce::String& title, Fn&& fn)
    {
        g.setColour(juce::Colour(0xff151f25));
        g.fillRoundedRectangle(box, 4.0f);
        g.setColour(juce::Colour(0xff25343d));
        g.drawRoundedRectangle(box, 4.0f, 1.0f);
        g.setColour(juce::Colour(0xff8fa3ad));
        g.setFont(juce::FontOptions("Hiragino Sans", 10.5f, juce::Font::plain));
        g.drawText(title, box.removeFromTop(20.0f).reduced(8.0f, 2.0f), juce::Justification::centredLeft);
        fn(g, box.reduced(6.0f, 4.0f));
    }

    void drawEtc(juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float l = r.getX() + 26, right = r.getRight() - 6, t = r.getY() + 4, b = r.getBottom() - 16;
        g.setColour(juce::Colour(0xff24323a));
        g.drawRect(l, t, right - l, b - t, 1.0f);
        g.setColour(juce::Colour(0xff6b7d87));
        g.setFont(9.0f);
        g.drawText("0", (int)l - 4, (int)b + 2, 16, 12, juce::Justification::left);
        g.drawText("500 ms", (int)right - 36, (int)b + 2, 38, 12, juce::Justification::right);
        g.drawText("0dB", (int)r.getX(), (int)t - 2, 24, 12, juce::Justification::right);
        g.drawText("-60", (int)r.getX(), (int)b - 10, 24, 12, juce::Justification::right);

        constexpr int kBins = 80;
        std::array<float, kBins> energies{};
        float peak = 1e-10f;
        for (const auto& p : analysis.paths)
        {
            const float ms = p.timeSec * 1000.0f;
            if (ms > 500.0f) continue;
            const int ix = juce::jlimit(0, kBins - 1, (int)(ms / 500.0f * (float)kBins));
            energies[(size_t)ix] += p.gain * p.gain;
            peak = std::max(peak, energies[(size_t)ix]);
        }
        g.setColour(juce::Colour(0xff9ddcc8));
        for (int i = 0; i < kBins; ++i)
        {
            if (energies[(size_t)i] <= 0.0f) continue;
            const float x = l + ((float)i + 0.5f) / (float)kBins * (right - l);
            const float db = 10.0f * std::log10(std::max(energies[(size_t)i] / peak, 1e-6f));
            const float y = b - (db + 60.0f) / 60.0f * (b - t);
            g.drawLine(x, b, x, y, 1.4f);
        }
    }

    void drawModes(juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float l = r.getX() + 10, right = r.getRight() - 6, t = r.getY() + 4, b = r.getBottom() - 16;
        g.setColour(juce::Colour(0xff24323a));
        g.drawRect(l, t, right - l, b - t, 1.0f);
        g.setColour(juce::Colour(0xff6b7d87));
        g.setFont(9.0f);
        g.drawText("31 Hz", (int)l, (int)b + 2, 34, 12, juce::Justification::left);
        g.drawText(juce::String((int)modeLimitHz) + " Hz", (int)right - 44, (int)b + 2, 44, 12, juce::Justification::right);

        float maxRes = 1e-5f;
        for (const auto& m : analysis.modes) maxRes = std::max(maxRes, std::abs(m.residue));
        const float lo = 31.0f, hi = std::max(100.0f, modeLimitHz);
        for (const auto& m : analysis.modes)
        {
            const float f = std::max(lo, m.frequencyHz);
            const float x = l + std::log(f / lo) / std::log(hi / lo) * (right - l);
            const float pwr = std::sqrt(std::abs(m.residue) / maxRes);
            const float y = b - pwr * (b - t);
            g.setColour((m.residue < 0.0f ? juce::Colour(0xffed9c65) : juce::Colour(0xff9ddcc8)).withAlpha(0.45f + 0.55f * pwr));
            g.drawLine(x, b, x, y, 1.3f);
        }
    }

    void drawDecay(juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float l = r.getX() + 26, right = r.getRight() - 8, t = r.getY() + 4, b = r.getBottom() - 16;
        g.setColour(juce::Colour(0xff24323a));
        g.drawRect(l, t, right - l, b - t, 1.0f);
        g.setColour(juce::Colour(0xff6b7d87));
        g.setFont(9.0f);
        g.drawText("125", (int)l, (int)b + 2, 24, 12, juce::Justification::left);
        g.drawText("1k", (int)((l + right) * 0.5f - 12), (int)b + 2, 24, 12, juce::Justification::centred);
        g.drawText("16k", (int)right - 24, (int)b + 2, 24, 12, juce::Justification::right);
        g.drawText("4s", (int)r.getX(), (int)t - 2, 22, 12, juce::Justification::right);
        g.drawText("0s", (int)r.getX(), (int)b - 10, 22, 12, juce::Justification::right);

        juce::Path p;
        for (int i = 0; i < roomspace::kNumBands; ++i)
        {
            const float x = l + (float)i / (float)(roomspace::kNumBands - 1) * (right - l);
            const float y = b - juce::jlimit(0.0f, 1.0f, analysis.t60Bands[(size_t)i] / 4.0f) * (b - t);
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        g.setColour(juce::Colour(0xffa58ce5));
        g.strokePath(p, juce::PathStrokeType(1.8f));
        g.setColour(juce::Colour(0xffc3b3f0));
        for (int i = 0; i < roomspace::kNumBands; ++i)
        {
            const float x = l + (float)i / (float)(roomspace::kNumBands - 1) * (right - l);
            const float y = b - juce::jlimit(0.0f, 1.0f, analysis.t60Bands[(size_t)i] / 4.0f) * (b - t);
            g.fillEllipse(x - 2.5f, y - 2.5f, 5.0f, 5.0f);
        }
    }

    roomspace::Engine::AnalysisResult analysis;
    float modeLimitHz = 250.0f;
    bool japanese = false;
};
