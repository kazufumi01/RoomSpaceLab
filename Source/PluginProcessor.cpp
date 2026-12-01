#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
std::unique_ptr<juce::RangedAudioParameter> fparam(const char* id, const char* name, float lo, float hi, float def, float step = 0.01f, const char* unit = "")
{
    return std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ id, 1 }, name,
        juce::NormalisableRange<float>(lo, hi, step), def, unit);
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout RoomSpaceProcessor::createParameters()
{
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    p.add(fparam("dimX", "Room width", 2.0f, 30.0f, 6.0f, 0.1f, " m"));
    p.add(fparam("dimY", "Room depth", 2.0f, 40.0f, 8.0f, 0.1f, " m"));
    p.add(fparam("dimZ", "Room height", 2.0f, 12.0f, 3.0f, 0.1f, " m"));
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "roomShape", 1 }, "Plan shape", juce::StringArray{ "Rectangular", "L-shaped" }, 0));

    p.add(fparam("srcX", "Source X", 0.15f, 29.85f, 3.0f, 0.05f, " m"));
    p.add(fparam("srcY", "Source Y", 0.15f, 39.85f, 6.0f, 0.05f, " m"));
    p.add(fparam("srcZ", "Source Z", 0.15f, 11.85f, 1.5f, 0.05f, " m"));
    p.add(fparam("srcAzimuth", "Source azimuth", 0.0f, 359.0f, 180.0f, 1.0f, " deg"));
    p.add(fparam("srcBeamWidth", "Source beam width", 20.0f, 360.0f, 360.0f, 1.0f, " deg"));

    p.add(fparam("micX", "Mic X", 0.15f, 29.85f, 3.0f, 0.05f, " m"));
    p.add(fparam("micY", "Mic Y", 0.15f, 39.85f, 2.0f, 0.05f, " m"));
    p.add(fparam("micZ", "Mic Z", 0.15f, 11.85f, 1.5f, 0.05f, " m"));
    p.add(fparam("micAzimuth", "Mic azimuth", 0.0f, 359.0f, 0.0f, 1.0f, " deg"));
    p.add(fparam("micBeamWidth", "Mic beam width", 20.0f, 360.0f, 360.0f, 1.0f, " deg"));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "micStereo", 1 }, "Stereo pair", true));
    p.add(fparam("micSpacing", "Stereo spacing", 0.05f, 1.0f, 0.20f, 0.01f, " m"));

    const juce::StringArray mats{ "Concrete", "Plaster", "Wood", "Glass", "Curtain", "Carpet", "Absorber", "Audience" };
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "floorMat", 1 }, "Floor material", mats, (int)roomspace::MaterialId::Wood));
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "ceilingMat", 1 }, "Ceiling material", mats, (int)roomspace::MaterialId::Plaster));
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "westMat", 1 }, "West wall material", mats, (int)roomspace::MaterialId::Concrete));
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "eastMat", 1 }, "East wall material", mats, (int)roomspace::MaterialId::Concrete));
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "southMat", 1 }, "South wall material", mats, (int)roomspace::MaterialId::Concrete));
    p.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID{ "northMat", 1 }, "North wall material", mats, (int)roomspace::MaterialId::Concrete));

    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{ "reflectionOrder", 1 }, "Reflection order", 1, 4, 4));
    p.add(fparam("modeLimit", "Modal limit", 100.0f, 500.0f, 250.0f, 10.0f, " Hz"));
    p.add(fparam("mix", "Wet Mix", 0.0f, 100.0f, 35.0f, 0.5f, "%"));
    p.add(fparam("output", "Output", -24.0f, 12.0f, 0.0f, 0.1f, " dB"));

    // Appended at the tail so existing automation/session parameters keep their order
    p.add(fparam("clutter", "Room clutter", 0.0f, 100.0f, 0.0f, 0.5f, "%"));
    p.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID{ "clutterSeed", 1 }, "Clutter seed", 1, 16, 1));
    p.add(fparam("biasX", "Density bias X", -100.0f, 100.0f, 0.0f, 1.0f, "%"));
    p.add(fparam("biasY", "Density bias Y", -100.0f, 100.0f, 0.0f, 1.0f, "%"));
    p.add(fparam("wallCenter", "Wall / center density", -100.0f, 100.0f, 0.0f, 1.0f, "%"));
    p.add(fparam("preDelay", "Pre-delay", 0.0f, 100.0f, 0.0f, 0.5f, " ms"));
    p.add(fparam("diffusion", "Diffusion", 0.0f, 100.0f, 50.0f, 0.5f, "%"));
    p.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID{ "manualDecay", 1 }, "Manual decay time", false));
    p.add(fparam("targetDecay", "Decay time", 0.15f, 8.0f, 1.20f, 0.05f, " s"));
    return p;
}

