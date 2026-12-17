#pragma once
// ============================================================================
//  MixerTrack: una pista del mezclador con su cadena de efectos:
//
//     Fase / mono / izquierda-derecha -> Puerta -> Autotune -> EQ paramétrico -> EQ (graves/medios/agudos) -> Filtro
//        -> Distorsión -> Compresor -> Transitorios -> Multibanda -> Chorus
//        -> Flanger/Phaser -> Ritmo -> Delay -> Reverb -> Sala real -> Patcher de efectos
//        -> Plugins (hasta 10)
//        -> Mejorar sonido -> Ancho estéreo -> Volumen y panorama -> Limitador -> Medidor
// ============================================================================
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Snapshot.h"
#include "TrackFx.h"
#include "Patcher.h"

namespace studoo
{
    class MixerTrack
    {
    public:
        void prepare (double sampleRate, int maxBlockSize);
        void reset();

        juce::AudioBuffer<float>& getBuffer() { return buffer; }

        // Procesa 'numSamples' muestras del buffer interno
        void process (int numSamples, const TrackParams& params, double bpm, bool silenced);

        void setPlugin (juce::AudioPluginInstance* p, int slot = 0) { if (juce::isPositiveAndBelow (slot, numFxSlots)) plugins[(size_t) slot] = p; }
        void ensureDelay();   // reserva la memoria del eco (hilo principal, con el candado del motor)
        void ensureRhythm() { rhythm.ensureMemory(); }
        void setRoom (int type) { room.setRoom (type); }   // hilo principal (reverb de sala real)
        // Patcher de efectos: hilo principal, con el candado del motor (nullptr = apagado)
        void setPatch (const std::shared_ptr<const PatchDesc>& desc);
        const PatchGraph* getPatch() const { return patchFx.get(); }
        // Vocoder: el motor le pasa la pista de la voz antes de process()
        void applyVocoder (const juce::AudioBuffer<float>& voice, int n, float mix) { vocoder.process (buffer, voice, n, mix); }
        // Dónde va la canción (para el efecto de ritmo), antes de process()
        void setTransport (double positionSteps, double samplesPerStep, bool playing)
        { transportPos = positionSteps; transportStep = samplesPerStep; transportPlaying = playing; }
        float getDetectedHz() const { return pitch.getDetectedHz(); }   // afinador
        void setAnalysePitch (bool on) { pitch.setAnalyse (on); }
        // Retraso que añaden sus plugins (en muestras): el motor retrasa las demás pistas lo mismo
        int getLatency() const
        {
            int total = 0;
            for (auto* p : plugins) if (p != nullptr) total += juce::jmax (0, p->getLatencySamples());
            return total;
        }
        bool hasPlugins() const { for (auto* p : plugins) if (p != nullptr) return true; return false; }
        juce::AudioPluginInstance* getPlugin (int slot = 0) const { return juce::isPositiveAndBelow (slot, numFxSlots) ? plugins[(size_t) slot] : nullptr; }

        // Nivel para el medidor (0..1), lo lee la interfaz
        float getPeak (int channel) const { return peak[(size_t) juce::jlimit (0, 1, channel)].load(); }
        void  decayPeaks();

    private:
        void updateEq (const TrackParams&);

        juce::AudioBuffer<float> buffer, pluginBuffer;
        double sr = 44100.0;

        // EQ: 3 bandas x 2 canales
        std::array<std::array<juce::dsp::IIR::Filter<float>, 2>, 3> eq;
        float lastLow = 1000.0f, lastMid = 1000.0f, lastHigh = 1000.0f;

        juce::dsp::Compressor<float> compressor;

        juce::AudioBuffer<float> delayLine;
        int delayWrite = 0;

        juce::Reverb reverb;
        juce::Reverb::Parameters lastReverb;

        juce::dsp::StateVariableTPTFilter<float> filter;
        float lastFilter = 0.0f;
        juce::dsp::Chorus<float> chorus;
        juce::dsp::Limiter<float> limiter;

        std::array<juce::AudioPluginInstance*, numFxSlots> plugins {};   // se procesan en orden
        juce::int64 silentSamples = 0;
        NoiseGate gate;
        PitchCorrector pitch;
        ParametricEq peq;
        RhythmFx rhythm;
        ModulationFx modFx;
        TransientShaper transient;
        MultibandComp multiband;
        Vocoder vocoder;
        ColourFx colourFx;
        RoomReverb room;
        std::unique_ptr<PatchGraph> patchFx;
        // "Mejorar sonido": filtros de un polo (graves y brillo) de cada lado
        std::array<float, 2> enhLow {}, enhHigh {};
        int maxBlock = 512;
        double transportPos = 0.0, transportStep = 0.0;
        bool transportPlaying = false;   // cuánto lleva la pista en silencio (para no gastar CPU)
        std::array<std::atomic<float>, 2> peak { 0.0f, 0.0f };
    };
}
