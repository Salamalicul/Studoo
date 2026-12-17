#include "NoteTools.h"
#include <algorithm>
#include <set>

namespace studoo::notetools
{
namespace
{
    double startOf (const juce::ValueTree& n)  { return (double) n[ids::start]; }
    double lengthOf (const juce::ValueTree& n) { return (double) n[ids::length]; }
}

void legato (Project& p, const juce::Array<juce::ValueTree>& notes, double patternLength)
{
    // Los momentos en que empieza alguna nota (los acordes empiezan a la vez)
    std::vector<double> starts;
    for (auto& n : notes) starts.push_back (startOf (n));
    std::sort (starts.begin(), starts.end());
    starts.erase (std::unique (starts.begin(), starts.end(), [] (double a, double b) { return std::abs (a - b) < 1.0e-6; }), starts.end());

    for (auto n : notes)
    {
        const double s = startOf (n);
        auto next = std::upper_bound (starts.begin(), starts.end(), s + 1.0e-6);
        const double end = next != starts.end() ? *next : juce::jmax (s + lengthOf (n), patternLength);
        const double length = juce::jmax (0.25, juce::jmin (end, patternLength) - s);
        n.setProperty (ids::length, length, p.um());
    }
}

void staccato (Project& p, const juce::Array<juce::ValueTree>& notes)
{
    for (auto n : notes)
        n.setProperty (ids::length, juce::jmax (0.25, lengthOf (n) * 0.5), p.um());
}

void setLength (Project& p, const juce::Array<juce::ValueTree>& notes, double length)
{
    for (auto n : notes)
        n.setProperty (ids::length, juce::jlimit (0.0625, 256.0, length), p.um());
}

void flam (Project& p, juce::ValueTree pattern, int channelUid, const juce::Array<juce::ValueTree>& notes)
{
    constexpr double before = 0.25;   // un cuarto de paso antes
    for (auto n : notes)
    {
        const double s = startOf (n);
        if (s < before) continue;
        const float vel = juce::jlimit (0.05f, 1.0f, (float) n.getProperty (ids::velocity, 0.8f) * 0.55f);
        p.addNote (pattern, channelUid, s - before, before, (int) n[ids::pitch], vel);
    }
}

void scaleVelocity (Project& p, const juce::Array<juce::ValueTree>& notes, float factor)
{
    for (auto n : notes)
        n.setProperty (ids::velocity, juce::jlimit (0.05f, 1.0f, (float) n.getProperty (ids::velocity, 0.8f) * factor), p.um());
}

void limitRange (Project& p, const juce::Array<juce::ValueTree>& notes, int low, int high)
{
    if (high - low < 11)
        high = low + 11;   // tiene que caber al menos una octava
    for (auto n : notes)
    {
        int pitch = n[ids::pitch];
        while (pitch < low)  pitch += 12;
        while (pitch > high) pitch -= 12;
        if (pitch != (int) n[ids::pitch])
            n.setProperty (ids::pitch, juce::jlimit (0, 127, pitch), p.um());
    }
}

int removeDuplicates (Project& p, juce::ValueTree pattern, const juce::Array<juce::ValueTree>& notes)
{
    std::set<std::pair<int, juce::int64>> seen;
    int removed = 0;
    for (auto n : notes)
    {
        const auto key = std::make_pair ((int) n[ids::pitch], (juce::int64) std::llround (startOf (n) * 1000.0));
        if (! seen.insert (key).second)
        {
            pattern.removeChild (n, p.um());
            ++removed;
        }
    }
    return removed;
}
}
