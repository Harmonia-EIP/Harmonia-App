#include <catch2/catch_test_macros.hpp>

#include "backend/core/JsonUtil.h"
#include "backend/net/ApiError.h"
#include "backend/storage/HistoryMapper.h"
#include "tools/SignupRules.h"
#include "tools/Tooltips.h"
#include "backend/storage/PaletteMapper.h"
#include "backend/storage/PresetMapper.h"
#include "backend/storage/SessionMapper.h"

using json = nlohmann::json;

// ============================================================
// JsonUtil : jamais d'exception (une exception = crash du DAW)
// ============================================================

TEST_CASE ("JsonUtil: types inattendus et null renvoient la valeur de repli", "[backend][json]")
{
    const auto j = json::parse (R"({ "s": "ok", "n": 3, "b": true, "nul": null, "wrong": [1, 2] })");

    CHECK (JsonUtil::getString (j, "s") == "ok");
    CHECK (JsonUtil::getString (j, "nul", "fb") == "fb");
    CHECK (JsonUtil::getString (j, "n", "fb") == "fb");
    CHECK (JsonUtil::getString (j, "absent", "fb") == "fb");

    CHECK (JsonUtil::getInt (j, "n") == 3);
    CHECK (JsonUtil::getInt (j, "s", -1) == -1);
    CHECK (JsonUtil::getInt (j, "nul", -1) == -1);

    CHECK (JsonUtil::getBool (j, "b"));
    CHECK_FALSE (JsonUtil::getBool (j, "wrong"));

    // pas un objet : repli partout
    const auto arr = json::array();
    CHECK (JsonUtil::getString (arr, "s", "fb") == "fb");
    CHECK (JsonUtil::getInt (arr, "n", 7) == 7);
}

TEST_CASE ("JsonUtil: parseObject refuse ce qui n'est pas un objet JSON", "[backend][json]")
{
    CHECK (JsonUtil::parseObject (R"({ "a": 1 })").has_value());
    CHECK_FALSE (JsonUtil::parseObject ("<html>502 Bad Gateway</html>").has_value());
    CHECK_FALSE (JsonUtil::parseObject ("").has_value());
    CHECK_FALSE (JsonUtil::parseObject ("[1, 2]").has_value());
}

TEST_CASE ("JsonUtil: toJuce garde l'UTF-8", "[backend][json]")
{
    // "Noé ✦" en octets UTF-8 (pas de littéral accentué : MSVC lit le source en Windows-1252)
    CHECK (JsonUtil::toJuce ("No\xc3\xa9 \xe2\x9c\xa6").length() == 5);
}

// ============================================================
// SessionMapper
// ============================================================

TEST_CASE ("Session: réponse de login complète", "[backend][session]")
{
    const auto body = json::parse (R"({
        "token": "abc", "user_id": 42, "username": "noe", "email": "n@x.io", "avatar_url": null,
        "palette": [ { "id": 1, "color": "#111111" }, { "id": 2, "color": "#222222" }, { "id": 3, "color": "#333333" } ],
        "last_color_id": 2
    })");

    const auto s = SessionMapper::fromAuthResponse (body);

    REQUIRE (s.has_value());
    CHECK_FALSE (s->isGuest);
    CHECK (s->userId == 42);
    CHECK (s->accessToken == "abc");
    CHECK (s->pseudo == "noe");
    CHECK (s->avatarUrl.isEmpty());
    CHECK (s->paletteColours == juce::StringArray { "#111111", "#222222", "#333333" });
    CHECK (s->paletteSlot == 1);
    CHECK (s->expiresAt > juce::Time::getCurrentTime());
}

TEST_CASE ("Session: login sans token refusé", "[backend][session]")
{
    CHECK_FALSE (SessionMapper::fromAuthResponse (json::parse (R"({ "user_id": 1 })")).has_value());
    CHECK_FALSE (SessionMapper::fromAuthResponse (json::parse (R"({ "token": "" })")).has_value());
    CHECK_FALSE (SessionMapper::fromAuthResponse (json::parse (R"({ "token": null })")).has_value());
    CHECK_FALSE (SessionMapper::fromAuthResponse (json::array()).has_value());
}

