#include "UpdateChecker.h"
#include "../engine/SampleLibrary.h"

#include "SemVer.h"
#include "../backend/core/AppPaths.h"
#include "../backend/core/JsonUtil.h"

#include <juce_cryptography/juce_cryptography.h>
#include <mutex>
#include <optional>

#ifndef HARMONIA_OFFICIAL_BUILD
 #define HARMONIA_OFFICIAL_BUILD 0
#endif

namespace UpdateChecker
{
namespace
{
    // Publié par le CI (build-deploy.yml), au même endroit que les zips du site
    constexpr auto officialUrl = "https://harmonia-eip.com/downloads/latest.json";

    juce::File skipFile() { return AppPaths::getAppDataDir().getChildFile ("HarmoniaUpdateSkip.txt"); }

    // L'installateur s'exécute en administrateur : on ne le prend qu'en HTTPS
    // (http seulement pour un serveur de test local).
    bool isTrustedInstallerUrl (const juce::URL& url)
    {
        const auto scheme = url.getScheme().toLowerCase();
        const auto host   = url.getDomain().toLowerCase();

        if (scheme == "https")
            return true;

        return scheme == "http" && (host == "localhost" || host == "127.0.0.1");
    }
}

juce::String currentVersion()
{
   #ifdef JucePlugin_VersionString
    return JucePlugin_VersionString;
   #else
    return "0.0.0";
   #endif
}

juce::String updateUrl()
{
    const auto overrideUrl = juce::SystemStats::getEnvironmentVariable ("HARMONIA_UPDATE_URL", {}).trim();

    if (overrideUrl.isNotEmpty())
        return overrideUrl;

    return HARMONIA_OFFICIAL_BUILD ? juce::String (officialUrl) : juce::String();
}

Info parse (const juce::String& json, const juce::URL& base, const juce::String& current,
            const juce::String& installedSounds)
{
    Info info;
    info.currentVersion = current;

    const auto body = JsonUtil::parseObject (json.toStdString());
    if (! body.has_value())
        return info;

    const auto latest = SemVer::parse (JsonUtil::toJuce (JsonUtil::getString (*body, "version")));
    const auto mine   = SemVer::parse (current);

    if (! latest.valid || ! mine.valid)
        return info;

    info.latestVersion = latest.toString();
    info.notes         = JsonUtil::toJuce (JsonUtil::getString (*body, "notes")).trim();

    const auto minVersion = SemVer::parse (JsonUtil::toJuce (JsonUtil::getString (*body, "min_version")));
    if (minVersion.valid)
        info.minVersion = minVersion.toString();

    // fichier pour Windows : lien relatif à latest.json ou adresse complète
    // sons déjà installés, dans la version publiée : l'installateur sans eux suffit
    const bool light = installedSounds.isNotEmpty()
                       && JsonUtil::toJuce (JsonUtil::getString (*body, "sounds")).trim() == installedSounds
                       && body->contains ("windows_update") && (*body)["windows_update"].is_object();
    const char* file = light ? "windows_update" : "windows";

    if (body->contains (file) && (*body)[file].is_object())
    {
        const auto& win = (*body)[file];
        const auto link = JsonUtil::toJuce (JsonUtil::getString (win, "url")).trim();

        if (link.isNotEmpty())
            info.installerUrl = link.startsWithIgnoreCase ("http://") || link.startsWithIgnoreCase ("https://")
                                    ? juce::URL (link)
                                    : base.getParentURL().getChildURL (link);

        info.sha256 = JsonUtil::toJuce (JsonUtil::getString (win, "sha256")).trim().toLowerCase();
        info.size   = JsonUtil::getInt64 (win, "size");
    }

    // sans installateur vérifiable, on ne propose rien
    const bool installable = info.installerUrl.isWellFormed()
                             && isTrustedInstallerUrl (info.installerUrl)
                             && info.sha256.length() == 64;

    info.checked   = true;
    info.available = installable && latest > mine;
    info.mandatory = info.available && minVersion.valid && mine < minVersion;
    return info;
}

Info fetchOnce()
{
    static std::mutex lock;
    static std::optional<Info> cached;

    std::lock_guard<std::mutex> guard (lock);

    if (cached.has_value())
        return *cached;

    Info result;
    result.currentVersion = currentVersion();

    const auto address = updateUrl();

    if (address.isNotEmpty())
    {
        const juce::URL url (address);
        int status = 0;

        auto stream = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                 .withConnectionTimeoutMs (6000)
                                                 .withExtraHeaders ("Cache-Control: no-cache")
                                                 .withStatusCode (&status)
                                                 .withNumRedirectsToFollow (3));

        if (stream != nullptr && status >= 200 && status < 300)
            result = parse (stream->readEntireStreamAsString(), url, result.currentVersion,
                            SampleLibrary::versionOf (SampleLibrary::sharedFolder()));
    }

