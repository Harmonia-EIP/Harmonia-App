#include "SampleLibrary.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>

namespace
{
    // starved: there was not enough memory; tried again once another instrument is let go
    enum State : int { idle = 0, decoding = 1, decoded = 2, broken = 3, starved = 4 };

    constexpr int readFrames = 65536;  // files are decoded by pieces: a long recording needs no big buffer

    std::int16_t toInt16 (float x) noexcept
    {
        return (std::int16_t) std::lround (juce::jlimit (-1.0f, 32767.0f / 32768.0f, x) * 32768.0f);
    }

    juce::String idOf (int choice)
    {
        const auto id = HarmoniaCharter::sampleInstrumentIds[(std::size_t) (choice - 1)];
        return juce::String::fromUTF8 (id.data(), (int) id.size());
    }

    bool isAttack (const juce::var& region)
    {
        return region.getProperty ("trigger", "attack").toString() == "attack";
    }

    std::size_t estimatedBytes (const juce::var& entry)
    {
        std::size_t total = 0;
        if (auto* regions = entry.getProperty ("regions", {}).getArray())
            for (const auto& r : *regions)
                if (isAttack (r))
                    total += (std::size_t) (juce::int64) r.getProperty ("frames", 0)
                           * (std::size_t) (int) r.getProperty ("channels", 1) * sizeof (std::int16_t);
        return total;
    }
}

SampleLibrary::SampleLibrary (juce::File f, std::size_t memoryBudget)
    : juce::Thread ("Harmonia samples"), folder (std::move (f)), budget (memoryBudget)
{
    for (auto& s : states)
        s.store (idle);
    formats.registerBasicFormats();
    startThread (juce::Thread::Priority::low);
}

SampleLibrary::~SampleLibrary()
{
    stopThread (5000);
}

SampleLibrary::Client::Client (SampleLibrary& l) : library (l)
{
    const juce::ScopedLock sl (library.lock);
    library.clients.push_back (this);
}

SampleLibrary::Client::~Client()
{
    const juce::ScopedLock sl (library.lock);
    library.clients.erase (std::remove (library.clients.begin(), library.clients.end(), this), library.clients.end());
}

std::size_t SampleLibrary::defaultBudget()
{
    const auto megabytes = juce::jlimit (512, 2560, juce::SystemStats::getMemorySizeInMegabytes() / 4);
    return (std::size_t) megabytes * 1024 * 1024;
}

juce::File SampleLibrary::defaultFolder()
{
    const auto fromEnvironment = juce::SystemStats::getEnvironmentVariable ("HARMONIA_SAMPLES_DIR", {});
    if (fromEnvironment.isNotEmpty())
        return juce::File (fromEnvironment);
    if (sharedFolder().getChildFile ("catalog.json").existsAsFile())
        return sharedFolder();
    const auto executable = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    const auto music = juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    // folderNextTo: the bundle's own folder; the executable's: Harmonia.exe, which is in no bundle
    for (const auto& place : { folderNextTo (executable).getParentDirectory(), executable.getParentDirectory(), music })
        if (const auto pack = packIn (place); pack != juce::File())
            return pack;
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    const auto inAppData = base.getChildFile ("Harmonia").getChildFile ("Samples");
    return inAppData.getChildFile ("catalog.json").existsAsFile() ? inAppData : sharedFolder();
}

juce::File SampleLibrary::sharedFolder()
{
    auto base = juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Harmonia").getChildFile ("Samples");
}

juce::String SampleLibrary::versionOf (const juce::File& pack)
{
    const auto file = pack.getChildFile ("VERSION.txt");
    return file.existsAsFile() ? file.loadFileAsString().trim() : juce::String();
}

juce::File SampleLibrary::packIn (const juce::File& place)
{
    const auto folder = place.getChildFile (folderName);
    for (const auto& f : { folder, folder.getChildFile (folderName) })
        if (f.getChildFile ("catalog.json").existsAsFile())
            return f;
    return {};
}

juce::File SampleLibrary::folderNextTo (const juce::File& executable)
{
    juce::File bundle;
    for (auto f = executable; f.getParentDirectory() != f; f = f.getParentDirectory())
        if (f.hasFileExtension (".vst3") || f.hasFileExtension (".app"))
            bundle = f;  // keep going: on Windows the .vst3 file sits inside a .vst3 folder
    return bundle == juce::File() ? juce::File() : bundle.getSiblingFile (folderName);
}

juce::File SampleLibrary::getFolder() const
{
    const juce::ScopedLock sl (lock);
    return folder;
}

