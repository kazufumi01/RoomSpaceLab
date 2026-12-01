#include "PluginEditor.h"

namespace
{
const juce::Colour kBg      { 0xff0d1317 };
const juce::Colour kPanel   { 0xff141d23 };
const juce::Colour kBorder  { 0xff25343d };
const juce::Colour kAccent  { 0xff9ddcc8 };
const juce::Colour kText    { 0xffe6eef2 };
const juce::Colour kMuted   { 0xff7f939e };

inline juce::String U(const char* s) { return juce::String::fromUTF8(s); }

bool scenesEqual(const roomspace::RoomScene& a, const roomspace::RoomScene& b)
{
    if (a.dimX != b.dimX || a.dimY != b.dimY || a.dimZ != b.dimZ || a.shape != b.shape
        || a.srcX != b.srcX || a.srcY != b.srcY || a.srcZ != b.srcZ
        || a.srcAzimuthDeg != b.srcAzimuthDeg || a.srcBeamWidthDeg != b.srcBeamWidthDeg
        || a.micX != b.micX || a.micY != b.micY || a.micZ != b.micZ
        || a.micAzimuthDeg != b.micAzimuthDeg || a.micBeamWidthDeg != b.micBeamWidthDeg
        || a.micStereoEnabled != b.micStereoEnabled || a.micSpacing != b.micSpacing
        || a.surfaces != b.surfaces || a.reflectionOrder != b.reflectionOrder
        || a.modeLimitHz != b.modeLimitHz || a.objects.size() != b.objects.size()
        || a.clutterPct != b.clutterPct || a.clutterSeed != b.clutterSeed
        || a.biasX != b.biasX || a.biasY != b.biasY || a.wallCenter != b.wallCenter
        || a.preDelayMs != b.preDelayMs || a.diffusionPct != b.diffusionPct
        || a.manualDecay != b.manualDecay || a.targetDecaySec != b.targetDecaySec)
        return false;
    for (size_t i = 0; i < a.objects.size(); ++i)
    {
        const auto& x = a.objects[i]; const auto& y = b.objects[i];
        if (x.id != y.id || x.type != y.type || x.x != y.x || x.y != y.y || x.z != y.z
            || x.w != y.w || x.d != y.d || x.h != y.h || x.rotationDeg != y.rotationDeg)
            return false;
    }
    return true;
}
} // namespace

