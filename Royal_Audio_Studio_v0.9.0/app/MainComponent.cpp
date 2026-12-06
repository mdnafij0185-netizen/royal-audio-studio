#include "MainComponent.h"
#include "SettingsPanel.h"

namespace ras
{
namespace
{
    constexpr int menuHeight = 28, toolbarHeight = 50, statusHeight = 24, barSize = 5;
    constexpr int leftDefault = 230, rightDefault = 300, bottomDefault = 230;

    // 0 marks a gap between groups.
    const juce::CommandID toolbarCommands[] = {
        CommandIDs::newProject, CommandIDs::openProject, CommandIDs::saveProject,
        CommandIDs::importAudio, CommandIDs::exportAudio, 0,
        CommandIDs::undo, CommandIDs::redo, CommandIDs::cut, CommandIDs::copy, CommandIDs::paste, CommandIDs::trim, 0,
        CommandIDs::play, CommandIDs::pause, CommandIDs::stop, CommandIDs::record, CommandIDs::loop, 0,
        CommandIDs::zoomIn, CommandIDs::zoomOut, CommandIDs::zoomFit
    };

    constexpr int selectionHeight = 38;

    juce::String timeText (double seconds)
    {
        const int total = (int) seconds;
        return juce::String (total / 60).paddedLeft ('0', 2) + ":" + juce::String (total % 60).paddedLeft ('0', 2)
             + "." + juce::String ((int) ((seconds - total) * 1000)).paddedLeft ('0', 3);
    }
}

//==============================================================================
MainComponent::MainComponent (AppSettings& s, bool openAudioDevice) : settings (s)
{
    setLanguage (settings.getLanguage());
    commands.registerAllCommandsForTarget (this);
    commands.setFirstCommandTarget (this);

    if (auto xml = settings.getXml ("keyMappings"))
        commands.getKeyMappings()->restoreFromXml (*xml);

    addKeyListener (commands.getKeyMappings());
    setWantsKeyboardFocus (true);

    setApplicationCommandManagerToWatch (&commands);
    menuBar.setModel (this);
    addAndMakeVisible (menuBar);

    for (auto id : toolbarCommands)
        if (id != 0)
        {
            auto* b = toolbar.add (new IconButton (id));
            b->setCommandToTrigger (&commands, id, false);
            addAndMakeVisible (b);
        }

    for (auto* c : std::initializer_list<juce::Component*> { &left, &waveform, &inspector, &bottom,
                                                             &leftBar, &rightBar, &bottomBar })
        addChildComponent (c);
    addAndMakeVisible (selectionBar);

    for (auto* c : std::initializer_list<juce::Component*> { &fileInfo, &recentTitle, &recent })
        left.addAndMakeVisible (c);

    for (auto* c : std::initializer_list<juce::Component*> { &inputLabel, &inputMeter, &outputLabel, &outputMeter,
                                                             &volumeLabel, &volumeSlider, &musicPanel })
        bottom.addAndMakeVisible (c);

    musicPanel.onChanged = [this] { musicChanged(); };
    musicPanel.onAdd = [this]
    {
        chooseFile (tr ("cmd.addMusic"), importWildcard(), false, [this] (const juce::File& f) { addMusicFile (f); });
    };
    musicPanel.onRemove = [this] (int i)
    {
        if (i >= 0 && i < (int) mix.tracks.size())
        {
            mix.tracks.erase (mix.tracks.begin() + i);
            musicPanel.rebuild();
            musicChanged();
        }
    };

    addAndMakeVisible (timeLabel);
    addAndMakeVisible (statusLabel);
    timeLabel.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 24.0f, juce::Font::plain)));
    timeLabel.setColour (juce::Label::textColourId, Colours::accent);
    timeLabel.setJustificationType (juce::Justification::centredRight);
    statusLabel.setColour (juce::Label::textColourId, Colours::mutedText);
    statusLabel.setFont (juce::Font (juce::FontOptions (13.0f)));
    fileInfo.setJustificationType (juce::Justification::topLeft);
    fileInfo.setMinimumHorizontalScale (1.0f);
    recentTitle.setColour (juce::Label::textColourId, Colours::accent);

    recent.setModel (this);
    recent.setRowHeight (24);
    recent.setColour (juce::ListBox::backgroundColourId, Colours::background);
    recentFiles.restoreFromString (settings.getString ("recentFiles"));

    volumeSlider.setRange (0.0, 100.0, 1.0);
    volumeSlider.setValue (settings.getInt ("volume", 100), juce::dontSendNotification);
    volumeSlider.setTextValueSuffix (" %");
    volumeSlider.setWantsKeyboardFocus (false);
    volumeSlider.onValueChange = [this]
    {
        engine.setVolume ((float) volumeSlider.getValue() / 100.0f);
        settings.set ("volume", (int) volumeSlider.getValue());
    };
    engine.setVolume ((float) volumeSlider.getValue() / 100.0f);

    selectionBar.setUnit ((TimeUnit) juce::jlimit (0, 2, settings.getInt ("timeUnit", 0)));
    selectionBar.setSnap (settings.getBool ("snapZero", false));
    selectionBar.retranslate();
    selectionBar.onUnitChanged = [this] (TimeUnit u) { settings.set ("timeUnit", (int) u); timerCallback(); };
    selectionBar.onSnapChanged = [this] (bool on) { settings.set ("snapZero", on); };
    waveform.onSelectionChange = [this]
    {
        commands.commandStatusChanged();
        timerCallback();
    };
    inspector.onRun = [this] (Effect e, bool preview) { runEffect (e, preview); };
    inspector.onLearnNoise = [this] { learnNoiseProfile(); };
    inspector.loadUserPresets = [this] { return settings.getString ("voicePresets"); };
    inspector.storeUserPresets = [this] (const juce::String& text) { settings.set ("voicePresets", text); settings.save(); };
    inspector.reloadPresets();
    inspector.onLoadReference = [this] { loadReference(); };
    inspector.onCompare = [this] { compareVoices(); };

    setUpSplitter (leftBar,   "leftWidth",    leftDefault,    1);
    setUpSplitter (rightBar,  "rightWidth",   rightDefault,  -1);
    setUpSplitter (bottomBar, "bottomHeight", bottomDefault, -1);

    if (openAudioDevice)
    {
        const auto state = settings.getXml ("audioDevice");
        juce::AudioDeviceManager::AudioDeviceSetup preferred;
        preferred.sampleRate = 48000.0;
        deviceOpen = devices.initialise (1, 2, state.get(), true, {}, &preferred).isEmpty()
                       && devices.getCurrentAudioDevice() != nullptr;

        if (! deviceOpen)   // no microphone: at least allow playback
            deviceOpen = devices.initialise (0, 2, nullptr, true).isEmpty() && devices.getCurrentAudioDevice() != nullptr;

        devices.addAudioCallback (&engine);
    }

    lastAutosave = juce::Time::getMillisecondCounter();
    refresh();
    documentEdited (true);
    setSize (1360, 800);
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    devices.removeAudioCallback (&engine);

    if (worker.joinable())
        worker.join();

    waitForAutosave();
    recordWriter = nullptr;

    if (settingsWindow != nullptr)  delete settingsWindow.getComponent();
    if (deviceWindow != nullptr)    delete deviceWindow.getComponent();

    saveState();
    recent.setModel (nullptr);
    menuBar.setModel (nullptr);
    removeKeyListener (commands.getKeyMappings());
}

