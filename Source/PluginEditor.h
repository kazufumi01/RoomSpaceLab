#pragma once
#include "PluginProcessor.h"
#include "PlanViewComponent.h"
#include "AnalysisViewComponent.h"
#include <array>
#include <memory>
#include <vector>

class RoomSpaceLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    RoomSpaceLookAndFeel()
    {
       #if JUCE_MAC
        setDefaultSansSerifTypefaceName("Hiragino Sans");
       #elif JUCE_WINDOWS
        setDefaultSansSerifTypefaceName("Yu Gothic UI");
       #endif
    }
};

class RoomSpaceEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RoomSpaceEditor(RoomSpaceProcessor&);
    ~RoomSpaceEditor() override { setLookAndFeel(nullptr); }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct SliderRow
    {
        juce::String id;
        juce::String enLabel, jaLabel;
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    struct ComboRow
    {
        juce::String id;
        juce::String enLabel, jaLabel;
        juce::Label label;
        juce::ComboBox combo;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void timerCallback() override;
    void refreshAnalysis(bool force = false);
    void updateLanguage();
    void updateGuide(const juce::String& key);
    void syncFurnitureEditor();

    RoomSpaceLookAndFeel lnf;
    RoomSpaceProcessor& processor;
    PlanViewComponent planView;
    AnalysisViewComponent analysisView;

    // Header
    juce::Label titleLabel, subtitleLabel;
    juce::ComboBox presetCombo, shapeCombo;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> shapeAttachment;
    juce::TextButton resetBtn, exportBtn, langBtn;

    // Left panel
    juce::Label dimHeader, surfHeader, furnHeader, solverHeader, clutterHeader;
    std::vector<std::unique_ptr<SliderRow>> leftSliders;
    std::vector<std::unique_ptr<ComboRow>> surfaceCombos;
    juce::ComboBox addObjCombo;
    juce::TextButton addObjBtn, delObjBtn;
    juce::Label furnXLabel, furnYLabel, furnRotLabel;
    juce::Slider furnXSlider, furnYSlider, furnRotSlider;

    // Right panel
    juce::Label srcHeader, micHeader, outHeader, reverbTimeReadout, guideHeader, guideBody;
    std::vector<std::unique_ptr<SliderRow>> rightSliders;
    juce::ToggleButton stereoBtn, manualDecayBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stereoAttachment, manualDecayAttachment;

    // Center metrics
    juce::Label metricsLabel, statusLabel;

    std::unique_ptr<juce::FileChooser> fileChooser;
    bool japanese = false;
    int selectedObjId = -1;
    roomspace::RoomScene lastUiScene;
    bool hasLastUiScene = false;
    bool syncingFurniture = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RoomSpaceEditor)
};
