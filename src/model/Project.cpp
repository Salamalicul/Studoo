#include "Project.h"
#include "Patch.h"
#include <set>

namespace studoo
{
// ============================================================================
//  Tipos de canal
// ============================================================================
juce::String channelTypeToString (ChannelType t)
{
    switch (t)
    {
        case ChannelType::sampler: return "sampler";
        case ChannelType::synth:   return "synth";
        case ChannelType::bass808: return "808";
        case ChannelType::plugin:  return "plugin";
        case ChannelType::audio:   return "audio";
        case ChannelType::patcher: return "patcher";
    }
    return "sampler";
}

ChannelType channelTypeFromString (const juce::String& s)
{
    if (s == "synth")  return ChannelType::synth;
    if (s == "808")    return ChannelType::bass808;
    if (s == "plugin") return ChannelType::plugin;
    if (s == "audio")  return ChannelType::audio;
    if (s == "patcher") return ChannelType::patcher;
    return ChannelType::sampler;
}

// ============================================================================
//  Automatización
// ============================================================================
AutomationTarget AutomationTarget::parse (const juce::String& s)
{
    AutomationTarget t;
    auto parts = juce::StringArray::fromTokens (s, ":", "");
    if (parts.size() != 3)
        return t;

    if (parts[0] == "mixer")        t.kind = Kind::mixer;
    else if (parts[0] == "channel") t.kind = Kind::channel;
    else if (parts[0] == "project") t.kind = Kind::project;

    t.index = parts[1].getIntValue();

    const auto& p = parts[2];
    if (p == "volume")         t.param = Param::volume;
    else if (p == "pan")       t.param = Param::pan;
    else if (p == "reverbMix") t.param = Param::reverbMix;
    else if (p == "delayMix")  t.param = Param::delayMix;
    else if (p == "cutoff")    t.param = Param::cutoff;
    else if (p == "eqLow")     t.param = Param::eqLow;
    else if (p == "eqHigh")    t.param = Param::eqHigh;
    else if (p == "eqMid")     t.param = Param::eqMid;
    else if (p == "trackFilter") t.param = Param::trackFilter;
    else if (p == "distortion")  t.param = Param::distortion;
    else if (p == "chorusMix")   t.param = Param::chorusMix;
    else if (p == "resonance")   t.param = Param::resonance;
    else if (p == "lfoRate")     t.param = Param::lfoRate;
    else if (p == "lfoAmount")   t.param = Param::lfoAmount;
    else if (p == "drive")       t.param = Param::drive;
    else if (p == "sampleTune")  t.param = Param::sampleTune;
    else if (p == "sendLevel")   t.param = Param::sendLevel;
    else if (p == "bpm")         t.param = Param::bpm;
    else if (p.startsWith ("macro") && p.length() == 6 && p.getLastCharacter() >= '1' && p.getLastCharacter() <= '8')
        t.param = (Param) ((int) Param::macro1 + (p.getLastCharacter() - '1'));
    // El tempo solo existe para la canción, y la canción solo tiene tempo
    if ((t.kind == Kind::project) != (t.param == Param::bpm))
        t.param = Param::invalid;
    return t;
}

juce::String AutomationTarget::toString() const
{
    return juce::String (kind == Kind::mixer ? "mixer" : kind == Kind::project ? "project" : "channel") + ":" + juce::String (index) + ":"
           + paramId (param).toString();
}

juce::Identifier AutomationTarget::paramId (Param p)
{
    switch (p)
    {
        case Param::volume:    return ids::volume;
        case Param::pan:       return ids::pan;
        case Param::reverbMix: return ids::reverbMix;
        case Param::delayMix:  return ids::delayMix;
        case Param::cutoff:    return ids::cutoff;
        case Param::eqLow:     return ids::eqLow;
        case Param::eqHigh:    return ids::eqHigh;
        case Param::eqMid:     return ids::eqMid;
        case Param::trackFilter: return ids::trackFilter;
        case Param::distortion:  return ids::distortion;
        case Param::chorusMix:   return ids::chorusMix;
        case Param::resonance:   return ids::resonance;
        case Param::lfoRate:     return ids::lfoRate;
        case Param::lfoAmount:   return ids::lfoAmount;
        case Param::drive:       return ids::drive;
        case Param::sampleTune:  return ids::sampleTune;
        case Param::sendLevel:   return ids::sendLevel;
        case Param::bpm:         return ids::bpm;
        case Param::invalid:   break;
        default:
            if (isMacro (p))
                return patch::macroId (macroIndex (p));
            break;
    }
    return ids::volume;
}

juce::String AutomationTarget::paramName (Param p)
{
    switch (p)
    {
        case Param::volume:    return "Volumen";
        case Param::pan:       return "Panorama";
        case Param::reverbMix: return "Reverb";
        case Param::delayMix:  return "Delay";
        case Param::cutoff:    return "Filtro";
        case Param::eqLow:     return "Graves (EQ)";
        case Param::eqHigh:    return "Agudos (EQ)";
        case Param::eqMid:     return "Medios (EQ)";
        case Param::trackFilter: return "Filtro de pista";
        case Param::distortion:  return juce::String::fromUTF8 ("Distorsión");
        case Param::chorusMix:   return "Chorus";
        case Param::resonance:   return "Resonancia";
        case Param::lfoRate:     return "Velocidad del LFO";
        case Param::lfoAmount:   return "Cantidad del LFO";
        case Param::drive:       return juce::String::fromUTF8 ("Distorsión del 808");
        case Param::sampleTune:  return "Tono del sample";
        case Param::sendLevel:   return juce::String::fromUTF8 ("Envío");
        case Param::bpm:         return "Tempo (BPM)";
        case Param::invalid:   break;
        default:
            if (isMacro (p))
                return "Rueda " + juce::String (macroIndex (p) + 1) + " (Patcher)";
            break;
    }
    return {};
}

float AutomationTarget::fromNormalised (Param p, float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    switch (p)
    {
        case Param::pan:
        case Param::trackFilter: return v * 2.0f - 1.0f;
        case Param::cutoff: return 20.0f * std::pow (1000.0f, v);
        case Param::lfoRate: return 0.1f * std::pow (200.0f, v);
        case Param::bpm:     return 40.0f + v * 210.0f;
        case Param::sampleTune: return std::round (v * 48.0f - 24.0f);
        case Param::eqLow:
        case Param::eqMid:
        case Param::eqHigh: return v * 24.0f - 12.0f;
        default:            return v;
    }
}

float AutomationTarget::toNormalised (Param p, float x)
{
    switch (p)
    {
        case Param::pan:
        case Param::trackFilter: return juce::jlimit (0.0f, 1.0f, (x + 1.0f) * 0.5f);
        case Param::cutoff: return juce::jlimit (0.0f, 1.0f, std::log (juce::jmax (20.0f, x) / 20.0f) / std::log (1000.0f));
        case Param::lfoRate: return juce::jlimit (0.0f, 1.0f, std::log (juce::jmax (0.1f, x) / 0.1f) / std::log (200.0f));
        case Param::bpm:     return juce::jlimit (0.0f, 1.0f, (x - 40.0f) / 210.0f);
        case Param::sampleTune: return juce::jlimit (0.0f, 1.0f, (x + 24.0f) / 48.0f);
        case Param::eqLow:
        case Param::eqMid:
        case Param::eqHigh: return juce::jlimit (0.0f, 1.0f, (x + 12.0f) / 24.0f);
        default:            return juce::jlimit (0.0f, 1.0f, x);
    }
}

// ============================================================================
//  Proyecto
// ============================================================================
namespace
{
    const juce::uint32 patternColours[] = { 0xffff8a1f, 0xff4fc3f7, 0xff9ccc65, 0xffba68c8,
                                            0xffffd54f, 0xffef5350, 0xff4db6ac, 0xfff06292 };
}

Project::Project()
{
    resetToDefault();
}

Project::~Project()
{
    state.removeListener (this);
}

juce::String Project::getDisplayName() const
{
    return file == juce::File() ? juce::String::fromUTF8 ("Proyecto sin título")
                                : file.getFileNameWithoutExtension();
}

void Project::setState (juce::ValueTree newState)
{
    state.removeListener (this);
    state = newState;
    ensureStructure();
    state.addListener (this);
    undoManager.clearUndoHistory();
    dirty = false;
    ++version;
    ++generation;
    sendChangeMessage();
}

juce::ValueTree Project::createMixerTrack (int index, const juce::String& name)
{
    juce::ValueTree t (ids::TRACK);
    t.setProperty (ids::index, index, nullptr);
    t.setProperty (ids::name, name, nullptr);
    t.setProperty (ids::volume, 0.8f, nullptr);
    t.setProperty (ids::pan, 0.0f, nullptr);
    t.setProperty (ids::muted, false, nullptr);
    t.setProperty (ids::solo, false, nullptr);
    t.setProperty (ids::eqLow, 0.0f, nullptr);
    t.setProperty (ids::eqMid, 0.0f, nullptr);
    t.setProperty (ids::eqHigh, 0.0f, nullptr);
    t.setProperty (ids::compOn, false, nullptr);
    t.setProperty (ids::compThreshold, -18.0f, nullptr);
    t.setProperty (ids::compRatio, 4.0f, nullptr);
    t.setProperty (ids::delayMix, 0.0f, nullptr);
    t.setProperty (ids::delayTime, 0.75f, nullptr);
    t.setProperty (ids::delayFeedback, 0.35f, nullptr);
    t.setProperty (ids::reverbMix, 0.0f, nullptr);
    t.setProperty (ids::reverbSize, 0.6f, nullptr);
    return t;
}

void Project::ensureStructure()
{
    // Seguridad: un proyecto puede venir de otra persona o estar estropeado.
    // Aquí se ordena: cada sección existe una sola vez, solo contiene lo que
    // le toca, los números de identificación no se repiten y el mezclador
    // tiene exactamente sus pistas, en orden.
    for (int i = state.getNumChildren(); --i >= 0;)
    {
        const auto type = state.getChild (i).getType();
        const bool known = type == ids::CHANNELS || type == ids::PATTERNS || type == ids::PLAYLIST
                        || type == ids::MIXER || type == ids::AUTOMATION || type == ids::MIDILINKS
                        || type == ids::MARKERS || type == ids::ARRANGEMENTS;
        if (! known || state.getChildWithName (type) != state.getChild (i))
            state.removeChild (i, nullptr);
    }
    for (auto id : { ids::CHANNELS, ids::PATTERNS, ids::PLAYLIST, ids::MIXER, ids::AUTOMATION, ids::MIDILINKS })
        if (! state.getChildWithName (id).isValid())
            state.appendChild (juce::ValueTree (id), nullptr);

    constexpr int maxValidUid = 100000000;
    int maxUid = 0;
    auto keepOnly = [&maxUid, maxValidUid] (juce::ValueTree parent, const juce::Identifier& childType, bool uniqueUid,
                               std::initializer_list<juce::Identifier> grandChildren)
    {
        std::set<int> seen;
        for (int i = parent.getNumChildren(); --i >= 0;)
        {
            auto child = parent.getChild (i);
            if (! child.hasType (childType))
            {
                parent.removeChild (i, nullptr);
                continue;
            }
            for (int k = child.getNumChildren(); --k >= 0;)
            {
                bool allowed = false;
                for (auto& g : grandChildren)
                    allowed = allowed || child.getChild (k).hasType (g);
                if (! allowed)
                    child.removeChild (k, nullptr);
            }
            if (uniqueUid || child.hasProperty (ids::uid))
            {
                const int uid = child[ids::uid];
                const bool valid = uid > 0 && uid <= maxValidUid;
                if (valid)
                    maxUid = juce::jmax (maxUid, uid);
                if (uniqueUid && (! valid || ! seen.insert (uid).second))
                    parent.removeChild (i, nullptr);
            }
        }
    };
    keepOnly (channels(), ids::CHANNEL, true, { ids::ZONE, ids::PATCH });
    // Patcher: como mucho un montaje por canal, y siempre válido
    auto fixPatches = [] (juce::ValueTree owner)
    {
        bool first = true;
        for (int k = 0; k < owner.getNumChildren(); ++k)
        {
            auto c = owner.getChild (k);
            if (! c.hasType (ids::PATCH))
                continue;
            if (! first)
            {
                owner.removeChild (k--, nullptr);
                continue;
            }
            first = false;
            patch::sanitize (c);
        }
        for (int m = 0; m < patch::numMacros; ++m)
            if (owner.hasProperty (patch::macroId (m)))
            {
                const float v = owner[patch::macroId (m)];
                if (! std::isfinite (v) || v < 0.0f || v > 1.0f)
                    owner.setProperty (patch::macroId (m), std::isfinite (v) ? juce::jlimit (0.0f, 1.0f, v) : 0.0f, nullptr);
            }
    };
    for (auto ch : channels())
        fixPatches (ch);
    keepOnly (patterns(), ids::PATTERN, true, { ids::STEPSET, ids::NOTE });
    keepOnly (playlist(), ids::CLIP, false, {});
    keepOnly (automation(), ids::LANE, false, { ids::POINT });
    keepOnly (state.getChildWithName (ids::MIDILINKS), ids::LINK, false, {});
    keepOnly (state.getChildWithName (ids::MARKERS), ids::MARKER, false, {});
    keepOnly (state.getChildWithName (ids::ARRANGEMENTS), ids::ARRANGEMENT, false, { ids::CLIP });

    // El mezclador: exactamente numMixerTracks pistas, en orden
    {
        auto mix = mixer();
        std::array<juce::ValueTree, numMixerTracks> tracks;
        for (auto t : mix)
        {
            const int index = t[ids::index];
            if (t.hasType (ids::TRACK) && juce::isPositiveAndBelow (index, numMixerTracks) && ! tracks[(size_t) index].isValid())
                tracks[(size_t) index] = t.createCopy();
        }
        mix.removeAllChildren (nullptr);
        for (auto& t : tracks)   // una pista solo puede llevar su patcher de efectos
            if (t.isValid())
            {
                for (int k = t.getNumChildren(); --k >= 0;)
                    if (! t.getChild (k).hasType (ids::PATCH))
                        t.removeChild (k, nullptr);
                fixPatches (t);
            }
        for (int i = 0; i < numMixerTracks; ++i)
            mix.appendChild (tracks[(size_t) i].isValid() ? tracks[(size_t) i]
                                                          : createMixerTrack (i, i == 0 ? juce::String ("Master") : "Pista " + juce::String (i)),
                             nullptr);
    }

    if (! state.hasProperty (ids::bpm))      state.setProperty (ids::bpm, 140.0, nullptr);
    if (! state.hasProperty (ids::playMode)) state.setProperty (ids::playMode, "pattern", nullptr);

    // Los canales y patrones nuevos nunca pueden repetir un número ya usado
    const int nextUid = state[ids::nextUid];
    if (nextUid <= maxUid || nextUid <= 0 || nextUid > maxValidUid)
        state.setProperty (ids::nextUid, maxUid + 1, nullptr);

    if (patterns().getNumChildren() == 0)
    {
        juce::ValueTree p (ids::PATTERN);
        p.setProperty (ids::uid, newUid(), nullptr);
        p.setProperty (ids::name, juce::String::fromUTF8 ("Patrón 1"), nullptr);
        p.setProperty (ids::length, 16, nullptr);
        p.setProperty (ids::colour, (juce::int64) patternColours[0], nullptr);
        patterns().appendChild (p, nullptr);
    }

    if (! findPattern ((int) state[ids::currentPattern]).isValid())
        state.setProperty (ids::currentPattern, patterns().getChild (0)[ids::uid], nullptr);

    if (! findChannel ((int) state[ids::selectedChannel]).isValid() && channels().getNumChildren() > 0)
        state.setProperty (ids::selectedChannel, channels().getChild (0)[ids::uid], nullptr);
}

void Project::resetToDefault()
{
    state.removeListener (this);
    state = juce::ValueTree (ids::PROJECT);
    state.setProperty (ids::version, 1, nullptr);
    state.setProperty (ids::bpm, 140.0, nullptr);
    state.setProperty (ids::metronome, false, nullptr);
    state.setProperty (ids::playMode, "pattern", nullptr);
    state.setProperty (ids::nextUid, 1, nullptr);
    ensureStructure();

    // Kit de batería incluido + 808 + sintetizador, cada uno en su pista del mezclador
    struct Def { const char* name; const char* sample; int mixer; };
    const Def kit[] = { { "Bombo", "builtin:kick", 1 }, { "Caja", "builtin:snare", 2 },
                        { "Hi-hat", "builtin:hihat", 3 }, { "Palmada", "builtin:clap", 4 } };

    for (auto& d : kit)
    {
        auto ch = addChannel (ChannelType::sampler, d.name, d.mixer);
        ch.setProperty (ids::sample, d.sample, nullptr);
        mixer().getChild (d.mixer).setProperty (ids::name, d.name, nullptr);
    }

    addChannel (ChannelType::bass808, "808", 5);
    mixer().getChild (5).setProperty (ids::name, "808", nullptr);
    addChannel (ChannelType::synth, "Sintetizador", 6);
    mixer().getChild (6).setProperty (ids::name, "Sinte", nullptr);

    // La canción empieza con el patrón 1 colocado al principio de la playlist
    auto pattern = patterns().getChild (0);
    addClip ("pattern", (int) pattern[ids::uid], 0, 0.0, 16.0);

    setState (state);
}

bool Project::loadFromXmlString (const juce::String& xmlText, juce::String& error)
{
    auto xml = juce::parseXML (xmlText);
    if (xml == nullptr)
    {
        error = juce::String::fromUTF8 ("El archivo no es un proyecto válido de Studoo.");
        return false;
    }

    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (ids::PROJECT))
    {
        error = juce::String::fromUTF8 ("El archivo no es un proyecto de Studoo.");
        return false;
    }

