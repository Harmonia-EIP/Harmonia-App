#include <catch2/catch_test_macros.hpp>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>

#include "PluginProcessor.h"

#include <atomic>
#include <thread>

// Le plugin en conditions réelles d'hôte (retours d'ATP : crashs en mode VST3 et dans le
// menu Audio / MIDI) :
//  - le VRAI Harmonia.vst3 (celui qui est livré) chargé comme le fait un DAW : notes tenues
//    plusieurs minutes, éditeur ouvert / fermé pendant que l'audio tourne, plusieurs
//    instances, sauvegarde / rechargement du projet, changements de configuration audio,
//    MIDI de tous types ;
//  - le panneau Audio / MIDI du Standalone (Options > Audio/MIDI Settings) ouvert, fermé,
//    et configuration audio changée pendant que le plugin joue.
//
// HARMONIA_VST3_PATH : défini par tests/CMakeLists.txt (bundle VST3 construit avec les tests).

namespace
{
    void pump (int ms = 30)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (ms);
    }

    std::unique_ptr<juce::AudioPluginInstance> loadVst3 (double rate = 48000.0, int block = 512)
    {
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> types;
        format.findAllTypesForFile (types, HARMONIA_VST3_PATH);

        if (types.isEmpty())
            return {};

        juce::String error;
        auto instance = format.createInstanceFromDescription (*types[0], rate, block, error);
        INFO ("chargement du VST3 : " << error);
        return instance;
    }

    bool isSane (const juce::AudioBuffer<float>& b)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float v = b.getSample (ch, i);
                if (! std::isfinite (v) || std::abs (v) > 1.0f)
                    return false;
            }
        return true;
    }

    /** Joue `blocks` blocs sur une instance (comme un hôte : buffer de toutes les sorties). */
    bool play (juce::AudioPluginInstance& p, int blocks, int block,
               const std::function<void (int, juce::MidiBuffer&)>& midiFor = {})
    {
        const int channels = juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels());
        juce::AudioBuffer<float> buffer (juce::jmax (1, channels), block);

        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer midi;
            if (midiFor)
                midiFor (b, midi);

            buffer.clear();
            p.processBlock (buffer, midi);

            if (! isSane (buffer))
                return false;
        }
        return true;
    }

    const std::initializer_list<int> chord { 36, 48, 55, 60, 64, 67, 72, 76, 79, 84, 88, 96 };

    void chordOn (int b, juce::MidiBuffer& m)
    {
        if (b == 0)
            for (const int n : chord)
                m.addEvent (juce::MidiMessage::noteOn (1, n, 1.0f), 0);
    }
}

// ============================================================
// Le vrai Harmonia.vst3, chargé comme dans un DAW
// ============================================================

TEST_CASE ("VST3 : le plugin livré se charge et se présente correctement", "[vst3]")
{
    auto p = loadVst3();
    REQUIRE (p != nullptr);

    CHECK (p->getName() == "Harmonia");
    CHECK (p->acceptsMidi());
    CHECK (p->getTotalNumOutputChannels() >= 1);
    CHECK (p->getParameters().size() >= (int) HarmoniaCharter::params.size());   // charte + volume
}

TEST_CASE ("VST3 : 12 notes tenues 2 minutes", "[vst3][long]")
{
    auto p = loadVst3();
    REQUIRE (p != nullptr);

    p->prepareToPlay (48000.0, 512);
    CHECK (play (*p, 120 * 48000 / 512, 512, chordOn));
    p->releaseResources();
}

TEST_CASE ("VST3 : éditeur ouvert / fermé 15 fois pendant que l'audio tourne", "[vst3][ui]")
{
    auto p = loadVst3();
    REQUIRE (p != nullptr);
    p->prepareToPlay (48000.0, 256);

    std::atomic<bool> stop { false }, insane { false };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> buffer (juce::jmax (1, p->getTotalNumOutputChannels()), 256);
        int b = 0;
        while (! stop.load())
        {
            juce::MidiBuffer midi;
            if (b++ % 40 == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 48 + b % 24, 1.0f), 0);
            buffer.clear();
            p->processBlock (buffer, midi);
            if (! isSane (buffer))
                insane = true;
        }
    });

    for (int i = 0; i < 15; ++i)
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditorIfNeeded());
        REQUIRE (editor != nullptr);
        editor->setVisible (true);
        pump (40);
        editor.reset();   // fermeture de la fenêtre du plugin dans le DAW
        pump (10);
    }

    stop = true;
    audio.join();
    CHECK_FALSE (insane.load());
    p->releaseResources();
}

