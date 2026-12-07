#include "PluginProcessor.h"
#include "PluginEditor.h"

HarmoniaAudioProcessor::HarmoniaAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
       apvts (*this, nullptr, "HARMONIA", HarmoniaParams::createLayout())
#else
     : apvts (*this, nullptr, "HARMONIA", HarmoniaParams::createLayout())
#endif
{
    paramRefs.bind (apvts);
    outputVolumeDb = apvts.getRawParameterValue (HarmoniaParams::Output::volumeId);
}

HarmoniaAudioProcessor::~HarmoniaAudioProcessor()
{
    // Projet fermé / plugin déchargé : envoie le changement de palette en attente
    // (non bloquant, thread détaché avec timeout court).
    backend->flushPaletteIfPending();
}

const juce::String HarmoniaAudioProcessor::getName() const   { return "HarmoniaPlugin"; }
bool HarmoniaAudioProcessor::acceptsMidi() const             { return true; }
bool HarmoniaAudioProcessor::producesMidi() const            { return false; }
bool HarmoniaAudioProcessor::isMidiEffect() const            { return false; }
double HarmoniaAudioProcessor::getTailLengthSeconds() const  { return 12.0; }  // longest reverb: T60 = 12 s

int HarmoniaAudioProcessor::getNumPrograms()                                  { return 1; }
int HarmoniaAudioProcessor::getCurrentProgram()                               { return 0; }
void HarmoniaAudioProcessor::setCurrentProgram (int)                          {}
const juce::String HarmoniaAudioProcessor::getProgramName (int)               { return {}; }
void HarmoniaAudioProcessor::changeProgramName (int, const juce::String&)     {}

void HarmoniaAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.clearVoices();
    synth.clearSounds();

    for (int i = 0; i < 8; ++i)
        synth.addVoice (new HarmoniaVoice (patches, (std::uint64_t) i + 1, &samples.get()));

    synth.addSound (new HarmoniaSound());
    synth.setCurrentPlaybackSampleRate (sampleRate);

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<HarmoniaVoice*> (synth.getVoice (i)))
            voice->prepare (sampleRate, samplesPerBlock, getTotalNumOutputChannels());

    effects.prepare (sampleRate);
    effectsScratch.setSize (2, juce::jmax (1, samplesPerBlock));

    outputGain.reset (sampleRate, 0.05);   // 50 ms : pas de clic quand on tourne le knob
    outputGain.setCurrentAndTargetValue (outputGainFor (outputVolumeDb->load()));
}

void HarmoniaAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool HarmoniaAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
}
#endif

void HarmoniaAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    for (int i = 0; i < HarmoniaCharter::analog::count; ++i)
        patches.analog[(size_t) i] = paramRefs.analog[(size_t) i]->load();

    // Changement de moteur : on coupe les voix en cours et on vide les effets,
    // sinon l'ancien état (notes tenues, queue de reverb/delay) reste "bloqué".
    const bool dx7Now = paramRefs.engine->load() > 0.5f;
    if (dx7Now != lastDx7Mode)
    {
        lastDx7Mode = dx7Now;
        synth.allNotesOff (0, false);   // false = coupe net, sans release
        effects.reset();
    }
    patches.dx7Mode = dx7Now;

    {
        // the instrument of the sample source is decoded in the background as soon as the patch plays one
        using namespace HarmoniaCharter::analog;
        const bool sampled = ! patches.dx7Mode && patches.analog[(size_t) sample_level] > 0.0;
        sampleClient.want (sampled ? (int) std::lround (patches.analog[(size_t) sample_instrument]) : 0);
    }
    if (patches.dx7Mode)
    {
        std::array<float, harmonia::dx7ParameterCount> dx7Values {};
        static_assert (harmonia::dx7ParameterCount == HarmoniaCharter::dx7End - HarmoniaCharter::dx7Begin);
        for (size_t i = 0; i < dx7Values.size(); ++i)
            dx7Values[i] = paramRefs.dx7[i]->load();
        patches.dx7 = harmonia::dx7PatchFromValues (dx7Values.data());
    }

    const int numSamples = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midiMessages, 0, numSamples, true);
    synth.renderNextBlock (buffer, midiMessages, 0, numSamples);

    // the effects of the shown controls act on both engines (a DX7 preset loads them neutral: it plays dry)
    if (buffer.getNumChannels() >= 2)
    {
        effects.process (patches.analog, buffer.getWritePointer (0), buffer.getWritePointer (1), numSamples);
    }
    else if (buffer.getNumChannels() == 1)
    {
        // mono output: the effects run on the voices' mix in both channels, then fold back
        const int chunk = effectsScratch.getNumSamples();
        for (int start = 0; start < numSamples; start += chunk)
        {
            const int n = juce::jmin (chunk, numSamples - start);
            effectsScratch.copyFrom (0, 0, buffer, 0, start, n);
            effectsScratch.copyFrom (1, 0, buffer, 0, start, n);
            effects.process (patches.analog, effectsScratch.getWritePointer (0), effectsScratch.getWritePointer (1), n);
            buffer.copyFrom (0, start, effectsScratch.getReadPointer (0), n, 0.5f);
            buffer.addFrom (0, start, effectsScratch, 1, 0, n, 0.5f);
        }
    }

    if (! applyOutputStage (buffer, numSamples))
    {
        // NaN / infini quelque part (voix ou effets) : silence déjà écrit en sortie ;
        // on coupe les voix et on vide les effets pour que ça ne reste pas coincé dans
        // les boucles de réinjection
        synth.allNotesOff (0, false);
        effects.reset();
        nonFiniteRecoveries.fetch_add (1);
    }

    {
        // jamais bloquant côté audio : si l'interface tient le verrou (elle attache ou
        // détache l'oscilloscope), on saute juste l'affichage de ce bloc
        const juce::ScopedTryLock sl (oscLock);
        if (sl.isLocked() && oscilloscope != nullptr)
            oscilloscope->pushBuffer (buffer, 0, buffer.getNumSamples());
    }
}

