#pragma once
// ============================================================================
//  Snapshot: una "foto" del proyecto preparada para el hilo de audio.
//
//  El hilo de audio no puede leer directamente el árbol del proyecto (podría
//  estar cambiando mientras tanto). Cada vez que editas algo, se crea una
//  foto nueva con todo listo para sonar y se le entrega al motor.
// ============================================================================
#include <juce_core/juce_core.h>
#include <array>
#include <vector>
#include "model/Project.h"
#include "model/Patch.h"

namespace studoo
{
    struct NoteEvent
    {
        double start = 0.0;  // en pasos (semicorcheas)
        double length = 1.0;
        int pitch = 60;
        float velocity = 0.8f;
        float pan = 0.0f;      // -1..1
        float fine = 0.0f;     // cents -100..100
        float mod = 0.0f;      // 0..1 (abre el filtro del sinte)
        bool slide = false;    // se desliza desde la nota anterior
        bool hasExtras() const { return std::abs (pan) > 0.001f || std::abs (fine) > 0.01f || mod > 0.001f || slide; }
    };

    struct SynthParams
    {
        int wave = 0; // 0 sierra, 1 cuadrada, 2 seno, 3 triángulo
        float attack = 0.005f, decay = 0.3f, sustain = 0.6f, release = 0.3f;
        float cutoff = 5000.0f, resonance = 0.2f, detune = 8.0f;
        float lfoRate = 4.0f, lfoAmount = 0.0f;   // LFO que mueve el filtro
        float timbre = 0.5f;                      // FM: cuánto modula; tabla de ondas: de seno a cuadrada
        int fmRatio = 2;                          // FM: frecuencia del modulador (x veces la nota)
        bool mono = false;                        // una nota a la vez: las notas solapadas se deslizan
        float glide = 0.0f;                       // segundos que tarda en deslizarse (modo mono)
        int unison = 7;                           // supersaw: cuántas sierras desafinadas
    };

    struct SamplerParams
    {
        float tune = 0.0f;              // semitonos
        float start = 0.0f, end = 1.0f; // parte del sample que suena (0..1)
        bool reverse = false;
        int slices = 1;                 // trocear en N partes (cada nota toca un trozo)
        // Trozos en los golpes detectados (si hay); si no, trozos iguales
        std::array<float, 64> slicePoints {};
        int numSlicePoints = 0;
        // Envolvente, filtro y bucle
        float attack = 0.0f, decay = 0.3f, sustain = 1.0f, release = 0.03f;
        float cutoff = 20000.0f, resonance = 0.1f;
        bool loop = false;
        // Granular: muchos trocitos ("granos") del sample a la vez -> texturas y pads
        bool granular = false;
        float grainSize = 0.08f, grainPos = 0.3f, grainSpread = 0.2f, grainDensity = 4.0f;
    };

    struct Bass808Params
    {
        float decay = 1.5f, glide = 0.08f, drive = 0.3f;
    };

    // Patcher: el montaje de cajas y cables, listo para el motor (valores ya revisados)
    struct PatchDesc
    {
        struct Node { int id = 0; int kind = -1; std::array<float, patch::maxParams> params {}; };
        struct Cable { int src = 0, srcPort = 0, dst = 0, dstPort = 0; float amount = 1.0f; };
        std::vector<Node> nodes;
        std::vector<Cable> cables;
        juce::String key;   // forma del montaje (cajas y cables): si cambia, el motor lo reconstruye

        static std::shared_ptr<const PatchDesc> fromTree (const juce::ValueTree& patch);
    };

    struct ChannelSnap
    {
        int uid = 0;
        ChannelType type = ChannelType::sampler;
        float volume = 0.8f, pan = 0.0f;
        bool muted = false;
        int mixer = 0;
        int root = 60;
        bool oneShot = true;
        juce::String samplePath;
        // Multisample: varios samples, cada uno para un grupo de notas
        struct Zone { juce::String path; int root = 60, lo = 0, hi = 127; };
        std::vector<Zone> zones;
        SynthParams synth;
        Bass808Params bass;
        SamplerParams sampler;
        std::vector<int> layerIndexes;   // capas: otros canales (posición) que tocan las mismas notas
        bool midiOut = false;            // manda sus notas por MIDI a un aparato de fuera
        int midiChannel = 1;
        // Patcher
        std::shared_ptr<const PatchDesc> patchDesc;
        std::array<float, patch::numMacros> patchMacros {};   // ruedas de la superficie (0..1)
    };