    setState (tree);
    return true;
}

bool Project::loadFromFile (const juce::File& f, juce::String& error)
{
    if (! f.existsAsFile())
    {
        error = juce::String::fromUTF8 ("No se encuentra el archivo.");
        return false;
    }

    // Un proyecto normal ocupa unos pocos KB: no abrimos archivos enormes
    if (f.getSize() > 50 * 1024 * 1024)
    {
        error = juce::String::fromUTF8 ("El archivo es demasiado grande para ser un proyecto de Studoo.");
        return false;
    }

    if (! loadFromXmlString (f.loadFileAsString(), error))
        return false;

    file = f;

    // Si un sample no está en su ruta original, lo buscamos junto al proyecto (o en "Samples").
    // Sirve también para proyectos hechos en otro ordenador (aunque sea Windows con rutas "C:\\...").
    auto relink = [&f] (juce::ValueTree node)
    {
        const auto path = node[ids::sample].toString();
        if (path.isEmpty() || path.startsWith ("builtin:"))
            return;
        if (juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile())
            return;
        const auto fileName = path.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false);
        if (fileName.isEmpty() || fileName.contains (".."))
            return;
        auto local = f.getParentDirectory().getChildFile (fileName);
        auto inSamples = f.getParentDirectory().getChildFile ("Samples").getChildFile (fileName);
        if (inSamples.existsAsFile())  node.setProperty (ids::sample, inSamples.getFullPathName(), nullptr);
        else if (local.existsAsFile()) node.setProperty (ids::sample, local.getFullPathName(), nullptr);
    };
    for (auto ch : channels())
    {
        relink (ch);
        for (auto zone : ch)
            if (zone.hasType (ids::ZONE))
                relink (zone);
    }
    dirty = false;
    return true;
}