void MainComponent::setUpSplitter (Splitter& bar, const char* key, int fallback, int direction)
{
    bar.onDragStart = [this, key, fallback] { dragStartSize = settings.getInt (key, fallback); };
    bar.onDrag = [this, key, direction] (int delta)
    {
        settings.set (key, juce::jlimit (90, 600, dragStartSize + direction * delta));
        resized();
    };
    bar.onDragEnd = [this] { settings.save(); };
}

void MainComponent::saveState()
{
    if (auto xml = commands.getKeyMappings()->createXml (true))
        settings.setXml ("keyMappings", xml.get());

    if (devices.getCurrentAudioDevice() != nullptr)
        if (auto xml = devices.createStateXml())
            settings.setXml ("audioDevice", xml.get());

    settings.set ("recentFiles", recentFiles.toString());
    settings.save();
}

// The command manager keeps its own copy of names and default keys, so it must be
// filled again whenever the language or the shortcut preset changes.
void MainComponent::registerCommands (bool keepCustomKeys)
{
    const auto custom = commands.getKeyMappings()->createXml (true);

    commands.clearCommands();
    commands.registerAllCommandsForTarget (this);

    if (keepCustomKeys && custom != nullptr)
        commands.getKeyMappings()->restoreFromXml (*custom);
}

void MainComponent::applyShortcutPreset (ShortcutPreset preset)
{
    settings.setShortcutPreset (preset);
    registerCommands (false);
    saveState();
}

void MainComponent::refresh()
{
    if (getLanguage() != settings.getLanguage())
    {
        setLanguage (settings.getLanguage());
        registerCommands (true);
    }

    int i = 0;
    for (auto id : toolbarCommands)
        if (const auto* spec = findCommandSpec (id))
            toolbar[i++]->setTooltip (tr (spec->nameKey));

    recentTitle.setText (tr ("info.recent"), juce::dontSendNotification);
    inputLabel.setText (tr ("level.in"), juce::dontSendNotification);
    outputLabel.setText (tr ("level.out"), juce::dontSendNotification);
    volumeLabel.setText (tr ("level.volume"), juce::dontSendNotification);
    waveform.setEmptyText (tr ("info.empty"));
    applyTheme (settings.getInt ("theme", 0));
    if (auto* look = dynamic_cast<Theme*> (&juce::LookAndFeel::getDefaultLookAndFeel()))
        look->refresh();
    timeLabel.setColour (juce::Label::textColourId, Colours::accent);
    selectionBar.restyle();
    selectionBar.retranslate();
    sendLookAndFeelChange();
    inspector.retranslate();
    musicPanel.retranslate();

    commands.commandStatusChanged();
    menuItemsChanged();
    timerCallback();
    resized();
    repaint();
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Colours::background);
    g.setColour (Colours::panel);
    g.fillRect (0, menuHeight, getWidth(), toolbarHeight);
}

void MainComponent::resized()
{
    auto area = getLocalBounds();
    menuBar.setBounds (area.removeFromTop (menuHeight));

    auto tools = area.removeFromTop (toolbarHeight).reduced (8, 6);
    timeLabel.setBounds (tools.removeFromRight (170));
    int i = 0;
    for (auto id : toolbarCommands)
    {
        if (id == 0)
            tools.removeFromLeft (16);
        else
            toolbar[i++]->setBounds (tools.removeFromLeft (38));
    }

    statusLabel.setBounds (area.removeFromBottom (statusHeight).reduced (6, 0));

    const bool pro = settings.isProMode();
    const bool showLeft = settings.getBool ("showLeft", true) && pro;
    const bool showRight = settings.getBool ("showRight", true);
    const bool showBottom = settings.getBool ("showBottom", true);

    left.setVisible (showLeft);          leftBar.setVisible (showLeft);
    inspector.setVisible (showRight);    rightBar.setVisible (showRight);
    bottom.setVisible (showBottom);      bottomBar.setVisible (showBottom);
    waveform.setVisible (true);

    if (showBottom)
    {
        const int h = juce::jlimit (150, juce::jmax (150, area.getHeight() - 200),
                                    settings.getInt ("bottomHeight", bottomDefault));
        bottom.setBounds (area.removeFromBottom (h));
        bottomBar.setBounds (area.removeFromBottom (barSize));
    }

    // Side panels never take so much room that the workspace disappears.
    const int sideLimit = juce::jmax (150, (area.getWidth() - 300) / 2);

    if (showLeft)
    {
        left.setBounds (area.removeFromLeft (juce::jmin (sideLimit, settings.getInt ("leftWidth", leftDefault))));
        leftBar.setBounds (area.removeFromLeft (barSize));
    }

    if (showRight)
    {
        inspector.setBounds (area.removeFromRight (juce::jmin (sideLimit, settings.getInt ("rightWidth", rightDefault))));
        rightBar.setBounds (area.removeFromRight (barSize));
    }

    selectionBar.setBounds (area.removeFromBottom (selectionHeight));
    waveform.setBounds (area);

    auto browser = left.body();
    fileInfo.setBounds (browser.removeFromTop (130));
    recentTitle.setBounds (browser.removeFromTop (26));
    recent.setBounds (browser);

    auto levels = bottom.body();
    musicPanel.setBounds (levels.removeFromRight (juce::jmax (300, levels.getWidth() - 330)));
    levels.removeFromRight (10);
    const auto meterRow = [&levels] (juce::Label& label, juce::Component& c)
    {
        auto row = levels.removeFromTop (28);
        label.setBounds (row.removeFromLeft (100));
        c.setBounds (row.reduced (0, 6));
    };
    meterRow (inputLabel, inputMeter);
    meterRow (outputLabel, outputMeter);
    levels.removeFromTop (6);
    volumeLabel.setBounds (levels.removeFromTop (22));
    volumeSlider.setBounds (levels.removeFromTop (26));
}