RoomSpaceEditor::RoomSpaceEditor(RoomSpaceProcessor& p)
    : AudioProcessorEditor(&p), processor(p), planView(p)
{
    setLookAndFeel(&lnf);
    auto styleLabel = [](juce::Label& l, juce::Colour col, float sz, bool bold = false) {
        l.setColour(juce::Label::textColourId, col);
        l.setFont(juce::FontOptions("Hiragino Sans", sz, bold ? juce::Font::bold : juce::Font::plain));
    };

    // Header
    titleLabel.setText("ROOM / SPACE", juce::dontSendNotification);
    styleLabel(titleLabel, kText, 18.0f, true);
    subtitleLabel.setText("by Johan Plus Kei", juce::dontSendNotification);
    styleLabel(subtitleLabel, kAccent, 12.0f);
    addAndMakeVisible(titleLabel);
    addAndMakeVisible(subtitleLabel);

    presetCombo.addItem("Custom", 1);
    presetCombo.addItem("Living room", 2);
    presetCombo.addItem("Bedroom", 3);
    presetCombo.addItem("Kitchen (L)", 4);
    presetCombo.addItem("Bathroom", 5);
    presetCombo.addItem("Japanese room", 6);
    presetCombo.setSelectedId(1, juce::dontSendNotification);
    presetCombo.onChange = [this] {
        const int id = presetCombo.getSelectedId();
        if (id >= 2)
        {
            processor.applyPreset((roomspace::RoomPreset)(id - 1));
            selectedObjId = -1;
            planView.setSelectedObjectId(-1);
            syncFurnitureEditor();
            refreshAnalysis(true);
            updateGuide("preset");
        }
    };
    addAndMakeVisible(presetCombo);

    shapeCombo.addItem("Rectangular", 1);
    shapeCombo.addItem("L-shaped", 2);
    shapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, "roomShape", shapeCombo);
    addAndMakeVisible(shapeCombo);

    resetBtn.setButtonText("Reset");
    resetBtn.onClick = [this] {
        presetCombo.setSelectedId(1, juce::dontSendNotification);
        processor.applyPreset(roomspace::RoomPreset::Custom);
        selectedObjId = -1;
        planView.setSelectedObjectId(-1);
        syncFurnitureEditor();
        refreshAnalysis(true);
    };
    addAndMakeVisible(resetBtn);

    exportBtn.setButtonText("Export RIR");
    exportBtn.onClick = [this] {
        fileChooser = std::make_unique<juce::FileChooser>(
            japanese ? U("RIR WAVを書き出す") : juce::String("Export Stereo RIR WAV"),
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("RoomSpace-RIR.wav"),
            "*.wav");
        juce::Component::SafePointer<RoomSpaceEditor> safeThis(this);
        fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [safeThis](const juce::FileChooser& fc) {
                if (safeThis == nullptr) return;
                const auto f = fc.getResult();
                if (f == juce::File{}) return;
                const bool ok = safeThis->processor.exportIR(f);
                safeThis->statusLabel.setText(
                    ok ? (safeThis->japanese ? U("書き出し完了: ") + f.getFileName() : juce::String("Exported: ") + f.getFileName())
                       : (safeThis->japanese ? U("書き出し失敗") : juce::String("Export failed")),
                    juce::dontSendNotification);
            });
    };
    addAndMakeVisible(exportBtn);

    langBtn.setButtonText(U("日本語"));
    langBtn.onClick = [this] {
        japanese = !japanese;
        updateLanguage();
    };
    addAndMakeVisible(langBtn);

    auto makeSliderRow = [&](std::vector<std::unique_ptr<SliderRow>>& list, const juce::String& id, const char* en, const char* ja) {
        auto r = std::make_unique<SliderRow>();
        r->id = id; r->enLabel = en; r->jaLabel = U(ja);
        r->label.setText(en, juce::dontSendNotification);
        styleLabel(r->label, kMuted, 11.0f);
        r->slider.setSliderStyle(juce::Slider::LinearHorizontal);
        r->slider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 54, 18);
        r->slider.setColour(juce::Slider::thumbColourId, kAccent);
        r->slider.setColour(juce::Slider::trackColourId, juce::Colour(0xff2c3f4a));
        r->slider.onDragStart = [this, id] { updateGuide(id); };
        addAndMakeVisible(r->label);
        addAndMakeVisible(r->slider);
        r->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.state, id, r->slider);
        list.push_back(std::move(r));
    };

    // Left panel
    styleLabel(dimHeader, kAccent, 11.5f, true);
    styleLabel(surfHeader, kAccent, 11.5f, true);
    styleLabel(furnHeader, kAccent, 11.5f, true);
    styleLabel(solverHeader, kAccent, 11.5f, true);
    styleLabel(clutterHeader, kAccent, 11.5f, true);
    addAndMakeVisible(dimHeader);
    addAndMakeVisible(surfHeader);
    addAndMakeVisible(furnHeader);
    addAndMakeVisible(solverHeader);
    addAndMakeVisible(clutterHeader);

    makeSliderRow(leftSliders, "dimX", "Width (m)", "幅 (m)");
    makeSliderRow(leftSliders, "dimY", "Depth (m)", "奥行 (m)");
    makeSliderRow(leftSliders, "dimZ", "Height (m)", "高さ (m)");

    const std::array<std::tuple<const char*, const char*, const char*>, 6> surfDefs = {{
        { "floorMat",   "Floor",   "床" },
        { "ceilingMat", "Ceiling", "天井" },
        { "westMat",    "West",    "西壁" },
        { "eastMat",    "East",    "東壁" },
        { "southMat",   "South",   "南壁" },
        { "northMat",   "North",   "北壁" }
    }};
    for (const auto& [id, en, ja] : surfDefs)
    {
        auto c = std::make_unique<ComboRow>();
        c->id = id; c->enLabel = en; c->jaLabel = U(ja);
        c->label.setText(en, juce::dontSendNotification);
        styleLabel(c->label, kMuted, 11.0f);
        for (int mi = 0; mi < (int)roomspace::MaterialId::Count; ++mi)
            c->combo.addItem(roomspace::getMaterialSpec((roomspace::MaterialId)mi).nameEn, mi + 1);
        c->combo.onChange = [this] { updateGuide("surface"); };
        addAndMakeVisible(c->label);
        addAndMakeVisible(c->combo);
        c->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.state, id, c->combo);
        surfaceCombos.push_back(std::move(c));
    }

    for (int oi = 0; oi < (int)roomspace::ObjectType::Count; ++oi)
        addObjCombo.addItem(roomspace::getObjectSpec((roomspace::ObjectType)oi).nameEn, oi + 1);
    addObjCombo.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(addObjCombo);

    addObjBtn.setButtonText("+ Add");
    addObjBtn.onClick = [this] {
        auto objs = processor.getObjects();
        int nextId = 1;
        for (const auto& o : objs) nextId = std::max(nextId, o.id + 1);
        const auto type = (roomspace::ObjectType)(addObjCombo.getSelectedId() - 1);
        const auto& sp = roomspace::getObjectSpec(type);
        const auto sc = processor.buildSceneFromState();
        roomspace::RoomObject o;
        o.id = nextId; o.type = type;
        o.w = sp.w; o.d = sp.d; o.h = sp.h;
        o.wallMounted = sp.wallMounted;
        o.x = sc.dimX * 0.5f;
        o.y = sp.wallMounted ? (sc.dimY - o.d * 0.5f) : (sc.dimY * 0.5f);
        o.z = sp.wallMounted ? 1.1f : 0.0f;
        objs.push_back(o);
        processor.setObjects(objs);
        selectedObjId = o.id;
        planView.setSelectedObjectId(o.id);
        syncFurnitureEditor();
        refreshAnalysis(true);
        updateGuide("furniture");
    };
    addAndMakeVisible(addObjBtn);

    delObjBtn.setButtonText("Del");
    delObjBtn.onClick = [this] {
        if (selectedObjId < 0) return;
        auto objs = processor.getObjects();
        objs.erase(std::remove_if(objs.begin(), objs.end(), [this](const roomspace::RoomObject& o) { return o.id == selectedObjId; }), objs.end());
        processor.setObjects(objs);
        selectedObjId = -1;
        planView.setSelectedObjectId(-1);
        syncFurnitureEditor();
        refreshAnalysis(true);
    };
    addAndMakeVisible(delObjBtn);

    auto setupFurnSlider = [&](juce::Label& lbl, juce::Slider& sl, float lo, float hi, float step, std::function<void(roomspace::RoomObject&, float)> setter) {
        styleLabel(lbl, kMuted, 10.5f);
        sl.setSliderStyle(juce::Slider::LinearHorizontal);
        sl.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 16);
        sl.setRange(lo, hi, step);
        sl.onValueChange = [this, setter, &sl] {
            if (syncingFurniture || selectedObjId < 0) return;
            auto objs = processor.getObjects();
            for (auto& o : objs)
            {
                if (o.id == selectedObjId) { setter(o, (float)sl.getValue()); break; }
            }
            processor.setObjects(objs);
            refreshAnalysis(true);
            updateGuide("furniture");
        };
        addAndMakeVisible(lbl);
        addAndMakeVisible(sl);
    };
    setupFurnSlider(furnXLabel, furnXSlider, 0.2f, 30.0f, 0.05f, [](roomspace::RoomObject& o, float v) { o.x = v; });
    setupFurnSlider(furnYLabel, furnYSlider, 0.2f, 40.0f, 0.05f, [](roomspace::RoomObject& o, float v) { o.y = v; });
    setupFurnSlider(furnRotLabel, furnRotSlider, -180.0f, 180.0f, 1.0f, [](roomspace::RoomObject& o, float v) { o.rotationDeg = v; });

    makeSliderRow(leftSliders, "reflectionOrder", "Order (1-4)", "反射次数");
    makeSliderRow(leftSliders, "modeLimit", "Modes (Hz)", "モード上限");

    makeSliderRow(leftSliders, "clutter",     "Clutter (%)",   "散らかり量");
    makeSliderRow(leftSliders, "clutterSeed", "Seed",          "配置シード");
    makeSliderRow(leftSliders, "biasX",       "Bias X (W-E)",  "左右偏り");
    makeSliderRow(leftSliders, "biasY",       "Bias Y (S-N)",  "前後偏り");
    makeSliderRow(leftSliders, "wallCenter",  "Wall-Center",   "壁際-中央");

    // Center
    planView.onObjectSelected = [this](int id) { selectedObjId = id; syncFurnitureEditor(); };
    planView.onSceneEdited = [this] { syncFurnitureEditor(); refreshAnalysis(true); };
    planView.onGuideHint = [this](const juce::String& k) { updateGuide(k); };
    addAndMakeVisible(planView);
    addAndMakeVisible(analysisView);

    styleLabel(metricsLabel, kText, 11.5f);
    styleLabel(statusLabel, kMuted, 11.0f);
    statusLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(metricsLabel);
    addAndMakeVisible(statusLabel);

    // Right panel
    styleLabel(srcHeader, kAccent, 11.5f, true);
    styleLabel(micHeader, kAccent, 11.5f, true);
    styleLabel(outHeader, kAccent, 11.5f, true);
    styleLabel(reverbTimeReadout, kAccent, 11.0f);
    styleLabel(guideHeader, kAccent, 11.5f, true);
    styleLabel(guideBody, kText, 11.5f);
    guideBody.setJustificationType(juce::Justification::topLeft);
    addAndMakeVisible(srcHeader);
    addAndMakeVisible(micHeader);
    addAndMakeVisible(outHeader);
    addAndMakeVisible(reverbTimeReadout);
    addAndMakeVisible(guideHeader);
    addAndMakeVisible(guideBody);

    makeSliderRow(rightSliders, "srcX", "Source X (m)", "音源 X (m)");
    makeSliderRow(rightSliders, "srcY", "Source Y (m)", "音源 Y (m)");
    makeSliderRow(rightSliders, "srcAzimuth", "Src Azimuth", "音源方位角");
    makeSliderRow(rightSliders, "srcBeamWidth", "Src Beam", "音源指向幅");

    makeSliderRow(rightSliders, "micX", "Mic X (m)", "マイク X (m)");
    makeSliderRow(rightSliders, "micY", "Mic Y (m)", "マイク Y (m)");
    makeSliderRow(rightSliders, "micAzimuth", "Mic Azimuth", "マイク方位");
    makeSliderRow(rightSliders, "micBeamWidth", "Mic Beam", "マイク指向幅");

    stereoBtn.setButtonText("Stereo Mic");
    stereoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "micStereo", stereoBtn);
    addAndMakeVisible(stereoBtn);
    makeSliderRow(rightSliders, "micSpacing", "Mic Spacing", "マイク間隔");

    manualDecayBtn.setButtonText("Time override");
    manualDecayBtn.onClick = [this] { updateGuide("manualDecay"); refreshAnalysis(true); };
    manualDecayAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.state, "manualDecay", manualDecayBtn);
    addAndMakeVisible(manualDecayBtn);

    makeSliderRow(rightSliders, "targetDecay", "Decay Time",    "残響タイム");
    makeSliderRow(rightSliders, "preDelay",    "Pre-Delay",     "プリディレイ");
    makeSliderRow(rightSliders, "diffusion",   "Diffusion (%)", "拡散密度");
    makeSliderRow(rightSliders, "mix",         "Wet Mix (%)",   "残響ミックス");
    makeSliderRow(rightSliders, "output",      "Output (dB)",   "出力 (dB)");

    // Must call setSize after all child components exist!
    setSize(1080, 700);
    updateLanguage();
    syncFurnitureEditor();
    refreshAnalysis(true);
    startTimerHz(15);
}

void RoomSpaceEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBg);
    g.setColour(kPanel);
    g.fillRoundedRectangle(8.0f, 52.0f, 250.0f, (float)getHeight() - 60.0f, 6.0f);
    g.fillRoundedRectangle((float)getWidth() - 266.0f, 52.0f, 258.0f, (float)getHeight() - 60.0f, 6.0f);
    g.setColour(kBorder);
    g.drawRoundedRectangle(8.0f, 52.0f, 250.0f, (float)getHeight() - 60.0f, 6.0f, 1.0f);
    g.drawRoundedRectangle((float)getWidth() - 266.0f, 52.0f, 258.0f, (float)getHeight() - 60.0f, 6.0f, 1.0f);
    g.drawHorizontalLine(44, 8.0f, (float)getWidth() - 8.0f);
}

void RoomSpaceEditor::resized()
{
    const int w = getWidth(), h = getHeight();
    // Header
    titleLabel.setBounds(12, 8, 150, 28);
    subtitleLabel.setBounds(156, 12, 130, 22);
    presetCombo.setBounds(300, 10, 150, 24);
    shapeCombo.setBounds(458, 10, 124, 24);
    resetBtn.setBounds(590, 10, 74, 24);
    exportBtn.setBounds(672, 10, 110, 24);
    langBtn.setBounds(w - 92, 10, 80, 24);

    // Left panel (x: 16..250)
    int ly = 58;
    const int lx = 16, lw = 234;
    dimHeader.setBounds(lx, ly, lw, 18); ly += 20;
    for (int i = 0; i < 3; ++i)
    {
        leftSliders[(size_t)i]->label.setBounds(lx, ly, 76, 20);
        leftSliders[(size_t)i]->slider.setBounds(lx + 76, ly, lw - 76, 20);
        ly += 22;
    }
    ly += 4;
    surfHeader.setBounds(lx, ly, lw, 18); ly += 20;
    for (auto& c : surfaceCombos)
    {
        c->label.setBounds(lx, ly, 64, 20);
        c->combo.setBounds(lx + 64, ly, lw - 64, 20);
        ly += 22;
    }
    ly += 4;
    furnHeader.setBounds(lx, ly, lw, 18); ly += 20;
    addObjCombo.setBounds(lx, ly, 126, 22);
    addObjBtn.setBounds(lx + 130, ly, 56, 22);
    delObjBtn.setBounds(lx + 190, ly, 44, 22);
    ly += 26;
    furnXLabel.setBounds(lx, ly, 64, 18); furnXSlider.setBounds(lx + 64, ly, lw - 64, 18); ly += 20;
    furnYLabel.setBounds(lx, ly, 64, 18); furnYSlider.setBounds(lx + 64, ly, lw - 64, 18); ly += 20;
    furnRotLabel.setBounds(lx, ly, 64, 18); furnRotSlider.setBounds(lx + 64, ly, lw - 64, 18); ly += 24;

    solverHeader.setBounds(lx, ly, lw, 18); ly += 20;
    for (int i = 3; i < 5; ++i)
    {
        leftSliders[(size_t)i]->label.setBounds(lx, ly, 82, 20);
        leftSliders[(size_t)i]->slider.setBounds(lx + 82, ly, lw - 82, 20);
        ly += 22;
    }
    ly += 6;
    clutterHeader.setBounds(lx, ly, lw, 18); ly += 20;
    for (int i = 5; i < 10; ++i)
    {
        leftSliders[(size_t)i]->label.setBounds(lx, ly, 82, 19);
        leftSliders[(size_t)i]->slider.setBounds(lx + 82, ly, lw - 82, 19);
        ly += 21;
    }

    // Right panel (x: w-258 .. w-16)
    const int rx = w - 258, rw = 242;
    int ry = 58;
    srcHeader.setBounds(rx, ry, rw, 18); ry += 20;
    for (int i = 0; i < 4; ++i)
    {
        rightSliders[(size_t)i]->label.setBounds(rx, ry, 86, 20);
        rightSliders[(size_t)i]->slider.setBounds(rx + 86, ry, rw - 86, 20);
        ry += 22;
    }
    ry += 4;
    micHeader.setBounds(rx, ry, rw, 18); ry += 20;
    for (int i = 4; i < 8; ++i)
    {
        rightSliders[(size_t)i]->label.setBounds(rx, ry, 86, 20);
        rightSliders[(size_t)i]->slider.setBounds(rx + 86, ry, rw - 86, 20);
        ry += 22;
    }
    stereoBtn.setBounds(rx, ry, rw, 20); ry += 22;
    rightSliders[8]->label.setBounds(rx, ry, 86, 20);
    rightSliders[8]->slider.setBounds(rx + 86, ry, rw - 86, 20);
    ry += 26;

    outHeader.setBounds(rx, ry, rw, 18); ry += 20;
    reverbTimeReadout.setBounds(rx, ry, rw, 18); ry += 20;
    manualDecayBtn.setBounds(rx, ry, rw, 20); ry += 22;
    for (int i = 9; i < 14; ++i)
    {
        rightSliders[(size_t)i]->label.setBounds(rx, ry, 86, 20);
        rightSliders[(size_t)i]->slider.setBounds(rx + 86, ry, rw - 86, 20);
        ry += 22;
    }
    ry += 6;
    guideHeader.setBounds(rx, ry, rw, 18); ry += 20;
    guideBody.setBounds(rx, ry, rw, h - ry - 14);

    // Center panel
    const int cx = 266, cw = w - 266 - 274;
    const int planH = h - 52 - 196 - 34;
    planView.setBounds(cx, 52, cw, planH);
    metricsLabel.setBounds(cx, 52 + planH + 4, cw - 170, 22);
    statusLabel.setBounds(cx + cw - 170, 52 + planH + 4, 170, 22);
    analysisView.setBounds(cx, 52 + planH + 28, cw, 196);
}

