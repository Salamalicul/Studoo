#include "Patch.h"
#include "Ids.h"
#include <set>
#include <map>
#include <functional>

namespace studoo::patch
{
namespace
{
    using S = Style;
    using C = Category;

    std::vector<KindDef> makeKinds()
    {
        std::vector<KindDef> k;
        auto add = [&k] (KindDef d) { k.push_back (std::move (d)); };

        // --- Entradas y salida -------------------------------------------------------------
        add ({ "notes", "Notas (entrada)", "Las notas que tocas o escribes en el piano roll entran por aquí. "
                                           "Únela a un instrumento (sinte, 808...) o a una caja de notas.",
               C::io, 0, 0, false, true, false, false, {} });
        add ({ "audioIn", "Sonido de la pista (entrada)", "En el patcher de efectos de una pista, el sonido de la pista entra por aquí. "
                                                          "En un canal de instrumento no suena nada.",
               C::io, 0, 1, false, false, false, false, {} });
        add ({ "out", "Salida", "Lo que llega aquí es lo que se oye. Puedes tener varias cajas de salida.",
               C::io, 1, 0, false, false, false, false,
               { { "Volumen", -48.0f, 6.0f, 0.0f, S::linear, "", "dB" } } });

        // --- Notas (MIDI) -------------------------------------------------------------------
        add ({ "transpose", "Transponer", "Sube o baja todas las notas que pasan (12 = una octava).",
               C::notes, 0, 0, true, true, false, false,
               { { "Semitonos", -24.0f, 24.0f, 12.0f, S::integer, "", "st" } } });
        add ({ "chord", "Acorde", "Cada nota que entra sale convertida en un acorde entero.",
               C::notes, 0, 0, true, true, false, false,
               { { "Tipo", 0.0f, 7.0f, 0.0f, S::choice, "Mayor|Menor|Quinta (power)|Séptima|Menor 7|Sus4|Octavas|Novena", "" },
                 { "Forma", 0.0f, 1.0f, 0.0f, S::choice, "Junto|Abierto", "" } } });
        add ({ "arp", "Arpegiador", "Las notas que mantienes suenan una detrás de otra, al ritmo de la canción.",
               C::notes, 0, 0, true, true, false, false,
               { { "Ritmo", 0.0f, 4.0f, 3.0f, S::choice, "1/4|1/8|1/8 tresillo|1/16|1/32", "" },
                 { "Dirección", 0.0f, 4.0f, 0.0f, S::choice, "Arriba|Abajo|Arriba y abajo|Al azar|Como las tocas", "" },
                 { "Octavas", 1.0f, 4.0f, 1.0f, S::integer, "", "" },
                 { "Duración", 0.05f, 1.0f, 0.5f, S::linear, "", "%" } } });
        add ({ "split", "Zona del teclado", "Solo deja pasar las notas entre \"Desde\" y \"Hasta\". "
                                            "Con dos zonas puedes tener un instrumento abajo y otro arriba.",
               C::notes, 0, 0, true, true, false, false,
               { { "Desde", 0.0f, 127.0f, 0.0f, S::note, "", "" },
                 { "Hasta", 0.0f, 127.0f, 59.0f, S::note, "", "" } } });
        add ({ "velocity", "Fuerza de las notas", "Cambia la fuerza (velocity) de las notas. \"Humanizar\" la varía un poco "
                                                  "en cada nota, como un músico de verdad.",
               C::notes, 0, 0, true, true, false, false,
               { { "Fuerza", 0.0f, 2.0f, 1.0f, S::linear, "", "%" },
                 { "Humanizar", 0.0f, 1.0f, 0.0f, S::linear, "", "%" } } });

        // --- Instrumentos -------------------------------------------------------------------
        add ({ "synth", "Sinte", "Un sintetizador completo. Necesita notas: únele un cable de notas.",
               C::sound, 0, 1, true, false, false, false,
               { { "Onda", 0.0f, 8.0f, 0.0f, S::choice, "Sierra|Cuadrada|Seno|Triángulo|FM|Tabla de ondas|Supersaw|3 osciladores|Cuerda pulsada", "" },
                 { "Filtro", 40.0f, 18000.0f, 5000.0f, S::log, "", "Hz" },
                 { "Resonancia", 0.0f, 1.0f, 0.2f, S::linear, "", "%" },
                 { "Ataque", 0.001f, 4.0f, 0.005f, S::log, "", "s" },
                 { "Caída", 0.01f, 4.0f, 0.3f, S::log, "", "s" },
                 { "Sostenido", 0.0f, 1.0f, 0.6f, S::linear, "", "%" },
                 { "Relajación", 0.005f, 6.0f, 0.3f, S::log, "", "s" },
                 { "Desafinar", 0.0f, 50.0f, 8.0f, S::linear, "", "" },
                 { "Timbre", 0.0f, 1.0f, 0.5f, S::linear, "", "%" },
                 { "Volumen", 0.0f, 1.5f, 0.8f, S::linear, "", "%" } } });
        add ({ "bass808", "808", "El bajo 808, con su caída de tono y su distorsión.",
               C::sound, 0, 1, true, false, false, false,
               { { "Caída", 0.1f, 4.0f, 1.5f, S::log, "", "s" },
                 { "Glide", 0.0f, 0.5f, 0.08f, S::linear, "", "s" },
                 { "Distorsión", 0.0f, 1.0f, 0.3f, S::linear, "", "%" },
                 { "Volumen", 0.0f, 1.5f, 0.8f, S::linear, "", "%" } } });
        add ({ "noise", "Ruido", "Un soplido (ruido) que suena con cada nota. Con un filtro hace viento, olas, platos...",
               C::sound, 0, 1, true, false, false, false,
               { { "Color", 0.0f, 2.0f, 0.0f, S::choice, "Blanco|Rosa|Grave", "" },
                 { "Ataque", 0.001f, 2.0f, 0.005f, S::log, "", "s" },
                 { "Caída", 0.01f, 4.0f, 0.4f, S::log, "", "s" },
                 { "Volumen", 0.0f, 1.5f, 0.6f, S::linear, "", "%" } } });

        // --- Efectos ------------------------------------------------------------------------
        add ({ "filter", "Filtro", "Quita graves o agudos. Mueve el \"Corte\" con un LFO o una envolvente y el sonido cobra vida.",
               C::effect, 1, 1, false, false, false, false,
               { { "Tipo", 0.0f, 2.0f, 0.0f, S::choice, "Paso bajo (quita agudos)|Paso alto (quita graves)|Paso banda (solo medios)", "" },
                 { "Corte", 20.0f, 20000.0f, 2000.0f, S::log, "", "Hz" },
                 { "Resonancia", 0.0f, 1.0f, 0.3f, S::linear, "", "%" } } });
        add ({ "drive", "Distorsión", "Ensucia y calienta el sonido.",
               C::effect, 1, 1, false, false, false, false,
               { { "Fuerza", 0.0f, 1.0f, 0.5f, S::linear, "", "%" },
                 { "Tono", 500.0f, 20000.0f, 8000.0f, S::log, "", "Hz" },
                 { "Mezcla", 0.0f, 1.0f, 1.0f, S::linear, "", "%" } } });
        add ({ "delay", "Eco", "Repite el sonido al ritmo de la canción.",
               C::effect, 1, 1, false, false, false, false,
               { { "Tiempo", 0.0f, 5.0f, 2.0f, S::choice, "1/16|1/8|1/8 con puntillo|1/4|1/2|1 compás", "" },
                 { "Repeticiones", 0.0f, 0.95f, 0.4f, S::linear, "", "%" },
                 { "Ping-pong", 0.0f, 1.0f, 0.0f, S::choice, "No|Sí (izquierda y derecha)", "" },
                 { "Mezcla", 0.0f, 1.0f, 0.35f, S::linear, "", "%" } } });
        add ({ "reverb", "Reverb", "Pone el sonido en una sala.",
               C::effect, 1, 1, false, false, false, false,
               { { "Tamaño", 0.0f, 1.0f, 0.6f, S::linear, "", "%" },
                 { "Amortiguar", 0.0f, 1.0f, 0.4f, S::linear, "", "%" },
                 { "Ancho", 0.0f, 1.0f, 1.0f, S::linear, "", "%" },
                 { "Mezcla", 0.0f, 1.0f, 0.3f, S::linear, "", "%" } } });
        add ({ "chorus", "Chorus", "Duplica el sonido un poco desafinado: más ancho y brillante.",
               C::effect, 1, 1, false, false, false, false,
               { { "Velocidad", 0.05f, 5.0f, 0.8f, S::log, "", "Hz" },
                 { "Profundidad", 0.0f, 1.0f, 0.4f, S::linear, "", "%" },
                 { "Mezcla", 0.0f, 1.0f, 0.5f, S::linear, "", "%" } } });
        add ({ "crusher", "Bitcrusher", "Sonido de consola antigua: menos bits y menos detalle.",
               C::effect, 1, 1, false, false, false, false,
               { { "Bits", 2.0f, 16.0f, 8.0f, S::integer, "", "" },
                 { "Reducir", 1.0f, 32.0f, 4.0f, S::integer, "", "x" },
                 { "Mezcla", 0.0f, 1.0f, 1.0f, S::linear, "", "%" } } });
        add ({ "gain", "Volumen y panorama", "Sube, baja o mueve a un lado el sonido. Con un LFO hace trémolo o autopan.",
               C::effect, 1, 1, false, false, false, false,
               { { "Volumen", -48.0f, 12.0f, 0.0f, S::linear, "", "dB" },
                 { "Panorama", -1.0f, 1.0f, 0.0f, S::linear, "", "" } } });
        add ({ "comp", "Compresor", "Iguala el volumen: lo fuerte baja y todo suena más compacto.",
               C::effect, 1, 1, false, false, false, false,
               { { "Umbral", -60.0f, 0.0f, -18.0f, S::linear, "", "dB" },
                 { "Ratio", 1.0f, 20.0f, 4.0f, S::log, "", ":1" },
                 { "Ataque", 0.1f, 100.0f, 5.0f, S::log, "", "ms" },
                 { "Relajación", 10.0f, 1000.0f, 120.0f, S::log, "", "ms" },
                 { "Ganancia", 0.0f, 24.0f, 4.0f, S::linear, "", "dB" } } });
        add ({ "width", "Ancho estéreo", "Más ancho (más de 100%) o más estrecho (0% = mono).",
               C::effect, 1, 1, false, false, false, false,
               { { "Ancho", 0.0f, 2.0f, 1.5f, S::linear, "", "%" } } });
        add ({ "ring", "Modulador en anillo", "Multiplica el sonido por un tono: sonidos metálicos y de robot.",
               C::effect, 1, 1, false, false, false, false,
               { { "Frecuencia", 20.0f, 4000.0f, 300.0f, S::log, "", "Hz" },
                 { "Mezcla", 0.0f, 1.0f, 0.5f, S::linear, "", "%" } } });

        // --- Mezclar ------------------------------------------------------------------------
        add ({ "mixer", "Mezclador (4 entradas)", "Junta hasta 4 sonidos, cada uno con su volumen.",
               C::mix, 4, 1, false, false, false, false,
               { { "Nivel 1", 0.0f, 1.5f, 1.0f, S::linear, "", "%" },
                 { "Nivel 2", 0.0f, 1.5f, 1.0f, S::linear, "", "%" },
                 { "Nivel 3", 0.0f, 1.5f, 1.0f, S::linear, "", "%" },
                 { "Nivel 4", 0.0f, 1.5f, 1.0f, S::linear, "", "%" } } });
        add ({ "xfade", "Mezcla A/B", "Pasa de un sonido (A) a otro (B). Con una rueda de la superficie haces transiciones.",
               C::mix, 2, 1, false, false, false, false,
               { { "A / B", 0.0f, 1.0f, 0.5f, S::linear, "", "%" } } });

        // --- Control ------------------------------------------------------------------------
        add ({ "lfo", "LFO", "Una onda lenta que mueve otras ruedas: une su salida amarilla a la entrada de control de otra caja.",
               C::control, 0, 0, true, false, true, true,
               { { "Forma", 0.0f, 4.0f, 0.0f, S::choice, "Seno|Triángulo|Sierra|Cuadrada|Al azar", "" },
                 { "Velocidad", 0.05f, 20.0f, 2.0f, S::log, "", "Hz" },
                 { "Sincronizar", 0.0f, 7.0f, 0.0f, S::choice, "Libre (usa Velocidad)|1/16|1/8|1/4|1/2|1 compás|2 compases|4 compases", "" },
                 { "Reiniciar", 0.0f, 1.0f, 0.0f, S::choice, "No|Con cada nota", "" } } });
        add ({ "env", "Envolvente", "Con cada nota sube y baja (ataque, caída, sostenido, relajación) y mueve otras ruedas.",
               C::control, 0, 0, true, false, true, false,
               { { "Ataque", 0.001f, 4.0f, 0.01f, S::log, "", "s" },
                 { "Caída", 0.01f, 4.0f, 0.4f, S::log, "", "s" },
                 { "Sostenido", 0.0f, 1.0f, 0.3f, S::linear, "", "%" },
                 { "Relajación", 0.005f, 6.0f, 0.3f, S::log, "", "s" } } });
        add ({ "follower", "Seguidor de volumen", "Cuanto más fuerte suena lo que le llega, más mueve otras ruedas (sidechain, auto-wah...).",
               C::control, 1, 0, false, false, true, false,
               { { "Sensibilidad", 0.1f, 8.0f, 1.5f, S::log, "", "x" },
                 { "Ataque", 0.1f, 200.0f, 5.0f, S::log, "", "ms" },
                 { "Relajación", 5.0f, 2000.0f, 150.0f, S::log, "", "ms" } } });
        add ({ "macro", "Rueda de la superficie", "Lleva una de las 8 ruedas de la superficie (las que ves en el canal y puedes automatizar) a otras cajas.",
               C::control, 0, 0, false, false, true, false,
               { { "Rueda", 0.0f, 7.0f, 0.0f, S::choice, "Rueda 1|Rueda 2|Rueda 3|Rueda 4|Rueda 5|Rueda 6|Rueda 7|Rueda 8", "" } } });
        add ({ "notedata", "Datos de la nota", "Convierte cada nota en un control: su fuerza, su altura o un valor al azar.",
               C::control, 0, 0, true, false, true, false,
               { { "Qué", 0.0f, 2.0f, 0.0f, S::choice, "Fuerza (velocity)|Altura (grave o agudo)|Al azar en cada nota", "" } } });
        add ({ "steps", "Secuencia de pasos", "8 pasos que se repiten al ritmo: cada uno pone la rueda a una altura. Ideal para puertas rítmicas.",
               C::control, 0, 0, false, false, true, false,
               { { "Paso 1", 0.0f, 1.0f, 1.0f, S::linear, "", "%" },
                 { "Paso 2", 0.0f, 1.0f, 0.2f, S::linear, "", "%" },
                 { "Paso 3", 0.0f, 1.0f, 0.7f, S::linear, "", "%" },
                 { "Paso 4", 0.0f, 1.0f, 0.2f, S::linear, "", "%" },
                 { "Paso 5", 0.0f, 1.0f, 1.0f, S::linear, "", "%" },
                 { "Paso 6", 0.0f, 1.0f, 0.4f, S::linear, "", "%" },
                 { "Paso 7", 0.0f, 1.0f, 0.8f, S::linear, "", "%" },
                 { "Paso 8", 0.0f, 1.0f, 0.0f, S::linear, "", "%" },
                 { "Ritmo", 0.0f, 3.0f, 0.0f, S::choice, "1/16|1/8|1/4|1/2", "" },
                 { "Suavizar", 0.0f, 1.0f, 0.1f, S::linear, "", "%" } } });
        return k;
    }

