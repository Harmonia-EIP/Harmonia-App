#pragma once
#include <juce_core/juce_core.h>

namespace Strings
{
    namespace Errors
    {
        inline const juce::String ErrorTitle = "Error";
        inline const juce::String MissingPrompt = "Missing Prompt";
        inline const juce::String MissingPromptAdvice = "Please enter a prompt before generating.";
        inline const juce::String PromptTooShort = "Prompt too short";
        inline const juce::String PromptTooLong = "Prompt too long";
        inline const juce::String PromptTooShortAdvice = "Describe the sound in at least 3 characters (e.g. \"warm pad\").";
        inline const juce::String AiError       = "AI Error";
        inline const juce::String UnknownError  = "An unknown error occurred.";
        inline const juce::String MissingFields = "Missing fields";
        inline const juce::String MissingFieldsAdvice = "Please fill in all fields.";
        inline const juce::String EmptyPrompt = "Can't generate patch from an empty prompt.";
        inline const juce::String NoUserConnected = "No user connected.";
        inline const juce::String SessionExpired = "Session expired";
        inline const juce::String SessionExpiredAdvice = "Your session has expired. Log in again to use the AI service.";
        inline const juce::String ErrorHTTP = "HTTP error";
        inline const juce::String UnreadableAIResponse = "Unreadable AI response.";
        inline const juce::String ThemeUpdateFailed = "Failed to update theme.";
        inline const juce::String LayoutUpdateFailed = "Failed to update layout.";
        inline const juce::String AiGuestError = "AI generation is not available in guest mode.";
        inline const juce::String AiGuestAdvice = "Please create an account or sign in to use the AI generation feature.";
        inline const juce::String AiServerError = "The AI service is temporarily unavailable.";
        inline const juce::String PleaseTryAgainLater = "Please try again later.";
        inline const juce::String AuthenticationError = "Authentication error";
        inline const juce::String NetworkError = "Network connection failed";
        inline const juce::String NetworkErrorAdvice = "Check your internet connection and try again.";
    }

    namespace History
    {
        inline const juce::String DefaultTip  = "Generation & Refinement History";
        inline const juce::String GuestTip    = "Sign in to see your history";
        inline const juce::String EmptyTip    = "No generations yet: your AI sounds will show up here";
        inline const juce::String SavedTip      = "Saved presets";
        inline const juce::String SavedEmptyTip = "No saved presets yet: open the list, Saved tab, then + saves the current sound";
        inline const juce::String SharedTip      = "Presets shared with you";
        inline const juce::String SharedEmptyTip = "Nothing shared with you yet: presets other people share with you will show up here";
        inline const juce::String OfflineTip  = "History unavailable: the Harmonia server can't be reached. "
                                                "Check your internet connection, it reloads when you come back to the window.";
        inline const juce::String OfflineTitle = "History unavailable";
        inline const juce::String OfflineAdvice = "The Harmonia server can't be reached, so your history can't be loaded. "
                                                  "Check your internet connection: it reloads automatically "
                                                  "when you come back to the plugin window.";
    }

    namespace Signup
    {
        // Mêmes règles que le backend (schemas/auth.py et schemas/common.py)
        inline const juce::String UsernameRule = "3 to 30 characters: letters, digits, '_', '.' or '-' (no spaces).";
        inline const juce::String PasswordRule = "At least 6 characters.";
        inline const juce::String EmailRule    = "A valid email address, e.g. name@example.com.";

        inline const juce::String InvalidUsernameTitle = "Invalid username";
        inline const juce::String InvalidEmailTitle    = "Invalid email";
        inline const juce::String InvalidPasswordTitle = "Invalid password";
        inline const juce::String NameTooLongTitle     = "Name too long";
        inline const juce::String NameTooLong          = "First and last name: 50 characters max each.";
        inline const juce::String PasswordTooLong      = "Password too long: 72 bytes max (about 72 characters).";
    }

    namespace Success
    {
        inline const juce::String Welcome = "Welcome";
        inline const juce::String PatchGenerated = "Patch generated successfully!";
        inline const juce::String AccountCreated = "Account created successfully!";
        inline const juce::String LoggedOut = "Logged out successfully!";
    }

    namespace Titles
    {
        inline const juce::String CreateAccount = "Create your Harmonia account";
        inline const juce::String SignIn = "Sign in to your account";
        inline const juce::String Subtitle = "AI SYNTHESIZER";
        inline const juce::String HarmoniaAiTitle = "HARMONIA AI SYNTH";
        inline const juce::String Harmonia = "Harmonia";
    }