void RoomSpaceEditor::timerCallback()
{
    refreshAnalysis(false);
}

void RoomSpaceEditor::refreshAnalysis(bool force)
{
    const auto sc = processor.buildSceneFromState();
    if (!force && hasLastUiScene && scenesEqual(sc, lastUiScene)) return;
    lastUiScene = sc;
    hasLastUiScene = true;

    const auto res = roomspace::Engine::computeAnalysis(sc);
    planView.setAnalysis(res, sc);
    analysisView.setAnalysis(res, sc.modeLimitHz);

    const float phys1k = roomspace::Engine::computePhysicalT60(sc, 1000.0f);
    rightSliders[9]->slider.setEnabled(sc.manualDecay);
    reverbTimeReadout.setText(
        (japanese ? U("部屋計算: ") : juce::String("Room: ")) + juce::String(phys1k, 2) + " s  ->  "
        + (japanese ? U("実効: ") : juce::String("Active: ")) + juce::String(res.t60At1k, 2) + " s",
        juce::dontSendNotification);

    const juce::String m = (japanese ? U("容積 ") : juce::String("Vol ")) + juce::String(res.volumeM3, 1) + " m3  |  "
        + (japanese ? U("距離 ") : juce::String("Dist ")) + juce::String(res.directDistM, 2) + " m (" + juce::String(res.directArrivalMs, 1) + " ms)  |  "
        + (japanese ? U("経路 ") : juce::String("Paths ")) + juce::String((int)res.paths.size()) + "  |  "
        + "RT60@1k " + juce::String(res.t60At1k, 2) + " s";
    metricsLabel.setText(m, juce::dontSendNotification);
}

