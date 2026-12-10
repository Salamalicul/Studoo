#include "PitchEditor.h"

namespace studoo
{
namespace pitchedit
{
// ============================================================================
//  Análisis: qué nota suena en cada momento y dónde empieza y acaba cada una
// ============================================================================
Analysis analyse (const juce::AudioBuffer<float>& audio, double sr)
{
    Analysis a;
    const int total = audio.getNumSamples();
    if (total <= 0 || sr <= 0.0)
        return a;

    // Para ir rápido se analiza a unos 11 kHz (de sobra para voces e instrumentos)
    const int decim = juce::jmax (1, juce::roundToInt (sr / 11025.0));
    const double rate = sr / decim;
    std::vector<float> mono ((size_t) (total / decim + 1), 0.0f);
    {
        float lp1 = 0.0f, lp2 = 0.0f;
        const float k = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 2500.0 / sr));
        for (int i = 0; i < total; ++i)
        {
            float v = 0.0f;
            for (int ch = 0; ch < audio.getNumChannels(); ++ch)
                v += audio.getSample (ch, i);
            v /= (float) juce::jmax (1, audio.getNumChannels());
            lp1 += (v - lp1) * k;
            lp2 += (lp1 - lp2) * k;
            if (i % decim == 0)
                mono[(size_t) (i / decim)] = lp2;
        }
    }

    const int frame = juce::jmax (64, (int) (rate * 0.046));          // ventana de unos 46 ms
    const int half = frame / 2;
    const int minTau = juce::jmax (2, (int) (rate / 1000.0));        // hasta 1000 Hz
    const int maxTau = juce::jmin (half - 1, (int) (rate / 70.0));   // desde 70 Hz
    const int hop = juce::jmax (1, (int) (rate * a.hop));
    std::vector<float> d ((size_t) half, 0.0f);

    for (int pos = 0; pos + frame < (int) mono.size(); pos += hop)
    {
        float energy = 0.0f;
        for (int i = 0; i < frame; ++i)
            energy += mono[(size_t) (pos + i)] * mono[(size_t) (pos + i)];
        if (energy / frame < 2.0e-5f)
        {
            a.curve.push_back (-1.0f);   // silencio
            continue;
        }
        // YIN: el retardo en el que la señal más se parece a sí misma
        float running = 0.0f;
        d[0] = 1.0f;
        int best = -1;
        for (int tau = 1; tau <= maxTau; ++tau)
        {
            float sum = 0.0f;
            for (int i = 0; i < half; ++i)
            {
                const float diff = mono[(size_t) (pos + i)] - mono[(size_t) (pos + i + tau)];
                sum += diff * diff;
            }
            running += sum;
            d[(size_t) tau] = running > 0.0f ? sum * (float) tau / running : 1.0f;
            if (best < 0 && tau >= minTau && tau > 2 && d[(size_t) tau - 1] < 0.15f && d[(size_t) tau - 1] < d[(size_t) tau]
                && d[(size_t) tau - 1] <= d[(size_t) tau - 2])
                best = tau - 1;
        }
        if (best < 0)
        {
            a.curve.push_back (-1.0f);   // no hay una nota clara (ruido, una "s"...)
            continue;
        }
        // Ajuste fino entre muestras
        const float y0 = d[(size_t) best - 1], y1 = d[(size_t) best], y2 = d[(size_t) best + 1];
        const float den = y0 - 2.0f * y1 + y2;
        const float shift = std::abs (den) > 1.0e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (y0 - y2) / den) : 0.0f;
        const double hz = rate / ((double) best + shift);
        a.curve.push_back ((float) (69.0 + 12.0 * std::log2 (hz / 440.0)));
    }

    // Notas: trozos seguidos con el tono parecido (se permite algo de vibrato)
    auto median = [] (std::vector<float> v)
    {
        std::sort (v.begin(), v.end());
        return v.empty() ? 0.0f : v[v.size() / 2];
    };
    std::vector<float> current;
    int startFrame = 0;
    auto close = [&] (int endFrame)
    {
        if ((int) current.size() * a.hop >= 0.06)
        {
            Note n;
            n.start = startFrame * a.hop;
            n.end = endFrame * a.hop + frame / rate * 0.5;
            n.midi = median (current);
            n.target = n.midi;
            a.notes.push_back (n);
        }
        current.clear();
    };
    for (int f = 0; f < (int) a.curve.size(); ++f)
    {
        const float m = a.curve[(size_t) f];
        if (m < 0.0f)
        {
            if (! current.empty()) close (f);
            continue;
        }
        if (! current.empty() && std::abs (m - median (std::vector<float> (current.end() - juce::jmin<size_t> (current.size(), 8), current.end()))) > 0.7f)
            close (f);
        if (current.empty())
            startFrame = f;
        current.push_back (m);
    }
    if (! current.empty())
        close ((int) a.curve.size());
    return a;
}

