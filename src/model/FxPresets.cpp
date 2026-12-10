#include "FxPresets.h"

namespace studoo::fxpresets
{
const std::vector<juce::Identifier>& effectIds()
{
    static const std::vector<juce::Identifier> list = []
    {
        std::vector<juce::Identifier> v = {
            ids::eqLow, ids::eqMid, ids::eqHigh, ids::compOn, ids::compThreshold, ids::compRatio,
            ids::delayMix, ids::delayTime, ids::delayFeedback, ids::reverbMix, ids::reverbSize,
            ids::trackFilter, ids::distortion, ids::chorusMix, ids::limiter,
            ids::gateThreshold, ids::tuneAmount, ids::tuneRoot, ids::tuneScale, ids::rhythmMode, ids::rhythmMix, ids::maximize,
            ids::flangerMix, ids::phaserMix, ids::modRate, ids::stereoWidth, ids::transAttack, ids::transSustain, ids::multiband,
            ids::bitcrush, ids::deEss, ids::tape, ids::envFilter, ids::roomType, ids::roomMix };
        for (int b = 0; b < numEqBands; ++b)
            for (auto* what : { "Freq", "Gain", "Q" })
                v.push_back (peqId (what, b));
        return v;
    }();
    return list;
}

void clearEffects (juce::ValueTree track, juce::UndoManager* um)
{
    for (auto& id : effectIds())
        track.removeProperty (id, um);
}

namespace
{
    struct Setting { const char* id; double value; };
    struct BuiltIn { const char* name; std::vector<Setting> settings; };
    const std::vector<BuiltIn>& builtIns()
    {
        static const std::vector<BuiltIn> list = {
            { "Voz trap (autotune)", { { "gateThreshold", -50 }, { "compOn", 1 }, { "compThreshold", -20 }, { "compRatio", 4 },
                                       { "tuneAmount", 0.6 }, { "eqHigh", 3 }, { "eqLow", -3 }, { "reverbMix", 0.15 },
                                       { "delayMix", 0.12 }, { "delayTime", 0.75 } } },
            { "Voz pop natural",     { { "gateThreshold", -55 }, { "compOn", 1 }, { "compThreshold", -18 }, { "compRatio", 3 },
                                       { "tuneAmount", 0.25 }, { "eqHigh", 2 }, { "eqLow", -2 }, { "deEss", 0.4 }, { "roomType", 2 }, { "roomMix", 0.25 } } },
            { "Voz de radio (teléfono)", { { "trackFilter", 0.45 }, { "eqHigh", -8 }, { "distortion", 0.2 }, { "compOn", 1 },
                                           { "compThreshold", -22 }, { "compRatio", 6 } } },
            { "Voz robot",           { { "tuneAmount", 1.0 }, { "chorusMix", 0.3 }, { "compOn", 1 }, { "compThreshold", -18 } } },
            { "Bajo apretado",       { { "compOn", 1 }, { "compThreshold", -24 }, { "compRatio", 6 }, { "stereoWidth", 0 }, { "eqLow", 2 } } },
            { "Batería con pegada",  { { "transAttack", 0.5 }, { "compOn", 1 }, { "compThreshold", -16 }, { "compRatio", 4 }, { "eqHigh", 2 } } },
            { "Pad ancho",           { { "stereoWidth", 1.8 }, { "chorusMix", 0.4 }, { "reverbMix", 0.4 }, { "reverbSize", 0.85 } } },
            { "Master final",        { { "multiband", 0.3 }, { "maximize", 4 }, { "limiter", 1 } } },
            { "Lo-fi",               { { "trackFilter", -0.35 }, { "tape", 0.5 }, { "bitcrush", 0.25 }, { "chorusMix", 0.2 }, { "eqHigh", -4 } } },
            { "Voz en la iglesia",   { { "compOn", 1 }, { "compThreshold", -18 }, { "roomType", 4 }, { "roomMix", 0.45 }, { "deEss", 0.3 } } },
            { "Bajo funky (auto-wah)", { { "envFilter", 0.8 }, { "compOn", 1 }, { "compThreshold", -20 }, { "tape", 0.3 } } },
        };
        return list;
    }
}

juce::StringArray builtInNames()
{
    juce::StringArray names;
    for (auto& b : builtIns())
        names.add (juce::String::fromUTF8 (b.name));
    return names;
}

void applyBuiltIn (juce::ValueTree track, int index, juce::UndoManager* um)
{
    if (! juce::isPositiveAndBelow (index, (int) builtIns().size()))
        return;
    clearEffects (track, um);
    for (auto& s : builtIns()[(size_t) index].settings)
    {
        const juce::Identifier id (s.id);
        if (id == ids::compOn || id == ids::limiter) track.setProperty (id, s.value > 0.5, um);
        else                                          track.setProperty (id, s.value, um);
    }
}

juce::File folder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Studoo").getChildFile ("Presets de efectos");
}

juce::Array<juce::File> userPresets()
{
    auto files = folder().findChildFiles (juce::File::findFiles, false, "*.studoofx");
    files.sort();
    return files;
}

bool save (const juce::ValueTree& track, const juce::String& name, juce::String& error)
{
    juce::ValueTree preset ("FXPRESET");
    preset.setProperty (ids::name, name, nullptr);
    for (auto& id : effectIds())
        if (track.hasProperty (id))
            preset.setProperty (id, track[id], nullptr);
    folder().createDirectory();
    auto file = folder().getChildFile (juce::File::createLegalFileName (name.isEmpty() ? juce::String ("Mi preset") : name) + ".studoofx");
    auto xml = preset.createXml();
    if (xml == nullptr || ! xml->writeTo (file))
    {
        error = juce::String::fromUTF8 ("No se pudo guardar el preset.");
        return false;
    }
    return true;
}

bool load (juce::ValueTree track, const juce::File& file, juce::UndoManager* um)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("FXPRESET"))
        return false;
    auto preset = juce::ValueTree::fromXml (*xml);
    clearEffects (track, um);
    for (auto& id : effectIds())   // solo efectos conocidos (nada de rutas, nombres o plugins)
        if (preset.hasProperty (id))
        {
            const auto v = preset[id];
            if (v.isBool() || v.isInt() || v.isDouble() || v.isInt64() || v.toString().containsOnly ("0123456789.-e"))
            {
                if (id == ids::compOn || id == ids::limiter) track.setProperty (id, (bool) v, um);
                else                                          track.setProperty (id, (double) v, um);
            }
        }
    return true;
}
}