    template <int N>
    std::array<juce::Identifier, N> makeIds (const char* prefix, int first)
    {
        std::array<juce::Identifier, N> a;
        for (int i = 0; i < N; ++i)
            a[(size_t) i] = juce::Identifier (juce::String (prefix) + juce::String (i + first));
        return a;
    }
}

const std::vector<KindDef>& kinds()
{
    static const std::vector<KindDef> k = makeKinds();
    return k;
}

int kindIndex (const juce::String& id)
{
    const auto& k = kinds();
    for (size_t i = 0; i < k.size(); ++i)
        if (id == k[i].id)
            return (int) i;
    return -1;
}

const KindDef* kindDef (int index)
{
    return juce::isPositiveAndBelow (index, (int) kinds().size()) ? &kinds()[(size_t) index] : nullptr;
}

juce::String categoryName (Category c)
{
    switch (c)
    {
        case Category::io:      return juce::String::fromUTF8 ("Entradas y salida");
        case Category::notes:   return juce::String::fromUTF8 ("Notas (cambian lo que tocas)");
        case Category::sound:   return juce::String::fromUTF8 ("Instrumentos");
        case Category::effect:  return juce::String::fromUTF8 ("Efectos");
        case Category::mix:     return juce::String::fromUTF8 ("Mezclar");
        case Category::control: return juce::String::fromUTF8 ("Control (mueven ruedas)");
    }
    return {};
}

PortType outputType (const KindDef& k, int port)
{
    if (port < 0) return PortType::none;
    if (port < k.audioOuts) return PortType::audio;
    port -= k.audioOuts;
    if (k.midiOut)
    {
        if (port == 0) return PortType::midi;
        --port;
    }
    if (k.controlOut && port == 0) return PortType::control;
    return PortType::none;
}

PortType inputType (const KindDef& k, int port)
{
    if (port >= modBase)
        return port - modBase < (int) k.params.size() ? PortType::control : PortType::none;
    if (port < 0) return PortType::none;
    if (port < k.audioIns) return PortType::audio;
    if (k.midiIn && port == k.audioIns) return PortType::midi;
    return PortType::none;
}

float toNorm (const ParamDef& p, float v)
{
    v = clampParam (p, v);
    if (p.max <= p.min) return 0.0f;
    if (p.style == Style::log && p.min > 0.0f)
        return std::log (v / p.min) / std::log (p.max / p.min);
    return (v - p.min) / (p.max - p.min);
}

float fromNorm (const ParamDef& p, float n)
{
    n = juce::jlimit (0.0f, 1.0f, std::isfinite (n) ? n : 0.0f);
    float v = p.style == Style::log && p.min > 0.0f ? p.min * std::pow (p.max / p.min, n)
                                                    : p.min + n * (p.max - p.min);
    if (p.style == Style::integer || p.style == Style::choice || p.style == Style::note)
        v = std::round (v);
    return juce::jlimit (p.min, p.max, v);
}

float clampParam (const ParamDef& p, float v)
{
    if (! std::isfinite (v)) v = p.def;
    v = juce::jlimit (p.min, p.max, v);
    if (p.style == Style::integer || p.style == Style::choice || p.style == Style::note)
        v = std::round (v);
    return v;
}

juce::StringArray choicesOf (const ParamDef& p)
{
    return juce::StringArray::fromTokens (juce::String::fromUTF8 (p.choices), "|", "");
}

juce::String formatParam (const ParamDef& p, float v)
{
    v = clampParam (p, v);
    const juce::String unit = juce::String::fromUTF8 (p.unit);
    switch (p.style)
    {
        case Style::choice:
        {
            const auto c = choicesOf (p);
            return c[(int) v];
        }
        case Style::note:
        {
            static const char* names[] = { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
            const int n = (int) v;
            return juce::String (names[n % 12]) + juce::String (n / 12 - 1);
        }
        case Style::integer:
            return (unit == "st" && v > 0 ? "+" : "") + juce::String ((int) v) + (unit.isEmpty() ? "" : " " + unit);
        default: break;
    }
    if (unit == "%")  return juce::String ((int) std::round (v * 100.0f)) + "%";
    if (unit == "Hz") return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (v, v < 10.0f ? 2 : 0) + " Hz";
    if (unit == "s")  return v < 1.0f ? juce::String ((int) std::round (v * 1000.0f)) + " ms" : juce::String (v, 2) + " s";
    if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == "ms") return juce::String (v, v < 10.0f ? 1 : 0) + " ms";
    if (unit.isEmpty()) return juce::String (v, 2);
    return juce::String (v, 1) + (unit.startsWith (":") ? unit : " " + unit);
}

const juce::Identifier& paramId (int index)
{
    static const auto a = makeIds<maxParams> ("p", 0);
    return a[(size_t) juce::jlimit (0, maxParams - 1, index)];
}

const juce::Identifier& macroId (int index)
{
    static const auto a = makeIds<numMacros> ("macro", 1);
    return a[(size_t) juce::jlimit (0, numMacros - 1, index)];
}

const juce::Identifier& macroNameId (int index)
{
    static const auto a = makeIds<numMacros> ("macroName", 1);
    return a[(size_t) juce::jlimit (0, numMacros - 1, index)];
}

float defaultAmount (PortType t)
{
    return t == PortType::control ? 0.5f : 1.0f;
}

// ============================================================================
void sanitize (juce::ValueTree patch)
{
    if (! patch.isValid())
        return;

    std::map<int, int> nodeKinds;   // nid -> tipo
    int nodes = 0;
    for (int i = 0; i < patch.getNumChildren(); ++i)
    {
        auto c = patch.getChild (i);
        if (! c.hasType (ids::PNODE))
            continue;
        const int kind = kindIndex (c[ids::kind].toString());
        const int nid = c[ids::nid];
        if (kind < 0 || nid <= 0 || nid > 9999 || nodeKinds.count (nid) > 0 || nodes >= maxNodes)
        {
            patch.removeChild (i--, nullptr);
            continue;
        }
        ++nodes;
        nodeKinds[nid] = kind;
        c.removeAllChildren (nullptr);
        for (auto id : { ids::px, ids::py })
        {
            const float v = c[id];
            c.setProperty (id, juce::jlimit (-5000.0f, 5000.0f, std::isfinite (v) ? v : 0.0f), nullptr);
        }
        const auto& def = kinds()[(size_t) kind];
        for (int p = 0; p < maxParams; ++p)
        {
            if (p >= (int) def.params.size())
                c.removeProperty (paramId (p), nullptr);
            else if (c.hasProperty (paramId (p)))
            {
                const float v = c[paramId (p)];
                const float fixed = clampParam (def.params[(size_t) p], v);
                if (! juce::approximatelyEqual (v, fixed) || ! std::isfinite (v))
                    c.setProperty (paramId (p), fixed, nullptr);
            }
        }
    }

    std::set<juce::String> seenCables;
    int cables = 0;
    for (int i = 0; i < patch.getNumChildren(); ++i)
    {
        auto c = patch.getChild (i);
        if (c.hasType (ids::PNODE))
            continue;
        bool ok = c.hasType (ids::CABLE) && cables < maxCables;
        const int src = c[ids::src], dst = c[ids::dst], sp = c[ids::srcPort], dp = c[ids::dstPort];
        PortType type = PortType::none;
        if (ok)
        {
            auto s = nodeKinds.find (src);
            auto d = nodeKinds.find (dst);
            ok = s != nodeKinds.end() && d != nodeKinds.end() && src != dst;
            if (ok)
            {
                type = outputType (kinds()[(size_t) s->second], sp);
                ok = type != PortType::none && type == inputType (kinds()[(size_t) d->second], dp);
            }
        }
        const juce::String key = juce::String (src) + "." + juce::String (sp) + ">" + juce::String (dst) + "." + juce::String (dp);
        if (ok)
            ok = seenCables.insert (key).second;
        if (! ok)
        {
            patch.removeChild (i--, nullptr);
            continue;
        }
        ++cables;
        c.removeAllChildren (nullptr);
        float a = c.hasProperty (ids::amount) ? (float) c[ids::amount] : defaultAmount (type);
        if (! std::isfinite (a)) a = defaultAmount (type);
        a = type == PortType::control ? juce::jlimit (-1.0f, 1.0f, a) : type == PortType::audio ? juce::jlimit (0.0f, 2.0f, a) : 1.0f;
        if (! juce::approximatelyEqual (a, (float) c[ids::amount]) || ! c.hasProperty (ids::amount))
            c.setProperty (ids::amount, a, nullptr);
    }

    for (int m = 0; m < numMacros; ++m)
        if (patch.hasProperty (macroNameId (m)))
        {
            const auto name = patch[macroNameId (m)].toString();
            if (name.length() > 24)
                patch.setProperty (macroNameId (m), name.substring (0, 24), nullptr);
        }
}

juce::String structureKey (const juce::ValueTree& patch)
{
    juce::String key;
    for (const auto& c : patch)
    {
        if (c.hasType (ids::PNODE))
            key << "n" << (int) c[ids::nid] << ":" << c[ids::kind].toString() << ";";
        else if (c.hasType (ids::CABLE))
            key << "c" << (int) c[ids::src] << "." << (int) c[ids::srcPort] << ">" << (int) c[ids::dst] << "." << (int) c[ids::dstPort] << ";";
    }
    return key;
}

bool wouldCreateCycle (const juce::ValueTree& patch, int fromNode, int toNode)
{
    if (fromNode == toNode)
        return true;
    // ¿Se puede llegar desde 'toNode' hasta 'fromNode' siguiendo cables?
    std::set<int> visited;
    std::vector<int> stack { toNode };
    while (! stack.empty())
    {
        const int n = stack.back();
        stack.pop_back();
        if (n == fromNode)
            return true;
        if (! visited.insert (n).second)
            continue;
        for (const auto& c : patch)
            if (c.hasType (ids::CABLE) && (int) c[ids::src] == n)
                stack.push_back ((int) c[ids::dst]);
    }
    return false;
}

juce::ValueTree findNode (const juce::ValueTree& patch, int nid)
{
    for (const auto& c : patch)
        if (c.hasType (ids::PNODE) && (int) c[ids::nid] == nid)
            return c;
    return {};
}

juce::ValueTree addNode (juce::ValueTree patch, const juce::String& kindId, float x, float y, juce::UndoManager* um)
{
    const int kind = kindIndex (kindId);
    if (kind < 0 || ! patch.isValid())
        return {};
    int nodes = 0, maxId = 0;
    for (const auto& c : patch)
        if (c.hasType (ids::PNODE))
        {
            ++nodes;
            maxId = juce::jmax (maxId, (int) c[ids::nid]);
        }
    if (nodes >= maxNodes || maxId >= 9999)
        return {};

    juce::ValueTree n (ids::PNODE);
    n.setProperty (ids::nid, maxId + 1, nullptr);
    n.setProperty (ids::kind, kindId, nullptr);
    n.setProperty (ids::px, x, nullptr);
    n.setProperty (ids::py, y, nullptr);
    const auto& def = kinds()[(size_t) kind];
    for (size_t p = 0; p < def.params.size(); ++p)
        n.setProperty (paramId ((int) p), def.params[p].def, nullptr);
    patch.appendChild (n, um);
    return n;
}

juce::ValueTree connect (juce::ValueTree patch, int src, int srcPort, int dst, int dstPort, juce::UndoManager* um)
{
    auto s = findNode (patch, src), d = findNode (patch, dst);
    if (! s.isValid() || ! d.isValid() || src == dst)
        return {};
    const auto* sk = kindDef (kindIndex (s[ids::kind].toString()));
    const auto* dk = kindDef (kindIndex (d[ids::kind].toString()));
    if (sk == nullptr || dk == nullptr)
        return {};
    const auto type = outputType (*sk, srcPort);
    if (type == PortType::none || type != inputType (*dk, dstPort))
        return {};
    int cables = 0;
    for (const auto& c : patch)
        if (c.hasType (ids::CABLE))
        {
            ++cables;
            if ((int) c[ids::src] == src && (int) c[ids::srcPort] == srcPort && (int) c[ids::dst] == dst && (int) c[ids::dstPort] == dstPort)
                return {};
        }
    if (cables >= maxCables || wouldCreateCycle (patch, src, dst))
        return {};

    juce::ValueTree c (ids::CABLE);
    c.setProperty (ids::src, src, nullptr);
    c.setProperty (ids::srcPort, srcPort, nullptr);
    c.setProperty (ids::dst, dst, nullptr);
    c.setProperty (ids::dstPort, dstPort, nullptr);
    c.setProperty (ids::amount, defaultAmount (type), nullptr);
    patch.appendChild (c, um);
    return c;
}

void removeNode (juce::ValueTree patch, int nid, juce::UndoManager* um)
{
    for (int i = patch.getNumChildren(); --i >= 0;)
    {
        auto c = patch.getChild (i);
        if ((c.hasType (ids::CABLE) && ((int) c[ids::src] == nid || (int) c[ids::dst] == nid))
            || (c.hasType (ids::PNODE) && (int) c[ids::nid] == nid))
            patch.removeChild (i, um);
    }
}

// ============================================================================
//  Montajes ya preparados
// ============================================================================
const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Sinte sencillo", "Notas, un sinte y la salida. Para empezar desde cero.", false },
        { "Pad que respira", "Acordes con un pad ancho; un LFO abre y cierra el filtro.", false },
        { "Arpegio de trance", "Mantén un acorde: el arpegiador lo toca solo, con eco y reverb.", false },
        { "Wobble (dubstep)", "Un LFO al ritmo mueve el filtro: wob wob wob.", false },
        { "Bajo en capas (808 + sinte)", "El 808 da los graves y un sinte una octava arriba da el ataque.", false },
        { "Teclado dividido", "Abajo un 808, arriba una guitarra pulsada. Un solo canal, dos instrumentos.", false },
        { "Puerta rítmica (trance gate)", "Un pad que se corta al ritmo con una secuencia de pasos.", false },
        { "Lo-fi casete", "Sinte suave, bitcrusher, distorsión y un filtro que tiembla un poco.", false },
        { "Viento y olas", "Ruido con un filtro que se mueve lento y mucha reverb.", false },
        { "Acordes con un dedo", "Cada tecla toca un acorde mayor entero.", false },
        { "Sinte que responde a la fuerza", "Cuanto más fuerte tocas, más se abre el filtro y más se ensucia.", false },
        { "Pasar tal cual", "El sonido de la pista entra y sale. Añade tus cajas en medio.", true },
        { "Eco en paralelo", "El sonido original más un eco sin graves al lado.", true },
        { "Graves y agudos por separado", "Divide en graves y agudos: distorsiona los graves y ensancha los agudos.", true },
        { "Trémolo y autopan", "El volumen sube y baja y el sonido va de lado a lado al ritmo.", true },
        { "Auto-wah", "Cuanto más fuerte suena, más se abre el filtro.", true },
        { "Radio antigua", "Solo medios, pocos bits y un poco de distorsión.", true },
        { "Puerta rítmica", "Corta el sonido al ritmo con una secuencia de pasos.", true },
        { "Reverb que se agacha", "Una reverb enorme que baja cuando suena el sonido y sube en los huecos.", true },
    };
    return p;
}

