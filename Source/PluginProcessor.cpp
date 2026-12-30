#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

VXDrawAudioProcessor::VXDrawAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (size_t i = 0; i < atomicInspectorStates.size(); ++i)
    {
        vxdraw::EffectInspectorPanel::EffectStateSnapshot def {};
        def.divIndex = 1;
        def.modeIndex = 0;
        def.bottomValues[2] = 0.0;
        def.bypassed = false;
        loadSnapshotIntoAtomics (i, def);
        defaultEffectMixes[i].store (1.0f, std::memory_order_release);
    }
}

VXDrawAudioProcessor::~VXDrawAudioProcessor() {}

void VXDrawAudioProcessor::setManualBpm (double bpm) noexcept
{
    if (! std::isfinite (bpm))
        return;

    const double clamped = std::clamp (bpm, 40.0, 300.0);
    currentBpm.store (clamped, std::memory_order_release);
}

vxdraw::EffectType VXDrawAudioProcessor::toInspectorType (EffectType type) noexcept
{
    switch (type)
    {
        case EffectType::Phone:   return vxdraw::EffectType::Phone;
        case EffectType::Stutter: return vxdraw::EffectType::Stutter;
        case EffectType::Reverse: return vxdraw::EffectType::Reverse;
        case EffectType::Throw:   return vxdraw::EffectType::Throw;
        case EffectType::Tape:    return vxdraw::EffectType::Tape;
        case EffectType::Demon:   return vxdraw::EffectType::Demon;
        case EffectType::Doubler: return vxdraw::EffectType::Doubler;
        default:                  return vxdraw::EffectType::Phone;
    }
}

int VXDrawAudioProcessor::effectTypeToIndex (EffectType type) noexcept
{
    switch (type)
    {
        case EffectType::Phone:   return 0;
        case EffectType::Stutter: return 1;
        case EffectType::Reverse: return 2;
        case EffectType::Throw:   return 3;
        case EffectType::Tape:    return 4;
        case EffectType::Demon:   return 5;
        case EffectType::Doubler: return 6;
        default:                  return -1;
    }
}

void VXDrawAudioProcessor::setDefaultEffectMix (EffectType type, float mix) noexcept
{
    const int idx = effectTypeToIndex (type);
    if (idx < 0)
        return;

    const float clamped = std::clamp (std::isfinite (mix) ? mix : 1.0f, 0.0f, 1.0f);
    defaultEffectMixes[static_cast<size_t> (idx)].store (clamped, std::memory_order_release);
    regionStore.setEffectMix (type, clamped);
}

float VXDrawAudioProcessor::getDefaultEffectMix (EffectType type) const noexcept
{
    const int idx = effectTypeToIndex (type);
    if (idx < 0)
        return 1.0f;

    return defaultEffectMixes[static_cast<size_t> (idx)].load (std::memory_order_acquire);
}

void VXDrawAudioProcessor::resetEffectsState()
{
    const double sr = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    const int bs    = currentBlockSize > 0 ? currentBlockSize : 512;

    phoneEffect.prepare (sr, bs);
    phoneEffect.reset();
    stutterEffect.prepare (sr);
    reverseEffect.prepare (sr);
    throwEffect.prepare (sr);
    tapeEffect.prepare (sr);
    demonEffect.prepare (sr);
    doublerEffect.prepare (sr);
}

void VXDrawAudioProcessor::loadSnapshotIntoAtomics (
    size_t idx,
    const vxdraw::EffectInspectorPanel::EffectStateSnapshot& snap) noexcept
{
    if (idx >= atomicInspectorStates.size())
        return;

    auto& dst = atomicInspectorStates[idx];
    dst.divIndex.store (snap.divIndex, std::memory_order_release);
    dst.modeIndex.store (snap.modeIndex, std::memory_order_release);
    dst.primaryValue.store (snap.primaryValue, std::memory_order_release);
    dst.bottomValues[0].store (snap.bottomValues[0], std::memory_order_release);
    dst.bottomValues[1].store (snap.bottomValues[1], std::memory_order_release);
    dst.bottomValues[2].store (snap.bottomValues[2], std::memory_order_release);
    dst.bypassed.store (snap.bypassed, std::memory_order_release);
}

