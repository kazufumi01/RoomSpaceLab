#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>

int main(int argc, char** argv)
{
    const char* outPath = argc > 1 ? argv[1] : "/tmp/ui_shot.png";
    juce::ScopedJuceInitialiser_GUI init;
    RoomSpaceProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    proc.applyPreset(roomspace::RoomPreset::LivingRoom);
    if (argc > 2)
    {
        auto setP = [&](const char* id, float v) {
            if (auto* p = proc.state.getParameter(id))
                p->setValueNotifyingHost(p->convertTo0to1(v));
        };
        setP("clutter", 65.0f);
        setP("biasX", -65.0f);
        setP("wallCenter", 50.0f);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    if (!ed) return 1;
    ed->setSize(ed->getWidth(), ed->getHeight());
    ed->resized();
    auto img = ed->createComponentSnapshot(ed->getLocalBounds());

    juce::File outFile(outPath);
    outFile.deleteFile();
    juce::FileOutputStream fos(outFile);
    if (!fos.openedOk()) return 2;
    juce::PNGImageFormat png;
    if (!png.writeImageToStream(img, fos)) return 3;
    std::cout << "Saved PNG: " << outPath << " (" << img.getWidth() << "x" << img.getHeight() << ")\n";
    return 0;
}