void SampleLibrary::setFolder (const juce::File& f)
{
    {
        const juce::ScopedLock sl (lock);
        folder = f;
    }
    ++generation;
    rescan.store (true);
    notify();
}

bool SampleLibrary::isInstalled() const
{
    const juce::ScopedLock sl (lock);
    return installed;
}

void SampleLibrary::want (int choice) noexcept
{
    wanted.store (choice);
}

std::shared_ptr<const harmonia::SampledInstrument> SampleLibrary::get (int choice) const noexcept
{
    if (choice <= 0 || choice >= choices)
        return nullptr;
    return std::atomic_load (&slots[(std::size_t) choice]);
}

SampleLibrary::Status SampleLibrary::status (int choice) const noexcept
{
    if (choice <= 0 || choice >= choices)
        return Status::none;
    {
        const juce::ScopedTryLock sl (lock);  // the UI asks; never wait for a long scan
        if (sl.isLocked())
        {
            if (! installed)
                return Status::notInstalled;
            if (! catalogue.hasProperty (idOf (choice)))
                return Status::notInPack;
        }
    }
    switch (states[(std::size_t) choice].load())
    {
        case decoded: return Status::ready;
        case broken:
        case starved: return Status::failed;
        default:      return Status::loading;
    }
}

juce::String SampleLibrary::credits() const
{
    const auto file = getFolder().getChildFile ("CREDITS.md");
    return file.existsAsFile() ? file.loadFileAsString() : juce::String();
}

std::size_t SampleLibrary::loadedBytes() const
{
    std::size_t total = 0;
    for (int c = 1; c < choices; ++c)
        if (auto instrument = get (c))
            total += instrument->bytes();
    return total;
}

bool SampleLibrary::waitUntilReady (int choice, int timeoutMs)
{
    want (choice);
    notify();
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (juce::Time::getMillisecondCounter() < end)
    {
        if (! rescan.load())
        {
            const auto s = status (choice);
            if (s == Status::ready)
                return true;
            if (s == Status::failed || s == Status::notInPack || s == Status::notInstalled || s == Status::none)
                return false;
        }
        juce::Thread::sleep (5);
    }
    return false;
}

void SampleLibrary::scanFolder()
{
    for (int c = 1; c < choices; ++c)
        letGo (c);
    juce::var parsed;
    const auto file = getFolder().getChildFile ("catalog.json");
    if (file.existsAsFile())
        parsed = juce::JSON::parse (file);
    auto* byId = new juce::DynamicObject();
    if (auto* instruments = parsed.getProperty ("instruments", {}).getArray())
        for (const auto& entry : *instruments)
            byId->setProperty (entry.getProperty ("id", {}).toString(), entry);
    const juce::ScopedLock sl (lock);
    catalogue = juce::var (byId);
    installed = parsed.isObject();
}

std::shared_ptr<harmonia::SampledInstrument> SampleLibrary::decode (int choice, const juce::var& entry)
{
    auto instrument = std::make_shared<harmonia::SampledInstrument>();
    instrument->id = idOf (choice).toStdString();
    instrument->gain = (double) entry.getProperty ("gain", 1.0);
    const auto root = getFolder();
    auto* regions = entry.getProperty ("regions", {}).getArray();
    if (regions == nullptr)
        return nullptr;
    juce::AudioBuffer<float> piece (2, readFrames);
    for (const auto& r : *regions)
    {
        if (! isAttack (r))
            continue;
        if (threadShouldExit() || rescan.load())  // another folder was asked for meanwhile
            return nullptr;
        const auto path = r.getProperty ("file", {}).toString();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (root.getChildFile (path)));
        if (reader == nullptr || reader->lengthInSamples <= 1)
            return nullptr;
        const int frames = (int) juce::jmin<juce::int64> (reader->lengthInSamples, std::numeric_limits<int>::max());
        const int channels = juce::jmin (2, (int) reader->numChannels);
        harmonia::Recording rec;
        rec.sampleRate = reader->sampleRate;
        rec.left.resize ((std::size_t) frames);
        if (channels > 1)
            rec.right.resize ((std::size_t) frames);
        for (int start = 0; start < frames; start += readFrames)
        {
            const int n = juce::jmin (readFrames, frames - start);
            if (! reader->read (&piece, 0, n, start, true, channels > 1))
                return nullptr;
            std::transform (piece.getReadPointer (0), piece.getReadPointer (0) + n, rec.left.begin() + start, toInt16);
            if (channels > 1)
                std::transform (piece.getReadPointer (1), piece.getReadPointer (1) + n, rec.right.begin() + start, toInt16);
        }
        harmonia::SampleRegion region;
        region.key = (int) r.getProperty ("key", 60);
        region.lokey = (int) r.getProperty ("lokey", 0);
        region.hikey = (int) r.getProperty ("hikey", 127);
        region.lovel = (int) r.getProperty ("lovel", 1);
        region.hivel = (int) r.getProperty ("hivel", 127);
        region.roundRobin = (int) r.getProperty ("round_robin", 1);
        region.tuneCents = (double) r.getProperty ("tune_cents", 0.0);
        region.volumeDb = (double) r.getProperty ("volume_db", 0.0);
        region.file = path.toStdString();
        region.recording = instrument->recordings.size();
        instrument->recordings.push_back (std::move (rec));
        instrument->regions.push_back (std::move (region));
    }
    return instrument->regions.empty() ? nullptr : instrument;
}