vxdraw::EffectInspectorPanel::EffectStateSnapshot
VXDrawAudioProcessor::readSnapshotFromAtomics (size_t idx) const noexcept
{
    vxdraw::EffectInspectorPanel::EffectStateSnapshot out {};
    if (idx >= atomicInspectorStates.size())
        return out;

    const auto& src = atomicInspectorStates[idx];
    out.divIndex = src.divIndex.load (std::memory_order_acquire);
    out.modeIndex = src.modeIndex.load (std::memory_order_acquire);
    out.primaryValue = src.primaryValue.load (std::memory_order_acquire);
    out.bottomValues[0] = src.bottomValues[0].load (std::memory_order_acquire);
    out.bottomValues[1] = src.bottomValues[1].load (std::memory_order_acquire);
    out.bottomValues[2] = src.bottomValues[2].load (std::memory_order_acquire);
    out.bypassed = src.bypassed.load (std::memory_order_acquire);
    return out;
}

float VXDrawAudioProcessor::getActiveLoopBeats() const
{
    if (vocalBuffer.hasAudio())
        return std::max (1.0f, vocalBuffer.getDurationBeats());

    return kLoopBeats;
}

void VXDrawAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    currentBlockSize  = samplesPerBlock > 0 ? samplesPerBlock : 512;

    vocalBuffer.prepare (currentSampleRate);
    resetEffectsState();
}

void VXDrawAudioProcessor::releaseResources() {}

bool VXDrawAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void VXDrawAudioProcessor::sanitizeBuffer (juce::AudioBuffer<float>& buffer,
                                           int numChannels,
                                           int numSamples) noexcept
{
    const int channelsToCheck = std::min (numChannels, buffer.getNumChannels());

    for (int ch = 0; ch < channelsToCheck; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        if (data == nullptr)
            continue;

        for (int i = 0; i < numSamples; ++i)
        {
            const float s = data[i];
            if (! std::isfinite (s))
                data[i] = 0.0f;
        }
    }
}

void VXDrawAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int totalOut    = getTotalNumOutputChannels();
    const int totalIn     = getTotalNumInputChannels();
    const int numChannels = std::min (totalOut, buffer.getNumChannels());
    const int numInputCh  = std::min (totalIn, buffer.getNumChannels());

    if (numSamples <= 0 || numChannels <= 0)
        return;

    for (int i = numInputCh; i < numChannels; ++i)
        buffer.clear (i, 0, numSamples);

    if (isPluginBypassed.load (std::memory_order_acquire) || numInputCh <= 0)
    {
        sanitizeBuffer (buffer, numChannels, numSamples);
        return;
    }

    const float loopBeats = std::max (1.0f, getActiveLoopBeats());
    double bpm = currentBpm.load (std::memory_order_acquire);
    if (! std::isfinite (bpm) || bpm < 40.0 || bpm > 300.0)
        bpm = 120.0;

    const bool syncTempo = syncTempoWithDaw.load (std::memory_order_acquire);
    bool hostIsPlaying = true;
    bool hasHostPpq = false;

    float storedBeat = currentPlayheadBeat.load (std::memory_order_acquire);
    double beatPos = std::isfinite (storedBeat) ? std::max (0.0, static_cast<double> (storedBeat)) : 0.0;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            hostIsPlaying = pos->getIsPlaying();

            if (syncTempo && pos->getBpm().hasValue())
            {
                const double hostBpm = *pos->getBpm();
                if (std::isfinite (hostBpm) && hostBpm >= 40.0 && hostBpm <= 300.0)
                {
                    bpm = hostBpm;
                    currentBpm.store (bpm, std::memory_order_release);
                }
            }

            if (pos->getPpqPosition().hasValue())
            {
                const double ppq = *pos->getPpqPosition();
                if (std::isfinite (ppq))
                {
                    hasHostPpq = true;
                    beatPos = std::fmod (std::max (0.0, ppq), static_cast<double> (loopBeats));
                }
            }
        }
    }

    const double sr = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    const double beatsPerSample = (hostIsPlaying || hasHostPpq) ? ((bpm / 60.0) / sr) : 0.0;

    auto* left  = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    if (left == nullptr)
        return;

    const bool unlocked = vocalBuffer.canUseEffects();
    const bool soloWet  = isWetSolo.load (std::memory_order_acquire);
    const float rawOutDb = outputGainDb.load (std::memory_order_acquire);
    const float outGain = juce::Decibels::decibelsToGain (
        std::clamp (std::isfinite (rawOutDb) ? rawOutDb : 0.0f, -24.0f, 12.0f));

    std::array<vxdraw::EffectInspectorPanel::EffectStateSnapshot, 7> snapCopy {};
    for (size_t idx = 0; idx < snapCopy.size(); ++idx)
        snapCopy[idx] = readSnapshotFromAtomics (idx);

    const auto sDemon   = snapCopy[static_cast<size_t> (vxdraw::EffectType::Demon)];
    const auto sDoubler = snapCopy[static_cast<size_t> (vxdraw::EffectType::Doubler)];
    const auto sPhone   = snapCopy[static_cast<size_t> (vxdraw::EffectType::Phone)];
    const auto sReverse = snapCopy[static_cast<size_t> (vxdraw::EffectType::Reverse)];
    const auto sStutter = snapCopy[static_cast<size_t> (vxdraw::EffectType::Stutter)];
    const auto sTape    = snapCopy[static_cast<size_t> (vxdraw::EffectType::Tape)];
    const auto sThrow   = snapCopy[static_cast<size_t> (vxdraw::EffectType::Throw)];

    demonEffect.setMode   (sDemon.modeIndex);
    doublerEffect.setMode (sDoubler.modeIndex);
    phoneEffect.setMode   (sPhone.modeIndex);
    reverseEffect.setMode (sReverse.modeIndex);
    stutterEffect.setMode (sStutter.modeIndex);
    tapeEffect.setMode    (sTape.modeIndex);
    throwEffect.setMode   (sThrow.modeIndex);

    demonEffect.setParameters   (sDemon.divIndex,   sDemon.primaryValue,   sDemon.bottomValues[0],   sDemon.bottomValues[1],   sDemon.bottomValues[2],   sDemon.bypassed);
    doublerEffect.setParameters (sDoubler.divIndex, sDoubler.primaryValue, sDoubler.bottomValues[0], sDoubler.bottomValues[1], sDoubler.bottomValues[2], sDoubler.bypassed);
    // Đảo đúng bandNorm (bottomValues[0] đang mang BAND) & drivePct (primaryValue đang mang DRIVE)
    phoneEffect.setParameters   (sPhone.bottomValues[0], sPhone.primaryValue, sPhone.bottomValues[1], sPhone.bottomValues[2], sPhone.bypassed);
    reverseEffect.setParameters (sReverse.divIndex, sReverse.primaryValue, sReverse.bottomValues[0], sReverse.bottomValues[1], sReverse.bottomValues[2], sReverse.bypassed);
    reverseEffect.setTempo (bpm);
    stutterEffect.setParameters (sStutter.divIndex, sStutter.primaryValue, sStutter.bottomValues[0], sStutter.bottomValues[1], sReverse.bypassed ? true : sStutter.bypassed);
    tapeEffect.setParameters    (sTape.divIndex,    sTape.primaryValue,    sTape.bottomValues[0],    sTape.bottomValues[1],    sTape.bottomValues[2],    sTape.bypassed);
    throwEffect.setParameters   (sThrow.divIndex,   sThrow.primaryValue,   sThrow.bottomValues[0],   sThrow.bottomValues[1],   sThrow.bottomValues[2],   sThrow.bypassed);

    if (! hostIsPlaying)
        phoneEffect.reset();

    for (int i = 0; i < numSamples; ++i)
    {
        const float curBeat = static_cast<float> (
            std::fmod (beatPos + i * beatsPerSample, static_cast<double> (loopBeats)));

        const float dryL = std::isfinite (left[i])  ? left[i]  : 0.0f;
        const float dryR = std::isfinite (right[i]) ? right[i] : 0.0f;

        float outL = dryL;
        float outR = dryR;

        if (unlocked)
        {
            const auto ev = regionStore.evaluateAt (curBeat);
            const auto fxType = toInspectorType (ev.type);
            const auto& fxSnap = snapCopy[static_cast<size_t> (fxType)];
            const bool activeEffectBypassed = (ev.type == EffectType::None) || fxSnap.bypassed;

            if (hostIsPlaying)
            {
                stutterEffect.pushSample (dryL, dryR);
                reverseEffect.pushSample (dryL, dryR);
            }

            float fxL = dryL;
            float fxR = dryR;

            const bool runDemon   = (hostIsPlaying && ev.type == EffectType::Demon   && ! sDemon.bypassed);
            const bool runDoubler = (hostIsPlaying && ev.type == EffectType::Doubler && ! sDoubler.bypassed);
            const bool runPhone   = (hostIsPlaying && ev.type == EffectType::Phone   && ! sPhone.bypassed);
            const bool runReverse = (hostIsPlaying && ev.type == EffectType::Reverse && ! sReverse.bypassed);
            const bool runStutter = (hostIsPlaying && ev.type == EffectType::Stutter && ! sStutter.bypassed);
            const bool runTape    = (hostIsPlaying && ev.type == EffectType::Tape    && ! sTape.bypassed);
            const bool runThrow   = (hostIsPlaying && ev.type == EffectType::Throw   && ! sThrow.bypassed);

            phoneEffect.processSample   (fxL, fxR, runPhone);
            stutterEffect.processSample (fxL, fxR, runStutter, bpm);
            reverseEffect.processSample (fxL, fxR, runReverse);

            if (ev.type == EffectType::Throw)
            {
                fxL = 0.0f;
                fxR = 0.0f;
            }
            throwEffect.processSample   (dryL, dryR, fxL, fxR, runThrow, bpm, hostIsPlaying);

            tapeEffect.processSample    (fxL, fxR, runTape, bpm);
            demonEffect.processSample   (fxL, fxR, runDemon);
            doublerEffect.processSample (fxL, fxR, runDoubler);

            const float fallbackMix = getDefaultEffectMix (ev.type);
            const float mix = std::clamp (ev.wetMix > 0.0f ? ev.wetMix : fallbackMix, 0.0f, 1.0f);
            if (! activeEffectBypassed && mix > 0.0f && hostIsPlaying)
            {
                if (soloWet)
                {
                    outL = fxL * mix;
                    outR = fxR * mix;
                }
                else if (ev.type == EffectType::Reverse)
                {
                    const float dryGain = ev.layerWithDry ? 0.35f : (1.0f - mix * 0.75f);
                    outL = dryL * dryGain + fxL * mix;
                    outR = dryR * dryGain + fxR * mix;
                }
                else
                {
                    const float dryGain = ev.layerWithDry ? std::max (0.35f, 1.0f - mix * 0.65f)
                                                          : (1.0f - mix);
                    outL = dryL * dryGain + fxL * mix;
                    outR = dryR * dryGain + fxR * mix;
                }
            }
            else if (soloWet)
            {
                outL = 0.0f;
                outR = 0.0f;
            }
        }

        left[i] = outL * outGain;
        if (numChannels > 1)
            right[i] = outR * outGain;
    }

    sanitizeBuffer (buffer, numChannels, numSamples);

    const float nextBeat = static_cast<float> (
        std::fmod (beatPos + numSamples * beatsPerSample, static_cast<double> (loopBeats)));
    currentPlayheadBeat.store (nextBeat, std::memory_order_release);
}

