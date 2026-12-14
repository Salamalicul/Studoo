#include "Patcher.h"
#include <cstring>
#include <map>

namespace studoo
{
using namespace patch;

namespace
{
    constexpr int sub = 32;   // muestras de cada trocito

    // Volumen que pasa de g0 a g1 a lo largo del trocito (sin clics)
    void rampAdd (float* dst, const float* src, int n, float g0, float g1)
    {
        const float step = (g1 - g0) / (float) juce::jmax (1, n);
        float g = g0;
        for (int i = 0; i < n; ++i, g += step)
            dst[i] += src[i] * g;
    }
    void rampMul (float* d, int n, float g0, float g1)
    {
        const float step = (g1 - g0) / (float) juce::jmax (1, n);
        float g = g0;
        for (int i = 0; i < n; ++i, g += step)
            d[i] *= g;
    }
    // Pasos de cada opción de "Sincronizar"/"Ritmo"
    double syncSteps (int choice)
    {
        static const double s[] = { 0.0, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0 };
        return s[juce::jlimit (0, 7, choice)];
    }
}

struct PatchGraph::Context
{
    double sr = 44100.0, tempo = 120.0;
    double pos = 0.0;              // en pasos, al empezar el trocito
    double stepsPerSample = 0.0;
    bool playing = false;          // la canción está sonando (lo sincronizado se alinea con ella)
    const std::array<float, numMacros>* macros = nullptr;
    const juce::AudioBuffer<float>* input = nullptr;
    int inputOffset = 0;
    bool effect = false;
    juce::Random* random = nullptr;
};

struct PatchGraph::Node
{
    virtual ~Node() = default;

    int id = 0, kind = -1;
    const KindDef* def = nullptr;
    std::array<float, maxParams> base {}, baseNorm {}, cur {};
    std::vector<std::vector<Input>> audioInputs;
    std::vector<Input> midiInputs;
    std::vector<Mod> mods;
    std::vector<juce::AudioBuffer<float>> ins;
    juce::AudioBuffer<float> out;
    juce::MidiBuffer midiIn, midiOut;
    float ctl = 0.0f;
    double sr = 44100.0;
    bool isNotes = false, isOut = false;

    void allocate (double sampleRate)
    {
        sr = sampleRate;
        ins.assign ((size_t) def->audioIns, juce::AudioBuffer<float> (2, sub));
        out.setSize (2, def->audioOuts > 0 ? sub : 1);
        out.clear();
        midiIn.ensureSize (2048);
        midiOut.ensureSize (2048);
        prepare();
    }

    void setBase (const std::array<float, maxParams>& p)
    {
        base = p;
        for (size_t i = 0; i < def->params.size(); ++i)
            baseNorm[i] = toNorm (def->params[i], base[i]);
        cur = base;
    }

    virtual void prepare() {}
    virtual void process (int n, Context&) = 0;
    virtual void notesOff() {}

    // Copia la entrada de sonido 0 a la salida (para los efectos)
    void passIn (int n)
    {
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, 0, ins[0], c, 0, n);
    }
};

namespace
{
    using Node = PatchGraph::Node;
    using Ctx = PatchGraph::Context;

    // =========================================================================
    //  Entradas y salida
    // =========================================================================
    struct NotesNode : Node { void process (int, Ctx&) override {} };   // el grafo le pone las notas

    struct AudioInNode : Node
    {
        void process (int n, Ctx& c) override
        {
            if (c.effect && c.input != nullptr)
                for (int ch = 0; ch < 2; ++ch)
                    out.copyFrom (ch, 0, *c.input, juce::jmin (ch, c.input->getNumChannels() - 1), c.inputOffset, n);
            else
                out.clear (0, n);
        }
    };

    struct OutNode : Node { void process (int, Ctx&) override {} };     // el grafo suma su entrada

    // =========================================================================
    //  Notas
    // =========================================================================
    // Base: recuerda qué hizo con cada nota encendida para apagar exactamente lo mismo
    struct NoteMapNode : Node
    {
        std::array<std::array<int, 4>, 128> made {};
        std::array<int, 128> count {};

        virtual int map (int note, float& velocity, std::array<int, 4>& outNotes, Ctx&) = 0;

