/**
 * @file SampleLibrary.h
 * @brief The recorded instruments installed on this machine, decoded in the background for the sample source.
 *
 * The sample packs (Harmonia-AI samples/README.md) are not in the plugin but in one folder (catalog.json,
 * CREDITS.md, one sub-folder per library) that the installers put where the plugin and the standalone app both
 * look. In this order (defaultFolder):
 * - the folder in the HARMONIA_SAMPLES_DIR environment variable,
 * - the one of the installers (sharedFolder): /Library/Application Support/Harmonia/Samples on macOS,
 *   C:\\ProgramData\\Harmonia\\Samples on Windows,
 * - "Harmonia Samples" next to the plugin or the app, or in the user's Music folder,
 * - in the user's application data (Harmonia/Samples).
 *
 * One library serves every instance of the process (juce::SharedResourcePointer in the processor): a grand piano
 * holds 1.3 GB, four tracks playing it must not hold it four times. Each instance says what it plays through its
 * own Client.
 *
 * The audio thread says which instrument the patch plays (want) and takes it once decoded (get): nothing is
 * read from disk or allocated on the audio thread. Instruments stay in memory (16-bit) up to a budget; the
 * least recently wanted ones are let go first, and freed on the library's own thread once no voice plays them.
 */

#pragma once

#include "../JuceHeader.h"
#include "../parameters/HarmoniaCharter.h"
#include "HarmoniaSamples.h"

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

class SampleLibrary : private juce::Thread
{
public:
    /** What the sample source can do with an instrument right now. */
    enum class Status
    {
        none,          ///< no instrument chosen (choice 0)
        notInstalled,  ///< no sample pack in the folder
        notInPack,     ///< the installed packs do not hold this instrument
        loading,       ///< being decoded in the background
        ready,
        failed         ///< a file could not be read
    };

    static constexpr int choices = (int) HarmoniaCharter::sampleInstrumentIds.size() + 1;  // 0 = none

    explicit SampleLibrary (juce::File folder = defaultFolder(), std::size_t memoryBudget = defaultBudget());
    ~SampleLibrary() override;

    /** One user of the library (a plugin instance): the instrument it plays stays loaded as long as it wants it. */
    class Client
    {
    public:
        explicit Client (SampleLibrary& library);
        ~Client();
        /** Audio thread, each block: the instrument the patch plays (0 = none). Decoded in the background if needed. */
        void want (int choice) noexcept { wanted.store (choice); }

    private:
        friend class SampleLibrary;
        SampleLibrary& library;
        std::atomic<int> wanted { 0 };

        JUCE_DECLARE_NON_COPYABLE (Client)
    };

    /** Decoded audio kept for the whole process: a quarter of the machine's memory, 512 MB to 2.5 GB. An
        instrument someone plays is kept even beyond it. */
    static std::size_t defaultBudget();

    /** The first of the folders above that holds a pack, else the one of the installers. */
    static juce::File defaultFolder();
    /** Where the installers put the sounds, for every user of the machine. */
    static juce::File sharedFolder();
    /** VERSION.txt of a pack ("1.0.0"); empty when there is none. */
    static juce::String versionOf (const juce::File& pack);
    /** The "Harmonia Samples" folder next to the outermost .vst3 / .app holding `executable` (the folder the
        download asks to drop both into), or an empty File when `executable` is in no such bundle. */
    static juce::File folderNextTo (const juce::File& executable);
    static constexpr const char* folderName = "Harmonia Samples";
    /** The folder that holds a pack in `place`/Harmonia Samples: itself, or the same name once more inside it
        (Windows unpacks an archive into a folder of its own). An empty File when there is none. */
    static juce::File packIn (const juce::File& place);

    juce::File getFolder() const;
    /** Message thread: use another folder (the instruments of the previous one are let go). */
    void setFolder (const juce::File& folder);
    bool isInstalled() const;

    /** As Client::want, for a library used on its own (tests). */
    void want (int choice) noexcept;
    /** Audio thread: the decoded instrument, or nullptr while it is not ready. */
    std::shared_ptr<const harmonia::SampledInstrument> get (int choice) const noexcept;

    Status status (int choice) const noexcept;
    /** The credits of the installed packs (CREDITS.md), to show to the user. */
    juce::String credits() const;
    std::size_t loadedBytes() const;

    /** Tests and offline renders: wait until `choice` is ready (or failed / absent). */
    bool waitUntilReady (int choice, int timeoutMs);

    /** Tests: called on the library's thread before an instrument is decoded; may throw std::bad_alloc, as a
        machine out of memory does. Set it before anything is wanted. */
    std::function<void (int choice)> beforeDecoding;

private:
    void run() override;
    void scanFolder();
    std::shared_ptr<harmonia::SampledInstrument> decode (int choice, const juce::var& entry);
    void letGo (int choice);
    void makeRoom (std::size_t needed, const std::vector<int>& keep);
    /** What every client plays, without repeats. */
    std::vector<int> wantedChoices() const;
    void load (int choice, const std::vector<int>& keep);

    mutable juce::CriticalSection lock;  // folder, catalogue, clients (never taken by the audio thread)
    std::vector<Client*> clients;
    juce::File folder;
    juce::var catalogue;                 // id -> catalogue entry
    bool installed = false;
    std::size_t budget;

    std::array<std::shared_ptr<const harmonia::SampledInstrument>, (std::size_t) choices> slots;  // atomic_load / atomic_store
    std::array<std::atomic<int>, (std::size_t) choices> states;
    std::atomic<int> wanted { 0 };
    std::atomic<bool> rescan { true };   // stays true until the folder asked for has been read
    std::atomic<int> generation { 0 };   // bumped by setFolder: a scan that started before is not the last
    std::vector<int> recent;  // decoded choices, least recently wanted first
    std::vector<std::shared_ptr<const harmonia::SampledInstrument>> graveyard;
    juce::AudioFormatManager formats;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleLibrary)
};
