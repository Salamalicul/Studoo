#pragma once
// ============================================================================
//  Patch: el "Patcher" de Studoo. Una pizarra con cajas (instrumentos,
//  efectos, notas, controles...) unidas con cables.
//
//  En el proyecto se guarda así:
//     PATCH  (macroName1..8: nombre de cada rueda de la superficie)
//       PNODE  nid, kind ("synth", "filter"...), px, py, p0..p9 (sus ruedas)
//       CABLE  src, srcPort, dst, dstPort, amount
//
//  Hay tres tipos de cable:
//     - sonido  (sale de una salida de sonido y entra en una entrada de sonido)
//     - notas   (MIDI: sale de "Notas" o de una caja de notas y entra en un instrumento)
//     - control (sale de un LFO, una envolvente, una rueda... y MUEVE una rueda de
//                otra caja: dstPort = 100 + número de la rueda)
//
//  Este archivo lo usan el motor de audio y la pantalla del Patcher.
// ============================================================================
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <vector>

namespace studoo::patch
{
    constexpr int maxParams  = 10;    // ruedas de cada caja
    constexpr int numMacros  = 8;     // ruedas de la superficie
    constexpr int modBase    = 100;   // dstPort >= 100: el cable mueve una rueda
    constexpr int maxNodes   = 64;
    constexpr int maxCables  = 256;

    enum class PortType { audio, midi, control, none };

    enum class Style { linear, log, integer, choice, note };

    struct ParamDef
    {
        const char* name = "";
        float min = 0.0f, max = 1.0f, def = 0.0f;
        Style style = Style::linear;
        const char* choices = "";     // opciones separadas por '|'
        const char* unit = "";        // "Hz", "dB", "s", "ms", "%", "st"...
    };

    enum class Category { io, notes, sound, effect, mix, control };

    struct KindDef
    {
        const char* id = "";
        const char* name = "";
        const char* help = "";
        Category category = Category::effect;
        int audioIns = 0, audioOuts = 0;
        bool midiIn = false, midiOut = false, controlOut = false;
        bool bipolar = false;         // la señal de control va de -1 a 1 (LFO); si no, de 0 a 1
        std::vector<ParamDef> params;
        int numInputs() const  { return audioIns + (midiIn ? 1 : 0); }
        int numOutputs() const { return audioOuts + (midiOut ? 1 : 0) + (controlOut ? 1 : 0); }
    };

    const std::vector<KindDef>& kinds();
    int kindIndex (const juce::String& id);                 // -1 si no existe
    const KindDef* kindDef (int index);
    juce::String categoryName (Category);

    PortType outputType (const KindDef&, int port);
    PortType inputType (const KindDef&, int port);          // dstPort >= modBase -> control

    // Rueda: valor real <-> 0..1
    float toNorm (const ParamDef&, float value);
    float fromNorm (const ParamDef&, float norm);
    float clampParam (const ParamDef&, float value);
    juce::String formatParam (const ParamDef&, float value);
    juce::StringArray choicesOf (const ParamDef&);

    const juce::Identifier& paramId (int index);            // p0..p9
    const juce::Identifier& macroId (int index);            // macro1..macro8 (en el canal o la pista)
    const juce::Identifier& macroNameId (int index);        // macroName1..8 (en el PATCH)

    // Seguridad: deja el montaje en un estado válido (cajas y cables que existen, números
    // sin repetir, valores dentro de rango, límites de cantidad). Hilo principal.
    void sanitize (juce::ValueTree patch);

    // Lo que cambia la forma del montaje (cajas y cables), no sus ruedas
    juce::String structureKey (const juce::ValueTree& patch);

    // ¿Crearía un círculo (el sonido volviendo a sí mismo)?
    bool wouldCreateCycle (const juce::ValueTree& patch, int fromNode, int toNode);

    // --- Edición (con deshacer) --------------------------------------------
    juce::ValueTree addNode (juce::ValueTree patch, const juce::String& kindId, float x, float y, juce::UndoManager*);
    juce::ValueTree findNode (const juce::ValueTree& patch, int nid);
    // Conecta (devuelve el cable o uno inválido si no se puede: tipos distintos, círculo, repetido)
    juce::ValueTree connect (juce::ValueTree patch, int src, int srcPort, int dst, int dstPort, juce::UndoManager*);
    void removeNode (juce::ValueTree patch, int nid, juce::UndoManager*);
    float defaultAmount (PortType);

    // --- Montajes ya preparados --------------------------------------------
    struct Preset
    {
        const char* name;
        const char* description;
        bool effect;                  // true: para una pista del mezclador (procesa su sonido)
    };
    const std::vector<Preset>& presets();
    // Crea el montaje del preset 'index' (o uno básico si index < 0)
    juce::ValueTree makePreset (int index, bool effect);
    // Valores de las ruedas de la superficie que usa cada preset
    std::array<float, numMacros> presetMacros (int index);

    // --- Tus propios montajes (archivos .studoopatch en Documentos/Studoo/Patcher) ---
    juce::File userPatchFolder (bool effect);
    juce::Array<juce::File> userPatches (bool effect);
    bool saveUserPatch (const juce::ValueTree& patch, const juce::String& name, bool effect);
    // Lee un montaje guardado (ya revisado: un archivo roto o malicioso no puede hacer daño). Inválido si no sirve.
    juce::ValueTree loadUserPatch (const juce::File&);
}
