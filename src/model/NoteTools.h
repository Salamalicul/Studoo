#pragma once
// ============================================================================
//  NoteTools: herramientas del piano roll que cambian varias notas a la vez
//  (como las de FL Studio). Trabajan con la lista de notas que les pases
//  (las elegidas o todas las del canal) y se pueden deshacer.
// ============================================================================
#include "Project.h"

namespace studoo::notetools
{
    // Cada nota dura hasta que empieza la siguiente (sin huecos)
    void legato (Project&, const juce::Array<juce::ValueTree>& notes, double patternLength);
    // Notas cortas: la mitad de lo que duraban (como mínimo 1/4 de paso)
    void staccato (Project&, const juce::Array<juce::ValueTree>& notes);
    // Todas de la misma duración
    void setLength (Project&, const juce::Array<juce::ValueTree>& notes, double length);
    // Flam: un golpe más flojito justo antes de cada nota (típico de la caja)
    void flam (Project&, juce::ValueTree pattern, int channelUid, const juce::Array<juce::ValueTree>& notes);
    // Fuerza x factor (1.2 = un 20% más fuerte)
    void scaleVelocity (Project&, const juce::Array<juce::ValueTree>& notes, float factor);
    // Mete en [low, high] las notas que se salen, subiéndolas o bajándolas de octava en octava
    void limitRange (Project&, const juce::Array<juce::ValueTree>& notes, int low, int high);
    // Quita las notas repetidas (misma altura y mismo momento); devuelve cuántas quitó
    int removeDuplicates (Project&, juce::ValueTree pattern, const juce::Array<juce::ValueTree>& notes);
}