    struct PatternSnap
    {
        int uid = 0;
        double length = 16.0;
        std::vector<std::vector<NoteEvent>> notesPerChannel; // índice = posición del canal
    };

    struct ClipSnap
    {
        bool isAudio = false;
        int patternIndex = -1; // si es un clip de patrón
        int channelIndex = -1; // si es un clip de audio
        double start = 0.0, length = 16.0, offset = 0.0;
        float gain = 1.0f;                     // clips de audio: volumen
        double timeRatio = 1.0;                // > 1: el audio avanza más deprisa (sigue un tempo más rápido)
        double pitchRatio = 1.0;               // > 1: más agudo (sin cambiar la velocidad)
        double fadeIn = 0.0, fadeOut = 0.0;    // clips de audio: fundidos (en pasos)
    };

    struct TrackParams
    {
        float volume = 0.8f, pan = 0.0f;
        bool mute = false, solo = false;
        float eqLow = 0.0f, eqMid = 0.0f, eqHigh = 0.0f;
        bool compOn = false;
        float compThreshold = -18.0f, compRatio = 4.0f;
        float delayMix = 0.0f, delayTime = 0.75f, delayFeedback = 0.35f;
        float reverbMix = 0.0f, reverbSize = 0.6f;
        float filter = 0.0f;        // -1 paso bajo .. 0 nada .. 1 paso alto
        float distortion = 0.0f, chorusMix = 0.0f;
        float sidechain = 0.0f;     // 0..1: cuánto se agacha cuando suena la pista de origen
        int sidechainSource = 1;
        int sendTo = 0;             // 0 = sin envío; si no, una pista de número MAYOR (así no hay bucles)
        float sendLevel = 0.0f;
        std::array<float, numEqBands> peqFreq { 100.0f, 400.0f, 2000.0f, 8000.0f };
        std::array<float, numEqBands> peqGain {};   // dB
        std::array<float, numEqBands> peqQ { 1.0f, 1.0f, 1.0f, 1.0f };
        float gateThreshold = -80.0f;
        float tuneAmount = 0.0f;
        int tuneRoot = 0, tuneScale = 0;
        int rhythmMode = 0;
        float rhythmMix = 1.0f;
        float maximize = 0.0f;
        std::array<int, numSends - 1> moreSendTo {};      // envíos 2 y 3
        std::array<float, numSends - 1> moreSendLevel {};
        bool sendOnly = false;      // solo suena por el envío (agrupar pistas en un "bus")
        bool limiter = false;
        // Studoo 2.2
        float flangerMix = 0.0f, phaserMix = 0.0f, modRate = 0.5f;
        float stereoWidth = 1.0f;
        float transAttack = 0.0f, transSustain = 0.0f;
        float multiband = 0.0f;
        float vocoderMix = 0.0f;
        int vocoderSource = 0;      // 0 = sin vocoder
        int peakTarget = 0;         // 0 = sin controlador de picos
        int peakParam = 0;
        float peakAmount = 0.0f;
        // Studoo 2.4
        float bitcrush = 0.0f, deEss = 0.0f, tape = 0.0f, envFilter = 0.0f;
        int roomType = 0;           // 0 = sin reverb de sala
        float roomMix = 0.3f;
        // Studoo 2.4: patcher de efectos (el montaje está en Snapshot::trackPatches)
        bool patchOn = false;
        std::array<float, patch::numMacros> patchMacros {};
        // Studoo 2.5
        bool phaseInvert = false, mono = false, swapLR = false;
        float enhance = 0.0f;
    };

    // Formas de las curvas de automatización y del LFO
    namespace curves
    {
        enum { straight = 0, smooth, step, fast, slow, numShapes };
        // t de 0 a 1 dentro de un tramo -> cuánto se ha avanzado (0..1)
        inline double shapeT (int shape, double t)
        {
            switch (shape)
            {
                case smooth: return t * t * (3.0 - 2.0 * t);
                case step:   return t < 1.0 ? 0.0 : 1.0;
                case fast:   return 1.0 - (1.0 - t) * (1.0 - t) * (1.0 - t);
                case slow:   return t * t * t;
                default:     return t;
            }
        }
        // Onda del LFO (fase 0..1) -> -1..1
        inline double lfoWave (int shape, double phase)
        {
            phase -= std::floor (phase);
            switch (shape)
            {
                case 2:  return 1.0 - 4.0 * std::abs (phase - 0.5);
                case 3:  return 2.0 * phase - 1.0;
                case 4:  return phase < 0.5 ? 1.0 : -1.0;
                default: return std::sin (phase * juce::MathConstants<double>::twoPi);
            }
        }
    }