juce::String Project::toXmlString() const
{
    if (auto xml = state.createXml())
        return xml->toString();
    return {};
}

bool Project::saveToFile (const juce::File& f)
{
    auto text = toXmlString();
    if (text.isEmpty())
        return false;

    // Guardado seguro: primero en un archivo temporal y luego se reemplaza
    juce::TemporaryFile temp (f);
    if (! temp.getFile().replaceWithText (text) || ! temp.overwriteTargetFileWithTemporary())
        return false;

    file = f;
    dirty = false;
    return true;
}

int Project::newUid()
{
    const int uid = juce::jlimit (1, 1000000000, (int) state[ids::nextUid]);
    state.setProperty (ids::nextUid, uid + 1, nullptr);
    return uid;
}

// ----------------------------------------------------------------------------
//  Cambios
// ----------------------------------------------------------------------------
void Project::changed (bool affectsSavedData)
{
    if (affectsSavedData)
        dirty = true;
    ++version;
    sendChangeMessage();
}

void Project::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    const bool uiOnly = (id == ids::selectedChannel || id == ids::selectedLane || id == ids::nextUid);
    if (! uiOnly)
        nameChange (tree, id, false);
    changed (! uiOnly);
}

void Project::nameChange (const juce::ValueTree& tree, const juce::Identifier& property, bool added)
{
    if (undoManager.isPerformingUndoRedo() || transactionNamed)
        return;
    auto u = [] (const char* t) { return juce::String::fromUTF8 (t); };
    // Nombre del control en español (si no está en la lista, el nombre interno)
    auto prop = [&u] (const juce::Identifier& id) -> juce::String
    {
        static const std::pair<const char*, const char*> names[] = {
            { "volume", "volumen" }, { "pan", "panorama" }, { "muted", "silencio" }, { "solo", "solo" }, { "name", "nombre" },
            { "eqLow", "graves" }, { "eqMid", "medios" }, { "eqHigh", "agudos" }, { "compOn", "compresor" },
            { "compThreshold", "umbral del compresor" }, { "compRatio", "ratio del compresor" }, { "delayMix", "eco" },
            { "delayTime", "tiempo del eco" }, { "delayFeedback", "repeticiones del eco" }, { "reverbMix", "reverb" },
            { "reverbSize", "tamaño de la reverb" }, { "trackFilter", "filtro" }, { "distortion", "distorsión" },
            { "chorusMix", "chorus" }, { "sidechain", "sidechain" }, { "sendLevel", "envío" }, { "sendTo", "envío" },
            { "limiter", "limitador" }, { "tuneAmount", "autotune" }, { "gateThreshold", "puerta" }, { "maximize", "maximizador" },
            { "flangerMix", "flanger" }, { "phaserMix", "phaser" }, { "stereoWidth", "ancho" }, { "multiband", "multibanda" },
            { "vocoderMix", "vocoder" }, { "cutoff", "filtro" }, { "resonance", "resonancia" }, { "attack", "ataque" },
            { "decay", "caída" }, { "sustain", "sostenido" }, { "release", "relajación" }, { "wave", "onda" },
            { "sample", "sample" }, { "root", "nota base" }, { "glide", "glide" }, { "drive", "distorsión" },
            { "mixer", "pista del mezclador" }, { "length", "duración" }, { "start", "posición" }, { "pitch", "tono" },
            { "velocity", "fuerza" }, { "layers", "capas" }, { "colour", "color" } };
        for (auto& [id2, es] : names)
            if (id == juce::Identifier (id2))
                return u (es);
        return id.toString();
    };
    juce::String name;
    const auto type = tree.getType();
    const bool isProperty = property.isValid();
    if (type == ids::NOTE)          name = isProperty ? u ("Nota cambiada") : added ? u ("Nota añadida") : u ("Nota borrada");
    else if (type == ids::STEPSET)  name = u ("Pasos del secuenciador");
    else if (type == ids::CLIP)     name = isProperty ? u ("Bloque movido o cambiado") : added ? u ("Bloque añadido a la playlist") : u ("Bloque borrado");
    else if (type == ids::POINT || type == ids::LANE) name = u ("Automatización");
    else if (type == ids::PATTERN)  name = isProperty ? u ("Patrón: ") + prop (property) : added ? u ("Patrón nuevo") : u ("Patrón borrado");
    else if (type == ids::MARKER)   name = u ("Marcador");
    else if (type == ids::CHANNEL)
        name = isProperty ? tree[ids::name].toString() + ": " + prop (property)
                          : (added ? u ("Canal añadido: ") : u ("Canal borrado: ")) + tree[ids::name].toString();
    else if (type == ids::TRACK)
        name = u ("Mezclador (") + tree[ids::name].toString() + "): " + prop (property);
    else if (type == ids::PROJECT && property == ids::bpm)
        name = u ("Tempo (BPM)");
    else if (type == ids::PROJECT)
        name = u ("Proyecto: ") + prop (property);
    if (name.isNotEmpty())
    {
        undoManager.setCurrentTransactionName (name);
        transactionNamed = true;
    }
}