//==============================================================================
void MainComponent::documentEdited (bool isNew)
{
    engine.stop();
    previewing = false;
    waveform.documentChanged (isNew);
    commands.commandStatusChanged();
    timerCallback();
}

void MainComponent::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounter();
    const float in = engine.takeInputPeak();
    inputMeter.push (in);
    outputMeter.push (engine.takeOutputPeak());

    if (in >= 0.99f)
        clipUntil = now + 2000;

    if (engine.isRecording())
        appendRecorded();

    const double rate = document.getRate();
    const int caret = waveform.selectionStart();
    double seconds = document.isEmpty() ? 0.0 : caret / rate;

    if (engine.isRecording())
    {
        seconds = (double) recorded.size() / recordRate;
        waveform.setPlayhead (-1);
    }
    else if (engine.isPlaying() || engine.isPaused())
    {
        seconds = engine.position() / rate;
        waveform.setPlayhead (previewing ? -1 : engine.position());
    }
    else
    {
        waveform.setPlayhead (-1);
    }

    timeLabel.setText (formatPosition (document.isEmpty() ? 0 : (juce::int64) std::llround (seconds * rate), rate,
                                       selectionBar.getUnit(), 3), juce::dontSendNotification);
    selectionBar.update();

    juce::String info = tr ("info.empty");
    if (! document.isEmpty())
    {
        const auto name = projectFile != juce::File() ? projectFile.getFileName() : sourceFile.getFileName();
        info = (name.isEmpty() ? juce::String ("-") : name) + (isDirty() ? " *" : "")
             + "\n" + tr ("info.rate") + ": " + juce::String (rate / 1000.0, 1) + " kHz"
             + "\n" + tr ("info.channels") + ": " + juce::String (document.channels())
             + "\n" + tr ("info.length") + ": " + timeText (document.length() / rate)
             + "\n" + tr ("info.selection") + ": "
             + timeText ((waveform.selectionEnd() - caret) / rate);
    }
    fileInfo.setText (info, juce::dontSendNotification);

    juce::String warning;
    if (engine.isRecording())
        warning = tr (engine.isRecordPaused() ? "status.paused" : "status.recording") + "  " + timeText (seconds);
    if (now < clipUntil)
        warning << "   " << tr ("status.clip");

    if (busy)
        statusLabel.setText (tr ("status.busy"), juce::dontSendNotification);
    else if (warning.isNotEmpty())
        statusLabel.setText (warning, juce::dontSendNotification);
    else if (statusLabel.getText() == tr ("status.busy") || engine.isRecording())
        statusLabel.setText ({}, juce::dontSendNotification);

    const int minutes = settings.getAutosaveMinutes();
    if (minutes > 0 && ! busy && ! engine.isRecording() && isDirty() && document.revision() != autosavedRevision
          && now - lastAutosave > (juce::uint32) minutes * 60000u)
        autosaveNow();
}

void MainComponent::setStatus (const juce::String& text)    { statusLabel.setText (text, juce::dontSendNotification); }

void MainComponent::showError (const juce::String& key)
{
    messageBox = juce::AlertWindow::showScopedAsync (
        juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                 .withTitle (tr ("error.title"))
                                 .withMessage (tr (key.toRawUTF8()))
                                 .withButton ("OK")
                                 .withAssociatedComponent (this),
        nullptr);
}

// Long jobs run off the message thread. Commands and the editor are disabled meanwhile.
void MainComponent::runInBackground (std::function<void()> work, std::function<void()> then)
{
    if (busy)
        return;

    if (worker.joinable())
        worker.join();

    engine.stop();
    busy = true;
    waveform.setEnabled (false);
    inspector.setEnabled (false);
    commands.commandStatusChanged();
    setStatus (tr ("status.busy"));

    worker = std::thread ([this, weak = juce::WeakReference<MainComponent> (this),
                           work = std::move (work), then = std::move (then)]
    {
        work();

        juce::MessageManager::callAsync ([weak, then]
        {
            if (weak == nullptr)
                return;

            weak->busy = false;
            weak->waveform.setEnabled (true);
            weak->inspector.setEnabled (true);
            weak->setStatus ({});
            then();
            weak->commands.commandStatusChanged();
        });
    });
}

//==============================================================================
void MainComponent::chooseFile (const juce::String& title, const juce::String& pattern, bool forSaving,
                                std::function<void (const juce::File&)> chosen)
{
    auto start = juce::File (settings.getString ("lastFolder"));
    if (! start.isDirectory())
        start = settings.getDataFolder().getParentDirectory();     // beside the program

    chooser = std::make_unique<juce::FileChooser> (title, start, pattern);
    const int mode = juce::FileBrowserComponent::canSelectFiles
                    | (forSaving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                 : juce::FileBrowserComponent::openMode);

    chooser->launchAsync (mode, [this, chosen] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file == juce::File())
            return;

        settings.set ("lastFolder", file.getParentDirectory().getFullPathName());
        chosen (file);
    });
}

void MainComponent::confirmDiscard (std::function<void()> proceed)
{
    if (! isDirty())
    {
        proceed();
        return;
    }

    messageBox = juce::AlertWindow::showScopedAsync (
        juce::MessageBoxOptions().withTitle (tr ("ask.unsavedTitle"))
                                 .withMessage (tr ("ask.unsaved"))
                                 .withButton (tr ("ask.save"))
                                 .withButton (tr ("ask.discard"))
                                 .withButton (tr ("ask.cancel"))
                                 .withAssociatedComponent (this),
        [this, proceed] (int result)
        {
            if (result == 1)
                save (false, proceed);
            else if (result == 2)
            {
                clearRecoveryFiles();
                proceed();
            }
        });
}

void MainComponent::openFile (const juce::File& file)
{
    if (busy || engine.isRecording())
        return;

    confirmDiscard ([this, file] { load (file, file.hasFileExtension ("rasproj")); });
}

void MainComponent::load (const juce::File& file, bool isProject)
{
    auto result = std::make_shared<LoadResult>();

    runInBackground ([result, file, isProject] { *result = isProject ? loadProject (file) : loadAudio (file); },
                     [this, result, file, isProject]
    {
        if (result->errorKey.isNotEmpty())
        {
            showError (result->errorKey);
            return;
        }

        document.reset (std::move (result->audio), result->rate);
        mix = isProject ? result->mix : MixSettings();
        musicPanel.rebuild();
        savedMusicVersion = ++musicVersion;
        mixCache = nullptr;
        projectFile = isProject ? file : juce::File();
        sourceFile = isProject ? juce::File() : file;
        savedRevision = autosavedRevision = document.revision();
        recentFiles.addFile (file);
        recent.updateContent();
        recent.repaint();
        documentEdited (true);

        if (result->missingMusic > 0)
            showError ("error.musicMissing");
    });
}

