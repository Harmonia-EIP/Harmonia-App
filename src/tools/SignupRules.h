#pragma once

#include <juce_core/juce_core.h>
#include "../config/String.h"

/**
 * Règles du formulaire d'inscription, vérifiées AVANT l'envoi au serveur.
 * Ce sont exactement celles du backend (schemas/auth.py, schemas/common.py) : l'utilisateur
 * apprend tout de suite ce qui ne va pas, avec la règle, au lieu d'un "Invalid input" du serveur.
 * Le serveur reste la référence : s'il change ses règles, il renvoie toujours son erreur.
 */
namespace SignupRules
{
    inline constexpr int usernameMin = 3;
    inline constexpr int usernameMax = 30;
    inline constexpr int nameMax = 50;
    inline constexpr int passwordMin = 6;
    inline constexpr int passwordMaxBytes = 72;   // limite de bcrypt côté serveur

    inline bool isValidUsername (const juce::String& u)
    {
        if (u.length() < usernameMin || u.length() > usernameMax)
            return false;

        return u.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-");
    }

    /** Forme simple (le serveur fait la vérification complète) : x@y.z, sans espace. */
    inline bool isValidEmail (const juce::String& e)
    {
        if (e.containsAnyOf (" \t\r\n") || e.indexOfChar ('@') != e.lastIndexOfChar ('@'))
            return false;

        const auto at = e.indexOfChar ('@');
        if (at <= 0)
            return false;

        const auto domain = e.substring (at + 1);
        const auto dot = domain.lastIndexOfChar ('.');

        return dot > 0 && dot < domain.length() - 1;
    }

    inline int utf8Bytes (const juce::String& s)
    {
        return (int) s.getNumBytesAsUTF8();
    }

    struct Problem
    {
        juce::String title, message;
        bool ok() const { return title.isEmpty(); }
    };

    /** Première règle non respectée (dans l'ordre des champs), ou un Problem vide si tout va bien.
        Les champs vides sont gérés avant (message "Missing fields"). */
    inline Problem check (const juce::String& username, const juce::String& firstName,
                          const juce::String& lastName, const juce::String& email,
                          const juce::String& password)
    {
        namespace S = Strings::Signup;

        if (! isValidUsername (username))
            return { S::InvalidUsernameTitle, "Username: " + S::UsernameRule };

        if (firstName.length() > nameMax || lastName.length() > nameMax)
            return { S::NameTooLongTitle, S::NameTooLong };

        if (! isValidEmail (email))
            return { S::InvalidEmailTitle, S::EmailRule };

        if (password.length() < passwordMin)
            return { S::InvalidPasswordTitle, "Password: " + S::PasswordRule };

        if (utf8Bytes (password) > passwordMaxBytes)
            return { S::InvalidPasswordTitle, S::PasswordTooLong };

        return {};
    }
}