// ----------------------------------------------------------------------------
//  Proyecto en .zip
// ----------------------------------------------------------------------------
bool Project::exportZip (const juce::File& zip, juce::String& error)
{
    auto copy = state.createCopy();
    juce::ZipFile::Builder builder;
    juce::StringArray used;
    auto addSample = [&] (juce::ValueTree node)
    {
        const auto path = node[ids::sample].toString();
        if (path.isEmpty() || path.startsWith ("builtin:") || ! juce::File::isAbsolutePath (path))
            return;
        juce::File f (path);
        if (! f.existsAsFile())
            return;
        // Nombres repetidos: "voz.wav", "voz (2).wav"...
        auto name = f.getFileName();
        for (int k = 2; used.contains (name); ++k)
            name = f.getFileNameWithoutExtension() + " (" + juce::String (k) + ")" + f.getFileExtension();
        used.add (name);
        builder.addFile (f, 9, "Samples/" + name);
        // La ruta guardada apunta a un archivo con ese nombre: al abrir, Studoo lo busca en "Samples"
        node.setProperty (ids::sample, f.getParentDirectory().getChildFile (name).getFullPathName(), nullptr);
    };
    for (auto ch : copy.getChildWithName (ids::CHANNELS))
    {
        addSample (ch);
        for (auto zone : ch)
            if (zone.hasType (ids::ZONE))
                addSample (zone);
    }
    juce::String xml;
    if (auto x = copy.createXml())
        xml = x->toString();
    const auto projectName = juce::File::createLegalFileName (getDisplayName()) + ".studoo";
    builder.addEntry (new juce::MemoryInputStream (xml.toRawUTF8(), xml.getNumBytesAsUTF8(), true), 9, projectName,
                      juce::Time::getCurrentTime());
    zip.deleteFile();
    juce::FileOutputStream out (zip);
    if (! out.openedOk() || ! builder.writeToStream (out, nullptr))
    {
        error = juce::String::fromUTF8 ("No se pudo crear el archivo .zip.");
        return false;
    }
    return true;
}

juce::File Project::extractZip (const juce::File& zip, const juce::File& folder, juce::String& error)
{
    juce::ZipFile z (zip);
    juce::File project;
    // Solo se aceptan un proyecto y sus samples (nada de rutas raras como "../")
    for (int i = 0; i < z.getNumEntries(); ++i)
        if (auto* e = z.getEntry (i))
        {
            const auto name = e->filename.replaceCharacter ('\\', '/');
            if (name.contains ("..") || name.startsWith ("/") || name.contains (":"))
            {
                error = juce::String::fromUTF8 ("El .zip tiene archivos con rutas no válidas.");
                return {};
            }
        }
    folder.createDirectory();
    for (int i = 0; i < z.getNumEntries(); ++i)
    {
        auto* e = z.getEntry (i);
        const auto name = e->filename.replaceCharacter ('\\', '/');
        if (name.endsWithIgnoreCase (".studoo") && ! name.contains ("/"))
        {
            if (z.uncompressEntry (i, folder).wasOk())
                project = folder.getChildFile (name);
        }
        else if (name.startsWith ("Samples/") && ! name.endsWith ("/"))
        {
            z.uncompressEntry (i, folder);
        }
    }
    if (! project.existsAsFile())
        error = juce::String::fromUTF8 ("Este .zip no tiene un proyecto de Studoo.");
    return project;
}

