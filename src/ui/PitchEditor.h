#pragma once
// ============================================================================
//  PitchEditor: editar el tono de una grabación nota a nota (como Newtone).
//  Studoo escucha la grabación, encuentra cada nota que cantas o tocas y la
//  dibuja como un bloque. Arrastra un bloque arriba o abajo para cambiar su
//  nota, o pulsa "Afinar todo" para llevar cada nota a su sitio.
// ============================================================================
#include "AppContext.h"
#include "Widgets.h"

namespace studoo
{
    namespace pitchedit
    {
        struct Note
        {
            double start = 0.0, end = 0.0;   // segundos
            float midi = 60.0f;              // nota detectada (con decimales: 60,3 = Do un poco alto)
            float target = 60.0f;            // la nota a la que tiene que sonar
        };

        struct Analysis
        {
            double hop = 0.01;               // segundos entre cada punto de la curva
            std::vector<float> curve;        // tono detectado en cada momento (nota MIDI con decimales, -1 = sin nota)
            std::vector<Note> notes;
        };

        Analysis analyse (const juce::AudioBuffer<float>&, double sampleRate);
        // Cambia el tono de cada nota (lo que no se toca queda exactamente igual)
        juce::AudioBuffer<float> render (const juce::AudioBuffer<float>&, double sampleRate, const std::vector<Note>&);
    }

    class PitchEditorPanel : public juce::Component
    {
    public:
        PitchEditorPanel (AppContext&, juce::ValueTree channel);

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        juce::Rectangle<int> gridArea() const;
        float midiToY (float midi) const;
        float yToMidi (float y) const;
        float timeToX (double t) const;
        int noteAt (juce::Point<float>) const;
        void listen();
        void save();

        AppContext& ctx;
        juce::ValueTree channel;
        double sampleRate = 44100.0;
        juce::AudioBuffer<float> audio;
        pitchedit::Analysis analysis;
        float lowMidi = 48.0f, highMidi = 72.0f;
        int dragNote = -1;
        float dragStartTarget = 0.0f;
        juce::TextButton tuneAllButton, listenButton, stopButton, saveButton, resetButton;
        juce::String status;
    };
}
