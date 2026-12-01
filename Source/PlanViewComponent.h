#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include <functional>

class PlanViewComponent final : public juce::Component
{
public:
    explicit PlanViewComponent(RoomSpaceProcessor& p) : processor(p) {}

    void setAnalysis(const roomspace::Engine::AnalysisResult& res, const roomspace::RoomScene& s)
    {
        analysis = res;
        scene = s;
        repaint();
    }

    void setSelectedObjectId(int id) { selectedObjectId = id; repaint(); }
    int getSelectedObjectId() const { return selectedObjectId; }
    void setJapanese(bool ja) { japanese = ja; repaint(); }

    std::function<void(int)> onObjectSelected;
    std::function<void()> onSceneEdited;
    std::function<void(const juce::String&)> onGuideHint;

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        g.fillAll(juce::Colour(0xff10171c));
        g.setColour(juce::Colour(0xff26353e));
        g.drawRect(bounds, 1.0f);

        const float pad = 34.0f;
        const float w = bounds.getWidth(), h = bounds.getHeight();
        scale = std::min((w - pad * 2.0f) / std::max(1.0f, scene.dimX),
                         (h - pad * 2.0f) / std::max(1.0f, scene.dimY));
        const float rw = scene.dimX * scale, rh = scene.dimY * scale;
        x0 = (w - rw) * 0.5f;
        y0 = (h - rh) * 0.5f;

        juce::Path outline = makeRoomOutline();
        {
            juce::Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(outline);
            g.setColour(juce::Colour(0xff19242a));
            g.fillRect(x0, y0, rw, rh);

            g.setColour(juce::Colour(0xff202e36));
            for (int x = 0; x <= (int)std::ceil(scene.dimX); ++x)
                g.drawVerticalLine((int)(x0 + (float)x * scale), y0, y0 + rh);
            for (int y = 0; y <= (int)std::ceil(scene.dimY); ++y)
                g.drawHorizontalLine((int)(y0 + (float)y * scale), x0, x0 + rw);

            // Clutter & density distribution overlay dots
            if (scene.clutterPct > 0.5f)
            {
                const auto dots = roomspace::generateClutterDots(scene);
                for (const auto& dt : dots)
                {
                    const float px = toScreenX(dt.nx * scene.dimX);
                    const float py = toScreenY(dt.ny * scene.dimY);
                    const float rPx = std::max(2.0f, dt.radius * scale);
                    g.setColour(juce::Colour(0x40ed9c65));
                    g.fillEllipse(px - rPx, py - rPx, rPx * 2.0f, rPx * 2.0f);
                }
            }

            // Draw early reflection lines (1st order)
            const auto sx = toScreenX(scene.srcX), sy = toScreenY(scene.srcY);
            const auto mx = toScreenX(scene.micX), my = toScreenY(scene.micY);
            g.setColour(juce::Colour(0x289ddcc8));
            int drawn = 0;
            for (const auto& path : analysis.paths)
            {
                if (path.order != 1 || drawn >= 6) continue;
                const float hx = (sx + toScreenX(path.imagePos[0])) * 0.5f;
                const float hy = (sy + toScreenY(path.imagePos[1])) * 0.5f;
                g.drawLine(sx, sy, hx, hy, 1.0f);
                g.drawLine(hx, hy, mx, my, 1.0f);
                ++drawn;
            }
            // Direct line
            g.setColour(juce::Colour(0x66e6eef2));
            float dash[2] = { 4.0f, 4.0f };
            g.drawDashedLine(juce::Line<float>(sx, sy, mx, my), dash, 2, 1.2f);
        }

        // Room wall outline
        g.setColour(juce::Colour(0xff526873));
        g.strokePath(outline, juce::PathStrokeType(2.0f));

        // Objects
        for (const auto& o : scene.objects)
            drawObject(g, o);

        // Source and Mic
        drawDevice(g, scene.srcX, scene.srcY, scene.srcAzimuthDeg, scene.srcBeamWidthDeg, "S", juce::Colour(0xffed9c65), false);
        drawDevice(g, scene.micX, scene.micY, scene.micAzimuthDeg, scene.micBeamWidthDeg, "M", juce::Colour(0xff9ddcc8), scene.micStereoEnabled);

