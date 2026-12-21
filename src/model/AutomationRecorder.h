#pragma once
// ============================================================================
//  AutomationRecorder: graba los movimientos de las ruedas en la
//  automatización mientras suena la canción (como en FL Studio).
//
//  Mueves una rueda (volumen, filtro, una rueda del Patcher...) con la
//  canción en marcha y la grabación de automatización encendida: se crea
//  (o se usa) la línea de esa rueda y se apuntan los puntos donde vas.
//  Lo que había en ese trozo se sustituye por lo que acabas de hacer.
// ============================================================================
#include "Project.h"
#include <map>

namespace studoo
{
    class AutomationRecorder : private juce::ValueTree::Listener
    {
    public:
        explicit AutomationRecorder (Project&);
        ~AutomationRecorder() override;

        void setEnabled (bool on)      { enabled = on; lastWritten.clear(); }
        bool isEnabled() const         { return enabled; }

        // ¿Hay que grabar ahora? (la canción está sonando) y dónde va (en pasos)
        std::function<bool()> isRolling;
        std::function<double()> position;

        // Hay que llamarlo cuando cambia el proyecto entero (abrir, nuevo...)
        void followProject();

        // Qué automatización corresponde a una propiedad de un canal o una pista (inválida si no se puede)
        static AutomationTarget targetFor (const juce::ValueTree& tree, const juce::Identifier& property);

    private:
        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
        void write (const AutomationTarget&, float value, double time);

        Project& project;
        juce::ValueTree attached;
        bool enabled = false, writing = false;
        struct Last { double time = 0.0; juce::ValueTree point; };
        std::map<juce::String, Last> lastWritten;   // línea -> último punto grabado en esta pasada
    };
}
