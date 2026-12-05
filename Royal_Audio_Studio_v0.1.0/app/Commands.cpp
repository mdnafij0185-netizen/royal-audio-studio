#include "Commands.h"

namespace ras
{
const juce::Array<CommandSpec>& getCommandSpecs()
{
    using namespace CommandIDs;

    static const juce::Array<CommandSpec> specs {
        CommandSpec { newProject,   "cmd.new",         "File",      false, "ctrl + alt + N",   "ctrl + N" },
        CommandSpec { openProject,  "cmd.open",        "File",      false, "ctrl + O",         "ctrl + O" },
        CommandSpec { saveProject,  "cmd.save",        "File",      false, "ctrl + S",         "ctrl + S" },
        CommandSpec { quit,         "cmd.quit",        "File",      true,  "ctrl + Q",         "ctrl + Q" },
        CommandSpec { undo,         "cmd.undo",        "Edit",      false, "ctrl + Z",         "ctrl + Z" },
        CommandSpec { redo,         "cmd.redo",        "Edit",      false, "ctrl + shift + Z", "ctrl + Y" },
        CommandSpec { split,        "cmd.split",       "Edit",      false, "ctrl + K",         "ctrl + I" },
        CommandSpec { play,         "cmd.play",        "Transport", false, "spacebar",         "spacebar" },
        CommandSpec { pause,        "cmd.pause",       "Transport", false, "",                 "P" },
        CommandSpec { stop,         "cmd.stop",        "Transport", false, "K",                "" },
        CommandSpec { record,       "cmd.record",      "Transport", false, "shift + spacebar", "R" },
        CommandSpec { loop,         "cmd.loop",        "Transport", false, "ctrl + L",         "L" },
        CommandSpec { zoomIn,       "cmd.zoomIn",      "View",      false, "=",                "ctrl + 1" },
        CommandSpec { zoomOut,      "cmd.zoomOut",     "View",      false, "-",                "ctrl + 3" },
        CommandSpec { selectTool,   "cmd.select",      "Edit",      false, "V",                "F1" },
        CommandSpec { toggleLeft,   "cmd.left",        "View",      true,  "shift + 1",        "shift + 1" },
        CommandSpec { toggleRight,  "cmd.right",       "View",      true,  "shift + 2",        "shift + 2" },
        CommandSpec { toggleBottom, "cmd.bottom",      "View",      true,  "shift + 3",        "shift + 3" },
        CommandSpec { resetLayout,  "cmd.resetLayout", "View",      true,  "alt + shift + 0",  "" },
        CommandSpec { preferences,  "cmd.settings",    "Settings",  true,  "ctrl + ,",         "ctrl + P" },
        CommandSpec { about,        "cmd.about",       "Help",      true,  "",                 "" },
    };

    return specs;
}

const CommandSpec* findCommandSpec (juce::CommandID id)
{
    for (const auto& s : getCommandSpecs())
        if (s.id == id)
            return &s;

    return nullptr;
}

juce::KeyPress getDefaultKey (const CommandSpec& s, ShortcutPreset preset)
{
    const juce::String text (preset == ShortcutPreset::premiere ? s.premiereKey : s.audacityKey);
    return text.isEmpty() ? juce::KeyPress() : juce::KeyPress::createFromDescription (text);
}
}