        void process (int, Ctx& c) override
        {
            for (const auto meta : midiIn)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn())
                {
                    const int note = m.getNoteNumber();
                    float vel = m.getFloatVelocity();
                    std::array<int, 4> notes {};
                    const int k = map (note, vel, notes, c);
                    // Si la nota ya sonaba, apaga lo de antes
                    for (int i = 0; i < count[(size_t) note]; ++i)
                        midiOut.addEvent (juce::MidiMessage::noteOff (m.getChannel(), made[(size_t) note][(size_t) i]), meta.samplePosition);
                    count[(size_t) note] = k;
                    for (int i = 0; i < k; ++i)
                    {
                        made[(size_t) note][(size_t) i] = notes[(size_t) i];
                        midiOut.addEvent (juce::MidiMessage::noteOn (m.getChannel(), notes[(size_t) i], juce::jlimit (0.01f, 1.0f, vel)),
                                          meta.samplePosition);
                    }
                }
                else if (m.isNoteOff())
                {
                    const int note = m.getNoteNumber();
                    for (int i = 0; i < count[(size_t) note]; ++i)
                        midiOut.addEvent (juce::MidiMessage::noteOff (m.getChannel(), made[(size_t) note][(size_t) i]), meta.samplePosition);
                    count[(size_t) note] = 0;
                }
                else
                {
                    midiOut.addEvent (m, meta.samplePosition);   // controles (pan, deslizar...) pasan tal cual
                }
            }
        }

        void notesOff() override { count.fill (0); }
    };

    struct TransposeNode : NoteMapNode
    {
        int map (int note, float&, std::array<int, 4>& o, Ctx&) override
        {
            const int t = note + (int) cur[0];
            if (t < 0 || t > 127) return 0;
            o[0] = t;
            return 1;
        }
    };

    struct ChordNode : NoteMapNode
    {
        int map (int note, float& vel, std::array<int, 4>& o, Ctx&) override
        {
            static const int shapes[8][4] = { { 0, 4, 7, -1 }, { 0, 3, 7, -1 }, { 0, 7, 12, -1 }, { 0, 4, 7, 10 },
                                              { 0, 3, 7, 10 }, { 0, 5, 7, -1 }, { 0, 12, 24, -1 }, { 0, 4, 7, 14 } };
            const int type = juce::jlimit (0, 7, (int) cur[0]);
            int k = 0;
            for (int i = 0; i < 4; ++i)
            {
                int iv = shapes[type][i];
                if (iv < 0) break;
                if (i == 1 && cur[1] > 0.5f && type != 6) iv += 12;   // abierto: la segunda nota una octava arriba
                const int t = note + iv;
                if (t >= 0 && t <= 127) o[(size_t) k++] = t;
            }
            vel *= k > 2 ? 0.8f : 0.9f;   // un acorde suena más fuerte: lo compensamos un poco
            return k;
        }
    };

    struct SplitNode : NoteMapNode
    {
        int map (int note, float&, std::array<int, 4>& o, Ctx&) override
        {
            const int lo = (int) juce::jmin (cur[0], cur[1]), hi = (int) juce::jmax (cur[0], cur[1]);
            if (note < lo || note > hi) return 0;
            o[0] = note;
            return 1;
        }
    };

    struct VelocityNode : NoteMapNode
    {
        int map (int note, float& vel, std::array<int, 4>& o, Ctx& c) override
        {
            vel *= cur[0];
            if (cur[1] > 0.0f && c.random != nullptr)
                vel += (c.random->nextFloat() * 2.0f - 1.0f) * cur[1] * 0.3f;
            o[0] = note;
            return 1;
        }
    };

    struct ArpNode : Node
    {
        struct Held { int note; float vel; };
        std::array<Held, 32> held {};
        int numHeld = 0;
        std::array<int, 128> order {};   // notas del arpegio (ya con octavas)
        int numOrder = 0, index = -1, direction = 1, playing = -1, channel = 1;
        float playingVel = 0.8f;
        double phase = 0.0;              // pasos desde la última nota
        double offAt = -1.0;
        bool restart = true;

        void rebuild (Ctx& c)
        {
            std::array<Held, 32> sorted = held;
            const int mode = (int) cur[1];
            if (mode != 4)
                std::sort (sorted.begin(), sorted.begin() + numHeld, [] (const Held& a, const Held& b) { return a.note < b.note; });
            numOrder = 0;
            const int octaves = juce::jlimit (1, 4, (int) cur[2]);
            for (int o = 0; o < octaves; ++o)
                for (int i = 0; i < numHeld && numOrder < 128; ++i)
                {
                    const int n = sorted[(size_t) i].note + 12 * o;
                    if (n <= 127) order[(size_t) numOrder++] = n;
                }
            juce::ignoreUnused (c);
        }

        float velocityOf (int note) const
        {
            for (int i = 0; i < numHeld; ++i)
                if (held[(size_t) i].note % 12 == note % 12) return held[(size_t) i].vel;
            return 0.8f;
        }

        int next (Ctx& c)
        {
            if (numOrder == 0) return -1;
            const int mode = (int) cur[1];
            if (mode == 3 && c.random != nullptr)
                return order[(size_t) c.random->nextInt (numOrder)];
            if (mode == 1)
                index = index <= 0 || index >= numOrder ? numOrder - 1 : index - 1;
            else if (mode == 2 && numOrder > 1)
            {
                if (index < 0 || index >= numOrder) { index = 0; direction = 1; }
                else
                {
                    if (index + direction >= numOrder || index + direction < 0) direction = -direction;
                    index += direction;
                }
            }
            else
                index = index < 0 || index + 1 >= numOrder ? 0 : index + 1;
            return order[(size_t) juce::jlimit (0, numOrder - 1, index)];
        }

        void stopNote (int at)
        {
            if (playing >= 0)
                midiOut.addEvent (juce::MidiMessage::noteOff (channel, playing), at);
            playing = -1;
            offAt = -1.0;
        }

        void process (int n, Ctx& c) override
        {
            static const double rates[] = { 4.0, 2.0, 4.0 / 3.0, 1.0, 0.5 };
            const double rate = rates[juce::jlimit (0, 4, (int) cur[0])];
            const double gate = juce::jlimit (0.05, 1.0, (double) cur[3]) * rate;

            // Las notas que llegan (ordenadas por tiempo) y el reloj del arpegio, muestra a muestra
            auto it = midiIn.begin();
            for (int i = 0; i < n; ++i)
            {
                while (it != midiIn.end() && (*it).samplePosition <= i)
                {
                    const auto m = (*it).getMessage();
                    if (m.isNoteOn())
                    {
                        channel = m.getChannel();
                        bool already = false;
                        for (int k = 0; k < numHeld; ++k) already = already || held[(size_t) k].note == m.getNoteNumber();
                        if (! already && numHeld < 32)
                        {
                            if (numHeld == 0) restart = true;
                            held[(size_t) numHeld++] = { m.getNoteNumber(), m.getFloatVelocity() };
                            rebuild (c);
                        }
                    }
                    else if (m.isNoteOff())
                    {
                        for (int k = 0; k < numHeld; ++k)
                            if (held[(size_t) k].note == m.getNoteNumber())
                            {
                                for (int j = k; j + 1 < numHeld; ++j) held[(size_t) j] = held[(size_t) j + 1];
                                --numHeld;
                                break;
                            }
                        rebuild (c);
                        if (numHeld == 0) { stopNote (i); index = -1; }
                    }
                    ++it;
                }

                if (numHeld > 0)
                {
                    if (restart) { phase = rate; restart = false; }
                    if (phase >= rate)
                    {
                        phase -= rate;
                        stopNote (i);
                        const int note = next (c);
                        if (note >= 0)
                        {
                            playingVel = velocityOf (note);
                            midiOut.addEvent (juce::MidiMessage::noteOn (channel, note, juce::jlimit (0.05f, 1.0f, playingVel)), i);
                            playing = note;
                            offAt = gate;
                        }
                    }
                    if (playing >= 0 && offAt >= 0.0 && phase >= offAt && offAt < rate - 1.0e-6)
                        stopNote (i);
                    phase += c.stepsPerSample;
                }
            }
        }

        void notesOff() override { numHeld = 0; numOrder = 0; playing = -1; index = -1; }
    };

    // =========================================================================
    //  Instrumentos
    // =========================================================================
    struct SynthNode : Node
    {
        SynthInstrument inst;
        ChannelSnap snap;
        std::array<float, maxParams> applied {};
        float lastGain = -1.0f;

        void prepare() override { inst.prepare (sr, sub); applied.fill (-12345.0f); }

        void process (int n, Ctx&) override
        {
            if (cur != applied)
            {
                applied = cur;
                auto& s = snap.synth;
                s.wave = juce::jlimit (0, 8, (int) cur[0]);
                s.cutoff = cur[1]; s.resonance = cur[2];
                s.attack = cur[3]; s.decay = cur[4]; s.sustain = cur[5]; s.release = cur[6];
                s.detune = cur[7]; s.timbre = cur[8];
                inst.setParameters (snap);
            }
            out.clear (0, n);
            inst.render (out, midiIn, n);
            const float g = cur[9];
            if (lastGain < 0.0f) lastGain = g;
            for (int c = 0; c < 2; ++c) rampMul (out.getWritePointer (c), n, lastGain, g);
            lastGain = g;
        }
        void notesOff() override { inst.allNotesOff(); }
    };

    struct BassNode : Node
    {
        Bass808Instrument inst;
        ChannelSnap snap;
        float lastGain = -1.0f;
        void prepare() override { inst.prepare (sr, sub); }
        void process (int n, Ctx&) override
        {
            snap.bass.decay = cur[0]; snap.bass.glide = cur[1]; snap.bass.drive = cur[2];
            inst.setParameters (snap);
            out.clear (0, n);
            inst.render (out, midiIn, n);
            const float g = cur[3];
            if (lastGain < 0.0f) lastGain = g;
            for (int c = 0; c < 2; ++c) rampMul (out.getWritePointer (c), n, lastGain, g);
            lastGain = g;
        }
        void notesOff() override { inst.allNotesOff(); }
    };

    struct NoiseNode : Node
    {
        float env = 0.0f, vel = 0.0f;
        bool attacking = false;
        float b0 = 0, b1 = 0, b2 = 0, lp = 0;
        juce::Random rnd;
        void process (int n, Ctx&) override
        {
            const float aRate = 1.0f / (float) juce::jmax (1.0, cur[1] * sr);
            const float dMul = std::exp (-1.0f / (float) juce::jmax (1.0, cur[2] * sr * 0.25));
            const int colour = (int) cur[0];
            const float lpk = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 300.0f / (float) sr);
            auto it = midiIn.begin();
            float* l = out.getWritePointer (0);
            float* r = out.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                while (it != midiIn.end() && (*it).samplePosition <= i)
                {
                    const auto m = (*it).getMessage();
                    if (m.isNoteOn()) { attacking = true; vel = m.getFloatVelocity(); }
                    ++it;
                }
                if (attacking) { env += aRate; if (env >= 1.0f) { env = 1.0f; attacking = false; } }
                else env *= dMul;
                float w = rnd.nextFloat() * 2.0f - 1.0f;
                if (colour == 1)
                {
                    b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;
                    w = (b0 + b1 + b2 + w * 0.1848f) * 0.25f;
                }
                else if (colour == 2)
                {
                    lp += (w - lp) * lpk;
                    w = lp * 3.0f;
                }
                const float s = w * env * vel * cur[3] * 0.5f;
                l[i] = s;
                r[i] = s;
            }
        }
        void notesOff() override { env = 0.0f; attacking = false; }
    };

    // =========================================================================
    //  Efectos
    // =========================================================================
    struct FilterNode : Node
    {
        juce::dsp::StateVariableTPTFilter<float> f;
        int lastType = -1;
        void prepare() override { f.prepare ({ sr, (juce::uint32) sub, 2 }); }
        void process (int n, Ctx&) override
        {
            passIn (n);
            const int type = (int) cur[0];
            if (type != lastType)
            {
                lastType = type;
                f.setType (type == 1 ? juce::dsp::StateVariableTPTFilterType::highpass
                         : type == 2 ? juce::dsp::StateVariableTPTFilterType::bandpass
                                     : juce::dsp::StateVariableTPTFilterType::lowpass);
            }
            f.setCutoffFrequency (juce::jlimit (20.0f, (float) (sr * 0.45), cur[1]));
            f.setResonance (0.6f + cur[2] * 8.0f);
            juce::dsp::AudioBlock<float> block (out);
            auto b = block.getSubBlock (0, (size_t) n);
            f.process (juce::dsp::ProcessContextReplacing<float> (b));
        }
        void notesOff() override {}
    };

    struct DriveNode : Node
    {
        std::array<float, 2> tone {};
        void process (int n, Ctx&) override
        {
            const float k = 1.0f + cur[0] * 14.0f;
            const float norm = 1.0f / std::tanh (k);
            const float a = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * cur[1] / (float) sr);
            const float mix = cur[2];
            for (int c = 0; c < 2; ++c)
            {
                const float* in = ins[0].getReadPointer (c);
                float* o = out.getWritePointer (c);
                for (int i = 0; i < n; ++i)
                {
                    const float wet = std::tanh (in[i] * k) * norm;
                    tone[(size_t) c] += (wet - tone[(size_t) c]) * a;
                    o[i] = in[i] * (1.0f - mix) + tone[(size_t) c] * mix * (1.0f / (1.0f + cur[0] * 0.5f));
                }
            }
        }
    };

    struct DelayNode : Node
    {
        juce::AudioBuffer<float> line;
        int write = 0;
        void prepare() override { line.setSize (2, (int) (sr * 6.0) + 1); line.clear(); write = 0; }
        void process (int n, Ctx& c) override
        {
            static const double steps[] = { 1.0, 2.0, 3.0, 4.0, 8.0, 16.0 };
            const double secs = steps[juce::jlimit (0, 5, (int) cur[0])] * 60.0 / (c.tempo * 4.0);
            const int len = line.getNumSamples();
            const int d = juce::jlimit (1, len - 1, (int) (secs * sr));
            const float fb = cur[1], mix = cur[3];
            const bool ping = cur[2] > 0.5f;
            float* dl = line.getWritePointer (0);
            float* dr = line.getWritePointer (1);
            const float* il = ins[0].getReadPointer (0);
            const float* ir = ins[0].getReadPointer (1);
            float* ol = out.getWritePointer (0);
            float* orr = out.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const int rp = (write - d + len) % len;
                const float yl = dl[rp], yr = dr[rp];
                if (ping)
                {
                    dl[write] = (il[i] + ir[i]) * 0.5f + yr * fb;
                    dr[write] = yl * fb;
                }
                else
                {
                    dl[write] = il[i] + yl * fb;
                    dr[write] = ir[i] + yr * fb;
                }
                ol[i] = il[i] * (1.0f - mix * 0.5f) + yl * mix;
                orr[i] = ir[i] * (1.0f - mix * 0.5f) + yr * mix;
                write = (write + 1) % len;
            }
        }
        void notesOff() override {}
    };

    struct ReverbNode : Node
    {
        juce::Reverb reverb;
        juce::Reverb::Parameters last;
        void prepare() override { reverb.setSampleRate (sr); last.roomSize = -1.0f; }
        void process (int n, Ctx&) override
        {
            juce::Reverb::Parameters p;
            p.roomSize = cur[0]; p.damping = cur[1]; p.width = cur[2];
            p.wetLevel = cur[3]; p.dryLevel = 1.0f - cur[3] * 0.5f;
            if (p.roomSize != last.roomSize || p.damping != last.damping || p.width != last.width
                || p.wetLevel != last.wetLevel || p.dryLevel != last.dryLevel)
            {
                reverb.setParameters (p);
                last = p;
            }
            passIn (n);
            reverb.processStereo (out.getWritePointer (0), out.getWritePointer (1), n);
        }
    };

    struct ChorusNode : Node
    {
        juce::dsp::Chorus<float> chorus;
        void prepare() override
        {
            chorus.prepare ({ sr, (juce::uint32) sub, 2 });
            chorus.setCentreDelay (7.0f);
            chorus.setFeedback (0.0f);
        }
        void process (int n, Ctx&) override
        {
            chorus.setRate (cur[0]);
            chorus.setDepth (cur[1]);
            chorus.setMix (cur[2]);
            passIn (n);
            juce::dsp::AudioBlock<float> block (out);
            auto b = block.getSubBlock (0, (size_t) n);
            chorus.process (juce::dsp::ProcessContextReplacing<float> (b));
        }
    };

    struct CrusherNode : Node
    {
        std::array<float, 2> held {};
        int counter = 0;
        void process (int n, Ctx&) override
        {
            const float levels = std::pow (2.0f, cur[0] - 1.0f);
            const int reduce = juce::jmax (1, (int) cur[1]);
            const float mix = cur[2];
            const float* il = ins[0].getReadPointer (0);
            const float* ir = ins[0].getReadPointer (1);
            float* ol = out.getWritePointer (0);
            float* orr = out.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                if (counter <= 0)
                {
                    held[0] = std::round (il[i] * levels) / levels;
                    held[1] = std::round (ir[i] * levels) / levels;
                    counter = reduce;
                }
                --counter;
                ol[i] = il[i] * (1.0f - mix) + held[0] * mix;
                orr[i] = ir[i] * (1.0f - mix) + held[1] * mix;
            }
        }
    };

    struct GainNode : Node
    {
        float gl = -1.0f, gr = -1.0f;
        void process (int n, Ctx&) override
        {
            const float g = cur[0] <= -47.9f ? 0.0f : juce::Decibels::decibelsToGain (cur[0]);
            const float angle = (juce::jlimit (-1.0f, 1.0f, cur[1]) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
            const float nl = g * std::cos (angle) * juce::MathConstants<float>::sqrt2;
            const float nr = g * std::sin (angle) * juce::MathConstants<float>::sqrt2;
            if (gl < 0.0f) { gl = nl; gr = nr; }
            passIn (n);
            rampMul (out.getWritePointer (0), n, gl, nl);
            rampMul (out.getWritePointer (1), n, gr, nr);
            gl = nl; gr = nr;
        }
    };

    struct CompNode : Node
    {
        juce::dsp::Compressor<float> comp;
        float lastMakeup = -1.0f;
        void prepare() override { comp.prepare ({ sr, (juce::uint32) sub, 2 }); }
        void process (int n, Ctx&) override
        {
            comp.setThreshold (cur[0]);
            comp.setRatio (juce::jmax (1.0f, cur[1]));
            comp.setAttack (cur[2]);
            comp.setRelease (cur[3]);
            passIn (n);
            juce::dsp::AudioBlock<float> block (out);
            auto b = block.getSubBlock (0, (size_t) n);
            comp.process (juce::dsp::ProcessContextReplacing<float> (b));
            const float m = juce::Decibels::decibelsToGain (cur[4]);
            if (lastMakeup < 0.0f) lastMakeup = m;
            for (int c = 0; c < 2; ++c) rampMul (out.getWritePointer (c), n, lastMakeup, m);
            lastMakeup = m;
        }
    };

    struct WidthNode : Node
    {
        void process (int n, Ctx&) override
        {
            const float w = cur[0];
            const float* il = ins[0].getReadPointer (0);
            const float* ir = ins[0].getReadPointer (1);
            float* ol = out.getWritePointer (0);
            float* orr = out.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float m = (il[i] + ir[i]) * 0.5f, s = (il[i] - ir[i]) * 0.5f * w;
                ol[i] = m + s;
                orr[i] = m - s;
            }
        }
    };

    struct RingNode : Node
    {
        double phase = 0.0;
        void process (int n, Ctx&) override
        {
            const double inc = cur[0] / sr;
            const float mix = cur[1];
            const float* il = ins[0].getReadPointer (0);
            const float* ir = ins[0].getReadPointer (1);
            float* ol = out.getWritePointer (0);
            float* orr = out.getWritePointer (1);
            for (int i = 0; i < n; ++i)
            {
                const float m = (float) std::sin (phase * juce::MathConstants<double>::twoPi);
                phase += inc;
                if (phase >= 1.0) phase -= 1.0;
                ol[i] = il[i] * (1.0f - mix) + il[i] * m * mix;
                orr[i] = ir[i] * (1.0f - mix) + ir[i] * m * mix;
            }
        }
    };

    // =========================================================================
    //  Mezclar
    // =========================================================================
    struct MixerNode : Node
    {
        std::array<float, 4> last { -1.0f, -1.0f, -1.0f, -1.0f };
        void process (int n, Ctx&) override
        {
            out.clear (0, n);
            for (int k = 0; k < 4; ++k)
            {
                const float g = cur[(size_t) k];
                if (last[(size_t) k] < 0.0f) last[(size_t) k] = g;
                if (! audioInputs[(size_t) k].empty())
                    for (int c = 0; c < 2; ++c)
                        rampAdd (out.getWritePointer (c), ins[(size_t) k].getReadPointer (c), n, last[(size_t) k], g);
                last[(size_t) k] = g;
            }
        }
    };

    struct XfadeNode : Node
    {
        float last = -1.0f;
        void process (int n, Ctx&) override
        {
            const float x = cur[0];
            if (last < 0.0f) last = x;
            out.clear (0, n);
            for (int c = 0; c < 2; ++c)
            {
                rampAdd (out.getWritePointer (c), ins[0].getReadPointer (c), n, 1.0f - last, 1.0f - x);
                rampAdd (out.getWritePointer (c), ins[1].getReadPointer (c), n, last, x);
            }
            last = x;
        }
    };

    // =========================================================================
    //  Control
    // =========================================================================
    struct LfoNode : Node
    {
        double phase = 0.0;
        float held = 0.0f;
        juce::Random rnd;
        void process (int n, Ctx& c) override
        {
            for (const auto meta : midiIn)
                if (meta.getMessage().isNoteOn() && cur[3] > 0.5f)
                    phase = 0.0;
            const double steps = syncSteps ((int) cur[2]);
            double inc;
            if (steps > 0.0)
            {
                inc = c.stepsPerSample / steps * n;   // ciclos por trocito siguiendo el tempo
                if (c.playing && cur[3] < 0.5f)       // con la canción en marcha, va a la par con los compases
                    phase = c.pos / steps - std::floor (c.pos / steps);
            }
            else
                inc = cur[1] * n / sr;
            const double before = phase;
            phase += inc;
            if (phase >= 1.0)
            {
                phase -= std::floor (phase);
                held = rnd.nextFloat() * 2.0f - 1.0f;
            }
            const double p = before;
            switch ((int) cur[0])
            {
                case 1:  ctl = (float) (1.0 - 4.0 * std::abs (p - 0.5)); break;
                case 2:  ctl = (float) (2.0 * p - 1.0); break;
                case 3:  ctl = p < 0.5 ? 1.0f : -1.0f; break;
                case 4:  ctl = held; break;
                default: ctl = (float) std::sin (p * juce::MathConstants<double>::twoPi); break;
            }
        }
    };

    struct EnvNode : Node
    {
        juce::ADSR adsr;
        int heldNotes = 0;
        void prepare() override { adsr.setSampleRate (sr); }
        void process (int n, Ctx&) override
        {
            adsr.setParameters ({ cur[0], cur[1], cur[2], cur[3] });
            for (const auto meta : midiIn)
            {
                const auto m = meta.getMessage();
                if (m.isNoteOn()) { ++heldNotes; adsr.noteOn(); }
                else if (m.isNoteOff()) { heldNotes = juce::jmax (0, heldNotes - 1); if (heldNotes == 0) adsr.noteOff(); }
            }
            float v = ctl;
            for (int i = 0; i < n; ++i)
                v = adsr.getNextSample();
            ctl = v;
        }
        void notesOff() override { heldNotes = 0; adsr.reset(); ctl = 0.0f; }
    };

    struct FollowerNode : Node
    {
        float env = 0.0f;
        void process (int n, Ctx&) override
        {
            const float level = juce::jmax (ins[0].getMagnitude (0, 0, n), ins[0].getMagnitude (1, 0, n));
            const float ms = level > env ? cur[1] : cur[2];
            const float k = 1.0f - std::exp (-(float) n / (float) juce::jmax (1.0, ms * 0.001 * sr));
            env += (level - env) * k;
            ctl = juce::jlimit (0.0f, 1.0f, env * cur[0]);
        }
    };

    struct MacroNode : Node
    {
        void process (int, Ctx& c) override
        {
            ctl = c.macros != nullptr ? (*c.macros)[(size_t) juce::jlimit (0, numMacros - 1, (int) cur[0])] : 0.0f;
        }
    };

    struct NoteDataNode : Node
    {
        juce::Random rnd;
        void process (int, Ctx&) override
        {
            for (const auto meta : midiIn)
            {
                const auto m = meta.getMessage();
                if (! m.isNoteOn()) continue;
                const int what = (int) cur[0];
                ctl = what == 0 ? m.getFloatVelocity() : what == 1 ? (float) m.getNoteNumber() / 127.0f : rnd.nextFloat();
            }
        }
    };

    struct StepsNode : Node
    {
        bool first = true;
        void process (int, Ctx& c) override
        {
            static const double len[] = { 1.0, 2.0, 4.0, 8.0 };
            const double stepLen = len[juce::jlimit (0, 3, (int) cur[8])];
            const int idx = (int) std::fmod (std::floor (juce::jmax (0.0, c.pos) / stepLen), 8.0);
            const float target = cur[(size_t) juce::jlimit (0, 7, idx)];
            const float smooth = cur[9];
            if (first || smooth < 0.01f) { ctl = target; first = false; }
            else
            {
                const double seconds = smooth * 0.05 + 0.0005;
                ctl += (target - ctl) * (float) (1.0 - std::exp (-(double) sub / (seconds * sr)));
            }
        }
    };

    std::unique_ptr<Node> makeNode (const juce::String& id)
    {
        if (id == "notes")     return std::make_unique<NotesNode>();
        if (id == "audioIn")   return std::make_unique<AudioInNode>();
        if (id == "out")       return std::make_unique<OutNode>();
        if (id == "transpose") return std::make_unique<TransposeNode>();
        if (id == "chord")     return std::make_unique<ChordNode>();
        if (id == "arp")       return std::make_unique<ArpNode>();
        if (id == "split")     return std::make_unique<SplitNode>();
        if (id == "velocity")  return std::make_unique<VelocityNode>();
        if (id == "synth")     return std::make_unique<SynthNode>();
        if (id == "bass808")   return std::make_unique<BassNode>();
        if (id == "noise")     return std::make_unique<NoiseNode>();
        if (id == "filter")    return std::make_unique<FilterNode>();
        if (id == "drive")     return std::make_unique<DriveNode>();
        if (id == "delay")     return std::make_unique<DelayNode>();
        if (id == "reverb")    return std::make_unique<ReverbNode>();
        if (id == "chorus")    return std::make_unique<ChorusNode>();
        if (id == "crusher")   return std::make_unique<CrusherNode>();
        if (id == "gain")      return std::make_unique<GainNode>();
        if (id == "comp")      return std::make_unique<CompNode>();
        if (id == "width")     return std::make_unique<WidthNode>();
        if (id == "ring")      return std::make_unique<RingNode>();
        if (id == "mixer")     return std::make_unique<MixerNode>();
        if (id == "xfade")     return std::make_unique<XfadeNode>();
        if (id == "lfo")       return std::make_unique<LfoNode>();
        if (id == "env")       return std::make_unique<EnvNode>();
        if (id == "follower")  return std::make_unique<FollowerNode>();
        if (id == "macro")     return std::make_unique<MacroNode>();
        if (id == "notedata")  return std::make_unique<NoteDataNode>();
        if (id == "steps")     return std::make_unique<StepsNode>();
        return {};
    }
}

