#include "MainComponent.h"
#include "SettingsPanel.h"

namespace ras
{
namespace
{
    constexpr int menuHeight = 28, toolbarHeight = 44, barSize = 5;
    constexpr int leftDefault = 240, rightDefault = 280, bottomDefault = 200;

    const juce::CommandID toolbarCommands[] = {
        CommandIDs::newProject, CommandIDs::openProject, CommandIDs::saveProject,
        CommandIDs::undo, CommandIDs::redo,
        CommandIDs::play, CommandIDs::pause, CommandIDs::stop, CommandIDs::record, CommandIDs::loop,
        CommandIDs::zoomIn, CommandIDs::zoomOut, CommandIDs::selectTool
    };
}

//==============================================================================
void Panel::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    auto area = getLocalBounds();
    auto head = area.removeFromTop (28);

    g.setColour (Colours::header);
    g.fillRect (head);
    g.setColour (Colours::accent);
    g.fillRect (head.removeFromLeft (3));
    g.setColour (Colours::text);
    g.setFont (juce::Font (juce::FontOptions (15.0f)));
    g.drawText (tr (titleKey), head.reduced (8, 0), juce::Justification::centredLeft);

    g.setColour (Colours::mutedText);
    g.setFont (juce::Font (juce::FontOptions (14.0f)));
    g.drawFittedText (tr (noteKey), area.reduced (12), juce::Justification::centred, 4);

    g.setColour (Colours::outline);
    g.drawRect (getLocalBounds());
}

Splitter::Splitter (bool isVerticalBar) : vertical (isVerticalBar)
{
    setMouseCursor (vertical ? juce::MouseCursor::LeftRightResizeCursor
                             : juce::MouseCursor::UpDownResizeCursor);
}

void Splitter::paint (juce::Graphics& g)
{
    g.fillAll (isMouseOverOrDragging() ? Colours::accent : Colours::background);
}

void Splitter::mouseDown (const juce::MouseEvent&)  { if (onDragStart) onDragStart(); }
void Splitter::mouseUp (const juce::MouseEvent&)    { if (onDragEnd) onDragEnd(); }

void Splitter::mouseDrag (const juce::MouseEvent& e)
{
    // Screen coordinates: the bar itself moves while being dragged.
    const auto moved = e.getScreenPosition() - e.getMouseDownScreenPosition();
    if (onDrag) onDrag (vertical ? moved.x : moved.y);
}

//==============================================================================
MainComponent::MainComponent (AppSettings& s) : settings (s)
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
    {
        auto* b = toolbar.add (new juce::TextButton());
        b->setCommandToTrigger (&commands, id, false);
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    for (auto* c : std::initializer_list<juce::Component*> { &left, &center, &right, &bottom,
                                                              &leftBar, &rightBar, &bottomBar })
        addChildComponent (c);

    setUpSplitter (leftBar,   "leftWidth",    leftDefault,    1);
    setUpSplitter (rightBar,  "rightWidth",   rightDefault,  -1);
    setUpSplitter (bottomBar, "bottomHeight", bottomDefault, -1);

    refresh();
    setSize (1280, 760);
}

MainComponent::~MainComponent()
{
    if (settingsWindow != nullptr)
        delete settingsWindow.getComponent();

    saveState();
    menuBar.setModel (nullptr);
    removeKeyListener (commands.getKeyMappings());
}

void MainComponent::setUpSplitter (Splitter& bar, const char* key, int fallback, int direction)
{
    bar.onDragStart = [this, key, fallback] { dragStartSize = settings.getInt (key, fallback); };
    bar.onDrag = [this, key, direction] (int delta)
    {
        settings.set (key, juce::jlimit (120, 600, dragStartSize + direction * delta));
        resized();
    };
    bar.onDragEnd = [this] { settings.save(); };
}

void MainComponent::saveState()
{
    if (auto xml = commands.getKeyMappings()->createXml (true))
        settings.setXml ("keyMappings", xml.get());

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

    for (int i = 0; i < toolbar.size(); ++i)
        if (const auto* spec = findCommandSpec (toolbarCommands[i]))
        {
            toolbar[i]->setButtonText (tr (spec->nameKey));
            toolbar[i]->setTooltip (spec->implemented ? tr (spec->nameKey)
                                                      : tr (spec->nameKey) + " - " + tr ("menu.notYet"));
        }

    commands.commandStatusChanged();
    menuItemsChanged();
    resized();
    repaint();
}

void MainComponent::paint (juce::Graphics& g)   { g.fillAll (Colours::background); }