// ----------------------------------------------------------------------------
//  Canales
// ----------------------------------------------------------------------------
juce::ValueTree Project::addChannel (ChannelType type, const juce::String& name, int mixerTrack)
{
    juce::ValueTree ch (ids::CHANNEL);
    ch.setProperty (ids::uid, newUid(), nullptr);
    ch.setProperty (ids::name, name, nullptr);
    ch.setProperty (ids::type, channelTypeToString (type), nullptr);
    ch.setProperty (ids::volume, 0.8f, nullptr);
    ch.setProperty (ids::pan, 0.0f, nullptr);
    ch.setProperty (ids::muted, false, nullptr);
    ch.setProperty (ids::mixer, mixerTrack, nullptr);
    ch.setProperty (ids::root, 60, nullptr);

    switch (type)
    {
        case ChannelType::sampler:
            ch.setProperty (ids::sample, "", nullptr);
            ch.setProperty (ids::oneShot, true, nullptr);
            break;
        case ChannelType::synth:
            ch.setProperty (ids::wave, 0, nullptr);
            ch.setProperty (ids::attack, 0.005f, nullptr);
            ch.setProperty (ids::decay, 0.3f, nullptr);
            ch.setProperty (ids::sustain, 0.6f, nullptr);
            ch.setProperty (ids::release, 0.3f, nullptr);
            ch.setProperty (ids::cutoff, 5000.0f, nullptr);
            ch.setProperty (ids::resonance, 0.2f, nullptr);
            ch.setProperty (ids::detune, 8.0f, nullptr);
            break;
        case ChannelType::bass808:
            ch.setProperty (ids::root, 36, nullptr);
            ch.setProperty (ids::decay, 1.5f, nullptr);
            ch.setProperty (ids::glide, 0.08f, nullptr);
            ch.setProperty (ids::drive, 0.3f, nullptr);
            break;
        case ChannelType::plugin:
            ch.setProperty (ids::pluginDesc, "", nullptr);
            ch.setProperty (ids::pluginState, "", nullptr);
            break;
        case ChannelType::audio:
            ch.setProperty (ids::sample, "", nullptr);
            break;
        case ChannelType::patcher:
            ch.appendChild (patch::makePreset (-1, false), nullptr);
            for (int m = 0; m < patch::numMacros; ++m)
                ch.setProperty (patch::macroId (m), 0.0f, nullptr);
            break;
    }

    channels().appendChild (ch, &undoManager);
    return ch;
}

void Project::removeChannel (int uid)
{
    auto ch = findChannel (uid);
    if (! ch.isValid())
        return;

    // Quitamos también sus pasos, notas, clips y automatizaciones
    for (auto pattern : patterns())
        for (int i = pattern.getNumChildren(); --i >= 0;)
            if ((int) pattern.getChild (i)[ids::channel] == uid)
                pattern.removeChild (i, &undoManager);

    auto pl = playlist();
    for (int i = pl.getNumChildren(); --i >= 0;)
        if (pl.getChild (i)[ids::kind].toString() == "audio" && (int) pl.getChild (i)[ids::ref] == uid)
            pl.removeChild (i, &undoManager);

    auto au = automation();
    for (int i = au.getNumChildren(); --i >= 0;)
    {
        auto t = AutomationTarget::parse (au.getChild (i)[ids::target].toString());
        if (t.kind == AutomationTarget::Kind::channel && t.index == uid)
            au.removeChild (i, &undoManager);
    }

    channels().removeChild (ch, &undoManager);

    if (getSelectedChannel() == uid && channels().getNumChildren() > 0)
        setSelectedChannel ((int) channels().getChild (0)[ids::uid]);
}

juce::ValueTree Project::findChannel (int uid)
{
    return channels().getChildWithProperty (ids::uid, uid);
}

int Project::getChannelIndex (int uid)
{
    return channels().indexOf (findChannel (uid));
}

int Project::findFreeMixerTrack()
{
    for (int t = 1; t < numMixerTracks; ++t)
    {
        bool used = false;
        for (auto ch : channels())
            used = used || (int) ch[ids::mixer] == t;
        if (! used)
            return t;
    }
    return 0;
}

// ----------------------------------------------------------------------------
//  Kits incluidos
// ----------------------------------------------------------------------------
juce::ValueTree Project::addKitSound (const kits::KitInfo& kit, const kits::SoundInfo& sound)
{
    const int track = findFreeMixerTrack();
    const auto name = juce::String::fromUTF8 (sound.name);
    auto ch = addChannel (ChannelType::sampler, name, track);
    ch.setProperty (ids::sample, kits::samplePath (kit, sound), &undoManager);
    if (track > 0)
        getMixerTrack (track).setProperty (ids::name, name.substring (0, 12), &undoManager);
    return ch;
}

static void apply808Preset (juce::ValueTree ch, const kits::Bass808Preset& p, juce::UndoManager* um)
{
    ch.setProperty (ids::decay, p.decay, um);
    ch.setProperty (ids::glide, p.glide, um);
    ch.setProperty (ids::drive, p.drive, um);
}

void Project::addKit (const kits::KitInfo& kit)
{
    int last = 0;
    for (auto& sound : kit.sounds)
        last = addKitSound (kit, sound)[ids::uid];

    if (kit.bass.present)
    {
        auto bass = addChannel (ChannelType::bass808, "808 " + juce::String::fromUTF8 (kit.name).upToFirstOccurrenceOf (" ", false, false),
                                findFreeMixerTrack());
        apply808Preset (bass, kit.bass, &undoManager);
    }

    if (last != 0)
        setSelectedChannel (last);
}

void Project::useKit (const kits::KitInfo& kit)
{
    // 1) Los canales de batería incluida que ya tienes cambian de sonido (los pasos se quedan)
    juce::StringArray covered;
    for (auto ch : channels())
    {
        if (channelTypeFromString (ch[ids::type].toString()) != ChannelType::sampler)
            continue;
        const auto role = kits::roleOf (ch[ids::sample].toString());
        if (role.isEmpty() || covered.contains (role))
            continue;

        for (auto& sound : kit.sounds)
            if (role == sound.id)
            {
                ch.setProperty (ids::sample, kits::samplePath (kit, sound), &undoManager);
                ch.setProperty (ids::name, juce::String::fromUTF8 (sound.name), &undoManager);
                covered.add (role);
                break;
            }
    }

    // 2) Los sonidos del kit que no tenías se añaden como canales nuevos
    for (auto& sound : kit.sounds)
        if (! covered.contains (sound.id))
            addKitSound (kit, sound);

    // 3) El 808 se ajusta al estilo del kit
    if (kit.bass.present)
    {
        auto bass = findChannelByType (ChannelType::bass808);
        if (! bass.isValid())
            bass = addChannel (ChannelType::bass808, "808", findFreeMixerTrack());
        apply808Preset (bass, kit.bass, &undoManager);
    }
}