RoomSpaceProcessor::RoomSpaceProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "PARAMETERS", createParameters())
{
}

void RoomSpaceProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store(sampleRate, std::memory_order_relaxed);
    engine.prepare(sampleRate, samplesPerBlock);
    lastAppliedScene = buildSceneFromState();
    engine.setScene(lastAppliedScene);
    sceneDirty.store(false, std::memory_order_release);
}

bool RoomSpaceProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::stereo() && in == juce::AudioChannelSet::stereo())
        || (out == juce::AudioChannelSet::mono() && in == juce::AudioChannelSet::mono());
}

roomspace::RoomScene RoomSpaceProcessor::buildSceneFromState() const
{
    auto val = [this](const char* id) { return state.getRawParameterValue(id)->load(std::memory_order_relaxed); };
    roomspace::RoomScene s;
    s.dimX = val("dimX");
    s.dimY = val("dimY");
    s.dimZ = val("dimZ");
    s.shape = ((int)std::round(val("roomShape")) == 1) ? roomspace::RoomShape::LShaped : roomspace::RoomShape::Rect;

    s.srcX = val("srcX"); s.srcY = val("srcY"); s.srcZ = val("srcZ");
    s.srcAzimuthDeg = val("srcAzimuth"); s.srcBeamWidthDeg = val("srcBeamWidth");

    s.micX = val("micX"); s.micY = val("micY"); s.micZ = val("micZ");
    s.micAzimuthDeg = val("micAzimuth"); s.micBeamWidthDeg = val("micBeamWidth");
    s.micStereoEnabled = val("micStereo") > 0.5f;
    s.micSpacing = val("micSpacing");

    s.surfaces[(size_t)roomspace::SurfaceId::Floor]   = (roomspace::MaterialId)(int)std::round(val("floorMat"));
    s.surfaces[(size_t)roomspace::SurfaceId::Ceiling] = (roomspace::MaterialId)(int)std::round(val("ceilingMat"));
    s.surfaces[(size_t)roomspace::SurfaceId::West]    = (roomspace::MaterialId)(int)std::round(val("westMat"));
    s.surfaces[(size_t)roomspace::SurfaceId::East]    = (roomspace::MaterialId)(int)std::round(val("eastMat"));
    s.surfaces[(size_t)roomspace::SurfaceId::South]   = (roomspace::MaterialId)(int)std::round(val("southMat"));
    s.surfaces[(size_t)roomspace::SurfaceId::North]   = (roomspace::MaterialId)(int)std::round(val("northMat"));

    s.reflectionOrder = (int)std::round(val("reflectionOrder"));
    s.modeLimitHz = val("modeLimit");
    s.mixPct = val("mix");
    s.outputDb = val("output");

    s.clutterPct = val("clutter");
    s.clutterSeed = (int)std::round(val("clutterSeed"));
    s.biasX = val("biasX");
    s.biasY = val("biasY");
    s.wallCenter = val("wallCenter");
    s.preDelayMs = val("preDelay");
    s.diffusionPct = val("diffusion");
    s.manualDecay = val("manualDecay") > 0.5f;
    s.targetDecaySec = val("targetDecay");

    {
        const juce::SpinLock::ScopedTryLockType lock(objectLock);
        if (lock.isLocked()) s.objects = objects;
        else s.objects = lastAppliedScene.objects;
    }
    roomspace::clampScene(s);
    return s;
}

void RoomSpaceProcessor::setObjects(const std::vector<roomspace::RoomObject>& newObjects)
{
    {
        const juce::SpinLock::ScopedLockType lock(objectLock);
        objects = newObjects;
    }
    markSceneDirty();
}

std::vector<roomspace::RoomObject> RoomSpaceProcessor::getObjects() const
{
    const juce::SpinLock::ScopedLockType lock(objectLock);
    return objects;
}