        // Labels
        g.setColour(juce::Colour(0xff7d909b));
        g.setFont(juce::FontOptions("Hiragino Sans", 11.0f, juce::Font::plain));
        g.drawText(juce::String(scene.dimX, 1) + " m", (int)x0, (int)(y0 + rh + 4), (int)rw, 16, juce::Justification::centred);
        g.drawText(juce::String(scene.dimY, 1) + " m", (int)(x0 - 34), (int)y0, 30, (int)rh, juce::Justification::centred);
        g.setColour(juce::Colour(0xff6b7c86));
        g.setFont(juce::FontOptions("Hiragino Sans", 10.0f, juce::Font::plain));
        g.drawText(japanese ? juce::String::fromUTF8("S/M: 移動 / 矢印: 向き / 家具: 移動と回転")
                            : juce::String::fromUTF8("Drag S/M to move · Arrow tip to aim · Knob to rotate"),
                   10, 6, (int)w - 20, 16, juce::Justification::centredRight);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        const auto pt = e.position;
        const float sx = toScreenX(scene.srcX), sy = toScreenY(scene.srcY);
        const float mx = toScreenX(scene.micX), my = toScreenY(scene.micY);

        auto tipFor = [&](float dx, float dy, float azDeg) -> juce::Point<float> {
            const float rad = azDeg * 3.14159265f / 180.0f;
            return { toScreenX(dx) + std::sin(rad) * 24.0f, toScreenY(dy) - std::cos(rad) * 24.0f };
        };

        if (scene.srcBeamWidthDeg < 359.5f && pt.getDistanceFrom(tipFor(scene.srcX, scene.srcY, scene.srcAzimuthDeg)) < 11.0f)
        {
            dragMode = DragMode::SrcDir;
            beginGesture("srcAzimuth");
            return;
        }
        if (scene.micBeamWidthDeg < 359.5f && pt.getDistanceFrom(tipFor(scene.micX, scene.micY, scene.micAzimuthDeg)) < 11.0f)
        {
            dragMode = DragMode::MicDir;
            beginGesture("micAzimuth");
            return;
        }
        if (pt.getDistanceFrom({ sx, sy }) < 16.0f)
        {
            dragMode = DragMode::Source;
            beginGesture("srcX"); beginGesture("srcY");
            if (onGuideHint) onGuideHint("src");
            return;
        }
        if (pt.getDistanceFrom({ mx, my }) < 16.0f)
        {
            dragMode = DragMode::Mic;
            beginGesture("micX"); beginGesture("micY");
            if (onGuideHint) onGuideHint("mic");
            return;
        }

