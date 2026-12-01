#include <catch2/catch_session.hpp>
#include <catch2/catch_test_case_info.hpp>
#include <catch2/reporters/catch_reporter_event_listener.hpp>
#include <catch2/reporters/catch_reporter_registrars.hpp>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cstdio>

namespace
{
    /** Écrit le nom de chaque test au moment où il démarre (sur stderr, non bufferisé).
        Si l'exécutable plante ou se bloque sur la CI, la dernière ligne affichée
        donne le test en cause (sinon la sortie bufferisée est perdue avec le processus). */
    class ProgressListener : public Catch::EventListenerBase
    {
    public:
        using Catch::EventListenerBase::EventListenerBase;

        void testCaseStarting (const Catch::TestCaseInfo& info) override
        {
            std::fprintf (stderr, "[test] %s\n", info.name.c_str());
            std::fflush (stderr);
        }
    };
}

CATCH_REGISTER_LISTENER (ProgressListener)

int main (int argc, char* argv[])
{
    // sortie envoyée vers un pipe (CI) : non bufferisée, pour ne rien perdre en cas de plantage
    std::setvbuf (stdout, nullptr, _IONBF, 0);

    juce::ScopedJuceInitialiser_GUI juceInit;
    return Catch::Session().run (argc, argv);
}
