#include <catch2/catch_test_macros.hpp>

#include "update/SemVer.h"
#include "update/UpdateChecker.h"

// ============================================================
// Versions : comparées nombre par nombre, pas comme du texte
// ============================================================

TEST_CASE ("SemVer : lecture et comparaison", "[update]")
{
    CHECK (SemVer::parse ("1.4.12").valid);
    CHECK (SemVer::parse ("v2.0.0").toString() == "2.0.0");
    CHECK (SemVer::parse ("1.5.0-beta").toString() == "1.5.0");
    CHECK (SemVer::parse ("1.5").toString() == "1.5.0");

    CHECK_FALSE (SemVer::parse ("").valid);
    CHECK_FALSE (SemVer::parse ("abc").valid);
    CHECK_FALSE (SemVer::parse ("1..2").valid);
    CHECK_FALSE (SemVer::parse ("1.2.3.4").valid);

    CHECK (SemVer::parse ("1.4.9")  < SemVer::parse ("1.4.10"));   // pas un tri de texte
    CHECK (SemVer::parse ("1.9.99") < SemVer::parse ("1.10.0"));
    CHECK (SemVer::parse ("1.99.0") < SemVer::parse ("2.0.0"));
    CHECK (SemVer::parse ("1.4.3") == SemVer::parse ("v1.4.3"));
}

// ============================================================
// latest.json
// ============================================================

namespace
{
    const juce::URL base ("https://harmonia-eip.com/downloads/latest.json");
    const juce::String sha = juce::String::repeatedString ("a", 64);   // 64 caractères hex

    juce::String latestJson (const juce::String& version, const juce::String& minVersion,
                             const juce::String& url = "HarmoniaSetup.exe",
                             const juce::String& hash = juce::String::repeatedString ("a", 64))
    {
        return "{ \"version\": \"" + version + "\", \"min_version\": \"" + minVersion + "\","
               " \"notes\": \"[1.5.0] - Updates\","
               " \"windows\": { \"url\": \"" + url + "\", \"sha256\": \"" + hash + "\", \"size\": 1234 } }";
    }
}

TEST_CASE ("Mise à jour : version plus récente proposée, lien relatif résolu", "[update]")
{
    const auto info = UpdateChecker::parse (latestJson ("1.5.2", "0.0.0"), base, "1.4.7");

    CHECK (info.checked);
    CHECK (info.available);
    CHECK_FALSE (info.mandatory);
    CHECK (info.latestVersion == "1.5.2");
    CHECK (info.installerUrl.toString (false) == "https://harmonia-eip.com/downloads/HarmoniaSetup.exe");
    CHECK (info.size == 1234);
    CHECK (info.notes == "[1.5.0] - Updates");
}

TEST_CASE ("Mise à jour : même version ou plus ancienne = rien à proposer", "[update]")
{
    CHECK_FALSE (UpdateChecker::parse (latestJson ("1.4.7", "0.0.0"), base, "1.4.7").available);
    CHECK_FALSE (UpdateChecker::parse (latestJson ("1.4.6", "0.0.0"), base, "1.4.7").available);
}

TEST_CASE ("Mise à jour : version sous min_version = obligatoire", "[update]")
{
    const auto old = UpdateChecker::parse (latestJson ("2.0.3", "2.0.0"), base, "1.9.40");
    CHECK (old.available);
    CHECK (old.mandatory);

    const auto recent = UpdateChecker::parse (latestJson ("2.0.3", "2.0.0"), base, "2.0.1");
    CHECK (recent.available);
    CHECK_FALSE (recent.mandatory);
}

TEST_CASE ("Mise à jour : installateur non vérifiable = jamais proposé", "[update]")
{
    // pas en HTTPS (l'installateur tourne en administrateur)
    CHECK_FALSE (UpdateChecker::parse (latestJson ("9.0.0", "0.0.0", "http://evil.example/x.exe"), base, "1.0.0").available);

    // empreinte absente ou tronquée
    CHECK_FALSE (UpdateChecker::parse (latestJson ("9.0.0", "0.0.0", "HarmoniaSetup.exe", ""), base, "1.0.0").available);
    CHECK_FALSE (UpdateChecker::parse (latestJson ("9.0.0", "0.0.0", "HarmoniaSetup.exe", "abc"), base, "1.0.0").available);

    // JSON cassé ou version illisible
    CHECK_FALSE (UpdateChecker::parse ("not json", base, "1.0.0").checked);
    CHECK_FALSE (UpdateChecker::parse (latestJson ("latest", "0.0.0"), base, "1.0.0").available);
}

TEST_CASE ("Mise à jour : serveur de test local accepté en http", "[update]")
{
    const juce::URL local ("http://127.0.0.1:8765/latest.json");
    const auto info = UpdateChecker::parse (latestJson ("1.5.0", "0.0.0"), local, "1.4.0");

    CHECK (info.available);
    CHECK (info.installerUrl.toString (false) == "http://127.0.0.1:8765/HarmoniaSetup.exe");
}

TEST_CASE ("Mise à jour : légère seulement si ces sons sont déjà installés", "[update]")
{
    const juce::String json = "{ \"version\": \"2.1.4\", \"min_version\": \"0.0.0\", \"sounds\": \"1.0.0\","
        " \"windows\": { \"url\": \"HarmoniaSetup.exe\", \"sha256\": \"" + sha + "\", \"size\": 2950000000 },"
        " \"windows_update\": { \"url\": \"HarmoniaUpdate.exe\", \"sha256\": \"" + sha + "\", \"size\": 4600000 } }";
    auto file = [&] (const juce::String& sounds) { return UpdateChecker::parse (json, base, "2.1.0", sounds).installerUrl.getFileName(); };

    CHECK (file ("1.0.0") == "HarmoniaUpdate.exe");
    CHECK (file ({}) == "HarmoniaSetup.exe");          // pas de sons : l'installateur complet
    CHECK (file ("0.9.0") == "HarmoniaSetup.exe");     // une nouvelle version des sons est sortie
    CHECK (UpdateChecker::parse (json, base, "2.0.2").size == 2950000000);   // plus qu'un int 32 bits

    // un latest.json d'avant la 2.1, sans fichier léger
    CHECK (UpdateChecker::parse (latestJson ("2.1.4", "0.0.0"), base, "2.1.0", "1.0.0").installerUrl.getFileName() == "HarmoniaSetup.exe");
}

// À lancer à la main (réseau, 1,3 Go) : les installateurs sont des fichiers de release GitHub, servis après une
// redirection. Même code que la 2.0.2, qui devra télécharger la 2.1.
TEST_CASE ("Mise à jour : un gros fichier d'une release GitHub arrive entier", "[.github]")
{
    const juce::String release = "https://github.com/Harmonia-EIP/Harmonia-App/releases/download/sounds-1.0.0/";
    const juce::String json = "{ \"version\": \"9.0.0\", \"min_version\": \"0.0.0\", \"windows\": { \"url\": \"" + release + "harmonia-sounds-1.0.0.tar\","
                              " \"sha256\": \"6d9dd15ad82fe677a2ffdffc509ef8c69ca29a55b6304f9393a9a7a781eb4d84\", \"size\": 1323304960 } }";
    const auto info = UpdateChecker::parse (json, base, "2.0.2");
    REQUIRE (info.available);

    std::atomic<float> progress { 0.0f };
    const std::atomic<bool> cancel { false };
    const auto result = UpdateChecker::download (info, progress, cancel);
    INFO (result.error);
    REQUIRE (result.success);
    CHECK (progress.load() == 1.0f);
    CHECK (result.file.getSize() == info.size);
    result.file.deleteFile();
}
