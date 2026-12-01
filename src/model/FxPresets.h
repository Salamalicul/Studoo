#pragma once
// ============================================================================
//  FxPresets: guardar y cargar todos los efectos de una pista del mezclador
//  (por ejemplo, tu cadena de voz) para usarlos en otras canciones.
//  Hay presets que vienen con Studoo y los que guardas tú.
//  (Los plugins VST3 de la pista no se incluyen.)
// ============================================================================
#include "Project.h"

namespace studoo::fxpresets
{
    juce::StringArray builtInNames();
    void applyBuiltIn (juce::ValueTree track, int index, juce::UndoManager*);

    juce::File folder();                                   // Documentos/Studoo/Presets de efectos
    juce::Array<juce::File> userPresets();
    bool save (const juce::ValueTree& track, const juce::String& name, juce::String& error);
    bool load (juce::ValueTree track, const juce::File&, juce::UndoManager*);

    void clearEffects (juce::ValueTree track, juce::UndoManager*);   // deja la pista sin efectos
    const std::vector<juce::Identifier>& effectIds();
}