void MainComponent::addMusicFile (const juce::File& file)
{
    auto result = std::make_shared<LoadResult>();

    runInBackground ([result, file] { *result = loadAudio (file); }, [this, result, file]
    {
        if (result->errorKey.isNotEmpty())
        {
            showError (result->errorKey);
            return;
        }

        MusicTrack t;
        t.name = file.getFileName();
        t.file = file;
        t.audio = std::make_shared<Buffer> (std::move (result->audio));
        t.rate = result->rate;
        mix.tracks.push_back (std::move (t));
        musicPanel.rebuild();
        musicChanged();
    });
}

void MainComponent::musicChanged()
{
    ++musicVersion;
    mixCache = nullptr;
    engine.stop();
    commands.commandStatusChanged();
    timerCallback();
}

void MainComponent::save (bool askName, std::function<void()> then)
{
    if (! hasContent())
        return;

    auto write = [this, then] (const juce::File& target)
    {
        const auto audio = document.get();
        const double rate = document.getRate();
        const auto revision = document.revision();
        const auto musicStamp = musicVersion;
        const auto snapshot = mix;
        auto ok = std::make_shared<bool> (false);
        waitForAutosave();

        runInBackground ([ok, target, audio, rate, snapshot] { *ok = saveProject (target, *audio, rate, snapshot); },
                         [this, ok, target, revision, musicStamp, then]
        {
            if (! *ok)
            {
                showError ("error.write");
                return;
            }

            projectFile = target;
            savedRevision = revision;
            savedMusicVersion = musicStamp;
            clearRecoveryFiles();
            recentFiles.addFile (target);
            recent.updateContent();
            setStatus (tr ("status.saved"));

            if (then)
                then();
        });
    };

    if (! askName && projectFile != juce::File())
        write (projectFile);
    else
        chooseFile (tr ("cmd.save"), "*.rasproj", true,
                    [write] (const juce::File& f) { write (f.withFileExtension ("rasproj")); });
}

void MainComponent::exportAudio()
{
    chooseFile (tr ("cmd.export"), "*.wav;*.flac;*.mp3", true, [this] (const juce::File& chosen)
    {
        const auto target = chosen.hasFileExtension ("wav;flac;mp3") ? chosen : chosen.withFileExtension ("wav");

        bool protectedFile = target == sourceFile
                          || (projectFile != juce::File() && target == projectAudioFile (projectFile));

        for (const auto& t : mix.tracks)
            protectedFile = protectedFile || target == t.file;

        if (protectedFile)
        {
            showError ("error.overwriteSource");
            return;
        }

        const auto audio = document.get();
        const double rate = document.getRate();
        const int bits = settings.getInt ("exportBits", 24);
        const int kbps = settings.getInt ("mp3Kbps", 192);
        const auto snapshot = mix;
        const bool withMusic = hasAudibleMusic (mix);
        auto ok = std::make_shared<bool> (false);

        runInBackground ([ok, target, audio, rate, bits, kbps, snapshot, withMusic]
                         {
                             const Buffer out = withMusic ? renderMix (*audio, rate, snapshot) : *audio;
                             *ok = exportFile (target, out, rate, bits, kbps);
                         },
                         [this, ok, target]
        {
            if (*ok)
                setStatus (tr ("status.exported") + ": " + target.getFullPathName());
            else
                showError (target.hasFileExtension ("mp3") ? "error.mp3" : "error.write");
        });
    });
}

void MainComponent::newProject()
{
    confirmDiscard ([this]
    {
        document.reset (Buffer (1, 0), 48000.0);
        mix = MixSettings();
        musicPanel.rebuild();
        projectFile = sourceFile = juce::File();
        savedRevision = document.revision();
        savedMusicVersion = ++musicVersion;
        mixCache = nullptr;
        documentEdited (true);
    });
}

void MainComponent::requestQuit()
{
    if (engine.isRecording())
        finishRecording();

    if (busy)
        return;

    confirmDiscard ([] { juce::JUCEApplicationBase::quit(); });
}

void MainComponent::filesDropped (const juce::StringArray& files, int, int)
{
    if (! files.isEmpty())
        openFile (juce::File (files[0]));
}

int MainComponent::getNumRows()     { return recentFiles.getNumFiles(); }

void MainComponent::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    if (selected)
        g.fillAll (Colours::header);

    g.setColour (Colours::text);
    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawText (recentFiles.getFile (row).getFileName(), 6, 0, width - 10, height, juce::Justification::centredLeft);
}

void MainComponent::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)    { openFile (recentFiles.getFile (row)); }

//==============================================================================
// Autosave and recovery. Only files this program created in its autosave folder are removed.
void MainComponent::autosaveNow()
{
    lastAutosave = juce::Time::getMillisecondCounter();

    if (autosaveRunning)
        return;

    waitForAutosave();
    autosavedRevision = document.revision();
    autosaveRunning = true;
    const auto folder = autosaveFolder();

    autosaver = std::thread ([this, folder, audio = document.get(), rate = document.getRate()]
    {
        folder.createDirectory();
        writeAudio (folder.getChildFile ("recovery.wav"), *audio, rate, 32);
        autosaveRunning = false;
    });

    setStatus (tr ("status.autosaved"));
}

void MainComponent::waitForAutosave()
{
    if (autosaver.joinable())
        autosaver.join();
}

void MainComponent::clearRecoveryFiles()
{
    waitForAutosave();
    autosaveFolder().getChildFile ("recovery.wav").deleteFile();

    for (const auto& take : autosaveFolder().findChildFiles (juce::File::findFiles, false, "recording*.wav"))
        take.deleteFile();
}