    namespace Labels
    {
        // info-bulle du badge quand le patch est un patch DX7
        inline const juce::String Dx7Explanation =
            "This sound plays on a DX7, Yamaha's classic FM synthesizer (1983). "
            "Its FM settings come from the AI; the filter, envelope, LFO, unison and effects "
            "shape it like the analog engine. Waveforms, mix and tuning of the oscillators "
            "only act on the analog engine, which is why they are dimmed.";
        inline const juce::String Waveform = "Waveform";
        inline const juce::String Filter = "Filter";
        inline const juce::String Prompt = "Prompt";
        inline const juce::String User = "User";
        inline const juce::String UnsetPreset = "No preset loaded";
        inline const juce::String GeneratingPreset = "Generating preset...";
        inline const juce::String GuestMode = "Guest";
    }

    namespace Placeholders
    {
        inline const juce::String identifier = "Email or username";
        inline const juce::String Username  = "Username (3-30 characters)";
        inline const juce::String FirstName = "First name";
        inline const juce::String LastName  = "Last name";
        inline const juce::String Email     = "Email";
        inline const juce::String Password  = "Password";
        inline const juce::String NewPassword = "Password (6+ characters)";
        inline const juce::juce_wchar PasswordChar = '*';
        inline const juce::String Prompt = "Describe your sound";
        inline const juce::String Refine = "Refine the current sound";
    }

    namespace Buttons
    {
        inline const juce::String Export = "Export";
        inline const juce::String Load   = "Load";
        inline const juce::String SignIn = "Sign in";
        inline const juce::String SigningIn = "Signing in...";
        inline const juce::String CreatingAccount = "Creating account...";
        inline const juce::String SignUp = "Sign up";
        inline const juce::String Logout = "Logout";
        inline const juce::String Generate = "Generate";
        inline const juce::String Back = "Go back";
        inline const juce::String CreateAccount = "Create account";
        inline const juce::String Clear = "Clear";
        inline const juce::String Theme = "Theme";
        inline const juce::String Layout = "Layout";
        inline const juce::String ResetMissingParams = "Default if missing";
        inline const juce::String GuestMode = "Continue as Guest";
        inline const juce::String Refine = "Refine";
    }

    namespace Filter
    {
        inline const juce::String LowPass  = "Low Pass";
        inline const juce::String HighPass = "High Pass";
        inline const juce::String BandPass = "Band Pass";
    }

    namespace Waveform
    {
        inline const juce::String Sine     = "Sine";
        inline const juce::String Square   = "Square";
        inline const juce::String Saw      = "Saw";
        inline const juce::String Triangle = "Triangle";
    }

    namespace Parameters
    {
        inline const juce::String Frequency = "Frequency";
        inline const juce::String Volume    = "Volume";
        inline const juce::String Attack    = "Attack";
        inline const juce::String Decay     = "Decay";
        inline const juce::String Sustain   = "Sustain";
        inline const juce::String Release   = "Release";
        inline const juce::String Cutoff    = "Cutoff";
        inline const juce::String Resonance = "Resonance";
    }

    namespace Themes
    {
        inline const juce::String Light = "Light";
        inline const juce::String Dark  = "Dark";
        inline const juce::String Blue  = "Blue";
        inline const juce::String Red   = "Red";
    }

    namespace Layouts
    {
        inline const juce::String Layout1 = "Layout 1";
        inline const juce::String Layout2 = "Layout 2";
        inline const juce::String Layout3 = "Layout 3";
        inline const juce::String Layout4 = "Layout 4";
    }

    namespace Sections
    {
        inline const juce::String Osc1    = "Osc 1 / Mix";
        inline const juce::String Filter  = "Filter";
        inline const juce::String Display = "Display";
        inline const juce::String Lfo     = "LFO";
        inline const juce::String Osc2    = "Osc 2";
        inline const juce::String Fx      = "Effects";
        inline const juce::String AmpEnv  = "Amp Envelope";
    }

    namespace Knobs
    {
        inline const juce::String Mix      = "Mix";
        inline const juce::String Noise    = "Noise";
        inline const juce::String Cutoff   = "Cutoff";
        inline const juce::String Reso     = "Reso";
        inline const juce::String FEnvAmt  = "F.Env Amt";
        inline const juce::String FEnvDec  = "F.Env Dec";
        inline const juce::String VelFlt   = "Vel >Flt";
        inline const juce::String Rate     = "Rate";
        inline const juce::String ToPitch  = "to Pitch";
        inline const juce::String ToCutoff = "to Cutoff";
        inline const juce::String Detune   = "Detune";
        inline const juce::String Drive    = "Drive";
        inline const juce::String Reverb   = "Reverb";
    }
}
