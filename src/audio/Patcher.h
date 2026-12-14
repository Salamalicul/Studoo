#pragma once
// ============================================================================
//  Patcher (motor): hace sonar un montaje de cajas y cables.
//
//  El sonido se calcula en trocitos de 32 muestras (menos de 1 ms). En cada
//  trocito se procesan las cajas en orden (primero las que dan señal a otras):
//    1. cada caja recoge lo que le llega por sus cables (sonido, notas y control)
//    2. las ruedas movidas por cables de control se recalculan
//    3. la caja hace su trabajo y deja su salida para las siguientes
//
//  Lo usan:
//    - PatcherInstrument: un canal del secuenciador (las notas entran por "Notas")
//    - MixerTrack: el patcher de efectos de una pista (el sonido entra por "Sonido de la pista")
// ============================================================================
#include <juce_dsp/juce_dsp.h>
#include "Instruments.h"
#include "Snapshot.h"

namespace studoo
{
    class PatchGraph
    {
    public:
        PatchGraph();
        ~PatchGraph();

        void prepare (double sampleRate, int maxBlockSize);

        // Hilo principal, con el candado del motor: cambia el montaje. Si solo cambian
        // ruedas o cantidades no se reconstruye nada (el sonido sigue sin cortes); si cambian
        // cajas o cables se reconstruye, conservando las cajas que siguen igual.
        void setDesc (const std::shared_ptr<const PatchDesc>&);
        const juce::String& getKey() const { return key; }

        // Hilo de audio (baratos)
        void setMacros (const std::array<float, patch::numMacros>& m) { macros = m; }
        void setTransport (double positionSteps, double bpm, bool playing);

        // Instrumento (effect = false): SUMA el sonido a 'io'.
        // Efecto (effect = true): 'io' es el sonido de la pista y se cambia por el resultado
        // (si no hay caja de salida, se deja pasar tal cual).
        void process (juce::AudioBuffer<float>& io, const juce::MidiBuffer* midi, int numSamples, bool effect);

        void allNotesOff();
        bool isEmpty() const { return nodes.empty(); }
        int getNumNodes() const { return (int) nodes.size(); }

        // Para la pantalla y las pruebas: el último valor de control de una caja (0 si no tiene)
        float getControlValue (int nodeId) const;

        struct Node;
        struct Context;

    private:
        struct Input { int node = -1; int cable = -1; };
        struct Mod   { int node = -1; int cable = -1; int param = 0; };

        std::vector<std::unique_ptr<Node>> nodes;      // en orden de proceso
        std::vector<float> cableAmounts;
        juce::String key;
        double sr = 44100.0;
        int maxBlock = 512;
        double tempo = 120.0, transportPos = 0.0, freeClock = 0.0;
        bool transportPlaying = false;
        std::array<float, patch::numMacros> macros {};
        juce::MidiBuffer slice;
    };

    class PatcherInstrument : public Instrument
    {
    public:
        void prepare (double sampleRate, int maxBlockSize) override { graph.prepare (sampleRate, maxBlockSize); }
        void setParameters (const ChannelSnap& c) override { graph.setMacros (c.patchMacros); }
        void setTransport (double positionSteps, double bpm, bool playing) override { graph.setTransport (positionSteps, bpm, playing); }
        void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int numSamples) override
        {
            graph.process (out, &midi, numSamples, false);
        }
        void allNotesOff() override { graph.allNotesOff(); }

        PatchGraph graph;
    };
}
