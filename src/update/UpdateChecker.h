#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>

/**
 * Mise à jour du plugin (voir RELEASING.md).
 *
 * Le CI publie à chaque déploiement (les installateurs, eux, sont dans une release GitHub) :
 *   https://harmonia-eip.com/downloads/latest.json
 *   { "version": "1.4.7", "min_version": "1.2.0", "notes": "...",
 *     "windows": { "url": "https://github.com/.../HarmoniaSetup.exe", "sha256": "...", "size": 1390000000 },
 *     "sounds": "1.0.0", "windows_update": { "url": "https://github.com/.../HarmoniaUpdate.exe", ... } }
 *
 * HarmoniaSetup.exe contient la bibliothèque de sons (1,4 Go). Qui a déjà cette version des sons reçoit
 * HarmoniaUpdate.exe, le plugin et l'app seuls ; les versions avant la 2.1 ne lisent que "windows".
 *
 * Le plugin compare avec sa propre version (JucePlugin_VersionString) :
 *   - plus récente            -> mise à jour proposée (pastille « Update »)
 *   - la mienne < min_version -> mise à jour obligatoire (fenêtre qu'on ne peut pas fermer)
 *
 * Seuls les builds du CI vérifient (HARMONIA_OFFICIAL_BUILD). Pour tester en local :
 * variable d'environnement HARMONIA_UPDATE_URL = adresse d'un latest.json.
 *
 * Tout est bloquant sauf mention contraire : à appeler depuis un thread de fond.
 */
namespace UpdateChecker
{
    struct Info
    {
        bool checked = false;              // latest.json lu et valide
        juce::String currentVersion;
        juce::String latestVersion, minVersion, notes;
        juce::URL installerUrl;
        juce::String sha256;               // hex minuscule
        juce::int64 size = 0;              // octets (0 = inconnu)

        bool available = false;            // latestVersion > currentVersion
        bool mandatory = false;            // currentVersion < minVersion
    };

    struct DownloadResult
    {
        bool success = false;
        bool cancelled = false;
        juce::File file;
        juce::String error;                // message affichable
    };

    /** Version de ce build ("1.4.7"). */
    juce::String currentVersion();

    /** Adresse de latest.json, vide si ce build ne vérifie pas (build local sans HARMONIA_UPDATE_URL). */
    juce::String updateUrl();

    /** Lit un latest.json (sans réseau, testable). base = adresse du fichier, pour les liens relatifs ;
        installedSounds = version des sons déjà installés par un installateur (vide : aucun). */
    Info parse (const juce::String& json, const juce::URL& base, const juce::String& current,
                const juce::String& installedSounds = {});

    /** Télécharge latest.json. Une seule requête par process : les autres instances du plugin
        (plusieurs pistes dans un DAW) réutilisent la réponse. */
    Info fetchOnce();

    /** Télécharge l'installateur dans le dossier temporaire et vérifie son SHA-256.
        progress (0..1) est mis à jour en continu ; cancel = true l'interrompt. */
    DownloadResult download (const Info& info, std::atomic<float>& progress, const std::atomic<bool>& cancel);

    /** Lance l'installateur. relaunchApp : installation silencieuse puis relance de l'app (standalone). */
    bool launchInstaller (const juce::File& installer, bool relaunchApp);

    /** « Ignorer cette version » (jamais pour une mise à jour obligatoire). Thread UI. */
    juce::String getSkippedVersion();
    void setSkippedVersion (const juce::String& version);
}