TEST_CASE ("Session: aller-retour fichier", "[backend][session]")
{
    UserSession s;
    s.isGuest        = false;
    s.userId         = 7;
    s.pseudo         = juce::String::fromUTF8 ("No\xc3\xa9");
    s.email          = "n@x.io";
    s.accessToken    = "tok";
    s.expiresAt      = juce::Time (1'800'000'000'000LL);
    s.paletteColours = { "#00D4FF", "#7B8CFF", "#9AA5B8" };
    s.paletteSlot    = 2;
    s.tooltipMode    = "header";

    const auto back = SessionMapper::fromFileJson (SessionMapper::toFileJson (s));

    REQUIRE (back.has_value());
    CHECK (back->userId == 7);
    CHECK (back->pseudo == s.pseudo);
    CHECK (back->accessToken == "tok");
    CHECK (back->expiresAt == s.expiresAt);
    CHECK (back->paletteColours == s.paletteColours);
    CHECK (back->paletteSlot == 2);
    CHECK (back->tooltipMode == "header");
}

TEST_CASE ("Session: fichier invalide ou incomplet", "[backend][session]")
{
    // utilisateur sans token : refusé ; invité sans token : accepté
    CHECK_FALSE (SessionMapper::fromFileJson (json::parse (R"({ "isGuest": false })")).has_value());
    CHECK (SessionMapper::fromFileJson (json::parse (R"({ "isGuest": true })")).has_value());

    // palette incomplète oubliée, slot ramené dans 0..2
    const auto s = SessionMapper::fromFileJson (json::parse (
        R"({ "accessToken": "t", "paletteColours": ["#000000"], "paletteSlot": 9 })"));
    REQUIRE (s.has_value());
    CHECK (s->paletteColours.isEmpty());
    CHECK (s->paletteSlot == 2);
}

TEST_CASE ("Session: GET /profile/me met à jour sans toucher au token", "[backend][session]")
{
    UserSession s;
    s.accessToken = "keep";
    s.pseudo      = "old";
    s.avatarUrl   = "https://old";

    SessionMapper::applyProfileResponse (json::parse (R"({ "username": "new", "avatar_url": null })"), s);

    CHECK (s.accessToken == "keep");
    CHECK (s.pseudo == "new");
    CHECK (s.avatarUrl.isEmpty());   // avatar supprimé ailleurs : il disparaît ici aussi
}

TEST_CASE ("Session: mode d'info-bulles du compte (tooltip_mode)", "[backend][session][tooltips]")
{
    // login : lu dans la réponse
    const auto login = SessionMapper::fromAuthResponse (json::parse (
        R"({ "token": "t", "user_id": 1, "tooltip_mode": "audio" })"));
    REQUIRE (login.has_value());
    CHECK (login->tooltipMode == "audio");

    // ancien backend sans le champ : toutes les info-bulles
    const auto old = SessionMapper::fromAuthResponse (json::parse (R"({ "token": "t" })"));
    REQUIRE (old.has_value());
    CHECK (old->tooltipMode == "all");

    // resynchro du profil : changé sur le site ; valeur inconnue ou absente ignorée
    UserSession s;
    SessionMapper::applyProfileResponse (json::parse (R"({ "tooltip_mode": "none" })"), s);
    CHECK (s.tooltipMode == "none");
    SessionMapper::applyProfileResponse (json::parse (R"({ "tooltip_mode": "loud" })"), s);
    CHECK (s.tooltipMode == "none");
    SessionMapper::applyProfileResponse (json::parse (R"({ "username": "x" })"), s);
    CHECK (s.tooltipMode == "none");

    // ancien fichier de session : valeur par défaut
    const auto file = SessionMapper::fromFileJson (json::parse (R"({ "accessToken": "t" })"));
    REQUIRE (file.has_value());
    CHECK (file->tooltipMode == "all");
}

TEST_CASE ("Tooltips: valeurs du backend <-> niveaux du plugin", "[tooltips]")
{
    using Tooltips::Level;

    CHECK (Tooltips::fromApi ("all")    == Level::All);
    CHECK (Tooltips::fromApi ("audio")  == Level::AudioOnly);
    CHECK (Tooltips::fromApi ("header") == Level::HeaderOnly);
    CHECK (Tooltips::fromApi ("none")   == Level::None);
    CHECK (Tooltips::fromApi ("")       == Level::All);
    CHECK (Tooltips::fromApi ("loud")   == Level::All);

    for (auto l : { Level::All, Level::AudioOnly, Level::HeaderOnly, Level::None })
        CHECK (Tooltips::fromApi (Tooltips::toApi (l)) == l);
}

// ============================================================
// PaletteMapper
// ============================================================

TEST_CASE ("Palette: validation des couleurs", "[backend][palette]")
{
    CHECK (PaletteMapper::isValidHex ("#00d4FF"));
    CHECK_FALSE (PaletteMapper::isValidHex ("00D4FF"));
    CHECK_FALSE (PaletteMapper::isValidHex ("#00D4F"));
    CHECK_FALSE (PaletteMapper::isValidHex ("#00D4FG"));

    CHECK (PaletteMapper::isValidPalette ({ "#000000", "#FFFFFF", "#123456" }));
    CHECK_FALSE (PaletteMapper::isValidPalette ({ "#000000", "#FFFFFF" }));
    CHECK_FALSE (PaletteMapper::isValidPalette ({ "#000000", "#FFFFFF", "red" }));

    CHECK (PaletteMapper::toHex (PaletteMapper::fromHex ("#7B8CFF")) == "#7B8CFF");
}

TEST_CASE ("Palette: lecture tolérante, rien n'est écrasé si invalide", "[backend][palette]")
{
    juce::StringArray colours { "#AAAAAA", "#BBBBBB", "#CCCCCC" };
    int slot = 1;

    // un id manquant (le 3) : la palette actuelle est gardée
    PaletteMapper::readFromJson (json::parse (
        R"({ "palette": [ { "id": 1, "color": "#111111" }, { "id": 2, "color": "#222222" }, { "id": 2, "color": "#333333" } ] })"),
        colours, slot);
    CHECK (colours[0] == "#AAAAAA");
    CHECK (slot == 1);

    // ids dans le désordre : remis dans l'ordre 1..3 ; last_color_id hors plage ramené à 0..2
    PaletteMapper::readFromJson (json::parse (
        R"({ "palette": [ { "id": 3, "color": "#333333" }, { "id": 1, "color": "#111111" }, { "id": 2, "color": "#222222" } ],
             "last_color_id": 99 })"),
        colours, slot);
    CHECK (colours == juce::StringArray { "#111111", "#222222", "#333333" });
    CHECK (slot == 2);
}

TEST_CASE ("Palette: corps du PUT (slot front 0..2 -> id backend 1..3)", "[backend][palette]")
{
    const auto body = PaletteMapper::toPutBody ({ "#111111", "#222222", "#333333" }, 0);

    CHECK (body["last_color_id"] == 1);
    REQUIRE (body["colors"].size() == 3);
    CHECK (body["colors"][2]["id"] == 3);
    CHECK (body["colors"][2]["color"] == "#333333");
}

// ============================================================
// ApiError : chaque réponse d'erreur donne un message affichable
// ============================================================

namespace
{
    HttpResponse response (int status, const std::string& body)
    {
        HttpResponse r;
        r.statusCode = status;
        r.body = body;
        return r;
    }
}

TEST_CASE ("ApiError: erreur réseau", "[backend][errors]")
{
    HttpResponse r;
    r.networkError = true;

    const auto e = parseApiError (r);
    CHECK (e.kind == ApiError::Kind::Network);
    CHECK (e.message.isNotEmpty());
}

TEST_CASE ("ApiError: codes backend connus", "[backend][errors]")
{
    const auto expired = parseApiError (response (401, R"({ "error_code": "TOKEN_EXPIRED", "detail": "jwt exp" })"));
    CHECK (expired.kind == ApiError::Kind::Unauthorized);
    CHECK (expired.code == "TOKEN_EXPIRED");
    CHECK (expired.detail == "jwt exp");
    CHECK (expired.message.isNotEmpty());
    CHECK_FALSE (expired.message.contains ("jwt"));   // le détail technique reste dans les logs

    const auto creds = parseApiError (response (400, R"({ "error_code": "INVALID_CREDENTIALS" })"));
    CHECK (creds.kind == ApiError::Kind::Http);
    CHECK (creds.message.isNotEmpty());
}

TEST_CASE ("ApiError: validation précise grâce à 'fields'", "[backend][errors]")
{
    const auto shortPwd = parseApiError (response (422, R"({
        "error_code": "VALIDATION_ERROR",
        "fields": [ { "field": "password", "type": "string_too_short", "ctx": { "min_length": 8 } } ] })"));
    CHECK (shortPwd.kind == ApiError::Kind::Validation);
    CHECK (shortPwd.message.contains ("8"));

    const auto generic = parseApiError (response (422, R"({ "error_code": "VALIDATION_ERROR" })"));
    CHECK (generic.kind == ApiError::Kind::Validation);
    CHECK (generic.message.isNotEmpty());
}

TEST_CASE ("ApiError: corps illisible (proxy, HTML)", "[backend][errors]")
{
    CHECK (parseApiError (response (502, "<html>Bad Gateway</html>")).kind == ApiError::Kind::Server);
    CHECK (parseApiError (response (401, "")).kind == ApiError::Kind::Unauthorized);

    const auto other = parseApiError (response (418, "teapot"));
    CHECK (other.kind == ApiError::Kind::Http);
    CHECK (other.message.isNotEmpty());

    CHECK (makeInvalidResponseError (200).kind == ApiError::Kind::Parse);
}

TEST_CASE ("ApiError: chaque erreur de l'IA a son propre message", "[backend][errors]")
{
    const auto rate    = parseApiError (response (429, R"({ "error_code": "RATE_LIMITED" })"));
    const auto model   = parseApiError (response (502, R"({ "error_code": "AI_BAD_STATUS", "detail": "AI service returned an invalid HTTP status (503)." })"));
    const auto offline = parseApiError (response (502, R"({ "error_code": "AI_NETWORK_ERROR" })"));
    const auto tooLong = parseApiError (response (422, R"({ "error_code": "VALIDATION_ERROR",
        "fields": [ { "field": "prompt", "type": "string_too_long", "ctx": { "max_length": 500 } } ] })"));

    CHECK (rate.message    == BackendStrings::RateLimited);
    CHECK (model.message   == BackendStrings::AiModelNotResponding);
    CHECK (offline.message == BackendStrings::AiUnreachable);
    CHECK (tooLong.message.contains ("500"));

    // quatre cas, quatre messages différents (avant : tous "temporarily unavailable")
    juce::StringArray unique { rate.message, model.message, offline.message, tooLong.message };
    unique.removeDuplicates (false);
    CHECK (unique.size() == 4);
}

TEST_CASE ("ApiError: un serveur trop lent n'est pas une coupure réseau", "[backend][errors]")
{
    HttpResponse slow;
    slow.networkError = true;
    slow.timedOut = true;

    HttpResponse down;
    down.networkError = true;

    CHECK (parseApiError (slow).message == BackendStrings::Timeout);
    CHECK (parseApiError (down).message != BackendStrings::Timeout);
    CHECK (parseApiError (slow).kind == ApiError::Kind::Network);
}

// ============================================================
// Inscription : règles vérifiées avant l'envoi (les mêmes que le backend)
// ============================================================

TEST_CASE ("Inscription: pseudo de 3 à 30 caractères, lettres, chiffres, _ . -", "[backend][signup]")
{
    CHECK (SignupRules::isValidUsername ("dog"));
    CHECK (SignupRules::isValidUsername ("dog_MAN.42-x"));
    CHECK (SignupRules::isValidUsername (juce::String::repeatedString ("a", 30)));

    CHECK_FALSE (SignupRules::isValidUsername ("ab"));
    CHECK_FALSE (SignupRules::isValidUsername (juce::String::repeatedString ("a", 31)));
    CHECK_FALSE (SignupRules::isValidUsername ("with space"));
    CHECK_FALSE (SignupRules::isValidUsername (juce::String::fromUTF8 ("emoji\xf0\x9f\x8e\xb9")));
    CHECK_FALSE (SignupRules::isValidUsername ("a@b"));
}

TEST_CASE ("Inscription: forme de l'email", "[backend][signup]")
{
    CHECK (SignupRules::isValidEmail ("dog@email.com"));
    CHECK (SignupRules::isValidEmail ("a.b+c@sub.domain.fr"));

    CHECK_FALSE (SignupRules::isValidEmail ("dog"));
    CHECK_FALSE (SignupRules::isValidEmail ("@email.com"));
    CHECK_FALSE (SignupRules::isValidEmail ("dog@email"));
    CHECK_FALSE (SignupRules::isValidEmail ("dog@email."));
    CHECK_FALSE (SignupRules::isValidEmail ("dog@@email.com"));
    CHECK_FALSE (SignupRules::isValidEmail ("dog @email.com"));
}

TEST_CASE ("Inscription: le premier problème est expliqué avec sa règle", "[backend][signup]")
{
    const auto ok = SignupRules::check ("dog", "Damien", "Chien", "dog@email.com", "secret");
    CHECK (ok.ok());

    const auto badUser = SignupRules::check ("d", "Damien", "Chien", "dog@email.com", "secret");
    CHECK (badUser.title == Strings::Signup::InvalidUsernameTitle);
    CHECK (badUser.message.contains ("3 to 30"));

    const auto badMail = SignupRules::check ("dog", "Damien", "Chien", "dog@", "secret");
    CHECK (badMail.title == Strings::Signup::InvalidEmailTitle);

    const auto shortPwd = SignupRules::check ("dog", "Damien", "Chien", "dog@email.com", "12345");
    CHECK (shortPwd.title == Strings::Signup::InvalidPasswordTitle);
    CHECK (shortPwd.message.contains ("6"));

    // 72 octets max (bcrypt) : 37 caractères accentués = 74 octets
    const auto longPwd = SignupRules::check ("dog", "Damien", "Chien", "dog@email.com",
                                             juce::String::repeatedString (juce::String::fromUTF8 ("\xc3\xa9"), 37));
    CHECK (longPwd.title == Strings::Signup::InvalidPasswordTitle);
    CHECK (longPwd.message.contains ("72"));

    const auto longName = SignupRules::check ("dog", juce::String::repeatedString ("a", 51), "Chien",
                                              "dog@email.com", "secret");
    CHECK (longName.title == Strings::Signup::NameTooLongTitle);
}

TEST_CASE ("ApiError: erreurs d'inscription du serveur, un message par champ", "[backend][errors][signup]")
{
    const auto user = parseApiError (response (422, R"({
        "error_code": "VALIDATION_ERROR",
        "fields": [ { "field": "username", "type": "string_pattern_mismatch" } ] })"));
    CHECK (user.message.contains ("3 to 30"));

    const auto longPwd = parseApiError (response (422, R"({
        "error_code": "VALIDATION_ERROR",
        "fields": [ { "field": "password", "type": "value_error" } ] })"));
    CHECK (longPwd.message.contains ("72"));

    const auto name = parseApiError (response (422, R"({
        "error_code": "VALIDATION_ERROR",
        "fields": [ { "field": "first_name", "type": "string_too_long" } ] })"));
    CHECK (name.message.contains ("50"));

    // la page de connexion accepte email OU pseudo : le message d'échec le dit
    const auto creds = parseApiError (response (400, R"({ "error_code": "INVALID_CREDENTIALS" })"));
    CHECK (creds.message.contains ("username"));
}

TEST_CASE ("Historique: le prompt est lu s'il est présent", "[backend][history]")
{
    const auto withPrompt = HistoryMapper::readEntry (nlohmann::json::parse (
        R"({ "id": 3, "name": "Pad", "type": "generate", "prompt": "warm pad" })"));
    CHECK (withPrompt.prompt == "warm pad");

    const auto without = HistoryMapper::readEntry (nlohmann::json::parse (
        R"({ "id": 4, "name": "Pad", "type": "generate", "prompt": null })"));
    CHECK (without.prompt.isEmpty());
}

// ============================================================
// Presets : modèle IA (comme l'historique)
// ============================================================

TEST_CASE ("Preset: le modèle IA est envoyé au Save seulement s'il est connu", "[backend][presets]")
{
    const std::map<juce::String, float> params { { "amp_gain", 0.5f } };

    const auto withModel = PresetMapper::toCreateBody ("Pad", params, " charter_v1 ", "Charter v1");
    CHECK (withModel["model_id"] == "charter_v1");
    CHECK (withModel["model_name"] == "Charter v1");
    CHECK (withModel["parameters"]["amp_gain"] == 0.5f);

    const auto manual = PresetMapper::toCreateBody ("Pad", params);
    CHECK_FALSE (manual.contains ("model_id"));
    CHECK_FALSE (manual.contains ("model_name"));

    const auto blank = PresetMapper::toCreateBody ("Pad", params, "  ", "");
    CHECK_FALSE (blank.contains ("model_id"));

    // limites du serveur : 100 / 200 caractères
    const auto longOne = PresetMapper::toCreateBody ("Pad", params,
                                                     juce::String::repeatedString ("a", 150),
                                                     juce::String::repeatedString ("b", 250));
    CHECK (longOne["model_id"].get<std::string>().size() == 100);
    CHECK (longOne["model_name"].get<std::string>().size() == 200);
}

TEST_CASE ("Preset: le modèle est lu, null ou absent donne vide", "[backend][presets]")
{
    const auto p = PresetMapper::readPreset (json::parse (
        R"({ "id": 3, "name": "Pad", "model_id": "latest", "model_name": "Harmonia latest" })"));
    CHECK (p.modelId == "latest");
    CHECK (p.modelName == "Harmonia latest");

    const auto none = PresetMapper::readPreset (json::parse (
        R"({ "id": 4, "name": "Hand made", "model_id": null })"));
    CHECK (none.modelId.isEmpty());
    CHECK (none.modelName.isEmpty());
}