// ============================================================================
PatchGraph::PatchGraph()  { slice.ensureSize (4096); }
PatchGraph::~PatchGraph() = default;

void PatchGraph::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    maxBlock = juce::jmax (sub, maxBlockSize);
    for (auto& n : nodes)
        n->allocate (sr);
}

void PatchGraph::setTransport (double positionSteps, double bpm, bool playing)
{
    tempo = juce::jlimit (20.0, 999.0, std::isfinite (bpm) ? bpm : 120.0);
    transportPos = std::isfinite (positionSteps) ? positionSteps : 0.0;
    transportPlaying = playing;
}

void PatchGraph::setDesc (const std::shared_ptr<const PatchDesc>& desc)
{
    if (desc == nullptr)
    {
        nodes.clear();
        cableAmounts.clear();
        key.clear();
        return;
    }

    if (desc->key == key && desc->nodes.size() == nodes.size())
    {
        // Misma forma: solo cambian las ruedas y las cantidades de los cables
        std::map<int, const PatchDesc::Node*> byId;
        for (auto& n : desc->nodes) byId[n.id] = &n;
        for (auto& n : nodes)
            if (auto it = byId.find (n->id); it != byId.end())
                n->setBase (it->second->params);
        for (size_t i = 0; i < desc->cables.size() && i < cableAmounts.size(); ++i)
            cableAmounts[i] = desc->cables[i].amount;
        return;
    }

    // Forma nueva: reutilizamos las cajas que siguen ahí (así no se corta su sonido)
    std::map<int, std::unique_ptr<Node>> old;
    for (auto& n : nodes)
        old[n->id] = std::move (n);

    std::vector<std::unique_ptr<Node>> fresh;
    std::map<int, int> indexOf;
    for (auto& d : desc->nodes)
    {
        const auto* def = kindDef (d.kind);
        if (def == nullptr) continue;
        std::unique_ptr<Node> node;
        if (auto it = old.find (d.id); it != old.end() && it->second != nullptr && it->second->kind == d.kind)
            node = std::move (it->second);
        else
        {
            node = makeNode (def->id);
            if (node == nullptr) continue;
            node->id = d.id;
            node->kind = d.kind;
            node->def = def;
            node->isNotes = std::strcmp (def->id, "notes") == 0;
            node->isOut = std::strcmp (def->id, "out") == 0;
            node->allocate (sr);
        }
        node->setBase (d.params);
        node->audioInputs.assign ((size_t) def->audioIns, {});
        node->midiInputs.clear();
        node->mods.clear();
        indexOf[d.id] = (int) fresh.size();
        fresh.push_back (std::move (node));
    }

    // Orden: una caja va después de todas las que le mandan algo (los círculos, si los hubiera, al final)
    const size_t count = fresh.size();
    std::vector<std::vector<int>> edges (count);
    std::vector<int> incoming (count, 0);
    for (auto& c : desc->cables)
    {
        auto s = indexOf.find (c.src), d = indexOf.find (c.dst);
        if (s == indexOf.end() || d == indexOf.end()) continue;
        edges[(size_t) s->second].push_back (d->second);
        ++incoming[(size_t) d->second];
    }
    std::vector<int> order, ready;
    for (size_t i = 0; i < count; ++i)
        if (incoming[i] == 0) ready.push_back ((int) i);
    while (! ready.empty())
    {
        const int i = ready.front();
        ready.erase (ready.begin());
        order.push_back (i);
        for (int d : edges[(size_t) i])
            if (--incoming[(size_t) d] == 0) ready.push_back (d);
    }
    for (size_t i = 0; i < count; ++i)
        if (std::find (order.begin(), order.end(), (int) i) == order.end())
            order.push_back ((int) i);

    std::vector<int> position (count);
    for (size_t k = 0; k < order.size(); ++k)
        position[(size_t) order[k]] = (int) k;

    cableAmounts.assign (desc->cables.size(), 1.0f);
    for (size_t ci = 0; ci < desc->cables.size(); ++ci)
    {
        const auto& c = desc->cables[ci];
        cableAmounts[ci] = c.amount;
        auto s = indexOf.find (c.src), d = indexOf.find (c.dst);
        if (s == indexOf.end() || d == indexOf.end()) continue;
        const int srcPos = position[(size_t) s->second];
        auto& dst = *fresh[(size_t) d->second];
        const auto type = inputType (*dst.def, c.dstPort);
        if (type == PortType::audio)
            dst.audioInputs[(size_t) c.dstPort].push_back ({ srcPos, (int) ci });
        else if (type == PortType::midi)
            dst.midiInputs.push_back ({ srcPos, (int) ci });
        else if (type == PortType::control)
            dst.mods.push_back ({ srcPos, (int) ci, c.dstPort - modBase });
    }

    std::vector<std::unique_ptr<Node>> sorted;
    for (int i : order)
        sorted.push_back (std::move (fresh[(size_t) i]));
    nodes.swap (sorted);
    key = desc->key;
    // 'old' y 'sorted' (lo que sobra) se liberan aquí, en el hilo principal
}

