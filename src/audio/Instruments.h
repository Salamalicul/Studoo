#pragma once
// ============================================================================
//  Instruments: los instrumentos que producen sonido a partir de notas.
//
//  Todos reciben "mensajes MIDI" (nota encendida / nota apagada) y escriben
//  sonido en un buffer estéreo:
//    - SamplerInstrument: reproduce un archivo de audio (bombo, voz, etc.),
//      más agudo o más grave según la nota.
//    - SynthInstrument: sintetizador con 2 osciladores, filtro y envolvente.
//    - Bass808Instrument: bajo 808 con caída de tono, glide y distorsión.
//    - PluginInstrument: un instrumento VST3 externo.
//    - MetronomeInstrument: el "clic" del metrónomo.
// ============================================================================
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "SampleCache.h"
#include "Snapshot.h"

namespace studoo
{
    class Instrument
    {
    public:
        virtual ~Instrument() = default;
        virtual void prepare (double sampleRate, int maxBlockSize) = 0;
        virtual void setParameters (const ChannelSnap&) {}
        // Suma el sonido a 'out' (2 canales) durante numSamples muestras
        virtual void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int numSamples) = 0;
        virtual void allNotesOff() = 0;
        // Dónde va la canción y a qué tempo (para lo que sigue el ritmo, como el Patcher)
        virtual void setTransport (double /*positionSteps*/, double /*bpm*/, bool /*playing*/) {}
    };

    // Base que trocea el bloque en cada evento MIDI para que todo suene a tiempo exacto
    class VoiceInstrument : public Instrument
    {
    public:
        void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int numSamples) override;

        // Ajustes de cada nota del piano roll: llegan como controles MIDI justo antes de la nota
        static constexpr int ccMod = 1, ccPan = 10, ccFine = 20, ccSlide = 65;

    protected:
        struct NoteExtras { float pan = 0.0f, fine = 0.0f, mod = 0.0f; bool slide = false; };
        NoteExtras extras;   // los de la próxima nota (se vuelven a cero después)
        static void panGains (float pan, float& gl, float& gr)
        {
            const float angle = (juce::jlimit (-1.0f, 1.0f, pan) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            gl = std::cos (angle) * juce::MathConstants<float>::sqrt2;
            gr = std::sin (angle) * juce::MathConstants<float>::sqrt2;
        }
        static double fineRatio (float cents) { return std::pow (2.0, (double) cents / 1200.0); }

        virtual void renderVoices (juce::AudioBuffer<float>& out, int start, int num) = 0;
        virtual void noteOn (int note, float velocity) = 0;
        virtual void noteOff (int note) = 0;
    };

    // ------------------------------------------------------------------------
    class SamplerInstrument : public VoiceInstrument
    {
    public:
        void prepare (double sampleRate, int maxBlockSize) override;
        void setParameters (const ChannelSnap&) override;
        void allNotesOff() override;

        // Cambia el sample y devuelve el anterior (para liberarlo fuera del hilo de audio)
        SamplePtr setSample (SamplePtr newSample);
        // Multisample: cambia los samples de cada zona y devuelve los anteriores (para liberarlos fuera)
        struct Zone { SamplePtr sample; int root = 60, lo = 0, hi = 127; };
        std::vector<Zone> setZones (std::vector<Zone> newZones, const juce::String& key);
        const juce::String& getZonesKey() const { return zonesKey; }
        const juce::String& getSamplePath() const { return samplePath; }
        void setSamplePath (const juce::String& p) { samplePath = p; }

    protected:
        void renderVoices (juce::AudioBuffer<float>&, int start, int num) override;
        void noteOn (int note, float velocity) override;
        void noteOff (int note) override;

    private:
        struct Voice
        {
            bool active = false;
            int note = 0;
            double position = 0.0, increment = 1.0;
            double regionStart = 0.0, regionEnd = 0.0;   // parte del sample que toca (en muestras)
            const SampleData* data = nullptr;             // el sample que suena (el normal o el de su zona)
            float gain = 1.0f, env = 1.0f;
            float gl = 1.0f, gr = 1.0f;                   // panorama de esta nota
            double glideRatio = 1.0;                      // nota deslizante: empieza en el tono de la anterior
            juce::ADSR adsr;                              // envolvente del sampler
            juce::dsp::StateVariableTPTFilter<float> filter;
            // Granular
            struct Grain { double pos = 0.0; int age = 0, length = 0; bool active = false; };
            std::array<Grain, 8> grains;
            int grainTimer = 0;
            bool releasing = false;
            juce::uint32 age = 0;
        };

        std::array<Voice, 16> voices;
        SamplePtr sample;
        juce::String samplePath;
        std::vector<Zone> zones;
        juce::String zonesKey;
        double sr = 44100.0;
        int root = 60;
        bool oneShot = true;
        SamplerParams params;
        juce::uint32 ageCounter = 0;
        juce::Random random;
        void renderGranular (Voice&, float* outL, float* outR, int num);
    };

    // ------------------------------------------------------------------------
    class SynthInstrument : public VoiceInstrument
    {
    public:
        void prepare (double sampleRate, int maxBlockSize) override;
        void setParameters (const ChannelSnap&) override;
        void allNotesOff() override;

    protected:
        void renderVoices (juce::AudioBuffer<float>&, int start, int num) override;
        void noteOn (int note, float velocity) override;
        void noteOff (int note) override;

    private:
        struct Voice
        {
            int note = -1;
            double phase1 = 0.0, phase2 = 0.0, inc1 = 0.0, inc2 = 0.0;
            float velocity = 0.0f;
            double glideRatio = 1.0;   // al deslizarse, empieza en la frecuencia de la nota anterior y llega a 1
            float glideTime = 0.0f;    // segundos del deslizamiento de esta voz
            double fine = 1.0;         // afinación fina de esta nota
            float gl = 1.0f, gr = 1.0f; // panorama de esta nota
            float modMul = 1.0f;       // modulación: abre el filtro (x veces el corte)
            bool released = false;     // ya se soltó (está en su cola)
            std::array<double, 7> uni {};   // supersaw: fase de cada sierra; 3 osciladores: el sub grave
            std::vector<float> ks;          // cuerda pulsada: la "cuerda" (un trocito de sonido que se repite)
            int ksPos = 0, ksLen = 0;
            juce::ADSR adsr;
            juce::dsp::StateVariableTPTFilter<float> filter;
            juce::uint32 age = 0;
        };

        float oscillator (double phase, double inc) const;
        void updateVoiceFrequency (Voice&);

        void renderVoiceRange (float* outL, float* outR, int num);

        std::array<Voice, 12> voices;
        SynthParams params;
        double sr = 44100.0;
        double lfoPhase = 0.0;   // LFO que mueve el filtro ("wobble")
        juce::Random ksNoise;    // el "pellizco" de la cuerda pulsada
        juce::uint32 ageCounter = 0;
    };

    // ------------------------------------------------------------------------
    class Bass808Instrument : public VoiceInstrument
    {
    public:
        void prepare (double sampleRate, int) override { sr = sampleRate; }
        void setParameters (const ChannelSnap&) override;
        void allNotesOff() override;

    protected:
        void renderVoices (juce::AudioBuffer<float>&, int start, int num) override;
        void noteOn (int note, float velocity) override;
        void noteOff (int note) override;

    private:
        Bass808Params params;
        double sr = 44100.0;
        bool active = false, releasing = false;
        int note = -1;
        double freq = 55.0, targetFreq = 55.0, phase = 0.0, timeSinceAttack = 0.0;
        float amp = 0.0f, velocity = 1.0f;
        float gl = 1.0f, gr = 1.0f, glideTime = 0.0f;
    };

    // ------------------------------------------------------------------------
    class PluginInstrument : public Instrument
    {
    public:
        void prepare (double sampleRate, int maxBlockSize) override;
        void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, int numSamples) override;
        void allNotesOff() override { pendingAllNotesOff = true; }

        void setPlugin (juce::AudioPluginInstance* p) { plugin = p; }
        juce::AudioPluginInstance* getPlugin() const  { return plugin; }

    private:
        juce::AudioPluginInstance* plugin = nullptr;
        juce::AudioBuffer<float> buffer;
        juce::MidiBuffer midiCopy;
        bool pendingAllNotesOff = false;
    };

    // ------------------------------------------------------------------------
    class MetronomeInstrument
    {
    public:
        void prepare (double sampleRate);
        void trigger (bool accent, int sampleOffset);
        void render (juce::AudioBuffer<float>& out, int numSamples);

    private:
        juce::AudioBuffer<float> high, low;
        const juce::AudioBuffer<float>* current = nullptr;
        int position = 0, startOffset = -1;
        const juce::AudioBuffer<float>* pending = nullptr;
    };
}