TEST_CASE ("VST3 : 4 instances jouent ensemble puis sont retirées dans le désordre", "[vst3]")
{
    std::vector<std::unique_ptr<juce::AudioPluginInstance>> instances;
    for (int i = 0; i < 4; ++i)
    {
        instances.push_back (loadVst3());
        REQUIRE (instances.back() != nullptr);
        instances.back()->prepareToPlay (48000.0, 512);
    }

    for (int round = 0; round < 200; ++round)
        for (auto& p : instances)
            REQUIRE (play (*p, 1, 512, [&] (int, juce::MidiBuffer& m)
            {
                if (round % 20 == 0)
                    m.addEvent (juce::MidiMessage::noteOn (1, 40 + round % 40, 1.0f), 0);
            }));

    instances.erase (instances.begin() + 2);
    instances.erase (instances.begin());
    instances.clear();
    pump (100);
    SUCCEED ("pas de crash");
}

TEST_CASE ("VST3 : sauvegarde / rechargement du projet entre deux instances", "[vst3]")
{
    auto a = loadVst3();
    auto b = loadVst3();
    REQUIRE (a != nullptr);
    REQUIRE (b != nullptr);

    // Le wrapper VST3 de JUCE ajoute ~2000 paramètres "MIDI CC x|y" (mappage des contrôleurs
    // MIDI pour les hôtes) : ils ne font pas partie d'Harmonia et ne sont pas dans l'état
    // sauvegardé. On ne regarde que les paramètres du plugin.
    auto isHarmoniaParam = [] (juce::AudioProcessorParameter* prm)
    {
        return ! prm->getName (64).startsWith ("MIDI CC");
    };

    // Valeurs aux extrémités (0 ou 1) : exactes pour TOUS les paramètres. Une valeur comme
    // 0.3 n'existe pas pour un paramètre à crans (moteur, Coarse, forme du LFO, niveaux DX7
    // 0-99...) : le plugin la range au cran le plus proche, et la copie côté hôte garde 0.3.
    auto& params = a->getParameters();
    int touched = 0;
    for (int i = 0; i < params.size(); i += 7)
        if (isHarmoniaParam (params[i]))
        {
            params[i]->setValueNotifyingHost ((touched % 2) == 0 ? 1.0f : 0.0f);
            ++touched;
        }

    REQUIRE (touched > 20);

    juce::MemoryBlock state;
    a->getStateInformation (state);
    b->setStateInformation (state.getData(), (int) state.getSize());

    for (int i = 0; i < params.size(); i += 7)
    {
        if (! isHarmoniaParam (params[i]))
            continue;

        INFO (params[i]->getName (64));
        CHECK (std::abs (b->getParameters()[i]->getValue() - params[i]->getValue()) < 1e-3f);
    }

    // état corrompu (projet abîmé) : ignoré sans planter
    const char garbage[] = "pas un etat Harmonia";
    b->setStateInformation (garbage, (int) sizeof (garbage));
    b->setStateInformation (nullptr, 0);
    SUCCEED ("pas de crash");
}

TEST_CASE ("VST3 : changements de configuration audio, comme dans le menu Audio du DAW", "[vst3]")
{
    auto p = loadVst3();
    REQUIRE (p != nullptr);

    std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditorIfNeeded());   // fenêtre ouverte

    for (const auto& [rate, block] : { std::pair<double, int> { 44100.0, 512 }, { 96000.0, 64 }, { 48000.0, 2048 },
                                       { 192000.0, 1024 }, { 22050.0, 16 }, { 48000.0, 480 } })
    {
        INFO (rate << " Hz / " << block);
        p->releaseResources();
        p->setRateAndBufferSizeDetails (rate, block);
        p->prepareToPlay (rate, block);
        CHECK (play (*p, 60, block, chordOn));
        pump (5);
    }

    // mono puis stéréo, si l'hôte le propose
    for (const auto& set : { juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo() })
    {
        auto layout = p->getBusesLayout();
        if (layout.outputBuses.isEmpty())
            break;
        layout.outputBuses.getReference (0) = set;
        if (p->setBusesLayout (layout))
        {
            p->prepareToPlay (48000.0, 512);
            CHECK (play (*p, 60, 512, chordOn));
        }
    }

    // rendu hors temps réel (export / bounce) : comme un DAW, on passe en hors temps réel PUIS
    // on re-prépare avec la taille de bloc de l'export. Avant, le test envoyait des blocs de
    // 4096 à un plugin préparé pour 512 : interdit par VST3 (le wrapper de JUCE déborde de ses
    // tampons), d'où un plantage aléatoire selon la mémoire.
    p->releaseResources();
    p->setNonRealtime (true);
    p->setRateAndBufferSizeDetails (48000.0, 4096);
    p->prepareToPlay (48000.0, 4096);
    CHECK (play (*p, 200, 4096, chordOn));
    p->setNonRealtime (false);

    editor.reset();
}