void MainComponent::offerRecovery()
{
    juce::File newest;

    for (auto* name : { "recovery.wav", "recording.wav" })
    {
        const auto f = autosaveFolder().getChildFile (name);
        if (f.existsAsFile() && (newest == juce::File() || f.getLastModificationTime() > newest.getLastModificationTime()))
            newest = f;
    }

    if (newest == juce::File())
        return;

    messageBox = juce::AlertWindow::showScopedAsync (
        juce::MessageBoxOptions().withTitle (tr ("ask.recoverTitle"))
                                 .withMessage (tr ("ask.recover"))
                                 .withButton (tr ("ask.open"))
                                 .withButton (tr ("ask.later"))
                                 .withAssociatedComponent (this),
        [this, newest] (int result)
        {
            if (result != 1)
            {
                // Move aside so new autosaves cannot overwrite it.
                const auto kept = autosaveFolder().getChildFile (
                    "kept-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + ".wav");
                newest.moveFileTo (kept);
                return;
            }

            auto loaded = std::make_shared<LoadResult>();
            runInBackground ([loaded, newest] { *loaded = loadAudio (newest); }, [this, loaded]
            {
                if (loaded->errorKey.isNotEmpty())
                {
                    showError (loaded->errorKey);
                    return;
                }

                document.reset (std::move (loaded->audio), loaded->rate);
                projectFile = sourceFile = juce::File();
                savedRevision = 0;      // still unsaved
                documentEdited (true);
            });
        });
}

//==============================================================================
bool MainComponent::ensureOutput()
{
    auto* device = devices.getCurrentAudioDevice();

    if (device == nullptr || device->getActiveOutputChannels().isZero())
    {
        showError ("error.noOutput");
        return false;
    }

    engine.prepare (device->getCurrentSampleRate());
    return true;
}

void MainComponent::playOrStop()
{
    if (engine.isRecording())
        return;

    if (engine.isPlaying())
    {
        engine.stop();
        return;
    }

    if (! ensureOutput())
        return;

    if (engine.isPaused())
    {
        engine.resume();
        return;
    }

    previewing = false;
    const bool loop = settings.getBool ("loop", false);
    const bool ranged = waveform.hasSelection();
    const int start = waveform.selectionStart(), end = waveform.selectionEnd();

    if (hasAudibleMusic (mix))
    {
        prepareMix ([this, start, end, ranged, loop] (BufferPtr mixed)
        {
            const int total = mixed->getNumSamples();
            engine.play (mixed, document.getRate(), start < total ? start : 0,
                         ranged ? juce::jmin (end, total) : total, loop);
        });
        return;
    }

    if (document.isEmpty())
        return;

    engine.play (document.get(), document.getRate(), ranged || start < document.length() ? start : 0,
                 ranged ? end : document.length(), loop);
}

// The mix is rendered once and reused until the voice or the music settings change.
void MainComponent::prepareMix (std::function<void (BufferPtr)> done)
{
    if (mixCache != nullptr && mixCacheRevision == document.revision() && mixCacheMusic == musicVersion)
    {
        done (mixCache);
        return;
    }

    auto result = std::make_shared<Buffer>();
    const auto audio = document.get();
    const double rate = document.getRate();
    const auto snapshot = mix;
    const auto revision = document.revision(), version = musicVersion;

    runInBackground ([result, audio, rate, snapshot] { *result = renderMix (*audio, rate, snapshot); },
                     [this, result, revision, version, done]
    {
        mixCache = result;
        mixCacheRevision = revision;
        mixCacheMusic = version;
        done (mixCache);
    });
}

void MainComponent::toggleRecording()
{
    if (engine.isRecording())
    {
        finishRecording();
        return;
    }

    auto* device = devices.getCurrentAudioDevice();

    if (device == nullptr || device->getActiveInputChannels().isZero())
    {
        showError ("error.noInput");
        return;
    }

    engine.stop();
    recordRate = device->getCurrentSampleRate();
    recorded.clear();
    recordedOnDisk = 0;
    recordInsertAt = waveform.selectionStart();
    recordReplaceLength = waveform.selectionEnd() - recordInsertAt;     // punch in over a selection

    autosaveFolder().createDirectory();
    const auto safety = autosaveFolder().getChildFile ("recording.wav");

    if (safety.existsAsFile())      // never overwrite an earlier take
        safety.moveFileTo (safety.getNonexistentSibling());

    std::unique_ptr<juce::OutputStream> stream = safety.createOutputStream();
    juce::WavAudioFormat wav;
    if (stream != nullptr)
        recordWriter = wav.createWriterFor (stream, juce::AudioFormatWriterOptions{}.withSampleRate (recordRate)
                                                        .withNumChannels (1).withBitsPerSample (24));

    engine.startRecording();
    waveform.setEnabled (false);
    inspector.setEnabled (false);
    commands.commandStatusChanged();
}

void MainComponent::appendRecorded()
{
    engine.drain (recorded);

    if (recordWriter != nullptr && recorded.size() > recordedOnDisk)
    {
        const float* channels[] = { recorded.data() + recordedOnDisk };
        recordWriter->writeFromFloatArrays (channels, 1, (int) (recorded.size() - recordedOnDisk));
        recordedOnDisk = recorded.size();

        if (juce::Time::getMillisecondCounter() - lastFlush > 5000)
        {
            recordWriter->flush();
            lastFlush = juce::Time::getMillisecondCounter();
        }
    }

    // Stop by itself at the length limit.
    if ((double) recorded.size() > maxMinutes * 60.0 * recordRate)
        engine.stopRecording();

    if (! engine.isRecording())
        finishRecording();
}

void MainComponent::finishRecording()
{
    const bool lost = engine.hasOverflowed();
    engine.stopRecording();
    engine.drain (recorded);

    if (recordWriter != nullptr && recorded.size() > recordedOnDisk)
    {
        const float* channels[] = { recorded.data() + recordedOnDisk };
        recordWriter->writeFromFloatArrays (channels, 1, (int) (recorded.size() - recordedOnDisk));
    }
    recordWriter = nullptr;

    waveform.setEnabled (true);
    inspector.setEnabled (true);

    if (! recorded.empty())
    {
        Buffer take (1, (int) recorded.size());
        take.copyFrom (0, 0, recorded.data(), (int) recorded.size());

        if (document.isEmpty())
        {
            document.reset (std::move (take), recordRate);
            projectFile = sourceFile = juce::File();
            savedRevision = 0;
            documentEdited (true);
            waveform.setSelection (0, 0);
        }
        else
        {
            const auto fitted = resample (take, recordRate, document.getRate());
            document.replace (recordInsertAt, recordReplaceLength, fitted);
            documentEdited();
            waveform.setSelection (recordInsertAt, recordInsertAt + fitted.getNumSamples());
        }
    }

    recorded.clear();
    recorded.shrink_to_fit();
    lastAutosave = 0;       // protect the new take at the next tick
    commands.commandStatusChanged();

    if (lost)
        showError ("error.overflow");
}

void MainComponent::showDevices()
{
    if (deviceWindow != nullptr)
    {
        deviceWindow->toFront (true);
        return;
    }

    auto* selector = new juce::AudioDeviceSelectorComponent (devices, 0, 1, 0, 2, false, false, true, false);
    selector->setSize (520, 460);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (selector);
    options.dialogTitle = tr ("cmd.devices");
    options.dialogBackgroundColour = Colours::panel;
    options.componentToCentreAround = this;
    options.useNativeTitleBar = true;
    options.resizable = true;
    deviceWindow = options.launchAsync();
}

//==============================================================================
void MainComponent::editSelection (std::function<void (Buffer&)> process, bool wholeIfNoSelection)
{
    int start = waveform.selectionStart(), end = waveform.selectionEnd();

    if (start == end)
    {
        if (! wholeIfNoSelection)
            return;

        start = 0;
        end = document.length();
    }

    auto part = std::make_shared<Buffer>();
    const auto audio = document.get();

    runInBackground ([part, audio, start, end, process] { *part = copyRange (*audio, start, end - start); process (*part); },
                     [this, part, start, end]
    {
        document.replace (start, end - start, *part);
        documentEdited();
        waveform.setSelection (start, start + part->getNumSamples());
    });
}

void MainComponent::runEffect (Effect effect, bool previewOnly)
{
    if (document.isEmpty() || busy || engine.isRecording())
        return;

    if (effect == Effect::noise && noiseProfile.empty())
    {
        showError ("error.noProfile");
        return;
    }

    const double rate = document.getRate();
    std::function<void (Buffer&)> process;

    if (effect == Effect::volume)       process = [db = inspector.gain()] (Buffer& b) { applyGain (b, db); };
    if (effect == Effect::eq)           process = [rate, s = inspector.eq()] (Buffer& b) { equalise (b, rate, s); };
    if (effect == Effect::compressor)   process = [rate, s = inspector.comp()] (Buffer& b) { compress (b, rate, s); };
    if (effect == Effect::gate)         process = [rate, s = inspector.gateSettings()] (Buffer& b) { gate (b, rate, s); };
    if (effect == Effect::reverb)       process = [rate, s = inspector.reverb()] (Buffer& b) { addReverb (b, rate, s); };
    if (effect == Effect::silence)      process = [rate, s = inspector.silence()] (Buffer& b) { shortenPauses (b, rate, s); };
    if (effect == Effect::deesser)      process = [rate, s = inspector.deEss()] (Buffer& b) { deEss (b, rate, s); };
    if (effect == Effect::limiter)      process = [rate, s = inspector.limiter()] (Buffer& b) { limit (b, rate, s); };
    if (effect == Effect::loudness)     process = [rate, t = inspector.loudnessTarget(), ceiling = inspector.limiter().ceilingDb] (Buffer& b)
                                                  { normaliseLoudness (b, rate, t, ceiling); };

    if (effect == Effect::match)
    {
        if (! refProfile.valid)
        {
            showError ("error.noRef");
            return;
        }

        process = [ref = refProfile, whole = document.get(), rate, strength = inspector.matchStrength()] (Buffer& b)
        {
            applyMatchPlan (b, rate, makeMatchPlan (analyseVoice (*whole, rate), ref, strength));
        };
    }

    if (effect == Effect::noise)        process = [profile = noiseProfile, amount = inspector.noiseAmount()] (Buffer& b)
                                                  { reduceNoise (b, profile, amount); };

    int start = waveform.selectionStart(), end = waveform.selectionEnd();
    if (start == end)
    {
        start = 0;
        end = document.length();
    }

    const int total = document.length();
    const int ramp = (int) (rate * 0.005);

    if (! previewOnly)
    {
        const auto audio = document.get();
        editSelection ([process, audio, start, end, total, ramp] (Buffer& b)
        {
            const int before = b.getNumSamples();
            process (b);
            if (b.getNumSamples() == before)        // pause removal changes the length: no edge blend
                blendEdges (b, copyRange (*audio, start, end - start), ramp, start > 0, end < total);
        }, true);
        return;
    }

    if (! ensureOutput())
        return;

    // Preview: process up to 15 seconds and play it without changing the document.
    const int length = juce::jmin (end - start, (int) (rate * 15.0));
    auto part = std::make_shared<Buffer>();
    const auto audio = document.get();

    runInBackground ([part, audio, start, length, process] { *part = copyRange (*audio, start, length); process (*part); },
                     [this, part, rate]
    {
        previewing = true;
        const int samples = part->getNumSamples();
        engine.play (std::make_shared<Buffer> (std::move (*part)), rate, 0, samples, false);
    });
}

void MainComponent::learnNoiseProfile()
{
    if (busy || engine.isRecording())
        return;

    const auto profile = learnNoise (copyRange (*document.get(), waveform.selectionStart(),
                                                waveform.selectionEnd() - waveform.selectionStart()));

    if (profile.empty() || waveform.selectionEnd() - waveform.selectionStart() < (int) (document.getRate() * 0.2))
    {
        showError ("error.noiseShort");
        return;
    }

    noiseProfile = profile;
    setStatus (tr ("status.noiseReady"));
}

juce::String MainComponent::matchReport (const VoiceProfile& mine, const MatchPlan& plan) const
{
    auto sign = [] (float v) { return (v >= 0 ? "+" : "") + juce::String (v, 1); };
    juce::String text = tr ("vm.refLoaded") + ": " + refName + "\n";

    if (! mine.valid)
        return text + tr ("vm.needDoc");

    text += "            " + tr ("vm.you") + " | " + tr ("vm.ref") + " | " + tr ("vm.change") + "\n";
    const std::pair<ToneGroup, const char*> groups[] = { { ToneGroup::bass, "vm.bass" }, { ToneGroup::mid, "vm.mid" },
                                                         { ToneGroup::presence, "vm.presence" }, { ToneGroup::treble, "vm.treble" } };
    const int first[] = { 0, 5, 14, 19 }, last[] = { 4, 13, 18, 20 };
    int i = 0;

    for (const auto& g : groups)
    {
        float change = 0;
        for (int b = first[i]; b <= last[i]; ++b)
            change += plan.bandGainDb[b];
        change /= (float) (last[i] - first[i] + 1);
        text += tr (g.second) + ": " + sign (toneOf (mine, g.first)) + " | " + sign (toneOf (refProfile, g.first))
              + " | " + sign (change) + " dB\n";
        ++i;
    }

    text += tr ("vm.loud") + ": " + juce::String (mine.loudnessDb, 1) + " | " + juce::String (refProfile.loudnessDb, 1)
          + " | " + sign (plan.loudnessGainDb) + " dB\n";
    text += tr ("vm.range") + ": " + juce::String (mine.rangeDb, 1) + " | " + juce::String (refProfile.rangeDb, 1)
          + (plan.useCompressor ? " | " + juce::String (plan.comp.ratio, 1) + ":1" : juce::String());
    return text;
}

void MainComponent::loadReference()
{
    if (busy || engine.isRecording())
        return;

    chooseFile (tr ("vm.load"), importWildcard(), false, [this] (const juce::File& file)
    {
        juce::int64 from = 0, to = 0;
        const bool hasFrom = inspector.referenceStartText().isNotEmpty(), hasTo = inspector.referenceEndText().isNotEmpty();

        auto seconds = [] (const juce::String& t, juce::int64& out)
        {
            return parsePosition (t, 1000.0, TimeUnit::time, out);      // milliseconds
        };

        if ((hasFrom && ! seconds (inspector.referenceStartText(), from)) || (hasTo && ! seconds (inspector.referenceEndText(), to)))
        {
            showError ("error.refShort");
            return;
        }

        struct Out { VoiceProfile profile; juce::String errorKey; };
        auto out = std::make_shared<Out>();

        runInBackground ([out, file, from, to, hasTo] 
        {
            auto loaded = loadAudio (file);
            if (loaded.errorKey.isNotEmpty())
            {
                out->errorKey = loaded.errorKey;
                return;
            }

            const int a = (int) juce::jlimit<juce::int64> (0, loaded.audio.getNumSamples(), (juce::int64) (from * 0.001 * loaded.rate));
            int b = hasTo ? (int) juce::jlimit<juce::int64> (0, loaded.audio.getNumSamples(), (juce::int64) (to * 0.001 * loaded.rate))
                          : loaded.audio.getNumSamples();
            b = juce::jmax (a, b);
            out->profile = analyseVoice (copyRange (loaded.audio, a, b - a), loaded.rate);
        },
        [this, out, file]
        {
            if (out->errorKey.isNotEmpty())  { showError (out->errorKey); return; }
            if (! out->profile.valid)        { showError ("error.refShort"); return; }

            refProfile = out->profile;
            refName = file.getFileName();
            inspector.setMatchReport (matchReport (VoiceProfile(), MatchPlan()));
            inspector.setSpectrum (nullptr, refProfile.bandDb);
            if (! document.isEmpty())
                compareVoices();
        });
    });
}

void MainComponent::compareVoices()
{
    if (busy || engine.isRecording())
        return;

    if (! refProfile.valid)
    {
        showError ("error.noRef");
        return;
    }

    if (document.isEmpty())
    {
        inspector.setMatchReport (matchReport (VoiceProfile(), MatchPlan()));
        return;
    }

    struct Out { VoiceProfile mine; MatchPlan plan; juce::String extra; };
    auto out = std::make_shared<Out>();
    const auto audio = document.get();
    const double rate = document.getRate();
    const auto ref = refProfile;
    const float strength = inspector.matchStrength();

    runInBackground ([out, audio, rate, ref, strength]
    {
        out->mine = analyseVoice (*audio, rate);
        out->plan = makeMatchPlan (out->mine, ref, strength);
        const float lufs = measureLoudness (*audio, rate);
        out->extra = "LUFS: " + (lufs > -99.0f ? juce::String (lufs, 1) : juce::String ("-")) + "   Peak: "
                   + juce::String (out->mine.peakDb, 1) + " dB";
    },
    [this, out]
    {
        if (! out->mine.valid)
        {
            showError ("error.voiceShort");
            return;
        }

        inspector.setMatchReport (matchReport (out->mine, out->plan) + "\n" + out->extra);
        inspector.setSpectrum (out->mine.bandDb, refProfile.bandDb);
    });
}

//==============================================================================
void MainComponent::getAllCommands (juce::Array<juce::CommandID>& ids)
{
    for (const auto& s : getCommandSpecs())
        ids.add (s.id);
}

void MainComponent::getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info)
{
    using namespace CommandIDs;
    const auto* spec = findCommandSpec (id);
    if (spec == nullptr)
        return;

    info.setInfo (tr (spec->nameKey), tr (spec->nameKey), spec->category, 0);

    const auto key = getDefaultKey (*spec, settings.getShortcutPreset());
    if (key.isValid())
        info.defaultKeypresses.add (key);

    const bool recording = engine.isRecording();
    const bool idle = ! busy && ! recording;
    const bool audio = idle && ! document.isEmpty();
    const bool content = idle && hasContent();
    const bool selection = audio && waveform.hasSelection();
    bool active = spec->implemented;

    switch (id)
    {
        case CommandIDs::newProject: case openProject: case importAudio: case addMusic:    active = idle; break;
        case CommandIDs::saveProject: case saveProjectAs: case CommandIDs::exportAudio: active = content; break;
        case undo:              active = idle && document.canUndo(); break;
        case redo:              active = idle && document.canRedo(); break;
        case cut: case copy: case CommandIDs::remove: case trim: case silence: case CommandIDs::learnNoiseProfile:
                                active = selection; break;
        case paste:             active = idle && clipboard.getNumSamples() > 0; break;
        case selectAll: case fadeIn: case fadeOut: case normaliseAudio: case reverseAudio:
        case zoomIn: case zoomOut: case zoomFit:                active = audio; break;
        case play:              active = content; break;
        case pause: case stop:  active = (! busy && hasContent()) || recording; break;
        case record:            active = ! busy; info.setTicked (recording); break;
        case loop:              info.setTicked (settings.getBool ("loop", false)); break;
        case audioDevices:      active = idle; break;
        case toggleLeft:        info.setTicked (settings.isProMode() && settings.getBool ("showLeft", true));
                                active = settings.isProMode(); break;
        case toggleRight:       info.setTicked (settings.getBool ("showRight", true)); break;
        case toggleBottom:      info.setTicked (settings.getBool ("showBottom", true)); break;
        default: break;
    }

    info.setActive (active);
}