// ============================================================================
//  Cambiar el tono de las notas
// ============================================================================
juce::AudioBuffer<float> render (const juce::AudioBuffer<float>& src, double sr, const std::vector<Note>& notes)
{
    juce::AudioBuffer<float> out (src);
    const int total = src.getNumSamples();
    if (total <= 0)
        return out;

    // Cuánto se cambia el tono en cada muestra (con rampas suaves de 15 ms entre notas)
    std::vector<float> ratio ((size_t) total, 1.0f), mix ((size_t) total, 0.0f);
    const int ramp = juce::jmax (1, (int) (0.015 * sr));
    bool any = false;
    for (auto& n : notes)
    {
        const float semis = n.target - n.midi;
        if (std::abs (semis) < 0.02f)
            continue;
        any = true;
        const int a = juce::jlimit (0, total, (int) (n.start * sr)), b = juce::jlimit (0, total, (int) (n.end * sr));
        const float r = std::pow (2.0f, semis / 12.0f);
        for (int i = a; i < b; ++i)
        {
            ratio[(size_t) i] = r;
            const float edge = (float) juce::jmin (i - a, b - 1 - i) / (float) ramp;
            mix[(size_t) i] = juce::jmax (mix[(size_t) i], juce::jlimit (0.0f, 1.0f, edge));
        }
    }
    if (! any)
        return out;

    // Dos "cabezas" que leen la grabación a otra velocidad y se cruzan (como el autotune de Studoo).
    // Se lee un poco por delante (es una grabación) para que la nota no llegue tarde.
    const int window = juce::jmax (64, (int) (0.04 * sr));
    for (int ch = 0; ch < src.getNumChannels(); ++ch)
    {
        const float* in = src.getReadPointer (ch);
        float* o = out.getWritePointer (ch);
        double phase = 0.0;
        for (int i = 0; i < total; ++i)
        {
            const float r = ratio[(size_t) i];
            phase += (1.0 - r) / window;
            phase -= std::floor (phase);
            if (mix[(size_t) i] <= 0.0f)
                continue;
            float shifted = 0.0f;
            for (int k = 0; k < 2; ++k)
            {
                double ph = phase + 0.5 * k;
                ph -= std::floor (ph);
                const double readPos = i + window * 0.5 - ph * window;
                const int idx = (int) std::floor (readPos);
                const float frac = (float) (readPos - idx);
                const float a0 = idx >= 0 && idx < total ? in[idx] : 0.0f;
                const float a1 = idx + 1 >= 0 && idx + 1 < total ? in[idx + 1] : 0.0f;
                const float gain = 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::twoPi * ph);
                shifted += (a0 + (a1 - a0) * frac) * gain;
            }
            o[i] = in[i] + (shifted - in[i]) * mix[(size_t) i];
        }
    }
    return out;
}
}

// ============================================================================
//  Ventana del editor
// ============================================================================
namespace
{
    constexpr int keysWidth = 54;
}