    struct LaneSnap
    {
        AutomationTarget target;
        int channelIndex = -1; // si el destino es un canal
        std::vector<std::pair<double, float>> points; // (tiempo en pasos, valor 0..1), ordenados
        std::vector<int> shapes;                      // forma de cada tramo (desde ese punto al siguiente)
        int lfoShape = 0;                             // 0 = sin LFO
        double lfoSteps = 16.0;
        float lfoDepth = 0.25f;
        // Bloques de automatización en la Playlist: si hay, la curva se lee dentro de cada bloque
        // (tiempo desde el principio del bloque) y fuera de ellos se queda el último valor
        struct Block { double start, length; };
        std::vector<Block> blocks;   // ordenados por inicio

        // Lee una línea del proyecto (puntos, formas y LFO), con valores seguros
        static LaneSnap fromTree (const juce::ValueTree& lane);

        float valueAt (double time) const
        {
            if (! blocks.empty())
            {
                const Block* last = nullptr;
                for (auto& b : blocks)
                {
                    if (b.start > time) break;
                    last = &b;
                }
                if (last == nullptr)
                    return localAt (0.0);
                return localAt (juce::jmin (time - last->start, last->length));
            }
            return localAt (time);
        }

        // Curva + LFO
        float localAt (double time) const
        {
            if (lfoShape <= 0)
                return curveAt (time);
            const float base = points.empty() ? 0.5f : curveAt (time);
            const double w = curves::lfoWave (lfoShape, time / juce::jmax (0.25, lfoSteps));
            return juce::jlimit (0.0f, 1.0f, base + lfoDepth * (float) w);
        }

        float curveAt (double time) const
        {
            if (points.empty()) return 0.0f;
            if (time <= points.front().first) return points.front().second;
            if (time >= points.back().first)  return points.back().second;
            for (size_t i = 1; i < points.size(); ++i)
                if (time < points[i].first)
                {
                    const auto& a = points[i - 1];
                    const auto& b = points[i];
                    const double span = b.first - a.first;
                    const double t = span > 0.0 ? (time - a.first) / span : 0.0;
                    const int shape = i - 1 < shapes.size() ? shapes[i - 1] : 0;
                    return (float) (a.second + (b.second - a.second) * curves::shapeT (shape, t));
                }
            return points.back().second;
        }
    };

    struct Snapshot
    {
        double bpm = 140.0;
        float swing = 0.0f;          // 0..1: retrasa las semicorcheas pares
        bool metronome = false;
        bool songMode = false;
        int currentPatternIndex = 0;
        double songLength = 16.0;
        int stepsPerBar = 16;        // compás de la canción (16 = 4/4, 12 = 3/4 o 6/8...)
        double loopStart = 0.0, loopEnd = 0.0;   // zona que se repite en modo canción (si loopEnd > loopStart)
        int tempoLane = -1;          // automatización del tempo (índice en 'lanes', -1 = no hay)

        // Tempo en una posición de la canción (con la automatización de tempo, si hay)
        double bpmAt (double steps) const
        {
            if (tempoLane < 0 || tempoLane >= (int) lanes.size())
                return bpm;
            return AutomationTarget::fromNormalised (AutomationTarget::Param::bpm, lanes[(size_t) tempoLane].valueAt (steps));
        }

        std::vector<ChannelSnap> channels;
        std::vector<PatternSnap> patterns;
        std::vector<ClipSnap> clips;
        std::array<TrackParams, numMixerTracks> mixer;
        std::array<std::shared_ptr<const PatchDesc>, numMixerTracks> trackPatches;   // patcher de efectos de cada pista
        std::vector<LaneSnap> lanes;

        static std::shared_ptr<Snapshot> build (const juce::ValueTree& projectState);
    };
}