void PatchGraph::allNotesOff()
{
    for (auto& n : nodes)
        n->notesOff();
}

float PatchGraph::getControlValue (int nodeId) const
{
    for (auto& n : nodes)
        if (n->id == nodeId)
            return n->ctl;
    return 0.0f;
}

void PatchGraph::process (juce::AudioBuffer<float>& io, const juce::MidiBuffer* midi, int numSamples, bool effect)
{
    if (nodes.empty() || numSamples <= 0)
        return;

    static thread_local juce::Random random;
    Context ctx;
    ctx.sr = sr;
    ctx.tempo = tempo;
    ctx.stepsPerSample = tempo * 4.0 / 60.0 / sr;
    ctx.macros = &macros;
    ctx.input = &io;
    ctx.effect = effect;
    ctx.random = &random;

    ctx.playing = transportPlaying;
    bool hasOut = false;
    for (auto& n : nodes)
        hasOut = hasOut || n->isOut;

    const int ioChannels = juce::jmin (2, io.getNumChannels());
    double pos = transportPlaying ? transportPos : freeClock;

    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = juce::jmin (sub, numSamples - start);
        ctx.pos = pos;
        ctx.inputOffset = start;

        slice.clear();
        if (midi != nullptr)
            slice.addEvents (*midi, start, n, -start);
        for (auto& node : nodes)
            node->midiOut.clear();

        float outL[sub], outR[sub];
        std::fill (outL, outL + n, 0.0f);
        std::fill (outR, outR + n, 0.0f);

        for (auto& nodePtr : nodes)
        {
            auto& node = *nodePtr;

            // Sonido que le llega
            for (size_t port = 0; port < node.audioInputs.size(); ++port)
            {
                auto& buf = node.ins[port];
                buf.clear (0, n);
                for (auto& in : node.audioInputs[port])
                {
                    auto& src = *nodes[(size_t) in.node];
                    const float a = cableAmounts[(size_t) in.cable];
                    for (int c = 0; c < 2; ++c)
                        buf.addFrom (c, 0, src.out, c, 0, n, a);
                }
            }
            // Notas que le llegan
            node.midiIn.clear();
            if (node.isNotes)
                node.midiOut.addEvents (slice, 0, n, 0);
            for (auto& in : node.midiInputs)
                node.midiIn.addEvents (nodes[(size_t) in.node]->midiOut, 0, n, 0);
            // Ruedas movidas por cables de control
            node.cur = node.base;
            if (! node.mods.empty())
            {
                std::array<float, maxParams> norm = node.baseNorm;
                std::array<bool, maxParams> moved {};
                for (auto& m : node.mods)
                {
                    norm[(size_t) m.param] += cableAmounts[(size_t) m.cable] * nodes[(size_t) m.node]->ctl;
                    moved[(size_t) m.param] = true;
                }
                for (size_t p = 0; p < node.def->params.size(); ++p)
                    if (moved[p])
                        node.cur[p] = fromNorm (node.def->params[p], norm[p]);
            }

            node.process (n, ctx);

            // La salida se suma a lo que se oye
            if (node.isOut)
            {
                const float g = node.cur[0] <= -47.9f ? 0.0f : juce::Decibels::decibelsToGain (node.cur[0]);
                const float* l = node.ins[0].getReadPointer (0);
                const float* r = node.ins[0].getReadPointer (1);
                for (int i = 0; i < n; ++i)
                {
                    outL[i] += l[i] * g;
                    outR[i] += r[i] * g;
                }
            }
        }

        // Seguridad: nada de valores rotos ni picos enormes
        for (int i = 0; i < n; ++i)
        {
            outL[i] = std::isfinite (outL[i]) ? juce::jlimit (-4.0f, 4.0f, outL[i]) : 0.0f;
            outR[i] = std::isfinite (outR[i]) ? juce::jlimit (-4.0f, 4.0f, outR[i]) : 0.0f;
        }

        if (ioChannels > 0)
        {
            float* l = io.getWritePointer (0, start);
            float* r = io.getWritePointer (ioChannels > 1 ? 1 : 0, start);
            if (effect)
            {
                if (hasOut)
                {
                    std::copy (outL, outL + n, l);
                    if (ioChannels > 1) std::copy (outR, outR + n, r);
                }
            }
            else
            {
                for (int i = 0; i < n; ++i) l[i] += outL[i];
                if (ioChannels > 1) for (int i = 0; i < n; ++i) r[i] += outR[i];
            }
        }
        pos += n * ctx.stepsPerSample;
    }
    if (! transportPlaying)
        freeClock = pos;
    // (Con la canción en marcha, la posición la manda el motor en cada bloque)
}
}