   #if ! JUCE_WINDOWS
    // seul un installateur Windows est publié pour l'instant
    result.available = result.mandatory = false;
   #endif

    cached = result;   // échec compris : on ne réessaie pas à chaque nouvelle instance
    return result;
}

DownloadResult download (const Info& info, std::atomic<float>& progress, const std::atomic<bool>& cancel)
{
    DownloadResult r;
    progress = 0.0f;

    if (! info.available)
    {
        r.error = "No update to download.";
        return r;
    }

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("HarmoniaUpdate");
    dir.createDirectory();

    const auto target = dir.getChildFile ("HarmoniaSetup-" + info.latestVersion + ".exe");
    const auto part   = target.withFileExtension (".part");
    part.deleteFile();

    int status = 0;
    auto in = info.installerUrl.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                       .withConnectionTimeoutMs (15000)
                                                       .withStatusCode (&status)
                                                       .withNumRedirectsToFollow (3));

    if (in == nullptr || status < 200 || status >= 300)
    {
        r.error = "Could not reach the download server. Check your connection and try again.";
        return r;
    }

    const auto total = info.size > 0 ? info.size : in->getTotalLength();

    {
        juce::FileOutputStream out (part);

        if (! out.openedOk())
        {
            r.error = "Could not write the update to disk.";
            return r;
        }

        juce::HeapBlock<char> buffer (64 * 1024);
        juce::int64 written = 0;

        while (! in->isExhausted())
        {
            if (cancel.load())
            {
                out.flush();
                r.cancelled = true;
                break;
            }

            const auto n = in->read (buffer, 64 * 1024);
            if (n <= 0)
                break;

            if (! out.write (buffer, (size_t) n))
            {
                r.error = "Could not write the update to disk (disk full?).";
                break;
            }

            written += n;

            if (total > 0)
                progress = juce::jlimit (0.0f, 1.0f, (float) ((double) written / (double) total));
        }

        out.flush();
    }

    if (r.cancelled || r.error.isNotEmpty())
    {
        part.deleteFile();
        return r;
    }

    // fichier complet et intact : même empreinte que celle publiée par le CI
    const auto actual = juce::SHA256 (part).toHexString().toLowerCase();

    if (actual != info.sha256)
    {
        part.deleteFile();
        r.error = "The downloaded file is damaged (checksum mismatch). Please try again.";
        return r;
    }

    target.deleteFile();

    if (! part.moveFileTo (target))
    {
        r.error = "Could not prepare the installer.";
        return r;
    }

    progress  = 1.0f;
    r.success = true;
    r.file    = target;
    return r;
}

bool launchInstaller (const juce::File& installer, bool relaunchApp)
{
    if (! installer.existsAsFile())
        return false;

    // Standalone : pas d'assistant, l'installateur relance l'app à la fin.
    // DAW : assistant normal, qui propose de fermer le DAW (le .vst3 est en cours d'utilisation).
    return installer.startAsProcess (relaunchApp ? "/SILENT /relaunch=1" : "");
}

juce::String getSkippedVersion()
{
    return skipFile().existsAsFile() ? skipFile().loadFileAsString().trim() : juce::String();
}

void setSkippedVersion (const juce::String& version)
{
    skipFile().getParentDirectory().createDirectory();
    skipFile().replaceWithText (version);
}
}