TEST_CASE ("VST3 : MIDI de tous types, en rafale", "[vst3]")
{
    auto p = loadVst3();
    REQUIRE (p != nullptr);
    p->prepareToPlay (48000.0, 256);
    juce::Random rng (16);

    CHECK (play (*p, 3000, 256, [&] (int b, juce::MidiBuffer& m)
    {
        for (int k = 0; k < 40; ++k)
        {
            const int ch = 1 + rng.nextInt (16);
            const int pos = rng.nextInt (256);
            switch (rng.nextInt (11))
            {
                case 0:  m.addEvent (juce::MidiMessage::noteOn (ch, rng.nextInt (128), (juce::uint8) rng.nextInt (128)), pos); break;
                case 1:  m.addEvent (juce::MidiMessage::noteOff (ch, rng.nextInt (128)), pos); break;
                case 2:  m.addEvent (juce::MidiMessage::controllerEvent (ch, 64, rng.nextBool() ? 127 : 0), pos); break;   // sustain
                case 3:  m.addEvent (juce::MidiMessage::allNotesOff (ch), pos); break;
                case 4:  m.addEvent (juce::MidiMessage::allSoundOff (ch), pos); break;
                case 5:  m.addEvent (juce::MidiMessage::pitchWheel (ch, rng.nextInt (16384)), pos); break;
                case 6:  m.addEvent (juce::MidiMessage::channelPressureChange (ch, rng.nextInt (128)), pos); break;
                case 7:  m.addEvent (juce::MidiMessage::programChange (ch, rng.nextInt (128)), pos); break;
                case 8:  m.addEvent (juce::MidiMessage::controllerEvent (ch, rng.nextInt (128), rng.nextInt (128)), pos); break;
                case 9:  m.addEvent (juce::MidiMessage::aftertouchChange (ch, rng.nextInt (128), rng.nextInt (128)), pos); break;
                default:
                {
                    const juce::uint8 sysex[] = { 0x43, 0x10, 0x01, (juce::uint8) rng.nextInt (128) };   // sysex (type Yamaha)
                    m.addEvent (juce::MidiMessage::createSysExMessage (sysex, (int) sizeof (sysex)), pos);
                }
            }
        }
        juce::ignoreUnused (b);
    }));

    p->releaseResources();
}

// ============================================================
// Standalone : panneau Audio / MIDI (Options > Audio/MIDI Settings)
// ============================================================

TEST_CASE ("Standalone : panneau Audio / MIDI ouvert, fermé, configuration changée pendant le jeu", "[standalone][ui]")
{
    // même chaîne que l'appli Standalone : périphérique audio -> AudioProcessorPlayer -> plugin
    HarmoniaAudioProcessor processor;
    juce::AudioDeviceManager devices;
    const auto initError = devices.initialiseWithDefaultDevices (0, 2);

    juce::AudioProcessorPlayer player;
    player.setProcessor (&processor);
    devices.addAudioCallback (&player);
    devices.addMidiInputDeviceCallback ({}, &player);

    // le panneau avec les entrées / sorties MIDI, ouvert et fermé plusieurs fois
    for (int i = 0; i < 6; ++i)
    {
        juce::AudioDeviceSelectorComponent panel (devices, 0, 0, 1, 2,
                                                  true,    // entrées MIDI
                                                  true,    // sortie MIDI
                                                  true, false);
        panel.setSize (500, 450);
        pump (60);
    }

    // une vraie carte son est là (pas sur un serveur de CI) : on change la configuration
    // comme dans le panneau, pendant que le plugin joue
    if (auto* device = devices.getCurrentAudioDevice())
    {
        auto setup = devices.getAudioDeviceSetup();

        for (const int size : device->getAvailableBufferSizes())
        {
            setup.bufferSize = size;
            devices.setAudioDeviceSetup (setup, true);
            pump (80);
        }

        for (const double rate : device->getAvailableSampleRates())
        {
            setup.sampleRate = rate;
            devices.setAudioDeviceSetup (setup, true);
            pump (80);
        }
    }
    else
    {
        WARN ("pas de périphérique audio (" << initError << ") : seul le panneau a été testé");
    }

    // active / désactive toutes les entrées MIDI, comme les cases du panneau
    for (const auto& input : juce::MidiInput::getAvailableDevices())
    {
        devices.setMidiInputDeviceEnabled (input.identifier, true);
        pump (20);
        devices.setMidiInputDeviceEnabled (input.identifier, false);
    }

    devices.removeMidiInputDeviceCallback ({}, &player);
    devices.removeAudioCallback (&player);
    player.setProcessor (nullptr);
    devices.closeAudioDevice();
    SUCCEED ("pas de crash");
}