juce::ValueTree Project::addSynthPreset (const kits::SynthPreset& p)
{
    const auto name = juce::String::fromUTF8 (p.name);
    const int track = findFreeMixerTrack();
    auto ch = addChannel (ChannelType::synth, name, track);
    ch.setProperty (ids::wave, p.wave, &undoManager);
    ch.setProperty (ids::attack, p.attack, &undoManager);
    ch.setProperty (ids::decay, p.decay, &undoManager);
    ch.setProperty (ids::sustain, p.sustain, &undoManager);
    ch.setProperty (ids::release, p.release, &undoManager);
    ch.setProperty (ids::cutoff, p.cutoff, &undoManager);
    ch.setProperty (ids::resonance, p.resonance, &undoManager);
    ch.setProperty (ids::detune, p.detune, &undoManager);
    ch.setProperty (ids::root, p.root, &undoManager);
    ch.setProperty (ids::timbre, p.timbre, &undoManager);
    ch.setProperty (ids::fmRatio, p.fmRatio, &undoManager);
    if (track > 0)
        getMixerTrack (track).setProperty (ids::name, name.substring (0, 12), &undoManager);
    return ch;
}

juce::ValueTree Project::add808Preset (const kits::Bass808Named& p)
{
    const auto name = juce::String::fromUTF8 (p.name);
    const int track = findFreeMixerTrack();
    auto ch = addChannel (ChannelType::bass808, name, track);
    ch.setProperty (ids::decay, p.decay, &undoManager);
    ch.setProperty (ids::glide, p.glide, &undoManager);
    ch.setProperty (ids::drive, p.drive, &undoManager);
    if (track > 0)
        getMixerTrack (track).setProperty (ids::name, "808", &undoManager);
    return ch;
}

juce::ValueTree Project::addPatcherChannel (int preset)
{
    const auto& all = patch::presets();
    const auto name = juce::isPositiveAndBelow (preset, (int) all.size()) && ! all[(size_t) preset].effect
                          ? juce::String::fromUTF8 (all[(size_t) preset].name) : juce::String ("Patcher");
    const int track = findFreeMixerTrack();
    auto ch = addChannel (ChannelType::patcher, name, track);
    if (preset >= 0)
        loadPatchPreset (ch, preset, false);
    if (track > 0)
        getMixerTrack (track).setProperty (ids::name, name.substring (0, 12), &undoManager);
    return ch;
}

juce::ValueTree Project::getOrCreatePatch (juce::ValueTree owner, bool effect)
{
    auto p = owner.getChildWithName (ids::PATCH);
    if (! p.isValid() && owner.isValid())
    {
        p = patch::makePreset (-1, effect);
        owner.appendChild (p, &undoManager);
    }
    return p;
}

void Project::loadPatchPreset (juce::ValueTree owner, int preset, bool effect)
{
    auto p = getOrCreatePatch (owner, effect);
    if (! p.isValid())
        return;
    p.copyPropertiesAndChildrenFrom (patch::makePreset (preset, effect), &undoManager);
    const auto macros = patch::presetMacros (preset);
    for (int m = 0; m < patch::numMacros; ++m)
        owner.setProperty (patch::macroId (m), macros[(size_t) m], &undoManager);
}

int Project::getSelectedChannel()
{
    return (int) state[ids::selectedChannel];
}

void Project::setSelectedChannel (int uid)
{
    state.setProperty (ids::selectedChannel, uid, nullptr);
}

juce::ValueTree Project::findChannelByBuiltin (const juce::String& builtinName)
{
    return channels().getChildWithProperty (ids::sample, builtinName);
}

juce::ValueTree Project::findChannelByType (ChannelType t)
{
    return channels().getChildWithProperty (ids::type, channelTypeToString (t));
}

// ----------------------------------------------------------------------------
//  Patrones
// ----------------------------------------------------------------------------
juce::ValueTree Project::addPattern (const juce::String& name)
{
    const int n = patterns().getNumChildren();
    juce::ValueTree p (ids::PATTERN);
    p.setProperty (ids::uid, newUid(), nullptr);
    p.setProperty (ids::name, name.isNotEmpty() ? name : juce::String::fromUTF8 ("Patrón ") + juce::String (n + 1), nullptr);
    p.setProperty (ids::length, getStepsPerBar() % 4 == 0 && getStepsPerBar() != 12 ? 16 : getStepsPerBar(), nullptr);
    p.setProperty (ids::colour, (juce::int64) patternColours[(size_t) n % 8], nullptr);
    patterns().appendChild (p, &undoManager);
    return p;
}

juce::ValueTree Project::duplicatePattern (int uid)
{
    auto source = findPattern (uid);
    if (! source.isValid())
        return {};

    auto copy = source.createCopy();
    copy.setProperty (ids::uid, newUid(), nullptr);
    copy.setProperty (ids::name, source[ids::name].toString() + " (copia)", nullptr);
    patterns().appendChild (copy, &undoManager);
    return copy;
}

void Project::removePattern (int uid)
{
    if (patterns().getNumChildren() <= 1)
        return;

    auto p = findPattern (uid);
    if (! p.isValid())
        return;

    auto pl = playlist();
    for (int i = pl.getNumChildren(); --i >= 0;)
        if (pl.getChild (i)[ids::kind].toString() == "pattern" && (int) pl.getChild (i)[ids::ref] == uid)
            pl.removeChild (i, &undoManager);

    patterns().removeChild (p, &undoManager);

    if (getCurrentPatternUid() == uid)
        setCurrentPattern ((int) patterns().getChild (0)[ids::uid]);
}

juce::ValueTree Project::findPattern (int uid)
{
    return patterns().getChildWithProperty (ids::uid, uid);
}

juce::ValueTree Project::getCurrentPattern()
{
    auto p = findPattern (getCurrentPatternUid());
    return p.isValid() ? p : patterns().getChild (0);
}

int Project::getCurrentPatternUid()
{
    return (int) state[ids::currentPattern];
}

void Project::setCurrentPattern (int uid)
{
    state.setProperty (ids::currentPattern, uid, nullptr);
}

int Project::getPatternLength (const juce::ValueTree& pattern)
{
    return juce::jlimit (4, 256, (int) pattern.getProperty (ids::length, 16));
}

juce::ValueTree Project::getStepSet (juce::ValueTree pattern, int channelUid, bool create)
{
    for (auto c : pattern)
        if (c.hasType (ids::STEPSET) && (int) c[ids::channel] == channelUid)
            return c;

    if (! create)
        return {};

    juce::ValueTree s (ids::STEPSET);
    s.setProperty (ids::channel, channelUid, nullptr);
    s.setProperty (ids::data, "", nullptr);
    pattern.appendChild (s, &undoManager);
    return s;
}

bool Project::getStep (const juce::ValueTree& pattern, int channelUid, int step)
{
    for (auto c : pattern)
        if (c.hasType (ids::STEPSET) && (int) c[ids::channel] == channelUid)
        {
            const auto data = c[ids::data].toString();
            return step >= 0 && step < data.length() && data[step] == '1';
        }
    return false;
}

