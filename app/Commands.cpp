#include "Commands.h"

namespace ras
{
const juce::Array<CommandSpec>& getCommandSpecs()
{
    using namespace CommandIDs;

    static const juce::Array<CommandSpec> specs {
        CommandSpec { newProject,   "cmd.new",         "File",      true,  "ctrl + alt + N",   "ctrl + N" },
        CommandSpec { openProject,  "cmd.open",        "File",      true,  "ctrl + O",         "ctrl + O" },
        CommandSpec { saveProject,  "cmd.save",        "File",      true,  "ctrl + S",         "ctrl + S" },
        CommandSpec { quit,         "cmd.quit",        "File",      true,  "ctrl + Q",         "ctrl + Q" },
        CommandSpec { undo,         "cmd.undo",        "Edit",      true,  "ctrl + Z",         "ctrl + Z" },
        CommandSpec { redo,         "cmd.redo",        "Edit",      true,  "ctrl + shift + Z", "ctrl + Y" },
        CommandSpec { split,        "cmd.split",       "Edit",      false, "ctrl + K",         "ctrl + I" },
        CommandSpec { play,         "cmd.play",        "Transport", true,  "spacebar",         "spacebar" },
        CommandSpec { pause,        "cmd.pause",       "Transport", true,  "",                 "P" },
        CommandSpec { stop,         "cmd.stop",        "Transport", true,  "K",                "" },
        CommandSpec { record,       "cmd.record",      "Transport", true,  "shift + spacebar", "R" },
        CommandSpec { loop,         "cmd.loop",        "Transport", true,  "ctrl + L",         "L" },
        CommandSpec { zoomIn,       "cmd.zoomIn",      "View",      true,  "=",                "ctrl + 1" },
        CommandSpec { zoomOut,      "cmd.zoomOut",     "View",      true,  "-",                "ctrl + 3" },
        CommandSpec { selectTool,   "cmd.select",      "Edit",      false, "V",                "F1" },
        CommandSpec { toggleLeft,   "cmd.left",        "View",      true,  "shift + 1",        "shift + 1" },
        CommandSpec { toggleRight,  "cmd.right",       "View",      true,  "shift + 2",        "shift + 2" },
        CommandSpec { toggleBottom, "cmd.bottom",      "View",      true,  "shift + 3",        "shift + 3" },
        CommandSpec { resetLayout,  "cmd.resetLayout", "View",      true,  "alt + shift + 0",  "" },
        CommandSpec { preferences,  "cmd.settings",    "Settings",  true,  "ctrl + ,",         "ctrl + P" },
        CommandSpec { importAudio, "cmd.import", "File", true, "ctrl + I", "ctrl + shift + I" },
        CommandSpec { exportAudio, "cmd.export", "File", true, "ctrl + M", "ctrl + shift + E" },
        CommandSpec { saveProjectAs, "cmd.saveAs", "File", true, "ctrl + shift + S", "ctrl + shift + S" },
        CommandSpec { cut, "cmd.cut", "Edit", true, "ctrl + X", "ctrl + X" },
        CommandSpec { copy, "cmd.copy", "Edit", true, "ctrl + C", "ctrl + C" },
        CommandSpec { paste, "cmd.paste", "Edit", true, "ctrl + V", "ctrl + V" },
        CommandSpec { remove, "cmd.delete", "Edit", true, "delete", "delete" },
        CommandSpec { trim, "cmd.trim", "Edit", true, "ctrl + T", "ctrl + T" },
        CommandSpec { silence, "cmd.silence", "Edit", true, "ctrl + shift + L", "ctrl + L" },
        CommandSpec { selectAll, "cmd.selectAll", "Edit", true, "ctrl + A", "ctrl + A" },
        CommandSpec { fadeIn, "cmd.fadeIn", "Audio", true, "ctrl + shift + I", "ctrl + shift + F" },
        CommandSpec { fadeOut, "cmd.fadeOut", "Audio", true, "ctrl + shift + O", "ctrl + shift + G" },
        CommandSpec { normaliseAudio, "cmd.normalise", "Audio", true, "ctrl + shift + N", "ctrl + shift + N" },
        CommandSpec { reverseAudio, "cmd.reverse", "Audio", true, "", "" },
        CommandSpec { zoomFit, "cmd.zoomFit", "View", true, "\\", "ctrl + shift + F1" },
        CommandSpec { audioDevices, "cmd.devices", "Settings", true, "", "" },
        CommandSpec { learnNoiseProfile, "cmd.learn", "Audio", true, "", "" },
        CommandSpec { addMusic, "cmd.addMusic", "Audio", true, "ctrl + shift + M", "" },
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
