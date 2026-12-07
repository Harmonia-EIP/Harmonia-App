/**
 * @file MainComponent.h
 * @brief Main synthesizer interface component for Harmonia.
 *
 * MainComponent is the central graphical interface of the Harmonia plugin.
 * It assembles all synthesis sections, visualizers, controls, AI generation
 * tools, preset management, and user session interactions into a single UI.
 *
 * Features:
 * - Full synthesizer parameter interface
 * - Oscillator, filter, LFO, FX, and envelope sections
 * - Oscilloscope and waveform visual feedback
 * - AI-powered preset generation
 * - Dynamic AI model list fetched from the backend (GET /ai/models)
 * - Generation history (load / delete / clear) fetched with the profile
 * - Preset loading and saving
 * - Session-aware user interface
 * - Animated particle background effects
 * - Responsive layout management
 * - Per-user 3-colour palette synced with the backend
 *
 * UI Sections:
 * - Oscillator 1 / Mix
 * - Filter and modulation
 * - Oscillator 2
 * - Effects
 * - LFO modulation
 * - Amplitude envelope
 * - Display / oscilloscope
 * - MIDI keyboard input
 *
 * The component communicates directly with:
 * - HarmoniaAudioProcessor
 * - BackendManager
 * - APVTS parameter system
 *
 * Threading:
 * - AI preset generation is executed asynchronously
 * - The AI model list is fetched asynchronously after the UI is created
 * - History deletion is sent to the backend asynchronously
 * - Palette sync is debounced and executed asynchronously by the backend
 * - UI updates are dispatched safely through JUCE message thread callbacks
 *
 * Lifetime:
 * - Owns all UI controls and visualizers
 * - Registers/unregisters oscilloscope safely with processor
 */
#pragma once

#define JUCE_USE_NATIVE_FILECHOOSERS 1

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

#include "themes/HarmoniaPalette.h"
#include "themes/HiveLookAndFeel.h"
#include "themes/PaletteSelector.h"

#include "backend/BackendManager.h"

#include "components/SynthComponent.h"
#include "components/OscilloscopeComponent.h"
#include "components/SectionPanel.h"
#include "components/EngineBadge.h"
#include "components/KnobControl.h"
#include "components/DisplayScreen.h"
#include "components/ParticleField.h"
#include "components/EnvelopeVisualizer.h"
#include "components/LfoVisualizer.h"
#include "components/WaveformSelector.h"
#include "components/OutputStrip.h"
#include "components/TooltipVeil.h"
#include "tools/Tooltips.h"

#include "sections/HeaderComponent.h"

#include "config/AiConfig.h"
#include "config/AppConfig.h"
#include "parameters/HarmoniaParameters.h"
#include "tools/PresetLoader.h"
#include "tools/Alert.h"
#include "tools/ParamRandomizer.h"
#include "update/UpdateChecker.h"
#include "update/UpdateDialog.h"

namespace UiState
{
    inline const juce::Identifier identity     { "ui_identity" };
    inline const juce::Identifier themeId      { "ui_theme_id" };
    inline const juce::Identifier customColour { "ui_custom_colour" };
    inline const juce::Identifier paletteSlot  { "ui_palette_slot" };
    inline const juce::Identifier presetName   { "ui_preset_name" };
    inline const juce::Identifier modelId      { "ui_model_id" };     // modèle IA du son en cours
    inline const juce::Identifier modelName    { "ui_model_name" };
    inline const juce::Identifier savedPresets { "ui_saved_presets" };  // ancien stockage local, migré vers le serveur
    inline const juce::Identifier keyLayout    { "ui_key_layout" };   // "azerty" / "qwerty" (pas lié au compte)
}