int Project::parseStepValue (const juce::String& list, int step, const juce::Identifier& which)
{
    const int def = stepValueDefault (which);
    if (list.isEmpty() || step < 0)
        return def;
    // Busca el valor número 'step' sin crear listas enteras (puede llamarse mucho)
    int index = 0, start = 0;
    for (int i = 0; i <= list.length(); ++i)
        if (i == list.length() || list[i] == ',')
        {
            if (index == step)
            {
                const auto token = list.substring (start, i).trim();
                if (token.isEmpty()) return def;
                return clampStepValue (which, token.getIntValue());
            }
            ++index;
            start = i + 1;
        }
    return def;
}

int Project::getStepValue (const juce::ValueTree& pattern, int channelUid, int step, const juce::Identifier& which)
{
    for (auto c : pattern)
        if (c.hasType (ids::STEPSET) && (int) c[ids::channel] == channelUid)
            return parseStepValue (c[which].toString(), step, which);
    return stepValueDefault (which);
}

void Project::setStepValue (juce::ValueTree pattern, int channelUid, int step, const juce::Identifier& which, int value)
{
    if (! pattern.isValid() || step < 0 || step >= 256)
        return;
    auto set = getStepSet (pattern, channelUid, true);
    auto values = juce::StringArray::fromTokens (set[which].toString(), ",", "");
    while (values.size() <= step)
        values.add (juce::String (stepValueDefault (which)));
    value = clampStepValue (which, value);
    if (values[step].getIntValue() == value && values[step].isNotEmpty())
        return;
    values.set (step, juce::String (value));
    set.setProperty (which, values.joinIntoString (","), &undoManager);
}

void Project::setStep (juce::ValueTree pattern, int channelUid, int step, bool on)
{
    if (! pattern.isValid() || step < 0 || step >= 256)
        return;

    auto set = getStepSet (pattern, channelUid, true);
    auto data = set[ids::data].toString();
    while (data.length() <= step)
        data << '0';

    if ((data[step] == '1') == on)
        return;

    data = data.substring (0, step) + (on ? "1" : "0") + data.substring (step + 1);
    set.setProperty (ids::data, data, &undoManager);
}

void Project::fillSteps (juce::ValueTree pattern, int channelUid, int every)
{
    if (! pattern.isValid() || every <= 0)
        return;
    const int length = juce::jlimit (1, 256, getPatternLength (pattern));
    juce::String data;
    for (int i = 0; i < length; ++i)
        data << (i % every == 0 ? '1' : '0');
    getStepSet (pattern, channelUid, true).setProperty (ids::data, data, &undoManager);
}

void Project::shiftSteps (juce::ValueTree pattern, int channelUid, int delta)
{
    auto set = getStepSet (pattern, channelUid, false);
    const int length = juce::jlimit (1, 256, getPatternLength (pattern));
    if (! set.isValid() || delta % length == 0)
        return;
    auto rotate = [length, delta] (juce::StringArray values, const juce::String& filler)
    {
        while (values.size() < length) values.add (filler);
        values.removeRange (length, values.size() - length);
        juce::StringArray out;
        for (int i = 0; i < length; ++i)
            out.add (values[((i - delta) % length + length) % length]);
        return out;
    };
    juce::StringArray bits;
    const auto data = set[ids::data].toString();
    for (int i = 0; i < data.length(); ++i) bits.add (juce::String::charToString (data[i]));
    set.setProperty (ids::data, rotate (bits, "0").joinIntoString (""), &undoManager);
    for (auto which : { ids::stepVel, ids::stepPitch, ids::stepShift })
        if (set.hasProperty (which))
            set.setProperty (which, rotate (juce::StringArray::fromTokens (set[which].toString(), ",", ""),
                                            juce::String (stepValueDefault (which))).joinIntoString (","), &undoManager);
}

void Project::randomizeSteps (juce::ValueTree pattern, int channelUid, juce::Random& random)
{
    if (! pattern.isValid())
        return;
    const int length = juce::jlimit (1, 256, getPatternLength (pattern));
    juce::String data;
    for (int i = 0; i < length; ++i)
    {
        // Más probable en los tiempos fuertes: suena a ritmo, no a ruido
        const float chance = i % 4 == 0 ? 0.55f : i % 2 == 0 ? 0.3f : 0.15f;
        data << (random.nextFloat() < chance ? '1' : '0');
    }
    getStepSet (pattern, channelUid, true).setProperty (ids::data, data, &undoManager);
}

void Project::clearSteps (juce::ValueTree pattern, int channelUid)
{
    auto set = getStepSet (pattern, channelUid, false);
    if (set.isValid())
        pattern.removeChild (set, &undoManager);
}

juce::ValueTree Project::cloneChannel (int uid)
{
    auto original = findChannel (uid);
    if (! original.isValid())
        return {};
    auto copy = original.createCopy();
    copy.setProperty (ids::uid, newUid(), nullptr);
    copy.setProperty (ids::name, (original[ids::name].toString() + " 2").substring (0, 40), nullptr);
    copy.removeProperty (ids::layers, nullptr);
    channels().addChild (copy, channels().indexOf (original) + 1, &undoManager);
    return copy;
}

void Project::clearPattern (juce::ValueTree pattern)
{
    for (int i = pattern.getNumChildren(); --i >= 0;)
        pattern.removeChild (i, &undoManager);
}

void Project::loadExampleBeat (juce::ValueTree pattern)
{
    clearPattern (pattern);
    pattern.setProperty (ids::length, 16, &undoManager);

    auto setSteps = [&] (const juce::ValueTree& ch, std::initializer_list<int> steps)
    {
        if (ch.isValid())
            for (int s : steps)
                setStep (pattern, (int) ch[ids::uid], s, true);
    };

    setSteps (findChannelByBuiltin ("builtin:kick"),  { 0, 6, 8, 11 });
    setSteps (findChannelByBuiltin ("builtin:snare"), { 4, 12 });
    setSteps (findChannelByBuiltin ("builtin:hihat"), { 0, 2, 4, 6, 8, 10, 12, 14, 15 });
    setSteps (findChannelByBuiltin ("builtin:clap"),  { 12 });

    // Una línea de 808 en Do menor que acompaña al bombo
    auto bass = findChannelByType (ChannelType::bass808);
    if (bass.isValid())
    {
        const int uid = bass[ids::uid];
        addNote (pattern, uid, 0.0, 6.0, 36);
        addNote (pattern, uid, 6.0, 2.0, 36);
        addNote (pattern, uid, 8.0, 3.0, 39);
        addNote (pattern, uid, 11.0, 5.0, 34);
    }
}

juce::ValueTree Project::addNote (juce::ValueTree pattern, int channelUid, double start,
                                  double length, int pitch, float velocity)
{
    juce::ValueTree n (ids::NOTE);
    n.setProperty (ids::channel, channelUid, nullptr);
    n.setProperty (ids::start, start, nullptr);
    n.setProperty (ids::length, length, nullptr);
    n.setProperty (ids::pitch, juce::jlimit (0, 127, pitch), nullptr);
    n.setProperty (ids::velocity, velocity, nullptr);
    pattern.appendChild (n, &undoManager);
    return n;
}