bool HarmoniaAudioProcessor::applyOutputStage (juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    bool allFinite = true;
    outputGain.setTargetValue (outputGainFor (outputVolumeDb->load()));

    const int numChannels = buffer.getNumChannels();
    auto* const* channels = buffer.getArrayOfWritePointers();
    float peak = 0.0f;

    for (int s = 0; s < numSamples; ++s)
    {
        const float gain = outputGain.getNextValue();

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float x = channels[ch][s] * gain;
            if (! std::isfinite (x))
                allFinite = false;

            const float y = harmonia::output::softLimit (harmonia::output::sanitize (x));
            channels[ch][s] = y;
            peak = juce::jmax (peak, std::abs (y));
        }
    }

    // le vumètre lit puis remet à zéro : on garde la plus haute crête en attendant
    float previous = outputPeak.load (std::memory_order_relaxed);
    while (peak > previous && ! outputPeak.compare_exchange_weak (previous, peak, std::memory_order_relaxed)) {}

    return allFinite;
}

bool HarmoniaAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* HarmoniaAudioProcessor::createEditor()
{
    return new HarmoniaAudioProcessorEditor (*this);
}

namespace
{
    const juce::Identifier charterVersionId ("charter_version");
}

void HarmoniaAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = apvts.copyState(); state.isValid())
    {
        state.setProperty (charterVersionId, HarmoniaParams::toJuce (HarmoniaCharter::version), nullptr);
        if (auto xml = state.createXml())
            copyXmlToBinary (*xml, destData);
    }
}

void HarmoniaAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    if (state.getProperty (charterVersionId).toString().startsWith ("3"))
    {
        apvts.replaceState (state);
        patchUndo.clear();   // projet rechargé : l'historique d'annulation ne correspond plus
        return;
    }

    // Saved before charter v3: the 20 v2 parameters, stored as physical values, become v3 by the
    // charter's rules; every other parameter takes its default; the UI properties are kept.
    std::array<float, HarmoniaCharter::v2Ids.size()> v2 {};
    for (size_t i = 0; i < v2.size(); ++i)
    {
        const auto id = HarmoniaParams::toJuce (HarmoniaCharter::v2Ids[i]);
        const auto child = state.getChildWithProperty ("id", id);
        v2[i] = child.isValid() ? (float) child.getProperty ("value")
                                : HarmoniaCharter::fromNormalized (HarmoniaCharter::v2Params[i], 0.0f);
    }
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild (i).hasProperty ("id") && state.getChild (i).hasProperty ("value"))
            state.removeChild (i, nullptr);
    apvts.replaceState (state);
    patchUndo.clear();

    // Applique les règles de migration du charter (défaut si le paramètre n'a pas de règle v2).
    for (int i = 0; i < HarmoniaCharter::analog::count; ++i)
    {
        const auto& spec = HarmoniaCharter::params[HarmoniaCharter::analogBegin + (size_t) i];

        if (auto* p = apvts.getParameter (HarmoniaParams::toJuce (spec.id)))
            p->setValueNotifyingHost (p->convertTo0to1 (HarmoniaCharter::upgradeFromV2 (spec, v2)));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HarmoniaAudioProcessor();
}

juce::MidiKeyboardState& HarmoniaAudioProcessor::getKeyboardState()
{
    return keyboardState;
}

void HarmoniaAudioProcessor::setOscilloscope (OscilloscopeComponent* osc)
{
    const juce::ScopedLock sl (oscLock);
    oscilloscope = osc;
}