juce::ValueTree makePreset (int index, bool effect)
{
    juce::ValueTree patch (ids::PATCH);
    struct P { int i; float v; };
    auto node = [&patch] (const char* kind, float x, float y, std::initializer_list<P> params = {}) -> int
    {
        auto n = addNode (patch, kind, x * 0.92f, y, nullptr);   // las cajas, un poco más juntas
        for (auto& p : params)
            n.setProperty (paramId (p.i), p.v, nullptr);
        return (int) n[ids::nid];
    };
    auto cable = [&patch] (int a, int ap, int b, int bp, float amount = -100.0f)
    {
        auto c = connect (patch, a, ap, b, bp, nullptr);
        jassert (c.isValid());
        if (c.isValid() && amount > -99.0f)
            c.setProperty (ids::amount, amount, nullptr);
    };
    auto mod = [&cable] (int a, int b, int param, float amount) { cable (a, 0, b, modBase + param, amount); };
    auto macroName = [&patch] (int m, const char* name) { patch.setProperty (macroNameId (m), juce::String::fromUTF8 (name), nullptr); };

    if (index < 0 || index >= (int) presets().size())
        index = effect ? 11 : 0;

    switch (index)
    {
        case 1:
        {
            const int n = node ("notes", 20, 140), ch = node ("chord", 200, 140, { { 0, 4 } });
            const int s = node ("synth", 380, 100, { { 0, 6 }, { 1, 3000 }, { 3, 0.8f }, { 5, 0.8f }, { 6, 1.6f }, { 9, 0.5f } });
            const int f = node ("filter", 580, 100, { { 1, 900 }, { 2, 0.3f } });
            const int l = node ("lfo", 580, 300, { { 2, 6 } });
            const int c = node ("chorus", 780, 100), r = node ("reverb", 960, 100, { { 0, 0.85f }, { 3, 0.4f } });
            const int o = node ("out", 1140, 120);
            const int m1 = node ("macro", 380, 300, { { 0, 0 } }), m2 = node ("macro", 780, 300, { { 0, 1 } });
            cable (n, 0, ch, 0); cable (ch, 0, s, 0); cable (s, 0, f, 0); cable (f, 0, c, 0); cable (c, 0, r, 0); cable (r, 0, o, 0);
            mod (l, f, 1, 0.2f); mod (m1, f, 1, 0.6f); mod (m2, r, 3, 0.5f);
            macroName (0, "Brillo"); macroName (1, "Espacio");
            break;
        }
        case 2:
        {
            const int n = node ("notes", 20, 140), a = node ("arp", 200, 120, { { 0, 3 }, { 1, 0 }, { 2, 2 }, { 3, 0.5f } });
            const int s = node ("synth", 400, 100, { { 0, 6 }, { 1, 6000 }, { 3, 0.002f }, { 4, 0.25f }, { 5, 0.3f }, { 6, 0.2f }, { 9, 0.6f } });
            const int f = node ("filter", 600, 100, { { 1, 1200 }, { 2, 0.35f } });
            const int st = node ("steps", 600, 320, { { 8, 0 }, { 9, 0.3f } });
            const int d = node ("delay", 800, 100, { { 0, 2 }, { 1, 0.35f }, { 2, 1 }, { 3, 0.3f } });
            const int r = node ("reverb", 980, 100, { { 3, 0.25f } }), o = node ("out", 1160, 120);
            const int m1 = node ("macro", 400, 330, { { 0, 0 } });
            cable (n, 0, a, 0); cable (a, 0, s, 0); cable (s, 0, f, 0); cable (f, 0, d, 0); cable (d, 0, r, 0); cable (r, 0, o, 0);
            mod (st, f, 1, 0.3f); mod (m1, f, 1, 0.5f);
            macroName (0, "Brillo");
            break;
        }
        case 3:
        {
            const int n = node ("notes", 20, 140);
            const int s = node ("synth", 200, 100, { { 0, 0 }, { 1, 18000 }, { 5, 1.0f }, { 7, 15 }, { 9, 0.7f } });
            const int f = node ("filter", 400, 100, { { 1, 200 }, { 2, 0.6f } });
            const int l = node ("lfo", 400, 320, { { 2, 2 }, { 3, 1 } });
            const int d = node ("drive", 600, 100, { { 0, 0.5f } }), c = node ("comp", 780, 100), o = node ("out", 980, 120);
            const int m1 = node ("macro", 200, 330, { { 0, 0 } }), m2 = node ("macro", 600, 330, { { 0, 1 } });
            cable (n, 0, s, 0); cable (n, 0, l, 0); cable (s, 0, f, 0); cable (f, 0, d, 0); cable (d, 0, c, 0); cable (c, 0, o, 0);
            mod (l, f, 1, 0.45f); mod (m1, f, 1, 0.4f); mod (m2, d, 0, 0.5f);
            macroName (0, "Abrir filtro"); macroName (1, "Suciedad");
            break;
        }
        case 4:
        {
            const int n = node ("notes", 20, 160), b = node ("bass808", 260, 60);
            const int t = node ("transpose", 200, 260, { { 0, 12 } });
            const int s = node ("synth", 400, 240, { { 0, 1 }, { 1, 1500 }, { 4, 0.2f }, { 5, 0.2f }, { 9, 0.4f } });
            const int x = node ("mixer", 640, 120, { { 1, 0.6f } }), o = node ("out", 860, 140);
            const int m1 = node ("macro", 640, 340, { { 0, 0 } });
            cable (n, 0, b, 0); cable (n, 0, t, 0); cable (t, 0, s, 0); cable (b, 0, x, 0); cable (s, 0, x, 1); cable (x, 0, o, 0);
            mod (m1, x, 1, 0.5f);
            macroName (0, "Agudos del bajo");
            break;
        }
        case 5:
        {
            const int n = node ("notes", 20, 180);
            const int lo = node ("split", 200, 80, { { 0, 0 }, { 1, 59 } }), hi = node ("split", 200, 280, { { 0, 60 }, { 1, 127 } });
            const int b = node ("bass808", 400, 60), s = node ("synth", 400, 260, { { 0, 8 }, { 4, 1.0f }, { 6, 0.6f } });
            const int r = node ("reverb", 600, 260, { { 3, 0.25f } });
            const int x = node ("mixer", 800, 160), o = node ("out", 1000, 180);
            cable (n, 0, lo, 0); cable (n, 0, hi, 0); cable (lo, 0, b, 0); cable (hi, 0, s, 0); cable (s, 0, r, 0);
            cable (b, 0, x, 0); cable (r, 0, x, 1); cable (x, 0, o, 0);
            break;
        }
        case 6:
        {
            const int n = node ("notes", 20, 140);
            const int s = node ("synth", 200, 100, { { 0, 6 }, { 3, 0.05f }, { 5, 1.0f }, { 6, 0.4f }, { 9, 0.6f } });
            const int g = node ("gain", 400, 100, { { 0, -48 } });
            const int st = node ("steps", 400, 300, { { 0, 1 }, { 1, 0 }, { 2, 1 }, { 3, 1 }, { 4, 0 }, { 5, 1 }, { 6, 0 }, { 7, 1 }, { 8, 0 }, { 9, 0.05f } });
            const int r = node ("reverb", 600, 100, { { 3, 0.25f } }), o = node ("out", 800, 120);
            cable (n, 0, s, 0); cable (s, 0, g, 0); cable (g, 0, r, 0); cable (r, 0, o, 0);
            mod (st, g, 0, 0.8f);
            break;
        }
        case 7:
        {
            const int n = node ("notes", 20, 140), s = node ("synth", 200, 100, { { 0, 3 }, { 1, 3000 }, { 9, 0.7f } });
            const int c = node ("crusher", 400, 100, { { 0, 10 }, { 1, 3 } }), d = node ("drive", 580, 100, { { 0, 0.3f }, { 1, 4000 } });
            const int f = node ("filter", 760, 100, { { 1, 3500 } }), l = node ("lfo", 760, 300, { { 1, 0.3f } });
            const int r = node ("reverb", 940, 100, { { 0, 0.4f }, { 3, 0.2f } }), o = node ("out", 1120, 120);
            cable (n, 0, s, 0); cable (s, 0, c, 0); cable (c, 0, d, 0); cable (d, 0, f, 0); cable (f, 0, r, 0); cable (r, 0, o, 0);
            mod (l, f, 1, 0.05f);
            break;
        }
        case 8:
        {
            const int n = node ("notes", 20, 140), z = node ("noise", 200, 100, { { 0, 1 }, { 1, 0.6f }, { 2, 2.0f } });
            const int f = node ("filter", 400, 100, { { 0, 2 }, { 1, 800 }, { 2, 0.7f } }), l = node ("lfo", 400, 300, { { 0, 1 }, { 1, 0.15f } });
            const int r = node ("reverb", 600, 100, { { 0, 0.9f }, { 3, 0.6f } }), o = node ("out", 800, 120);
            const int m1 = node ("macro", 200, 300, { { 0, 0 } });
            cable (n, 0, z, 0); cable (z, 0, f, 0); cable (f, 0, r, 0); cable (r, 0, o, 0);
            mod (l, f, 1, 0.35f); mod (m1, f, 1, 0.4f);
            macroName (0, "Tono del viento");
            break;
        }
        case 9:
        {
            const int n = node ("notes", 20, 140), ch = node ("chord", 200, 140, { { 0, 0 } });
            const int s = node ("synth", 380, 100, { { 0, 7 }, { 1, 4000 }, { 9, 0.45f } });
            const int c = node ("chorus", 580, 100), r = node ("reverb", 760, 100, { { 0, 0.5f }, { 3, 0.25f } }), o = node ("out", 940, 120);
            cable (n, 0, ch, 0); cable (ch, 0, s, 0); cable (s, 0, c, 0); cable (c, 0, r, 0); cable (r, 0, o, 0);
            break;
        }
        case 10:
        {
            const int n = node ("notes", 20, 160), s = node ("synth", 220, 100, { { 0, 0 }, { 9, 0.7f } });
            const int f = node ("filter", 420, 100, { { 1, 400 }, { 2, 0.45f } }), d = node ("drive", 620, 100, { { 0, 0.0f } });
            const int e = node ("env", 220, 320, { { 0, 0.005f }, { 1, 0.4f }, { 2, 0.2f } });
            const int v = node ("notedata", 420, 320, { { 0, 0 } }), o = node ("out", 820, 120);
            cable (n, 0, s, 0); cable (n, 0, e, 0); cable (n, 0, v, 0); cable (s, 0, f, 0); cable (f, 0, d, 0); cable (d, 0, o, 0);
            mod (e, f, 1, 0.45f); mod (v, f, 1, 0.25f); mod (v, d, 0, 0.6f);
            break;
        }
        case 11:
        {
            const int i = node ("audioIn", 40, 120), o = node ("out", 400, 120);
            cable (i, 0, o, 0);
            break;
        }
        case 12:
        {
            const int i = node ("audioIn", 20, 140), d = node ("delay", 220, 260, { { 0, 2 }, { 1, 0.45f }, { 2, 1 }, { 3, 1.0f } });
            const int f = node ("filter", 420, 260, { { 0, 1 }, { 1, 600 } }), x = node ("mixer", 620, 120, { { 1, 0.6f } }), o = node ("out", 820, 140);
            const int m1 = node ("macro", 420, 440, { { 0, 0 } });
            cable (i, 0, x, 0); cable (i, 0, d, 0); cable (d, 0, f, 0); cable (f, 0, x, 1); cable (x, 0, o, 0);
            mod (m1, x, 1, 0.5f);
            macroName (0, "Cantidad de eco");
            break;
        }
        case 13:
        {
            const int i = node ("audioIn", 20, 180);
            const int lp = node ("filter", 220, 60, { { 0, 0 }, { 1, 200 }, { 2, 0.1f } }), hp = node ("filter", 220, 300, { { 0, 1 }, { 1, 200 }, { 2, 0.1f } });
            const int d = node ("drive", 420, 60, { { 0, 0.4f } }), w = node ("width", 420, 300, { { 0, 1.6f } });
            const int x = node ("mixer", 640, 160, { { 0, 0.7f }, { 1, 0.7f } }), o = node ("out", 840, 180);
            const int m1 = node ("macro", 640, 400, { { 0, 0 } }), m2 = node ("macro", 820, 400, { { 0, 1 } });
            cable (i, 0, lp, 0); cable (i, 0, hp, 0); cable (lp, 0, d, 0); cable (hp, 0, w, 0); cable (d, 0, x, 0); cable (w, 0, x, 1); cable (x, 0, o, 0);
            mod (m1, x, 0, 0.5f); mod (m2, x, 1, 0.5f);
            macroName (0, "Graves"); macroName (1, "Agudos");
            break;
        }
        case 14:
        {
            const int i = node ("audioIn", 20, 120), g = node ("gain", 240, 100, { { 0, -3 } });
            const int l1 = node ("lfo", 120, 300, { { 2, 2 } }), l2 = node ("lfo", 320, 300, { { 2, 4 } }), o = node ("out", 460, 120);
            cable (i, 0, g, 0); cable (g, 0, o, 0);
            mod (l1, g, 0, 0.12f); mod (l2, g, 1, 0.6f);
            break;
        }
        case 15:
        {
            const int i = node ("audioIn", 20, 140), fo = node ("follower", 220, 300, { { 0, 2.0f } });
            const int f = node ("filter", 420, 100, { { 1, 300 }, { 2, 0.6f } }), o = node ("out", 620, 120);
            cable (i, 0, fo, 0); cable (i, 0, f, 0); cable (f, 0, o, 0);
            mod (fo, f, 1, 0.6f);
            break;
        }
        case 16:
        {
            const int i = node ("audioIn", 20, 120), f = node ("filter", 200, 100, { { 0, 2 }, { 1, 1500 }, { 2, 0.4f } });
            const int c = node ("crusher", 380, 100, { { 0, 8 }, { 1, 4 }, { 2, 0.7f } }), d = node ("drive", 560, 100, { { 0, 0.35f } });
            const int k = node ("comp", 740, 100), o = node ("out", 920, 120);
            cable (i, 0, f, 0); cable (f, 0, c, 0); cable (c, 0, d, 0); cable (d, 0, k, 0); cable (k, 0, o, 0);
            break;
        }
        case 17:
        {
            const int i = node ("audioIn", 20, 120), g = node ("gain", 240, 100, { { 0, -48 } });
            const int st = node ("steps", 240, 300, { { 0, 1 }, { 1, 0 }, { 2, 1 }, { 3, 1 }, { 4, 0 }, { 5, 1 }, { 6, 0 }, { 7, 1 }, { 9, 0.05f } });
            const int o = node ("out", 460, 120);
            cable (i, 0, g, 0); cable (g, 0, o, 0);
            mod (st, g, 0, 0.8f);
            break;
        }
        case 18:
        {
            const int i = node ("audioIn", 20, 160), r = node ("reverb", 220, 300, { { 0, 0.95f }, { 3, 1.0f } });
            const int fo = node ("follower", 220, 480, { { 0, 3.0f }, { 2, 300.0f } }), g = node ("gain", 420, 300, { { 0, 0 } });
            const int x = node ("mixer", 620, 160, { { 1, 0.7f } }), o = node ("out", 820, 180);
            cable (i, 0, x, 0); cable (i, 0, r, 0); cable (i, 0, fo, 0); cable (r, 0, g, 0); cable (g, 0, x, 1); cable (x, 0, o, 0);
            mod (fo, g, 0, -0.6f);
            break;
        }
        default:
        {
            const int n = node ("notes", 40, 120), s = node ("synth", 260, 100), o = node ("out", 480, 120);
            cable (n, 0, s, 0); cable (s, 0, o, 0);
            break;
        }
    }

    for (int m = 0; m < numMacros; ++m)
        if (! patch.hasProperty (macroNameId (m)))
            patch.setProperty (macroNameId (m), "Rueda " + juce::String (m + 1), nullptr);
    return patch;
}

