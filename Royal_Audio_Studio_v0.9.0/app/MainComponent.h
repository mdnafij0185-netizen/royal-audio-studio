#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <thread>
#include "AppSettings.h"
#include "AudioFiles.h"
#include "Engine.h"
#include "Inspector.h"
#include "MusicPanel.h"
#include "Waveform.h"
#include "SelectionBar.h"
#include "VoiceMatch.h"
#include "Widgets.h"

namespace ras
{
    class MainComponent : public juce::Component,
                          public juce::ApplicationCommandTarget,
                          public juce::MenuBarModel,
                          public juce::FileDragAndDropTarget,
                          private juce::Timer,
                          private juce::ListBoxModel
    {
    public:
        // openAudioDevice is false in automated tests.
        MainComponent (AppSettings&, bool openAudioDevice);
        ~MainComponent() override;

        void resized() override;
        void paint (juce::Graphics&) override;

        juce::ApplicationCommandTarget* getNextCommandTarget() override { return nullptr; }
        void getAllCommands (juce::Array<juce::CommandID>&) override;
        void getCommandInfo (juce::CommandID, juce::ApplicationCommandInfo&) override;
        bool perform (const InvocationInfo&) override;

        juce::StringArray getMenuBarNames() override;
        juce::PopupMenu getMenuForIndex (int, const juce::String&) override;
        void menuItemSelected (int, int) override {}

        bool isInterestedInFileDrag (const juce::StringArray&) override     { return ! busy && ! engine.isRecording(); }
        void filesDropped (const juce::StringArray&, int, int) override;

        void showSettings (int tabIndex = 0);
        void saveState();
        void refresh();
        void applyShortcutPreset (ShortcutPreset);      // replaces custom shortcuts
        juce::ApplicationCommandManager& getCommandManager()    { return commands; }

        void requestQuit();             // asks about unsaved work first
        void offerRecovery();
        void openFile (const juce::File&);                      // audio or project
        void addMusicFile (const juce::File&);
        MixSettings& getMix()           { return mix; }

        // Used by tests.
        Document& getDocument()         { return document; }
        Waveform& getWaveform()         { return waveform; }
        void documentEdited (bool isNew = false);
        void musicChanged();

    private:
        void timerCallback() override;
        int getNumRows() override;
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override;
        void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override;

        void registerCommands (bool keepCustomKeys);
        void togglePanel (const char* key);
        void resetLayout();
        void setUpSplitter (Splitter&, const char* key, int fallback, int direction);

        void runInBackground (std::function<void()> work, std::function<void()> then);
        void confirmDiscard (std::function<void()> proceed);
        void showError (const juce::String& key);
        void setStatus (const juce::String& text);
        void chooseFile (const juce::String& title, const juce::String& pattern, bool forSaving,
                         std::function<void (const juce::File&)>);

        void load (const juce::File&, bool isProject);
        void save (bool askName, std::function<void()> then = {});
        void exportAudio();
        void newProject();
        void playOrStop();
        void prepareMix (std::function<void (BufferPtr)> done);
        void toggleRecording();
        void finishRecording();
        void appendRecorded();
        void showDevices();
        bool ensureOutput();

        void editSelection (std::function<void (Buffer&)>, bool wholeIfNoSelection);
        void runEffect (Effect, bool previewOnly);
        void learnNoiseProfile();
        void loadReference();
        void compareVoices();
        juce::String matchReport (const VoiceProfile& mine, const MatchPlan&) const;

        juce::File autosaveFolder() const   { return settings.getDataFolder().getChildFile ("autosave"); }
        void autosaveNow();
        void waitForAutosave();
        void clearRecoveryFiles();
        bool hasContent() const             { return ! document.isEmpty() || ! mix.tracks.empty(); }
        bool isDirty() const                { return (! document.isEmpty() && document.revision() != savedRevision)
                                                  || (! mix.tracks.empty() && musicVersion != savedMusicVersion); }

        AppSettings& settings;
        juce::ApplicationCommandManager commands;
        juce::MenuBarComponent menuBar;
        juce::OwnedArray<IconButton> toolbar;
        juce::Label timeLabel, statusLabel;
        juce::TooltipWindow tooltips { this };

        Document document;
        Engine engine;
        juce::AudioDeviceManager devices;
        bool deviceOpen = false;

        Panel left { "panel.left" }, bottom { "panel.bottom" };
        juce::Label fileInfo, recentTitle;
        juce::ListBox recent;
        juce::RecentlyOpenedFilesList recentFiles;
        Meter inputMeter, outputMeter;
        juce::Label inputLabel, outputLabel, volumeLabel;
        juce::Slider volumeSlider;
        MixSettings mix;
        MusicPanel musicPanel { mix };
        juce::uint64 musicVersion = 0, savedMusicVersion = 0, mixCacheRevision = 0, mixCacheMusic = 0;
        BufferPtr mixCache;
        Waveform waveform { document };
        SelectionBar selectionBar { waveform };
        Inspector inspector;

        Splitter leftBar { true }, rightBar { true }, bottomBar { false };
        int dragStartSize = 0;

        juce::File projectFile, sourceFile;
        juce::uint64 savedRevision = 0, autosavedRevision = 0;
        Buffer clipboard;
        double clipboardRate = 48000.0;
        std::vector<float> noiseProfile;
        VoiceProfile refProfile;
        juce::String refName;

        std::vector<float> recorded;
        double recordRate = 48000.0;
        std::unique_ptr<juce::AudioFormatWriter> recordWriter;     // crash safety copy
        size_t recordedOnDisk = 0;
        int recordInsertAt = 0, recordReplaceLength = 0;
        juce::uint32 lastFlush = 0, lastAutosave = 0, clipUntil = 0;
        bool previewing = false, busy = false;

        std::thread worker, autosaver;
        std::atomic<bool> autosaveRunning { false };

        std::unique_ptr<juce::FileChooser> chooser;
        juce::Component::SafePointer<juce::DialogWindow> settingsWindow, deviceWindow;
        juce::ScopedMessageBox messageBox;

        JUCE_DECLARE_WEAK_REFERENCEABLE (MainComponent)
    };
}