bool MainComponent::perform (const InvocationInfo& invocation)
{
    using namespace CommandIDs;
    const int start = waveform.selectionStart(), length = waveform.selectionEnd() - start;
    const int middle = length > 0 ? start + length / 2 : start;

    switch (invocation.commandID)
    {
        case CommandIDs::quit:          requestQuit(); break;
        case CommandIDs::newProject:    newProject(); break;

        case CommandIDs::openProject:
            chooseFile (tr ("cmd.open"), "*.rasproj", false, [this] (const juce::File& f) { openFile (f); });
            break;

        case CommandIDs::addMusic:
            chooseFile (tr ("cmd.addMusic"), importWildcard(), false, [this] (const juce::File& f) { addMusicFile (f); });
            break;

        case CommandIDs::importAudio:
            chooseFile (tr ("cmd.import"), importWildcard(), false, [this] (const juce::File& f) { openFile (f); });
            break;

        case CommandIDs::saveProject:   save (false); break;
        case CommandIDs::saveProjectAs: save (true); break;
        case CommandIDs::exportAudio:   exportAudio(); break;

        case CommandIDs::undo:          document.undo(); documentEdited(); break;
        case CommandIDs::redo:          document.redo(); documentEdited(); break;

        case CommandIDs::copy:
        case CommandIDs::cut:
            clipboard = copyRange (*document.get(), start, length);
            clipboardRate = document.getRate();

            if (invocation.commandID == CommandIDs::cut)
            {
                document.replace (start, length, Buffer (document.channels(), 0));
                documentEdited();
                waveform.setSelection (start, start);
            }
            break;

        case CommandIDs::paste:
        {
            if (document.isEmpty())
            {
                document.reset (Buffer (clipboard.getNumChannels(), 0), clipboardRate);
                projectFile = sourceFile = juce::File();
            }

            const auto fitted = resample (clipboard, clipboardRate, document.getRate());
            const int at = juce::jmin (start, document.length());
            document.replace (at, length, fitted);
            documentEdited();
            waveform.setSelection (at, at + fitted.getNumSamples());
            break;
        }

        case CommandIDs::remove:
            document.replace (start, length, Buffer (document.channels(), 0));
            documentEdited();
            waveform.setSelection (start, start);
            break;

        case CommandIDs::trim:
        {
            const auto kept = copyRange (*document.get(), start, length);
            document.replace (0, document.length(), kept);
            documentEdited();
            waveform.setSelection (0, 0);
            waveform.zoomToFit();
            break;
        }

        case CommandIDs::silence:           editSelection ([] (Buffer& b) { b.clear(); }, false); break;
        case CommandIDs::fadeIn:            editSelection ([] (Buffer& b) { fade (b, true); }, true); break;
        case CommandIDs::fadeOut:           editSelection ([] (Buffer& b) { fade (b, false); }, true); break;
        case CommandIDs::normaliseAudio:    editSelection ([] (Buffer& b) { normalise (b, -1.0f); }, true); break;
        case CommandIDs::reverseAudio:      editSelection ([] (Buffer& b) { reverse (b); }, true); break;
        case CommandIDs::selectAll:         waveform.setSelection (0, document.length()); break;
        case CommandIDs::learnNoiseProfile: learnNoiseProfile(); break;

        case CommandIDs::play:              playOrStop(); break;

        case CommandIDs::pause:
            if (engine.isRecording())       engine.setRecordPaused (! engine.isRecordPaused());
            else if (engine.isPlaying())    engine.pause();
            else if (engine.isPaused())     engine.resume();
            break;

        case CommandIDs::stop:
            if (engine.isRecording())       finishRecording();
            else                            engine.stop();
            break;

        case CommandIDs::record:            toggleRecording(); break;

        case CommandIDs::loop:
            settings.set ("loop", ! settings.getBool ("loop", false));
            engine.setLoop (settings.getBool ("loop", false) && ! previewing);
            commands.commandStatusChanged();
            break;

        case CommandIDs::zoomIn:            waveform.zoom (0.5, middle); break;
        case CommandIDs::zoomOut:           waveform.zoom (2.0, middle); break;
        case CommandIDs::zoomFit:           waveform.zoomToFit(); break;

        case CommandIDs::toggleLeft:        togglePanel ("showLeft"); break;
        case CommandIDs::toggleRight:       togglePanel ("showRight"); break;
        case CommandIDs::toggleBottom:      togglePanel ("showBottom"); break;
        case CommandIDs::resetLayout:       resetLayout(); break;
        case CommandIDs::preferences:       showSettings(); break;
        case CommandIDs::audioDevices:      showDevices(); break;

        case CommandIDs::about:
            messageBox = juce::AlertWindow::showScopedAsync (
                juce::MessageBoxOptions().withTitle (tr ("cmd.about"))
                                         .withMessage (tr ("about.text") + "\nv" RAS_VERSION)
                                         .withButton ("OK")
                                         .withAssociatedComponent (this),
                nullptr);
            break;

        default: return false;
    }

    return true;
}