juce::AudioProcessorEditor* VXDrawAudioProcessor::createEditor()
{
    return new VXDrawAudioProcessorEditor (*this);
}

void VXDrawAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("VXDrawState");
    state.setProperty ("bypassed", getBypassed(), nullptr);
    state.setProperty ("wetSolo", getWetSolo(), nullptr);
    state.setProperty ("syncTempoWithDaw", getSyncTempoWithDaw(), nullptr);
    state.setProperty ("outputGainDb", getOutputGainDb(), nullptr);

    juce::ValueTree inspectorTree ("InspectorStates");
    for (size_t i = 0; i < atomicInspectorStates.size(); ++i)
    {
        const auto s = readSnapshotFromAtomics (i);
        juce::ValueTree node ("Effect");
        node.setProperty ("index", static_cast<int> (i), nullptr);
        node.setProperty ("divIndex", s.divIndex, nullptr);
        node.setProperty ("modeIndex", s.modeIndex, nullptr);
        node.setProperty ("primaryValue", s.primaryValue, nullptr);
        node.setProperty ("bottom0", s.bottomValues[0], nullptr);
        node.setProperty ("bottom1", s.bottomValues[1], nullptr);
        node.setProperty ("bottom2", s.bottomValues[2], nullptr);
        node.setProperty ("bypassed", s.bypassed, nullptr);
        node.setProperty ("defaultMix", defaultEffectMixes[i].load (std::memory_order_acquire), nullptr);
        inspectorTree.addChild (node, -1, nullptr);
    }
    state.addChild (inspectorTree, -1, nullptr);

    juce::ValueTree regionsTree ("Regions");
    const auto& allRegions = regionStore.getAll();
    for (int i = 0; i < RegionStore::kMaxRegions; ++i)
    {
        const auto& r = allRegions[static_cast<size_t> (i)];
        if (! r.active)
            continue;

        juce::ValueTree node ("Region");
        node.setProperty ("index", i, nullptr);
        node.setProperty ("type", static_cast<int> (r.type), nullptr);
        node.setProperty ("startBeat", r.startBeat, nullptr);
        node.setProperty ("endBeat", r.endBeat, nullptr);
        node.setProperty ("curveShape", static_cast<int> (r.curveShape), nullptr);
        node.setProperty ("curveAmount", r.curveAmount, nullptr);
        node.setProperty ("fadeInBeats", r.fadeInBeats, nullptr);
        node.setProperty ("fadeOutBeats", r.fadeOutBeats, nullptr);
        node.setProperty ("wetMix", r.wetMix, nullptr);
        node.setProperty ("layerWithDry", r.layerWithDry, nullptr);
        regionsTree.addChild (node, -1, nullptr);
    }

    state.addChild (regionsTree, -1, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VXDrawAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (! state.isValid())
            return;

        setBypassed (static_cast<bool> (state.getProperty ("bypassed", false)));
        setWetSolo (static_cast<bool> (state.getProperty ("wetSolo", false)));
        setSyncTempoWithDaw (static_cast<bool> (state.getProperty ("syncTempoWithDaw", true)));
        setOutputGainDb (static_cast<float> (state.getProperty ("outputGainDb", 0.0)));

        const auto inspectorTree = state.getChildWithName ("InspectorStates");
        if (inspectorTree.isValid())
        {
            for (int i = 0; i < inspectorTree.getNumChildren(); ++i)
            {
                const auto node = inspectorTree.getChild (i);
                const int idx = static_cast<int> (node.getProperty ("index", -1));
                if (idx < 0 || idx >= static_cast<int> (atomicInspectorStates.size()))
                    continue;

                vxdraw::EffectInspectorPanel::EffectStateSnapshot snap {};
                snap.divIndex = static_cast<int> (node.getProperty ("divIndex", 1));
                snap.modeIndex = static_cast<int> (node.getProperty ("modeIndex", 0));
                snap.primaryValue = static_cast<double> (node.getProperty ("primaryValue", 0.0));
                snap.bottomValues[0] = static_cast<double> (node.getProperty ("bottom0", 0.0));
                snap.bottomValues[1] = static_cast<double> (node.getProperty ("bottom1", 0.0));
                snap.bottomValues[2] = static_cast<double> (node.getProperty ("bottom2", 0.0));
                snap.bypassed = static_cast<bool> (node.getProperty ("bypassed", false));
                loadSnapshotIntoAtomics (static_cast<size_t> (idx), snap);

                const float savedMix = static_cast<float> (node.getProperty ("defaultMix", 1.0));
                const float clampedMix = std::clamp (std::isfinite (savedMix) ? savedMix : 1.0f, 0.0f, 1.0f);
                defaultEffectMixes[static_cast<size_t> (idx)].store (clampedMix, std::memory_order_release);

                EffectType fxType = EffectType::None;
                switch (idx)
                {
                    case 0: fxType = EffectType::Phone;   break;
                    case 1: fxType = EffectType::Stutter; break;
                    case 2: fxType = EffectType::Reverse; break;
                    case 3: fxType = EffectType::Throw;   break;
                    case 4: fxType = EffectType::Tape;    break;
                    case 5: fxType = EffectType::Demon;   break;
                    case 6: fxType = EffectType::Doubler; break;
                    default: break;
                }
                if (fxType != EffectType::None)
                    regionStore.setEffectMix (fxType, clampedMix);
            }
        }

        regionStore.clear();
        const auto regionsTree = state.getChildWithName ("Regions");
        if (regionsTree.isValid())
        {
            const float loopBeats = getActiveLoopBeats();
            for (int i = 0; i < regionsTree.getNumChildren(); ++i)
            {
                const auto node = regionsTree.getChild (i);
                const auto type = static_cast<EffectType> (static_cast<int> (node.getProperty ("type", 0)));
                const float startBeat = static_cast<float> (node.getProperty ("startBeat", 0.0));
                const float endBeat   = static_cast<float> (node.getProperty ("endBeat", 1.0));

                const int idx = regionStore.add (startBeat, endBeat, type, loopBeats);
                if (idx >= 0)
                {
                    const auto shape      = static_cast<CurveShape> (static_cast<int> (node.getProperty ("curveShape", 3)));
                    const float amount    = static_cast<float> (node.getProperty ("curveAmount", 0.5));
                    const float fadeIn    = static_cast<float> (node.getProperty ("fadeInBeats", 0.125));
                    const float fadeOut   = static_cast<float> (node.getProperty ("fadeOutBeats", 0.125));
                    const float wetMix    = static_cast<float> (node.getProperty ("wetMix", 1.0));
                    const bool layerDry   = static_cast<bool> (node.getProperty ("layerWithDry", false));

                    regionStore.setEnvelope (idx, shape, amount, fadeIn, fadeOut, wetMix, layerDry);
                }
            }
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VXDrawAudioProcessor();
}

void VXDrawAudioProcessor::setEffectInspectorState (
    vxdraw::EffectType fx,
    const vxdraw::EffectInspectorPanel::EffectStateSnapshot& snap)
{
    const auto idx = static_cast<size_t> (fx);
    if (idx >= atomicInspectorStates.size())
        return;

    loadSnapshotIntoAtomics (idx, snap);
}

vxdraw::EffectInspectorPanel::EffectStateSnapshot VXDrawAudioProcessor::getEffectInspectorState (
    vxdraw::EffectType fx) const noexcept
{
    const auto idx = static_cast<size_t> (fx);
    if (idx >= atomicInspectorStates.size())
        return {};

    return readSnapshotFromAtomics (idx);
}