void RoomSpaceEditor::syncFurnitureEditor()
{
    syncingFurniture = true;
    const auto objs = processor.getObjects();
    const roomspace::RoomObject* found = nullptr;
    for (const auto& o : objs) if (o.id == selectedObjId) { found = &o; break; }
    const bool en = (found != nullptr);
    furnXSlider.setEnabled(en);
    furnYSlider.setEnabled(en);
    furnRotSlider.setEnabled(en);
    delObjBtn.setEnabled(en);
    if (found)
    {
        furnXSlider.setValue(found->x, juce::dontSendNotification);
        furnYSlider.setValue(found->y, juce::dontSendNotification);
        furnRotSlider.setValue(found->rotationDeg, juce::dontSendNotification);
    }
    syncingFurniture = false;
}

void RoomSpaceEditor::updateLanguage()
{
    planView.setJapanese(japanese);
    analysisView.setJapanese(japanese);
    langBtn.setButtonText(japanese ? juce::String("English") : U("日本語"));
    resetBtn.setButtonText(japanese ? U("初期化") : juce::String("Reset"));
    exportBtn.setButtonText(japanese ? U("IR書き出し") : juce::String("Export RIR"));
    addObjBtn.setButtonText(japanese ? U("＋追加") : juce::String("+ Add"));
    delObjBtn.setButtonText(japanese ? U("削除") : juce::String("Del"));

    dimHeader.setText(japanese ? U("部屋の寸法") : juce::String("ROOM DIMENSIONS"), juce::dontSendNotification);
    surfHeader.setText(japanese ? U("6面の材質") : juce::String("6 SURFACES"), juce::dontSendNotification);
    furnHeader.setText(japanese ? U("家具・物体") : juce::String("FURNITURE & OBJECTS"), juce::dontSendNotification);
    solverHeader.setText(japanese ? U("計算設定") : juce::String("SOLVER"), juce::dontSendNotification);
    clutterHeader.setText(japanese ? U("散らかり・粗密分布") : juce::String("CLUTTER & DENSITY"), juce::dontSendNotification);
    srcHeader.setText(japanese ? U("音源 (S)") : juce::String("SOURCE (S)"), juce::dontSendNotification);
    micHeader.setText(japanese ? U("マイク (M)") : juce::String("MICROPHONE (M)"), juce::dontSendNotification);
    outHeader.setText(japanese ? U("ミックス・出力") : juce::String("MIX & OUTPUT"), juce::dontSendNotification);
    guideHeader.setText(japanese ? U("音の変化の説明") : juce::String("WHAT CHANGES IN SOUND?"), juce::dontSendNotification);

    furnXLabel.setText(japanese ? U("家具 X") : juce::String("Obj X"), juce::dontSendNotification);
    furnYLabel.setText(japanese ? U("家具 Y") : juce::String("Obj Y"), juce::dontSendNotification);
    furnRotLabel.setText(japanese ? U("回転角") : juce::String("Rot deg"), juce::dontSendNotification);
    stereoBtn.setButtonText(japanese ? U("ステレオマイク") : juce::String("Stereo mic pair"));
    manualDecayBtn.setButtonText(japanese ? U("残響タイム指定 (手動)") : juce::String("Manual decay time"));

    for (auto& r : leftSliders) r->label.setText(japanese ? r->jaLabel : r->enLabel, juce::dontSendNotification);
    for (auto& r : rightSliders) r->label.setText(japanese ? r->jaLabel : r->enLabel, juce::dontSendNotification);
    for (auto& c : surfaceCombos)
    {
        c->label.setText(japanese ? c->jaLabel : c->enLabel, juce::dontSendNotification);
        for (int mi = 0; mi < (int)roomspace::MaterialId::Count; ++mi)
        {
            const auto& msp = roomspace::getMaterialSpec((roomspace::MaterialId)mi);
            c->combo.changeItemText(mi + 1, japanese ? U(msp.nameJa) : juce::String(msp.nameEn));
        }
        c->combo.setText(c->combo.getItemText(c->combo.getSelectedItemIndex()), juce::dontSendNotification);
    }

    for (int oi = 0; oi < (int)roomspace::ObjectType::Count; ++oi)
    {
        const auto& osp = roomspace::getObjectSpec((roomspace::ObjectType)oi);
        addObjCombo.changeItemText(oi + 1, japanese ? U(osp.nameJa) : juce::String(osp.nameEn));
    }
    addObjCombo.setText(addObjCombo.getItemText(addObjCombo.getSelectedItemIndex()), juce::dontSendNotification);

    const char* presetEn[6] = { "Custom", "Living room", "Bedroom", "Kitchen (L)", "Bathroom", "Japanese room" };
    const char* presetJa[6] = { "カスタム", "リビング", "寝室", "キッチン (L字)", "浴室", "和室" };
    for (int pi = 0; pi < 6; ++pi)
        presetCombo.changeItemText(pi + 1, japanese ? U(presetJa[pi]) : juce::String(presetEn[pi]));
    presetCombo.setText(presetCombo.getItemText(presetCombo.getSelectedItemIndex()), juce::dontSendNotification);

    shapeCombo.changeItemText(1, japanese ? U("長方形") : juce::String("Rectangular"));
    shapeCombo.changeItemText(2, japanese ? U("L字型") : juce::String("L-shaped"));
    shapeCombo.setText(shapeCombo.getItemText(shapeCombo.getSelectedItemIndex()), juce::dontSendNotification);

    updateGuide("");
    refreshAnalysis(true);
}