void MainComponent::resized()
{
    auto area = getLocalBounds();
    menuBar.setBounds (area.removeFromTop (menuHeight));

    auto tools = area.removeFromTop (toolbarHeight).reduced (6, 6);
    const int buttonWidth = juce::jmin (110, tools.getWidth() / juce::jmax (1, toolbar.size()));
    for (auto* b : toolbar)
        b->setBounds (tools.removeFromLeft (buttonWidth).reduced (2, 0));

    const bool pro = settings.isProMode();
    const bool showLeft = settings.getBool ("showLeft", true);
    const bool showRight = pro && settings.getBool ("showRight", true);
    const bool showBottom = pro && settings.getBool ("showBottom", true);

    left.setVisible (showLeft);       leftBar.setVisible (showLeft);
    right.setVisible (showRight);     rightBar.setVisible (showRight);
    bottom.setVisible (showBottom);   bottomBar.setVisible (showBottom);
    center.setVisible (true);

    if (showBottom)
    {
        const int h = juce::jlimit (100, juce::jmax (100, area.getHeight() - 200),
                                    settings.getInt ("bottomHeight", bottomDefault));
        bottom.setBounds (area.removeFromBottom (h));
        bottomBar.setBounds (area.removeFromBottom (barSize));
    }

    // Side panels never take so much room that the workspace disappears.
    const int sideLimit = juce::jmax (120, (area.getWidth() - 300) / 2);

    if (showLeft)
    {
        left.setBounds (area.removeFromLeft (juce::jmin (sideLimit, settings.getInt ("leftWidth", leftDefault))));
        leftBar.setBounds (area.removeFromLeft (barSize));
    }

    if (showRight)
    {
        right.setBounds (area.removeFromRight (juce::jmin (sideLimit, settings.getInt ("rightWidth", rightDefault))));
        rightBar.setBounds (area.removeFromRight (barSize));
    }

    center.setBounds (area);
}

//==============================================================================
void MainComponent::getAllCommands (juce::Array<juce::CommandID>& ids)
{
    for (const auto& s : getCommandSpecs())
        ids.add (s.id);
}

void MainComponent::getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info)
{
    const auto* spec = findCommandSpec (id);
    if (spec == nullptr)
        return;

    info.setInfo (tr (spec->nameKey), tr (spec->nameKey), spec->category, 0);
    info.setActive (spec->implemented);

    const auto key = getDefaultKey (*spec, settings.getShortcutPreset());
    if (key.isValid())
        info.defaultKeypresses.add (key);

    const bool pro = settings.isProMode();

    if (id == CommandIDs::toggleLeft)
        info.setTicked (settings.getBool ("showLeft", true));

    if (id == CommandIDs::toggleRight)
    {
        info.setTicked (pro && settings.getBool ("showRight", true));
        info.setActive (pro);
    }

    if (id == CommandIDs::toggleBottom)
    {
        info.setTicked (pro && settings.getBool ("showBottom", true));
        info.setActive (pro);
    }
}

bool MainComponent::perform (const InvocationInfo& invocation)
{
    switch (invocation.commandID)
    {
        case CommandIDs::quit:          juce::JUCEApplicationBase::getInstance()->systemRequestedQuit(); return true;
        case CommandIDs::toggleLeft:    togglePanel ("showLeft");   return true;
        case CommandIDs::toggleRight:   togglePanel ("showRight");  return true;
        case CommandIDs::toggleBottom:  togglePanel ("showBottom"); return true;
        case CommandIDs::resetLayout:   resetLayout();              return true;
        case CommandIDs::preferences:   showSettings();             return true;

        case CommandIDs::about:
            messageBox = juce::AlertWindow::showScopedAsync (
                juce::MessageBoxOptions().withTitle (tr ("cmd.about"))
                                         .withMessage (tr ("about.text") + "\nv" RAS_VERSION)
                                         .withButton ("OK")
                                         .withAssociatedComponent (this),
                nullptr);
            return true;

        default: return false;
    }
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

    auto add = [&] (std::initializer_list<juce::CommandID> ids)
    {
        for (auto id : ids)
            menu.addCommandItem (&commands, id);
    };

    switch (index)
    {
        case 0:  add ({ newProject, openProject, saveProject }); menu.addSeparator(); add ({ quit }); break;
        case 1:  add ({ undo, redo, split }); break;
        case 2:  add ({ toggleLeft, toggleRight, toggleBottom, CommandIDs::resetLayout }); menu.addSeparator();
                 add ({ zoomIn, zoomOut }); break;
        case 3:  add ({ selectTool }); break;
        case 10: add ({ preferences }); break;
        case 11: add ({ about }); break;
        default: menu.addItem (1, tr ("menu.notYet"), false); break;
    }

    return menu;
}
}