std::array<float, numMacros> presetMacros (int)
{
    std::array<float, numMacros> m;
    m.fill (0.0f);
    return m;
}

// ============================================================================
//  Tus propios montajes
// ============================================================================
juce::File userPatchFolder (bool effect)
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Studoo").getChildFile ("Patcher")
               .getChildFile (effect ? "Efectos" : "Instrumentos");
}

juce::Array<juce::File> userPatches (bool effect)
{
    auto files = userPatchFolder (effect).findChildFiles (juce::File::findFiles, false, "*.studoopatch");
    files.sort();
    if (files.size() > 200)
        files.removeRange (200, files.size() - 200);
    return files;
}

bool saveUserPatch (const juce::ValueTree& patch, const juce::String& name, bool effect)
{
    const auto clean = juce::File::createLegalFileName (name.trim()).substring (0, 60);
    if (clean.isEmpty() || ! patch.isValid())
        return false;
    auto folder = userPatchFolder (effect);
    if (! folder.createDirectory())
        return false;
    auto copy = patch.createCopy();
    sanitize (copy);
    return folder.getChildFile (clean + ".studoopatch").replaceWithText (copy.toXmlString());
}

juce::ValueTree loadUserPatch (const juce::File& file)
{
    if (file.getSize() > 2 * 1024 * 1024)
        return {};
    auto xml = juce::parseXML (file);
    if (xml == nullptr)
        return {};
    auto tree = juce::ValueTree::fromXml (*xml);
    if (! tree.hasType (ids::PATCH))
        return {};
    sanitize (tree);
    return tree;
}
}