void RoomSpaceProcessor::applyPreset(roomspace::RoomPreset preset)
{
    const auto s = roomspace::makePresetScene(preset);
    auto setParam = [this](const char* id, float v) {
        if (auto* p = state.getParameter(id))
            p->setValueNotifyingHost(p->convertTo0to1(v));
    };
    setParam("dimX", s.dimX);
    setParam("dimY", s.dimY);
    setParam("dimZ", s.dimZ);
    setParam("roomShape", (float)(int)s.shape);
    setParam("srcX", s.srcX); setParam("srcY", s.srcY); setParam("srcZ", s.srcZ);
    setParam("srcAzimuth", s.srcAzimuthDeg); setParam("srcBeamWidth", s.srcBeamWidthDeg);
    setParam("micX", s.micX); setParam("micY", s.micY); setParam("micZ", s.micZ);
    setParam("micAzimuth", s.micAzimuthDeg); setParam("micBeamWidth", s.micBeamWidthDeg);
    setParam("micStereo", s.micStereoEnabled ? 1.0f : 0.0f);
    setParam("micSpacing", s.micSpacing);

    setParam("floorMat",   (float)(int)s.surfaces[(size_t)roomspace::SurfaceId::Floor]);
    setParam("ceilingMat", (float)(int)s.surfaces[(size_t)roomspace::SurfaceId::Ceiling]);
    setParam("westMat",    (float)(int)s.surfaces[(size_t)roomspace::SurfaceId::West]);
    setParam("eastMat",    (float)(int)s.surfaces[(size_t)roomspace::SurfaceId::East]);
    setParam("southMat",   (float)(int)s.surfaces[(size_t)roomspace::SurfaceId::South]);
    setParam("northMat",   (float)(int)s.surfaces[(size_t)roomspace::SurfaceId::North]);
    setParam("reflectionOrder", (float)s.reflectionOrder);
    setParam("modeLimit", s.modeLimitHz);
    setParam("clutter", s.clutterPct);
    setParam("clutterSeed", (float)s.clutterSeed);
    setParam("biasX", s.biasX);
    setParam("biasY", s.biasY);
    setParam("wallCenter", s.wallCenter);
    setParam("preDelay", s.preDelayMs);
    setParam("diffusion", s.diffusionPct);
    setParam("manualDecay", s.manualDecay ? 1.0f : 0.0f);
    setParam("targetDecay", s.targetDecaySec);
    setObjects(s.objects);
}

void RoomSpaceProcessor::syncEngineIfNeeded()
{
    // Always pick up lightweight parameter changes; full scene re-tap when parameters differ or objects dirty
    const auto next = buildSceneFromState();
    const bool dirty = sceneDirty.exchange(false, std::memory_order_acq_rel);
    const bool changed = dirty
        || next.dimX != lastAppliedScene.dimX || next.dimY != lastAppliedScene.dimY || next.dimZ != lastAppliedScene.dimZ
        || next.shape != lastAppliedScene.shape
        || next.srcX != lastAppliedScene.srcX || next.srcY != lastAppliedScene.srcY || next.srcZ != lastAppliedScene.srcZ
        || next.srcAzimuthDeg != lastAppliedScene.srcAzimuthDeg || next.srcBeamWidthDeg != lastAppliedScene.srcBeamWidthDeg
        || next.micX != lastAppliedScene.micX || next.micY != lastAppliedScene.micY || next.micZ != lastAppliedScene.micZ
        || next.micAzimuthDeg != lastAppliedScene.micAzimuthDeg || next.micBeamWidthDeg != lastAppliedScene.micBeamWidthDeg
        || next.micStereoEnabled != lastAppliedScene.micStereoEnabled || next.micSpacing != lastAppliedScene.micSpacing
        || next.surfaces != lastAppliedScene.surfaces
        || next.reflectionOrder != lastAppliedScene.reflectionOrder
        || next.mixPct != lastAppliedScene.mixPct || next.outputDb != lastAppliedScene.outputDb
        || next.clutterPct != lastAppliedScene.clutterPct || next.clutterSeed != lastAppliedScene.clutterSeed
        || next.biasX != lastAppliedScene.biasX || next.biasY != lastAppliedScene.biasY
        || next.wallCenter != lastAppliedScene.wallCenter
        || next.preDelayMs != lastAppliedScene.preDelayMs || next.diffusionPct != lastAppliedScene.diffusionPct
        || next.manualDecay != lastAppliedScene.manualDecay || next.targetDecaySec != lastAppliedScene.targetDecaySec;

    if (changed)
    {
        lastAppliedScene = next;
        engine.setScene(next);
    }
}

void RoomSpaceProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numChans = buffer.getNumChannels();
    if (numSamples <= 0 || numChans <= 0) return;

    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c)
        buffer.clear(c, 0, numSamples);

    syncEngineIfNeeded();

    if (numChans >= 2)
        engine.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), numSamples, false);
    else
        engine.processStereo(buffer.getWritePointer(0), nullptr, numSamples, true);
}

bool RoomSpaceProcessor::exportIR(const juce::File& file)
{
    const auto sceneNow = buildSceneFromState();
    const double sr = currentSampleRate.load(std::memory_order_relaxed);
    std::vector<float> l, r;
    engine.renderIR(sr, 2.5, sceneNow, l, r);

    juce::AudioBuffer<float> buf(2, (int)l.size());
    std::copy(l.begin(), l.end(), buf.getWritePointer(0));
    std::copy(r.begin(), r.end(), buf.getWritePointer(1));

    juce::WavAudioFormat wav;
    auto fs = std::make_unique<juce::FileOutputStream>(file);
    if (!fs->openedOk()) return false;
    std::unique_ptr<juce::OutputStream> stream = std::move(fs);
    const auto opts = juce::AudioFormatWriterOptions{}
        .withSampleRate(sr)
        .withChannelLayout(juce::AudioChannelSet::stereo())
        .withBitsPerSample(24);
    auto writer = wav.createWriterFor(stream, opts);
    if (!writer) return false;
    return writer->writeFromAudioSampleBuffer(buf, 0, buf.getNumSamples());
}

void RoomSpaceProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    auto objsTree = juce::ValueTree("OBJECTS");
    for (const auto& o : getObjects())
    {
        juce::ValueTree ot("OBJ");
        ot.setProperty("id", o.id, nullptr);
        ot.setProperty("type", (int)o.type, nullptr);
        ot.setProperty("x", o.x, nullptr);
        ot.setProperty("y", o.y, nullptr);
        ot.setProperty("z", o.z, nullptr);
        ot.setProperty("w", o.w, nullptr);
        ot.setProperty("d", o.d, nullptr);
        ot.setProperty("h", o.h, nullptr);
        ot.setProperty("rot", o.rotationDeg, nullptr);
        ot.setProperty("wallMounted", o.wallMounted, nullptr);
        ot.setProperty("wall", (int)o.wall, nullptr);
        objsTree.appendChild(ot, nullptr);
    }
    tree.removeChild(tree.getChildWithName("OBJECTS"), nullptr);
    tree.appendChild(objsTree, nullptr);
    if (auto xml = tree.createXml()) copyXmlToBinary(*xml, destData);
}

void RoomSpaceProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (tree.isValid() && tree.hasType(state.state.getType()))
        {
            std::vector<roomspace::RoomObject> loadedObjs;
            auto objsTree = tree.getChildWithName("OBJECTS");
            if (objsTree.isValid())
            {
                for (int i = 0; i < objsTree.getNumChildren(); ++i)
                {
                    auto ot = objsTree.getChild(i);
                    roomspace::RoomObject o;
                    o.id = (int)ot.getProperty("id", i + 1);
                    o.type = (roomspace::ObjectType)(int)ot.getProperty("type", 0);
                    o.x = (float)ot.getProperty("x", 2.0f);
                    o.y = (float)ot.getProperty("y", 2.0f);
                    o.z = (float)ot.getProperty("z", 0.0f);
                    o.w = (float)ot.getProperty("w", 1.0f);
                    o.d = (float)ot.getProperty("d", 1.0f);
                    o.h = (float)ot.getProperty("h", 1.0f);
                    o.rotationDeg = (float)ot.getProperty("rot", 0.0f);
                    o.wallMounted = (bool)ot.getProperty("wallMounted", false);
                    o.wall = (roomspace::SurfaceId)(int)ot.getProperty("wall", 5);
                    loadedObjs.push_back(o);
                }
                tree.removeChild(objsTree, nullptr);
            }
            state.replaceState(tree);
            setObjects(loadedObjs);
        }
    }
}

juce::AudioProcessorEditor* RoomSpaceProcessor::createEditor() { return new RoomSpaceEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RoomSpaceProcessor(); }