        const float rx = toRoomX(pt.x), ry = toRoomY(pt.y);
        // Check rotate handle of selected object
        for (const auto& o : scene.objects)
        {
            if (o.id != selectedObjectId) continue;
            auto lp = toObjectLocal(rx, ry, o);
            if (std::abs(lp.x) < 12.0f / std::max(1.0f, scale) && lp.y > o.d * 0.5f + 4.0f / scale && lp.y < o.d * 0.5f + 22.0f / scale)
            {
                dragMode = DragMode::RotateObj;
                if (onGuideHint) onGuideHint("furniture");
                return;
            }
        }
        // Check object hit (reverse order)
        for (int i = (int)scene.objects.size() - 1; i >= 0; --i)
        {
            const auto& o = scene.objects[(size_t)i];
            auto lp = toObjectLocal(rx, ry, o);
            if (std::abs(lp.x) <= o.w * 0.5f && std::abs(lp.y) <= o.d * 0.5f)
            {
                selectedObjectId = o.id;
                dragMode = DragMode::MoveObj;
                if (onObjectSelected) onObjectSelected(o.id);
                if (onGuideHint) onGuideHint("furniture");
                repaint();
                return;
            }
        }
        selectedObjectId = -1;
        if (onObjectSelected) onObjectSelected(-1);
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragMode == DragMode::None) return;
        const float rx = toRoomX(e.position.x), ry = toRoomY(e.position.y);

        auto setP = [&](const char* id, float val) {
            if (auto* p = processor.state.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(val));
        };

        if (dragMode == DragMode::Source)
        {
            setP("srcX", juce::jlimit(0.15f, scene.dimX - 0.15f, rx));
            setP("srcY", juce::jlimit(0.15f, scene.dimY - 0.15f, ry));
        }
        else if (dragMode == DragMode::Mic)
        {
            setP("micX", juce::jlimit(0.15f, scene.dimX - 0.15f, rx));
            setP("micY", juce::jlimit(0.15f, scene.dimY - 0.15f, ry));
        }
        else if (dragMode == DragMode::SrcDir)
        {
            const float az = std::fmod(std::atan2(rx - scene.srcX, ry - scene.srcY) * 180.0f / 3.14159265f + 360.0f, 360.0f);
            setP("srcAzimuth", az);
        }
        else if (dragMode == DragMode::MicDir)
        {
            const float az = std::fmod(std::atan2(rx - scene.micX, ry - scene.micY) * 180.0f / 3.14159265f + 360.0f, 360.0f);
            setP("micAzimuth", az);
        }
        else if (dragMode == DragMode::MoveObj || dragMode == DragMode::RotateObj)
        {
            auto objs = processor.getObjects();
            for (auto& o : objs)
            {
                if (o.id != selectedObjectId) continue;
                if (dragMode == DragMode::MoveObj)
                {
                    o.x = juce::jlimit(0.15f, scene.dimX - 0.15f, rx);
                    o.y = juce::jlimit(0.15f, scene.dimY - 0.15f, ry);
                }
                else
                {
                    o.rotationDeg = -std::atan2(rx - o.x, ry - o.y) * 180.0f / 3.14159265f;
                }
                break;
            }
            processor.setObjects(objs);
        }
        if (onSceneEdited) onSceneEdited();
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        if (dragMode == DragMode::Source) { endGesture("srcX"); endGesture("srcY"); }
        else if (dragMode == DragMode::Mic) { endGesture("micX"); endGesture("micY"); }
        else if (dragMode == DragMode::SrcDir) { endGesture("srcAzimuth"); }
        else if (dragMode == DragMode::MicDir) { endGesture("micAzimuth"); }
        dragMode = DragMode::None;
    }