void RoomSpaceEditor::updateGuide(const juce::String& key)
{
    if (key.startsWith("dim"))
        guideBody.setText(japanese ? U("部屋の幅・奥行・高さを変えると、反射音の到達時刻と室内モード（共鳴周波数）が変わります。")
                                   : juce::String("Room dimensions shift reflection arrival times and low-frequency room mode resonances."), juce::dontSendNotification);
    else if (key == "surface")
        guideBody.setText(japanese ? U("壁・床・天井の材質を変えると、各反射の減衰と全体の残響時間 (RT60) が変わります。")
                                   : juce::String("Surface materials change absorption per bounce and the overall reverberation time (RT60)."), juce::dontSendNotification);
    else if (key == "furniture")
        guideBody.setText(japanese ? U("家具は配置・回転でき、吸音面積による RT60 低下と反射経路の遮蔽に反映されます。")
                                   : juce::String("Furnishings add absorption to RT60 and attenuate reflection paths passing through their rotated box."), juce::dontSendNotification);
    else if (key.startsWith("src") || key == "mic" || key.startsWith("mic"))
        guideBody.setText(japanese ? U("音源・マイクの位置や方位角・指向幅を変えると、初期反射バランスとステレオ感が変わります。")
                                   : juce::String("Source and mic position, azimuth, and beam width shape early reflection balance and stereo width."), juce::dontSendNotification);
    else if (key == "clutter" || key == "clutterSeed")
        guideBody.setText(japanese ? U("散らかり量：小物や凹凸による反射のばらけ（フラッター抑制）と中高域の吸音を一括設定します。シードで配置パターンを切替。")
                                   : juce::String("Clutter scatters specular reflections (suppressing flutter) and adds porous high-mid absorption. Seed picks the pattern."), juce::dontSendNotification);
    else if (key == "biasX" || key == "biasY" || key == "wallCenter")
        guideBody.setText(japanese ? U("粗密分布：部屋の左右・前後・壁際と中央で物の密度を偏らせます。密な場所を通る反射ほど柔らかく減衰します。")
                                   : juce::String("Density bias shifts objects left/right, front/back, or wall/center. Reflections crossing denser zones soften more."), juce::dontSendNotification);
    else if (key == "preDelay" || key == "diffusion" || key == "manualDecay" || key == "targetDecay")
        guideBody.setText(japanese ? U("残響タイム指定をオンにすると、部屋の周波数特性を保ったまま全体の減衰時間(秒)を自由に設定できます。プリディレイと拡散密度で立ち上がりを調整。")
                                   : juce::String("Enable Manual decay time to scale the room's RT60 directly in seconds while keeping its material frequency balance."), juce::dontSendNotification);
    else
        guideBody.setText(japanese ? U("平面図で S / M や家具をドラッグして配置を調整できます。スライダーを動かすと音への影響をここに表示します。")
                                   : juce::String("Drag S, M, or furniture in the plan view. Move any control to see how it affects the room sound."), juce::dontSendNotification);
}