void MainComponent::togglePanel (const char* key)
{
    settings.set (key, ! settings.getBool (key, true));
    settings.save();
    refresh();
}

void MainComponent::resetLayout()
{
    for (auto* key : { "leftWidth", "rightWidth", "bottomHeight", "showLeft", "showRight", "showBottom" })
        settings.remove (key);

    settings.save();
    refresh();
}

void MainComponent::showSettings (int tabIndex)
{
    if (settingsWindow != nullptr)
    {
        settingsWindow->toFront (true);
        return;
    }

    auto* panel = new SettingsPanel (settings, commands,
                                     [safe = juce::Component::SafePointer<MainComponent> (this)] (ShortcutPreset preset)
                                     {
                                         if (safe != nullptr)
                                             safe->applyShortcutPreset (preset);
                                     },
                                     [safe = juce::Component::SafePointer<MainComponent> (this)]
                                     {
                                         if (safe != nullptr)
                                             safe->refresh();
                                     });
    panel->showTab (tabIndex);

    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (panel);
    options.dialogTitle = tr ("settings.title");
    options.dialogBackgroundColour = Colours::panel;
    options.componentToCentreAround = this;
    options.useNativeTitleBar = true;
    options.resizable = true;
    settingsWindow = options.launchAsync();
}

//==============================================================================
juce::StringArray MainComponent::getMenuBarNames()
{
    juce::StringArray names;

    for (auto* key : { "menu.file", "menu.edit", "menu.view", "menu.selection", "menu.track", "menu.audio",
                       "menu.effects", "menu.ai", "menu.mastering", "menu.tools", "menu.settings", "menu.help" })
        names.add (tr (key));

    return names;
}