PitchEditorPanel::PitchEditorPanel (AppContext& c, juce::ValueTree ch) : ctx (c), channel (ch)
{
    if (auto data = ctx.samples.get (channel[ids::sample].toString()))
    {
        audio = data->buffer;
        sampleRate = data->sampleRate;
    }
    analysis = pitchedit::analyse (audio, sampleRate);
    if (! analysis.notes.empty())
    {
        lowMidi = 200.0f; highMidi = 0.0f;
        for (auto& n : analysis.notes)
        {
            lowMidi = juce::jmin (lowMidi, n.midi);
            highMidi = juce::jmax (highMidi, n.midi);
        }
        lowMidi = std::floor (lowMidi) - 4.0f;
        highMidi = std::ceil (highMidi) + 4.0f;
    }
    status = analysis.notes.empty() ? txt ("No se han encontrado notas claras en esta grabación.")
                                    : juce::String ((int) analysis.notes.size()) + txt (" notas encontradas. Arrastra una arriba o abajo; doble clic: afinarla.");

    for (auto* b : { &tuneAllButton, &listenButton, &stopButton, &saveButton, &resetButton })
    {
        addAndMakeVisible (*b);
        makeNonFocusing (*b);
    }
    tuneAllButton.setButtonText (txt ("Afinar todo"));
    tuneAllButton.setTooltip (txt ("Lleva cada nota a la nota más cercana (como un autotune, pero solo donde hace falta)."));
    tuneAllButton.onClick = [this]
    {
        for (auto& n : analysis.notes) n.target = std::round (n.midi);
        status = txt ("Todas las notas afinadas. Pulsa Escuchar.");
        repaint();
    };
    listenButton.setButtonText (txt ("Escuchar"));
    listenButton.onClick = [this] { listen(); };
    stopButton.setButtonText (txt ("Parar"));
    stopButton.onClick = [this] { ctx.engine.stopBuffer(); };
    saveButton.setButtonText (txt ("Guardar"));
    saveButton.setTooltip (txt ("Crea una copia de la grabación con los cambios (el archivo original no se toca)."));
    saveButton.onClick = [this] { save(); };
    resetButton.setButtonText (txt ("Volver al original"));
    resetButton.onClick = [this] { for (auto& n : analysis.notes) n.target = n.midi; repaint(); };
    setSize (900, 540);
}

juce::Rectangle<int> PitchEditorPanel::gridArea() const
{
    return getLocalBounds().reduced (12).withTrimmedTop (34).withTrimmedBottom (66);
}

float PitchEditorPanel::midiToY (float midi) const
{
    auto g = gridArea().toFloat();
    return g.getBottom() - (midi - lowMidi) / juce::jmax (1.0f, highMidi - lowMidi) * g.getHeight();
}

float PitchEditorPanel::yToMidi (float y) const
{
    auto g = gridArea().toFloat();
    return lowMidi + (g.getBottom() - y) / g.getHeight() * (highMidi - lowMidi);
}

float PitchEditorPanel::timeToX (double t) const
{
    auto g = gridArea().toFloat().withTrimmedLeft ((float) keysWidth);
    const double len = juce::jmax (0.1, audio.getNumSamples() / sampleRate);
    return g.getX() + (float) (t / len) * g.getWidth();
}

int PitchEditorPanel::noteAt (juce::Point<float> p) const
{
    const float rowH = gridArea().getHeight() / juce::jmax (1.0f, highMidi - lowMidi);
    for (int i = 0; i < (int) analysis.notes.size(); ++i)
    {
        const auto& n = analysis.notes[(size_t) i];
        auto r = juce::Rectangle<float> (timeToX (n.start), midiToY (n.target) - rowH * 0.5f,
                                         juce::jmax (4.0f, timeToX (n.end) - timeToX (n.start)), rowH);
        if (r.expanded (2.0f).contains (p))
            return i;
    }
    return -1;
}

void PitchEditorPanel::mouseDown (const juce::MouseEvent& e)
{
    dragNote = noteAt (e.position);
    if (dragNote >= 0)
        dragStartTarget = analysis.notes[(size_t) dragNote].target;
}

void PitchEditorPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNote < 0)
        return;
    const float rowH = gridArea().getHeight() / juce::jmax (1.0f, highMidi - lowMidi);
    float delta = -(float) e.getDistanceFromDragStartY() / rowH;
    // Normal: de semitono en semitono (la nota queda afinada). Con Mayús: fino.
    auto& n = analysis.notes[(size_t) dragNote];
    n.target = e.mods.isShiftDown() ? dragStartTarget + delta : std::round (dragStartTarget + delta);
    n.target = juce::jlimit (lowMidi, highMidi, n.target);
    repaint();
}

void PitchEditorPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int i = noteAt (e.position); i >= 0)
    {
        auto& n = analysis.notes[(size_t) i];
        n.target = std::round (n.midi);   // afinarla
        repaint();
    }
}

void PitchEditorPanel::listen()
{
    status = txt ("Preparando...");
    repaint();
    auto result = std::make_shared<juce::AudioBuffer<float>> (pitchedit::render (audio, sampleRate, analysis.notes));
    ctx.engine.playBuffer (result, sampleRate, 0.9f);
    status = txt ("Sonando la versión con los cambios.");
    repaint();
}

