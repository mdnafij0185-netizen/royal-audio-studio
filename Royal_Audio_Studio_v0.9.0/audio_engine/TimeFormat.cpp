#include "TimeFormat.h"

namespace ras
{
juce::String formatPosition (juce::int64 sample, double rate, TimeUnit unit, int decimals)
{
    if (unit == TimeUnit::samples)
        return juce::String (sample);

    const double seconds = rate > 0 ? (double) sample / rate : 0.0;
    decimals = juce::jlimit (0, 6, decimals);

    if (unit == TimeUnit::seconds)
        return juce::String (seconds, decimals);

    const int minutes = (int) (seconds / 60.0);
    const juce::String rest = juce::String (seconds - minutes * 60.0, decimals);
    return juce::String (minutes) + ":" + (rest.upToFirstOccurrenceOf (".", false, false).length() < 2 ? "0" : "") + rest;
}

bool parsePosition (const juce::String& input, double rate, TimeUnit unit, juce::int64& sample)
{
    const auto text = input.trim();

    if (text.isEmpty() || rate <= 0 || ! text.containsOnly ("0123456789.:"))
        return false;

    if (unit == TimeUnit::samples)
    {
        if (text.containsAnyOf (".:"))
            return false;

        sample = text.getLargeIntValue();
        return true;
    }

    const auto parts = juce::StringArray::fromTokens (text, ":", "");

    if (parts.size() > 3 || (unit == TimeUnit::seconds && parts.size() > 1))
        return false;

    double seconds = 0;
    for (int i = 0; i < parts.size(); ++i)
    {
        const auto& p = parts[i];

        if (p.isEmpty() || p.indexOfChar ('.') != p.lastIndexOfChar ('.') || (i + 1 < parts.size() && p.containsChar ('.')))
            return false;

        seconds = seconds * 60.0 + p.getDoubleValue();
    }

    sample = (juce::int64) std::llround (seconds * rate);
    return true;
}
}