juce::PopupMenu MainComponent::getMenuForIndex (int index, const juce::String&)
{
    using namespace CommandIDs;
    juce::PopupMenu menu;

    auto add = [&] (std::initializer_list<int> ids)
    {
        for (auto id : ids)
            if (id == 0)
                menu.addSeparator();
            else
                menu.addCommandItem (&commands, id);
    };

    switch (index)
    {
        case 0:  add ({ CommandIDs::newProject, openProject, CommandIDs::saveProject, saveProjectAs, 0, importAudio, CommandIDs::exportAudio, 0, CommandIDs::quit }); break;
        case 1:  add ({ undo, redo, 0, cut, copy, paste, CommandIDs::remove, 0, trim, silence }); break;
        case 2:  add ({ toggleLeft, toggleRight, toggleBottom, CommandIDs::resetLayout, 0, zoomIn, zoomOut, zoomFit }); break;
        case 3:  add ({ selectAll }); break;
        case 5:  add ({ play, pause, stop, record, loop, 0, addMusic, 0, audioDevices }); break;
        case 6:  add ({ fadeIn, fadeOut, normaliseAudio, reverseAudio, 0, CommandIDs::learnNoiseProfile }); break;
        case 10: add ({ preferences, audioDevices }); break;
        case 11: add ({ about }); break;
        default: menu.addItem (1, tr ("menu.notYet"), false); break;
    }

    return menu;
}
}