void PitchEditorPanel::save()
{
    const auto result = pitchedit::render (audio, sampleRate, analysis.notes);
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Studoo").getChildFile ("Grabaciones");
    dir.createDirectory();
    auto file = dir.getNonexistentChildFile (juce::File::createLegalFileName (channel[ids::name].toString()) + " (afinado)", ".wav", false);
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), sampleRate,
                                                                               (unsigned int) result.getNumChannels(), 24, {}, 0));
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (result, 0, result.getNumSamples()))
        {
            status = txt ("No se pudo guardar el archivo.");
            repaint();
            return;
        }
    }
    ctx.project.beginTransaction();
    channel.setProperty (ids::sample, file.getFullPathName(), ctx.project.um());
    status = txt ("Guardado. Tu canción ya usa la versión afinada.");
    repaint();
}

void PitchEditorPanel::resized()
{
    auto row = getLocalBounds().reduced (12).removeFromBottom (34);
    for (auto* b : { &tuneAllButton, &listenButton, &stopButton, &resetButton })
    {
        b->setBounds (row.removeFromLeft (b == &resetButton ? 150 : 110));
        row.removeFromLeft (8);
    }
    saveButton.setBounds (row.removeFromRight (120));
}

void PitchEditorPanel::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::text);
    g.setFont (Fonts::bold (14.0f));
    g.drawText (txt ("Editar el tono nota a nota · ") + channel[ids::name].toString(), 12, 6, getWidth() - 24, 20, juce::Justification::centredLeft);

    auto grid = gridArea().toFloat();
    g.setColour (juce::Colour (0xff121417));
    g.fillRect (grid);
    const float rowH = grid.getHeight() / juce::jmax (1.0f, highMidi - lowMidi);
    // Filas de notas (las negras, más oscuras) y nombres a la izquierda
    for (int m = (int) std::ceil (lowMidi); m <= (int) highMidi; ++m)
    {
        const float y = midiToY ((float) m);
        const int pc = ((m % 12) + 12) % 12;
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        g.setColour (black ? juce::Colour (0xff0c0d10) : juce::Colour (0xff181b20));
        g.fillRect (juce::Rectangle<float> (grid.getX() + keysWidth, y - rowH * 0.5f, grid.getWidth() - keysWidth, rowH));
        g.setColour (pc == 0 ? Colours::text : Colours::textDim);
        g.setFont (Fonts::regular (9.5f));
        if (rowH >= 9.0f || pc == 0)
            g.drawText (noteName (m), juce::Rectangle<float> (grid.getX(), y - 6.0f, keysWidth - 6.0f, 12.0f), juce::Justification::centredRight);
    }

    // La curva del tono tal como se cantó
    juce::Path curve;
    bool drawing = false;
    for (int f = 0; f < (int) analysis.curve.size(); ++f)
    {
        const float m = analysis.curve[(size_t) f];
        const float x = timeToX (f * analysis.hop + 0.023);
        if (m < 0.0f || m < lowMidi || m > highMidi) { drawing = false; continue; }
        if (! drawing) { curve.startNewSubPath (x, midiToY (m)); drawing = true; }
        else           curve.lineTo (x, midiToY (m));
    }
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.strokePath (curve, juce::PathStrokeType (1.2f));

    // Bloques de las notas (donde van a sonar); si se movieron, la sombra de donde estaban
    for (auto& n : analysis.notes)
    {
        const float x0 = timeToX (n.start), x1 = juce::jmax (x0 + 4.0f, timeToX (n.end));
        const bool moved = std::abs (n.target - n.midi) > 0.02f;
        if (moved)
        {
            g.setColour (juce::Colours::white.withAlpha (0.1f));
            g.fillRoundedRectangle (juce::Rectangle<float> (x0, midiToY (n.midi) - rowH * 0.4f, x1 - x0, rowH * 0.8f), 3.0f);
        }
        auto r = juce::Rectangle<float> (x0, midiToY (n.target) - rowH * 0.45f, x1 - x0, rowH * 0.9f);
        const float off = n.target - std::round (n.target);
        const bool inTune = std::abs (off) < 0.15f;
        g.setColour ((inTune ? Colours::green : Colours::accent).withAlpha (moved ? 0.95f : 0.7f));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (r, 3.0f, 1.0f);
    }

    g.setColour (Colours::textDim);
    g.setFont (Fonts::regular (11.5f));
    g.drawText (status + txt ("   (Verde = afinada; naranja = desafinada. Mayús + arrastrar: ajuste fino)"),
                12, getHeight() - 64, getWidth() - 24, 16, juce::Justification::centredLeft);
}
}
