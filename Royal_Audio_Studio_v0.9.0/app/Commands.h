#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ras
{
    namespace CommandIDs
    {
        enum
        {
            newProject = 0x2001, openProject, saveProject, quit,
            undo, redo, split,
            play, pause, stop, record, loop,
            zoomIn, zoomOut, selectTool,
            toggleLeft, toggleRight, toggleBottom, resetLayout,
            preferences, about,
            importAudio, exportAudio, saveProjectAs, cut, copy, paste, remove, trim, silence, selectAll,
            fadeIn, fadeOut, normaliseAudio, reverseAudio, zoomFit, audioDevices, learnNoiseProfile, addMusic
        };
    }

    enum class ShortcutPreset { premiere, audacity };

    struct CommandSpec
    {
        juce::CommandID id;
        const char* nameKey;
        const char* category;
        bool implemented;               // false: shown greyed out until its phase is built
        const char* premiereKey;        // KeyPress description, "" for none
        const char* audacityKey;
    };

    const juce::Array<CommandSpec>& getCommandSpecs();
    const CommandSpec* findCommandSpec (juce::CommandID);
    juce::KeyPress getDefaultKey (const CommandSpec&, ShortcutPreset);
}