void SampleLibrary::letGo (int choice)
{
    auto& slot = slots[(std::size_t) choice];
    auto previous = std::atomic_load (&slot);
    std::atomic_store (&slot, std::shared_ptr<const harmonia::SampledInstrument>());
    states[(std::size_t) choice].store (idle);
    recent.erase (std::remove (recent.begin(), recent.end(), choice), recent.end());
    if (previous != nullptr)
    {
        graveyard.push_back (std::move (previous));  // freed here once no voice holds it
        for (auto& s : states)  // there may be room now for what did not fit before
        {
            int expected = starved;
            s.compare_exchange_strong (expected, idle);
        }
    }
}

void SampleLibrary::makeRoom (std::size_t needed, const std::vector<int>& keep)
{
    while (! recent.empty() && loadedBytes() + needed > budget)
    {
        const auto oldest = std::find_if (recent.begin(), recent.end(), [&keep] (int c)
                                          { return std::find (keep.begin(), keep.end(), c) == keep.end(); });
        if (oldest == recent.end())
            break;
        letGo (*oldest);
    }
}

std::vector<int> SampleLibrary::wantedChoices() const
{
    std::vector<int> all { wanted.load() };
    {
        const juce::ScopedLock sl (lock);
        for (const auto* client : clients)
            all.push_back (client->wanted.load());
    }
    std::sort (all.begin(), all.end());
    all.erase (std::unique (all.begin(), all.end()), all.end());
    all.erase (std::remove_if (all.begin(), all.end(), [] (int c) { return c <= 0 || c >= choices; }), all.end());
    return all;
}

void SampleLibrary::load (int choice, const std::vector<int>& keep)
{
    auto& state = states[(std::size_t) choice];
    juce::var entry;
    {
        const juce::ScopedLock sl (lock);
        entry = catalogue.getProperty (idOf (choice), {});
    }
    if (entry.isObject() && state.load() == idle)
    {
        state.store (decoding);
        int outcome = broken;
        try
        {
            makeRoom (estimatedBytes (entry), keep);
            if (beforeDecoding)
                beforeDecoding (choice);
            if (auto instrument = decode (choice, entry))
            {
                std::atomic_store (&slots[(std::size_t) choice],
                                   std::shared_ptr<const harmonia::SampledInstrument> (std::move (instrument)));
                outcome = decoded;
            }
            else if (rescan.load() || threadShouldExit())
            {
                outcome = idle;
            }
        }
        catch (const std::bad_alloc&)
        {
            outcome = starved;  // the patch plays without its instrument: never take the host down for a sample
        }
        state.store (outcome);
    }
    recent.erase (std::remove (recent.begin(), recent.end(), choice), recent.end());
    if (state.load() == decoded)
        recent.push_back (choice);
}

void SampleLibrary::run()
{
    while (! threadShouldExit())
    {
        try
        {
            if (rescan.load())
            {
                const int asked = generation.load();
                scanFolder();
                if (generation.load() == asked)
                    rescan.store (false);  // only now does status() report on the new folder
            }

            const auto all = wantedChoices();
            for (const int choice : all)
                if (! threadShouldExit() && ! rescan.load())
                    load (choice, all);

            graveyard.erase (std::remove_if (graveyard.begin(), graveyard.end(),
                                             [] (const auto& p) { return p.use_count() <= 1; }),
                             graveyard.end());
        }
        catch (const std::exception&)
        {
            // an exception leaving this thread would end the host; the next round tries again
        }
        wait (25);
    }
}