class MainComponent : public juce::Component,
                      private juce::Timer
{
public:
    /**
     * @brief Constructs the main plugin interface.
     *
     * Initializes:
     * - Look and feel
     * - Visual sections
     * - Parameter controls
     * - Oscilloscope routing
     * - Preset management
     * - AI generation tools
     * - Palette restoration / sync callbacks
     * - History callbacks (select / delete / clear)
     *
     * @param p Reference to the audio processor.
     * @param be Backend manager used for AI and session communication.
     * @param session Current authenticated user session.
     * @param models Optional initial AI model list. Usually empty: the list is
     *               fetched asynchronously by refreshModelsAsync() right after
     *               construction (connected users only).
     */
    MainComponent (HarmoniaAudioProcessor& p,
                   BackendManager& be,
                   const UserSession& session,
                   const AIModelList& models = {});

    /**
     * @brief Destructor.
     *
     * Safely unregisters oscilloscope from the processor
     * and resets look-and-feel ownership.
     */
    ~MainComponent() override;

    /**
     * @brief Paints the main background and header visuals.
     *
     * Draws:
     * - Global background
     * - Header gradient
     * - Accent separators
     *
     * @param g JUCE graphics context.
     */
    void paint (juce::Graphics&) override;

    /**
     * @brief Updates layout positions and component sizing.
     *
     * Handles:
     * - Responsive section placement
     * - Header/button layout
     * - Keyboard sizing
     * - Visualizer sizing
     * - Dynamic knob arrangement
     */
    void resized() override;

    /**
     * @brief After a click anywhere in the plugin (knob, button, selector…),
     *        gives keyboard focus back to the piano so the computer keys play
     *        notes right away. Clicks in a text field keep their focus.
     *
     * Registered on all children with addMouseListener (this, true).
     */
    void mouseUp (const juce::MouseEvent& e) override;

    /** Clic sur un knob / sélecteur : point d'annulation (Ctrl+Z revient à avant ce geste). */
    void mouseDown (const juce::MouseEvent& e) override;

    /** Ctrl+Z : annuler, Ctrl+Y ou Ctrl+Maj+Z : rétablir (remontent du piano focalisé). */
    bool keyPressed (const juce::KeyPress& key) override;

    /** Contrôle (knob ou sélecteur) réglé par les flèches : le dernier cliqué, ou nullptr. */
    juce::Component* getArrowTarget() const noexcept { return arrowTarget.getComponent(); }

    /** Flèches : +1 / -1 pas sur la cible. Knob : 1 % de la course (0,2 % avec Maj) ;
        sélecteur / paramètre entier : un cran. false si pas de cible utilisable. */
    bool nudgeArrowTarget (int dir, bool fine);

    /**
     * @brief Callback triggered when user logs out.
     */
    std::function<void()> onLogout;


private:

    void refreshProfileAsync();

    /** Échec du chargement du profil : historique marqué "serveur injoignable". */
    std::function<void (bool)> profileFailedHandler();

    /** Fenêtre du plugin redevenue active (retour depuis le navigateur, le DAW...) :
        on redemande le profil, pour un pseudo / une palette changés sur le site entre-temps.
        Détection par le focus de la FENÊTRE (ComponentPeer), vérifié 2 fois par seconde :
        le focus clavier JUCE, lui, n'est pas toujours rendu quand on part sur une autre appli.
        Au plus une requête toutes les profileResyncMinMs (allers-retours rapides). */
    void timerCallback() override;
    bool isWindowActive() const;
    bool windowActive = false;
    juce::uint32 lastProfileSyncMs = 0;
    static constexpr juce::uint32 profileResyncMinMs = 3000;

    /** Gives focus to the piano on the next message loop, unless a text field
        outside this component (history search…) has just taken it. */
    /** evenFromOwnTextField : true reprend le focus même au prompt (requête lancée...). */
    void focusKeyboardSoon (bool evenFromOwnTextField = true);

    // Mise à jour (RELEASING.md) : latest.json lu en fond, pastille dans le header,
    // fenêtre par-dessus l'interface (ouverte d'office si la mise à jour est obligatoire)
    void checkForUpdatesAsync();
    void showUpdateDialog();
    void closeUpdateDialog();

    juce::Component::SafePointer<juce::Component> arrowTarget;
    void setArrowTarget (juce::Component* c);

    /**
     * Custom by default: the header restores the user palette (setSlots)
     * in its constructor, and applyTheme() must not overwrite it with a
     * built-in theme.
     */
    HarmoniaPalette::Theme currentTheme { HarmoniaPalette::Theme::Custom };

    void applyTheme();

    static void repaintAllChildren (juce::Component& root)
    {
        root.repaint();
        for (int i = 0; i < root.getNumChildComponents(); ++i)
            repaintAllChildren (*root.getChildComponent(i));
    }

    /** Reference to the main audio processor. */
    HarmoniaAudioProcessor& processor;

    /** Backend communication manager. */
    BackendManager& backend;

    /** Current authenticated user session. */
    UserSession session;

    //==========================================================================
    // Look & feel / visuals

    /** Custom Harmonia look-and-feel implementation. */
    HiveLookAndFeel lookAndFeel;

    void saveThemeToState (int slot = -1);
    void setPresetName (const juce::String& name);
    void restorePresetLabel();

    //==========================================================================
    // Presets enregistrés (capsule ⇄ en mode Enregistrés)

    /** "+" puis ✓ du menu Enregistrés : enregistre l'état actuel dans « My presets ». */
    void saveCurrentPreset (const juce::String& chosenName);
    void loadSavedPreset (const SavedPreset& preset);
    // Modèle IA qui a fait le son en cours (gardé dans le state, envoyé au Save) ; vide : inconnu
    void setCurrentModel (const juce::String& id, const juce::String& name);
    void pushSavedPresets();
    void refreshPresetsAsync (bool throttle);
    void removeSavedPresetAsync (const SavedPreset& preset);
    void fetchAndLoadPresetAsync (int presetId);
    std::vector<SavedPreset> readLegacySavedPresets() const;

    std::vector<SavedPreset> savedPresets;         // « My presets » (GET /library)
    std::vector<SavedPreset> sharedPresets;        // « Shared with me »
    std::vector<SavedPreset> legacySavedPresets;   // anciens presets locaux, à envoyer au serveur
    juce::uint32 lastPresetSyncMs = 0;

    void activatePalette();


    /** Applique le niveau d'info-bulles (Tooltips::level) à tout le plugin, header compris. */
    Tooltips::Window tooltipWindow { this, 1000 };

    /** Animated particle background layer. */
    ParticleField particles;

    //==========================================================================
    // Header UI

    std::unique_ptr<HeaderComponent> headerComponent;

    //==========================================================================
    // Section containers

    std::unique_ptr<SectionPanel> oscMixPanel;
    std::unique_ptr<SectionPanel> filterPanel;
    std::unique_ptr<SectionPanel> screenPanel;
    std::unique_ptr<SectionPanel> lfoPanel;
    std::unique_ptr<SectionPanel> osc2Panel;
    std::unique_ptr<SectionPanel> fxPanel;
    std::unique_ptr<SectionPanel> ampPanel;

    /** Volume de sortie + vumètre, sous l'oscilloscope (agit sur les deux moteurs, reste actif en DX7). */
    std::unique_ptr<OutputStrip> outputStrip;

    // contenu de chaque panneau (appelés par resized)
    void layoutAmp();
    void layoutOsc1();
    void layoutFilter();
    void layoutDisplay();
    void layoutLfo();
    void layoutOsc2();
    void layoutFx();

    //==========================================================================
    // Visualizers & displays

    /** Audio waveform oscilloscope. */
    OscilloscopeComponent oscilloscope;

    /** Display wrapper around oscilloscope. */
    DisplayScreen displayScreen;

    /** MIDI keyboard component. */
    SynthComponent synthComponent;

    /** ADSR envelope visualizer. */
    EnvelopeVisualizer ampEnvViz;

    /** LFO waveform visualizer. */
    LfoVisualizer lfoViz;

    //==========================================================================
    // Oscillator 1 controls

    /** Oscillator 1 waveform selector. */
    std::unique_ptr<WaveformSelector> osc1WaveSel;

    /** Oscillator mix control. */
    std::unique_ptr<KnobControl> oscMixKnob;

    /** Noise level control. */
    std::unique_ptr<KnobControl> noiseLevelKnob;

    //==========================================================================
    // Filter controls

    /** Filter cutoff frequency control. */
    std::unique_ptr<KnobControl> filterCutoffKnob;

    /** Filter resonance control. */
    std::unique_ptr<KnobControl> filterResoKnob;

    /** Filter type selector. */
    std::unique_ptr<FilterTypeSelector> filterTypeSel;

    /** Filter envelope modulation amount control. */
    std::unique_ptr<KnobControl> filterEnvAmtKnob;

    /** Filter envelope decay control. */
    std::unique_ptr<KnobControl> filterEnvDecayKnob;

    /** Velocity-to-filter modulation control. */
    std::unique_ptr<KnobControl> velocityFilterKnob;

    //==========================================================================
    // LFO controls

    /** LFO rate control. */
    std::unique_ptr<KnobControl> lfoRateKnob;

    /** LFO-to-pitch modulation control. */
    std::unique_ptr<KnobControl> lfoToPitchKnob;

    /** LFO-to-cutoff modulation control. */
    std::unique_ptr<KnobControl> lfoToCutoffKnob;

    //==========================================================================
    // Oscillator 2 controls

    /** Oscillator 2 waveform selector. */
    std::unique_ptr<WaveformSelector> osc2WaveSel;

    /** Oscillator 2 detune control. */
    std::unique_ptr<KnobControl> osc2DetuneKnob;

    //==========================================================================
    // FX controls

    /** Distortion amount control. */
    std::unique_ptr<KnobControl> distortionKnob;

    /** Reverb mix control. */
    std::unique_ptr<KnobControl> reverbKnob;

    //==========================================================================
    // v3: the essential new parameters only; the others are set by the AI, saved in
    // presets and automatable from the host, but not shown

    std::unique_ptr<KnobControl> unisonVoicesKnob;   ///< Osc 1 / Mix: thickness
    std::unique_ptr<KnobControl> unisonDetuneKnob;   ///< Osc 1 / Mix: unison spread (dimmed with one voice)
    std::unique_ptr<KnobControl> stereoWidthKnob;    ///< Osc 1 / Mix: stereo width
    std::unique_ptr<KnobControl> osc2CoarseKnob;     ///< Osc 2: interval in semitones
    std::unique_ptr<FilterSlopeSelector> filterSlopeSel;  ///< Filter: 12 / 24 dB, in the title row
    std::unique_ptr<KnobControl> delayMixKnob;       ///< Effects: echo level
    std::unique_ptr<KnobControl> reverbSizeKnob;     ///< Effects: reverb size

    //==========================================================================
    // DX7 mode: a badge says so; the shown controls act on the DX7 too, except the oscillators' own settings

    EngineBadge engineBadge;

    /** The settings of the analog oscillators (waveforms, mix, detune, interval): dimmed in DX7 mode. */
    std::vector<juce::Component*> oscillatorOnlyControls() const;

    /** Les six sections de paramètres (Osc 1, Filter, LFO, Osc 2, Effects, Amp Envelope). */
    std::vector<SectionPanel*> analogPanels() const;

    /** Paramètres verrouillables contenus dans un panneau. */
    std::vector<LockableControl*> lockablesIn (const SectionPanel& panel) const;

    /** Met à jour le point de chaque section (aucun / une partie / tout gardé). */
    void refreshSectionLocks();

    /** Clic sur le point d'une section : tout garder, ou tout libérer si tout est déjà gardé. */
    void toggleSectionLock (SectionPanel& panel);
    std::unique_ptr<juce::ParameterAttachment> engineWatch;
    std::unique_ptr<juce::ParameterAttachment> unisonWatch;
    void showEngine (bool dx7);

    //==========================================================================
    // ADSR controls

    /** Envelope attack control. */
    std::unique_ptr<KnobControl> attackKnob;

    /** Envelope decay control. */
    std::unique_ptr<KnobControl> decayKnob;

    /** Envelope sustain control. */
    std::unique_ptr<KnobControl> sustainKnob;

    /** Envelope release control. */
    std::unique_ptr<KnobControl> releaseKnob;

    std::vector<LockableControl*> lockables;
    void setRefineUi (bool refine);
    juce::StringArray getLockedParamIds() const;

    //==========================================================================
    // Utilities

    /** File chooser used for preset loading/saving. */
    std::unique_ptr<juce::FileChooser> chooser;

    UpdateChecker::Info updateInfo;
    std::unique_ptr<UpdateDialog> updateDialog;

    //==========================================================================
    // Internal helpers

    /**
     * @brief Creates and registers all parameter controls.
     *
     * Instantiates:
     * - Knobs
     * - Selectors
     * - Modulation controls
     */
    void buildControls();

    /**
     * @brief Connects button callbacks and interactions.
     */
    void wireHeaderButtons();

    /**
     * @brief Registers particle feedback interactions for a control.
     *
     * Adds animated particle bursts when controls are rapidly tweaked.
     *
     * @param c Component to monitor.
     */
    void registerJuiceFor (juce::Component* c);

    /**
     * @brief Opens and loads a preset file.
     */
    void doLoadPreset();

    /**
     * @brief Saves current synthesizer state as a preset.
     */
    void doSavePreset();


    void refreshHistoryAsync();
    void touchHistoryAsync (int entryId);
    /**
     * @brief Loads a history entry into the synth parameters.
     *
     * Generate mode: every parameter is replaced.
     * Refine mode: locked parameters keep their current value.
     */
    void loadHistoryEntry (const HeaderComponent::HistoryList::value_type& entry);

    /**
     * @brief Fetches the AI model list (GET /ai/models) on a background thread
     *        and updates the header menu when it arrives.
     *
     * Does nothing for guests. On network failure the header keeps its current
     * state and generation still works through the "latest" model.
     */
    void refreshModelsAsync();

    void doGenerateWithAi();
    void doRefineWithAi();
    bool getAiPrompt (juce::String& prompt);
    void runAiRequest (std::function<AiResult()> request, juce::StringArray lockedIds,
                       const juce::String& prompt);
    void showAiError (const AiResult& result);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};