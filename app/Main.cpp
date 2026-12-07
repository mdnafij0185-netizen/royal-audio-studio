#include <juce_gui_basics/juce_gui_basics.h>
#include "MainComponent.h"

namespace ras
{
class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow (AppSettings& s, bool openDevice)
        : juce::DocumentWindow ("Royal Audio Studio", Colours::background, allButtons), settings (s)
    {
        setUsingNativeTitleBar (true);
        content = new MainComponent (settings, openDevice);
        setContentOwned (content, true);
        setResizable (true, false);
        setResizeLimits (900, 560, 10000, 10000);

        const auto saved = settings.getString ("window");
        if (saved.isEmpty() || ! restoreWindowStateFromString (saved))
            centreWithSize (getWidth(), getHeight());

        setVisible (true);
        content->grabKeyboardFocus();
    }

    ~MainWindow() override
    {
        settings.set ("window", getWindowStateAsString());
        clearContentComponent();
    }

    void closeButtonPressed() override { content->requestQuit(); }

    MainComponent* content = nullptr;

private:
    AppSettings& settings;
};

class Application : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "Royal Audio Studio"; }
    const juce::String getApplicationVersion() override { return RAS_VERSION; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void systemRequestedQuit() override
    {
        if (window != nullptr)
            window->content->requestQuit();
        else
            quit();
    }

    void initialise (const juce::String&) override
    {
        const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        const auto fallback = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                  .getChildFile ("RoyalAudioStudio");

        settings = std::make_unique<AppSettings> (
            AppSettings::chooseDataFolder (exe.getParentDirectory(), fallback)
                .getChildFile ("RoyalAudioStudio.settings"));

        applyTheme (settings->getInt ("theme", 0));
        theme = std::make_unique<Theme>();
        juce::LookAndFeel::setDefaultLookAndFeel (theme.get());
        const auto arguments = getCommandLineParameterArray();
        const bool developerShot = arguments.contains ("--screenshot");
        window = std::make_unique<MainWindow> (*settings, ! developerShot);

        if (! developerShot)
            window->content->offerRecovery();

        // Developer checks: --load <audio file> opens it, --music <audio file> adds a music track afterwards.
        const int load = arguments.indexOf ("--load");
        if (load >= 0 && load + 1 < arguments.size())
            window->content->openFile (juce::File::getCurrentWorkingDirectory().getChildFile (arguments[load + 1].unquoted()));

        const int music = arguments.indexOf ("--music");
        if (music >= 0 && music + 1 < arguments.size())
            juce::Timer::callAfterDelay (700, [this, file = juce::File::getCurrentWorkingDirectory().getChildFile (arguments[music + 1].unquoted())]
                                         { if (window != nullptr) window->content->addMusicFile (file); });

        // Developer check: --screenshot <file.png> [--settings [--shortcuts]] saves a picture of the UI and exits.
        const auto args = getCommandLineParameterArray();
        const int i = args.indexOf ("--screenshot");

        if (i >= 0 && i + 1 < args.size())
        {
            const auto target = juce::File::getCurrentWorkingDirectory().getChildFile (args[i + 1].unquoted());
            const bool wantSettings = args.contains ("--settings");

            if (wantSettings)
                window->content->showSettings (args.contains ("--shortcuts") ? 1 : 0);

            juce::Timer::callAfterDelay (2500, [this, target, wantSettings]
            {
                juce::Component* shot = window->content;

                if (wantSettings)
                    if (auto* top = juce::TopLevelWindow::getActiveTopLevelWindow())
                        shot = top;

                const auto image = shot->createComponentSnapshot (shot->getLocalBounds());
                target.deleteFile();
                juce::FileOutputStream stream (target);

                if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
                    setApplicationReturnValue (1);

                quit();
            });
        }
    }

    void shutdown() override
    {
        window = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        theme = nullptr;

        if (settings != nullptr)
            settings->save();

        settings = nullptr;
    }

private:
    std::unique_ptr<AppSettings> settings;
    std::unique_ptr<Theme> theme;
    std::unique_ptr<MainWindow> window;
};
}

START_JUCE_APPLICATION (ras::Application)
