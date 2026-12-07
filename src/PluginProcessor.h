/**
 * @file PluginProcessor.h
 * @brief Main audio processor of the Harmonia synthesizer plugin.
 *
 * HarmoniaAudioProcessor is responsible for:
 *
 * Audio responsibilities:
 * - Polyphonic synthesizer voice management
 * - MIDI event processing
 * - Real-time audio rendering
 * - DSP effect processing
 * - Reverb processing
 *
 * UI/Data responsibilities:
 * - Parameter state management (APVTS)
 * - MIDI keyboard synchronization
 * - Oscilloscope audio streaming
 * - Plugin state serialization
 *
 * Backend responsibilities:
 * - Owns the BackendManager (auth, session, AI, palette sync), so that it lives
 *   as long as the plugin and not as long as the editor window
 *
 * Internal architecture:
 * HarmoniaAudioProcessor
 * ├── APVTS parameters
 * ├── Harmonia synthesizer voices
 * ├── Reverb DSP processor
 * ├── MIDI keyboard state
 * ├── Oscilloscope audio monitor
 * └── BackendManager
 */
#pragma once

#include "JuceHeader.h"
#include "parameters/HarmoniaParameters.h"
#include "engine/HarmoniaEngineV3.h"
#include "components/Synth.h"
#include "components/OscilloscopeComponent.h"
#include "backend/BackendManager.h"
#include "engine/OutputStage.h"
#include "tools/PatchUndo.h"

#include <atomic>

/**
 * @class HarmoniaAudioProcessor
 * @brief Main JUCE audio processor for the Harmonia synthesizer.
 *
 * This class contains the complete audio engine
 * of the plugin.
 *
 * Core features:
 * - Polyphonic synthesis engine
 * - Real-time MIDI synthesis
 * - Audio DSP processing
 * - Parameter automation support
 * - Plugin state persistence
 * - Oscilloscope audio monitoring
 *
 * DSP chain:
 * MIDI Input
 * → Synth Voices
 * → Reverb
 * → Oscilloscope Tap
 * → Audio Output
 */
class HarmoniaAudioProcessor : public juce::AudioProcessor
{
public:
    /**
     * @brief Creates the audio processor.
     *
     * Initializes:
     * - Audio buses
     * - Parameter tree state
     * - Parameter references
     * - Backend (no disk or network access in its constructor)
     */
    HarmoniaAudioProcessor();

    /**
     * @brief Destroys the processor.
     *
     * Sends any pending palette change to the server (non blocking).
     */
    ~HarmoniaAudioProcessor() override;

    /**
     * @brief Prepares DSP resources before playback starts.
     *
     * Initializes:
     * - Synth voices
     * - Reverb DSP
     * - Playback sample rate
     *
     * @param sampleRate Current playback sample rate.
     * @param samplesPerBlock Maximum block size.
     */
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;

    /**
     * @brief Releases playback resources.
     */
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations

    /**
     * @brief Validates supported audio bus layouts.
     *
     * Supports:
     * - Mono
     * - Stereo
     *
     * @param layouts Proposed bus layout.
     * @return True if supported.
     */
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

   #endif

    /**
     * @brief Main real-time audio processing callback.
     *
     * Processing stages:
     * - MIDI processing
     * - Synth rendering
     * - Reverb processing
     * - Oscilloscope monitoring
     *
     * The backend must NEVER be called from here (locks, files, HTTP).
     *
     * @param buffer Audio buffer to process.
     * @param midiMessages MIDI event buffer.
     */
    void processBlock(juce::AudioBuffer<float>&,
                      juce::MidiBuffer&) override;

    /**
     * @brief Creates the plugin editor.
     *
     * @return Pointer to the editor instance.
     */
    juce::AudioProcessorEditor* createEditor() override;

    /**
     * @brief Indicates that the plugin provides an editor.
     *
     * @return Always true.
     */
    bool hasEditor() const override;

    /**
     * @brief Returns the plugin name.
     */
    const juce::String getName() const override;

    /**
     * @brief Indicates MIDI input support.
     */
    bool acceptsMidi() const override;

    /**
     * @brief Indicates MIDI output support.
     */
    bool producesMidi() const override;

    /**
     * @brief Indicates whether the plugin is a MIDI effect.
     */
    bool isMidiEffect() const override;

    /**
     * @brief Returns the plugin tail duration.
     *
     * Mostly determined by the reverb effect.
     */
    double getTailLengthSeconds() const override;

    /**
     * @brief Returns the number of programs.
     */
    int getNumPrograms() override;

    /**
     * @brief Returns the current program index.
     */
    int getCurrentProgram() override;

    /**
     * @brief Changes the current program.
     *
     * @param index Program index.
     */
    void setCurrentProgram(int index) override;

    /**
     * @brief Returns the name of a program.
     *
     * @param index Program index.
     */
    const juce::String getProgramName(int index) override;

    /**
     * @brief Renames a program.
     *
     * @param index Program index.
     * @param newName New program name.
     */
    void changeProgramName(int index,
                           const juce::String& newName) override;