private:
    enum class DragMode { None, Source, Mic, SrcDir, MicDir, MoveObj, RotateObj };

    float toScreenX(float rx) const { return x0 + rx * scale; }
    float toScreenY(float ry) const { return y0 + (scene.dimY - ry) * scale; }
    float toRoomX(float sx) const { return (sx - x0) / std::max(1.0f, scale); }
    float toRoomY(float sy) const { return scene.dimY - (sy - y0) / std::max(1.0f, scale); }

    void beginGesture(const char* id) { if (auto* p = processor.state.getParameter(id)) p->beginChangeGesture(); }
    void endGesture(const char* id) { if (auto* p = processor.state.getParameter(id)) p->endChangeGesture(); }

    static juce::Point<float> toObjectLocal(float px, float py, const roomspace::RoomObject& o)
    {
        const float dx = px - o.x, dy = py - o.y;
        const float a = -o.rotationDeg * 3.14159265f / 180.0f;
        return { dx * std::cos(a) - dy * std::sin(a), dx * std::sin(a) + dy * std::cos(a) };
    }

    juce::Path makeRoomOutline() const
    {
        const float rw = scene.dimX * scale, rh = scene.dimY * scale;
        juce::Path p;
        if (scene.shape == roomspace::RoomShape::LShaped)
        {
            const float cx = x0 + rw * 0.54f, cy = y0 + rh * 0.41f;
            p.startNewSubPath(x0, y0 + rh);
            p.lineTo(x0 + rw, y0 + rh);
            p.lineTo(x0 + rw, cy);
            p.lineTo(cx, cy);
            p.lineTo(cx, y0);
            p.lineTo(x0, y0);
            p.closeSubPath();
        }
        else
        {
            p.addRectangle(x0, y0, rw, rh);
        }
        return p;
    }

    void drawObject(juce::Graphics& g, const roomspace::RoomObject& o) const
    {
        const auto& sp = roomspace::getObjectSpec(o.type);
        const float cx = toScreenX(o.x), cy = toScreenY(o.y);
        const float ow = std::max(8.0f, o.w * scale), od = std::max(6.0f, o.d * scale);
        const float rad = -o.rotationDeg * 3.14159265f / 180.0f;

        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(juce::AffineTransform::rotation(rad, cx, cy));
        const juce::Rectangle<float> r(cx - ow * 0.5f, cy - od * 0.5f, ow, od);

        g.setColour(juce::Colour(sp.colorArgb).withAlpha(0.78f));
        g.fillRoundedRectangle(r, 2.5f);
        g.setColour(o.id == selectedObjectId ? juce::Colour(0xff9ddcc8) : juce::Colour(0xff0d1317));
        g.drawRoundedRectangle(r, 2.5f, o.id == selectedObjectId ? 2.0f : 1.0f);

        g.setColour(juce::Colour(0xffeaf2f5));
        g.setFont(juce::FontOptions("Hiragino Sans", 9.5f, juce::Font::plain));
        g.drawText(japanese ? juce::String::fromUTF8(sp.nameJa) : juce::String(sp.nameEn), r.toNearestInt(), juce::Justification::centred, true);

        if (o.id == selectedObjectId)
        {
            const float handleY = cy - od * 0.5f - 13.0f;
            g.setColour(juce::Colour(0xff9ddcc8));
            g.drawLine(cx, cy - od * 0.5f, cx, handleY, 1.4f);
            g.fillEllipse(cx - 4.5f, handleY - 4.5f, 9.0f, 9.0f);
        }
    }

    void drawDevice(juce::Graphics& g, float rx, float ry, float azDeg, float beamDeg,
                    const juce::String& label, juce::Colour col, bool stereo) const
    {
        const float x = toScreenX(rx), y = toScreenY(ry);
        if (beamDeg < 359.5f)
        {
            const float rad = azDeg * 3.14159265f / 180.0f;
            const float half = beamDeg * 0.5f * 3.14159265f / 180.0f;
            juce::Path cone;
            cone.startNewSubPath(x, y);
            const float radius = 34.0f;
            const int steps = 16;
            for (int i = 0; i <= steps; ++i)
            {
                const float a = rad - half + (2.0f * half) * ((float)i / (float)steps);
                cone.lineTo(x + std::sin(a) * radius, y - std::cos(a) * radius);
            }
            cone.closeSubPath();
            g.setColour(col.withAlpha(0.16f));
            g.fillPath(cone);

            const float tx = x + std::sin(rad) * 24.0f, ty = y - std::cos(rad) * 24.0f;
            g.setColour(col);
            g.drawLine(x, y, tx, ty, 1.6f);
            g.fillEllipse(tx - 3.5f, ty - 3.5f, 7.0f, 7.0f);
        }

        if (stereo)
        {
            const float rad = azDeg * 3.14159265f / 180.0f;
            const float hs = std::max(5.0f, scene.micSpacing * 0.5f * scale);
            const float dx = std::cos(rad) * hs, dy = std::sin(rad) * hs;
            g.setColour(col.withAlpha(0.85f));
            g.fillEllipse(x - dx - 3.0f, y - dy - 3.0f, 6.0f, 6.0f);
            g.fillEllipse(x + dx - 3.0f, y + dy - 3.0f, 6.0f, 6.0f);
        }

        g.setColour(col.withAlpha(0.28f));
        g.fillEllipse(x - 10.0f, y - 10.0f, 20.0f, 20.0f);
        g.setColour(col);
        g.fillEllipse(x - 6.0f, y - 6.0f, 12.0f, 12.0f);
        g.setColour(juce::Colour(0xff10171c));
        g.fillEllipse(x - 2.5f, y - 2.5f, 5.0f, 5.0f);
        g.setColour(col);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(label, (int)(x - 10), (int)(y - 22), 20, 14, juce::Justification::centred);
    }

    RoomSpaceProcessor& processor;
    roomspace::RoomScene scene;
    roomspace::Engine::AnalysisResult analysis;
    int selectedObjectId = -1;
    bool japanese = false;
    float x0 = 0.0f, y0 = 0.0f, scale = 40.0f;
    DragMode dragMode = DragMode::None;
};
