#include "Strings.h"

namespace ras
{
namespace
{
    struct Entry { const char* key; const char* en; const char* bn; };

    const Entry entries[] = {
        { "menu.file", "File", "ফাইল" },
        { "menu.edit", "Edit", "এডিট" },
        { "menu.view", "View", "ভিউ" },
        { "menu.selection", "Selection", "সিলেকশন" },
        { "menu.track", "Track", "ট্র্যাক" },
        { "menu.audio", "Audio", "অডিও" },
        { "menu.effects", "Effects", "ইফেক্ট" },
        { "menu.ai", "AI Studio", "AI স্টুডিও" },
        { "menu.mastering", "Mastering", "মাস্টারিং" },
        { "menu.tools", "Tools", "টুলস" },
        { "menu.settings", "Settings", "সেটিংস" },
        { "menu.help", "Help", "সাহায্য" },

        { "cmd.new", "New Project", "নতুন প্রজেক্ট" },
        { "cmd.open", "Open Project", "প্রজেক্ট খুলুন" },
        { "cmd.save", "Save Project", "সেভ করুন" },
        { "cmd.quit", "Exit", "বন্ধ করুন" },
        { "cmd.undo", "Undo", "আনডু" },
        { "cmd.redo", "Redo", "রিডু" },
        { "cmd.split", "Split", "ভাগ করুন" },
        { "cmd.play", "Play", "চালান" },
        { "cmd.pause", "Pause", "বিরতি" },
        { "cmd.stop", "Stop", "থামান" },
        { "cmd.record", "Record", "রেকর্ড" },
        { "cmd.loop", "Loop", "লুপ" },
        { "cmd.zoomIn", "Zoom In", "জুম ইন" },
        { "cmd.zoomOut", "Zoom Out", "জুম আউট" },
        { "cmd.select", "Selection Tool", "সিলেকশন টুল" },
        { "cmd.left", "Show Browser Panel", "ব্রাউজার প্যানেল দেখান" },
        { "cmd.right", "Show Inspector Panel", "ইন্সপেক্টর প্যানেল দেখান" },
        { "cmd.bottom", "Show Mixer Panel", "মিক্সার প্যানেল দেখান" },
        { "cmd.resetLayout", "Reset Layout", "লেআউট রিসেট" },
        { "cmd.settings", "Preferences...", "পছন্দসমূহ..." },
        { "cmd.about", "About", "পরিচিতি" },

        { "panel.left", "Browser", "ব্রাউজার" },
        { "panel.center", "Workspace", "ওয়ার্কস্পেস" },
        { "panel.right", "Inspector", "ইন্সপেক্টর" },
        { "panel.bottom", "Mixer", "মিক্সার" },
        { "panel.left.note", "Audio import arrives in the next phase.", "অডিও ইম্পোর্ট পরের ধাপে আসবে।" },
        { "panel.center.note", "Waveform and timeline arrive in later phases.", "ওয়েভফর্ম ও টাইমলাইন পরের ধাপগুলোতে আসবে।" },
        { "panel.right.note", "Clip controls are not available yet.", "ক্লিপ কন্ট্রোল এখনো তৈরি হয়নি।" },
        { "panel.bottom.note", "The mixer is not available yet.", "মিক্সার এখনো তৈরি হয়নি।" },

        { "menu.notYet", "Not available yet", "এখনো তৈরি হয়নি" },
        { "settings.title", "Preferences", "পছন্দসমূহ" },
        { "settings.general", "General", "সাধারণ" },
        { "settings.shortcuts", "Keyboard Shortcuts", "কিবোর্ড শর্টকাট" },
        { "settings.language", "Language", "ভাষা" },
        { "settings.mode", "Interface mode", "ইন্টারফেস মোড" },
        { "settings.mode.simple", "Simple", "সিম্পল" },
        { "settings.mode.pro", "Pro", "প্রো" },
        { "settings.preset", "Shortcut preset", "শর্টকাট প্রিসেট" },
        { "settings.presetNote", "Choosing a preset replaces your custom shortcuts.", "প্রিসেট বদলালে আপনার নিজের শর্টকাট মুছে যাবে।" },
        { "settings.dataFolder", "Settings folder", "সেটিংস ফোল্ডার" },
        { "about.text", "Royal Audio Studio\nPhase 1: application foundation\nLicence: AGPLv3. Built with JUCE.",
                        "Royal Audio Studio\nধাপ ১: অ্যাপের কাঠামো\nলাইসেন্স: AGPLv3। JUCE দিয়ে তৈরি।" },
    };

    Language current = Language::english;
}

void setLanguage (Language l)   { current = l; }
Language getLanguage()          { return current; }

juce::String lookUp (const juce::String& key, Language l)
{
    for (const auto& e : entries)
        if (key == e.key)
            return juce::String::fromUTF8 (l == Language::bangla ? e.bn : e.en);

    return key;
}

juce::String tr (const char* key)   { return lookUp (key, current); }

juce::StringArray getStringKeys()
{
    juce::StringArray keys;
    for (const auto& e : entries)
        keys.add (e.key);
    return keys;
}
}