    /**
     * @brief Serializes plugin state.
     *
     * Stores:
     * - Parameter values
     * - Automation state
     *
     * Never store the session or the access token here: it would end up
     * in the project files.
     *
     * @param destData Destination memory block.
     */
    void getStateInformation(juce::MemoryBlock& destData) override;

    /**
     * @brief Restores plugin state.
     *
     * @param data Serialized state data.
     * @param sizeInBytes Data size.
     */
    void setStateInformation(const void* data,
                             int sizeInBytes) override;

    /**
     * @brief Returns the shared MIDI keyboard state.
     */
    juce::MidiKeyboardState& getKeyboardState();

    /**
     * @brief Returns the parameter tree state.
     */
    juce::AudioProcessorValueTreeState& getAPVTS()
    {
        return apvts;
    }

    /**
     * @brief Returns the backend (auth, session, AI, palette sync).
     *
     * Lives as long as the processor. Call it from the message thread
     * or from background threads, never from processBlock().
     * Callbacks to UI components must go through
     * juce::Component::SafePointer + MessageManager::callAsync, because
     * the editor can be closed while a request is in flight.
     */
    /** Annuler / rétablir sur le patch (Ctrl+Z / Ctrl+Y). Vit avec le plugin, pas avec la fenêtre. */
    PatchUndo& getPatchUndo() noexcept { return patchUndo; }

    BackendManager& getBackend()
    {
        return *backend;
    }

    /** @brief The recorded instruments of the sample source (folder, status, credits). */
    SampleLibrary& getSampleLibrary()
    {
        return *samples;
    }

    /**
     * @brief Attaches an oscilloscope component.
     *
     * The oscilloscope receives processed audio samples
     * during playback for waveform visualization.
     *
     * @param osc Oscilloscope instance.
     */
    void setOscilloscope(OscilloscopeComponent* osc);

    /**
     * @brief Crête de sortie (0..1, après volume et limiteur) depuis le dernier appel,
     *        puis remise à zéro. Pour le vumètre (thread UI) ; sans verrou.
     */
    float takeOutputPeak() noexcept { return outputPeak.exchange (0.0f); }

    /** Nombre de fois où une valeur non finie (NaN, infini) a été interceptée en sortie
        (voix et effets remis à zéro à chaque fois). 0 en temps normal. */
    int getNonFiniteRecoveries() const noexcept { return nonFiniteRecoveries.load(); }

private:
    /**
     * AudioProcessorValueTreeState storing all plugin parameters.
     */
    juce::AudioProcessorValueTreeState apvts;

    /** Historique annuler / rétablir des actions de l'utilisateur (après apvts : il le lit). */
    PatchUndo patchUndo { apvts };

    /** Physical value of every charter v3 parameter (audio thread). */
    HarmoniaParams::AtomicRefs paramRefs;

    /** What the voices play in the current block (analog patch, DX7 voice, engine), shared with the effects. */
    HarmoniaPatches patches;

    /** Recorded instruments of the sample source, decoded in the background, shared by every instance of the
        process. Declared before the synthesiser: it outlives the voices that play its instruments. */
    juce::SharedResourcePointer<SampleLibrary> samples;
    SampleLibrary::Client sampleClient { *samples };

    /**
     * Polyphonic synthesizer engine.
     */
    juce::Synthesiser synth;

    bool lastDx7Mode = false;

    /**
     * Shared MIDI keyboard state used by the UI
     * and MIDI processing pipeline.
     */
    juce::MidiKeyboardState keyboardState;

    /** Chorus, delay and reverb on the mix of the voices, analog or DX7. */
    harmonia::Effects effects;

    /** Stereo scratch for the effects when the output is mono. */
    juce::AudioBuffer<float> effectsScratch;

    /** Volume de sortie (dB, hors charte), lissé pour éviter les clics. */
    std::atomic<float>* outputVolumeDb = nullptr;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGain;

    /** Plus haute crête de sortie depuis la dernière lecture du vumètre. */
    std::atomic<float> outputPeak { 0.0f };

    /** Volume + limiteur doux sur tout le buffer (les deux moteurs).
        Renvoie false si une valeur non finie a été remplacée par du silence. */
    bool applyOutputStage (juce::AudioBuffer<float>& buffer, int numSamples) noexcept;

    /** Gain total de sortie : marge moteur (-12 dB) + volume choisi. Le volume au minimum
        (-60 dB ou moins) coupe toujours complètement le son. */
    static float outputGainFor (float volumeDb) noexcept
    {
        if (volumeDb <= harmonia::output::silenceDb)
            return 0.0f;

        return harmonia::output::dbToGain (volumeDb + harmonia::output::engineHeadroomDb);
    }

    std::atomic<int> nonFiniteRecoveries { 0 };

    /**
     * Optional oscilloscope visualization target.
     */
    OscilloscopeComponent* oscilloscope = nullptr;   // protégé par oscLock (UI : bloquant, audio : try-lock)

    /**
     * Synchronization lock protecting oscilloscope access.
     */
    juce::CriticalSection oscLock;

    /**
     * Backend facade (auth, session, AI, palette sync).
     * Owned here so it survives the editor being closed and reopened.
     */
    std::shared_ptr<BackendManager> backend = std::make_shared<BackendManager>();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HarmoniaAudioProcessor)
};