bool Project::patternHasNotes (const juce::ValueTree& pattern, int channelUid)
{
    for (auto c : pattern)
        if (c.hasType (ids::NOTE) && (int) c[ids::channel] == channelUid)
            return true;
    return false;
}

// ----------------------------------------------------------------------------
//  Playlist
// ----------------------------------------------------------------------------
juce::ValueTree Project::addClip (const juce::String& kind, int ref, int track,
                                  double start, double length, double offset)
{
    juce::ValueTree c (ids::CLIP);
    c.setProperty (ids::uid, newUid(), nullptr);
    c.setProperty (ids::kind, kind, nullptr);
    c.setProperty (ids::ref, ref, nullptr);
    c.setProperty (ids::track, juce::jlimit (0, numPlaylistTracks - 1, track), nullptr);
    c.setProperty (ids::start, juce::jmax (0.0, start), nullptr);
    c.setProperty (ids::length, juce::jmax (1.0, length), nullptr);
    c.setProperty (ids::offset, offset, nullptr);
    playlist().appendChild (c, &undoManager);
    return c;
}

double Project::getSongLengthSteps()
{
    double end = 0.0;
    for (auto c : playlist())
        end = juce::jmax (end, (double) c[ids::start] + (double) c[ids::length]);

    // Redondeamos al compás siguiente
    const double bar = getStepsPerBar();
    return juce::jmax (bar, std::ceil (end / bar) * bar);
}

int Project::stepsPerBarOf (const juce::ValueTree& s)
{
    const int num = juce::jlimit (2, 7, (int) s.getProperty (ids::timeSigNum, 4));
    const int den = (int) s.getProperty (ids::timeSigDen, 4) == 8 ? 8 : 4;
    return num * 16 / den;
}

// ----------------------------------------------------------------------------
//  Mezclador y automatización
// ----------------------------------------------------------------------------
juce::ValueTree Project::getMixerTrack (int index)
{
    return mixer().getChild (index);
}

juce::ValueTree Project::addAutomationLane (const AutomationTarget& target)
{
    juce::ValueTree lane (ids::LANE);
    lane.setProperty (ids::uid, newUid(), nullptr);
    lane.setProperty (ids::target, target.toString(), nullptr);
    lane.setProperty (ids::name, describeTarget (target), nullptr);

    // Empieza con dos puntos al valor actual del parámetro
    float current = 0.8f;
    juce::ValueTree owner = target.kind == AutomationTarget::Kind::mixer ? getMixerTrack (target.index)
                          : target.kind == AutomationTarget::Kind::project ? state
                                                                           : findChannel (target.index);
    if (owner.isValid())
        current = (float) owner.getProperty (AutomationTarget::paramId (target.param), current);

    const float norm = AutomationTarget::toNormalised (target.param, current);
    for (double t : { 0.0, getSongLengthSteps() })
    {
        juce::ValueTree p (ids::POINT);
        p.setProperty (ids::time, t, nullptr);
        p.setProperty (ids::value, norm, nullptr);
        lane.appendChild (p, nullptr);
    }

    automation().appendChild (lane, &undoManager);
    state.setProperty (ids::selectedLane, lane[ids::uid], nullptr);
    return lane;
}

juce::String Project::describeTarget (const AutomationTarget& t)
{
    juce::String owner;
    if (t.kind == AutomationTarget::Kind::project)
    {
        owner = juce::String::fromUTF8 ("Canción");
    }
    else if (t.kind == AutomationTarget::Kind::mixer)
    {
        auto track = getMixerTrack (t.index);
        owner = t.index == 0 ? juce::String ("Master") : "Pista " + juce::String (t.index) + " (" + track[ids::name].toString() + ")";
    }
    else
    {
        owner = "Canal " + findChannel (t.index)[ids::name].toString();
    }
    if (AutomationTarget::isMacro (t.param))
    {
        // Las ruedas del Patcher llevan el nombre que les hayas puesto
        auto o = t.kind == AutomationTarget::Kind::mixer ? getMixerTrack (t.index) : findChannel (t.index);
        const auto name = o.getChildWithName (ids::PATCH)[patch::macroNameId (AutomationTarget::macroIndex (t.param))].toString();
        if (name.isNotEmpty())
            return owner + juce::String::fromUTF8 (" · ") + name;
    }
    return owner + juce::String::fromUTF8 (" · ") + AutomationTarget::paramName (t.param);
}

// ----------------------------------------------------------------------------
//  Versiones de la canción (arreglos)
// ----------------------------------------------------------------------------
juce::String Project::getArrangementName()
{
    const auto name = playlist()[ids::arrangement].toString();
    return name.isNotEmpty() ? name : juce::String::fromUTF8 ("Principal");
}

juce::StringArray Project::getArrangementNames()
{
    juce::StringArray names { getArrangementName() };
    for (auto a : state.getChildWithName (ids::ARRANGEMENTS))
        names.addIfNotAlreadyThere (a[ids::name].toString());
    return names;
}

void Project::switchArrangement (const juce::String& name)
{
    auto arrs = state.getOrCreateChildWithName (ids::ARRANGEMENTS, &undoManager);
    auto target = arrs.getChildWithProperty (ids::name, name);
    if (! target.isValid() || name == getArrangementName())
        return;
    // Guarda la versión actual con sus bloques
    juce::ValueTree saved (ids::ARRANGEMENT);
    saved.setProperty (ids::name, getArrangementName(), nullptr);
    auto pl = playlist();
    for (auto c : pl)
        saved.appendChild (c.createCopy(), nullptr);
    arrs.removeChild (target, &undoManager);
    arrs.appendChild (saved, &undoManager);
    // y pone la elegida
    pl.removeAllChildren (&undoManager);
    for (auto c : target)
        pl.appendChild (c.createCopy(), &undoManager);
    pl.setProperty (ids::arrangement, name, &undoManager);
}

void Project::addArrangement (const juce::String& name, bool copyCurrent)
{
    auto clean = name.trim().substring (0, 30);
    if (clean.isEmpty() || getArrangementNames().contains (clean))
        return;
    auto arrs = state.getOrCreateChildWithName (ids::ARRANGEMENTS, &undoManager);
    juce::ValueTree a (ids::ARRANGEMENT);
    a.setProperty (ids::name, clean, nullptr);
    if (copyCurrent)
        for (auto c : playlist())
            a.appendChild (c.createCopy(), nullptr);
    arrs.appendChild (a, &undoManager);
    switchArrangement (clean);
}

void Project::renameArrangement (const juce::String& newName)
{
    auto clean = newName.trim().substring (0, 30);
    if (clean.isEmpty() || getArrangementNames().contains (clean))
        return;
    playlist().setProperty (ids::arrangement, clean, &undoManager);
}

void Project::deleteArrangement (const juce::String& name)
{
    auto arrs = state.getChildWithName (ids::ARRANGEMENTS);
    auto a = arrs.getChildWithProperty (ids::name, name);
    if (a.isValid() && name != getArrangementName())
        arrs.removeChild (a, &undoManager);
}
}
