#include "DrumSynth.h"

namespace studoo
{
namespace
{
    const char* soundIds[] = { "kick", "snare", "clap", "hihat", "openhat", "tommid", "perc", "cowbell" };
    double lerp (double a, double b, double t) { return a + (b - a) * t; }
}

juce::StringArray DrumSynthPanel::soundNames()
{
    return { txt ("Bombo"), txt ("Caja"), txt ("Palmada"), txt ("Hi-hat"), txt ("Hi-hat abierto"), txt ("Tom"),
             txt ("Percusión"), txt ("Cencerro") };
}

juce::AudioBuffer<float> DrumSynthPanel::render (const Settings& s, double sampleRate)
{
    // Cada rueda (0..1) mueve los ajustes del generador de Studoo, alrededor de un sonido "normal"
    kits::Character c;
    const double t = s.tone, d = s.decay, p = s.punch, n = s.noise;
    // Bombo: tono (grave-agudo), caída (corto-largo), golpe (click y caída del tono)
    c.kF0 = lerp (100.0, 260.0, t);
    c.kF1 = lerp (35.0, 75.0, t);
    c.kAmpDecay = lerp (14.0, 2.5, d);
    c.kLen = lerp (0.25, 1.4, d);
    c.kClick = lerp (0.05, 0.9, p);
    c.kPitchDecay = lerp (14.0, 45.0, p);
    // Caja y palmada
    c.sTone = lerp (150.0, 320.0, t);
    c.sNoiseDecay = lerp (30.0, 8.0, d);
    c.sLen = lerp (0.15, 0.6, d);
    c.sNoise = lerp (0.3, 1.2, n);
    c.sToneAmt = lerp (0.9, 0.3, n);
    c.sCentre = lerp (2500.0, 7000.0, t);
    c.cCentre = lerp (900.0, 2000.0, t);
    c.cTail = lerp (22.0, 7.0, d);
    c.cLen = lerp (0.2, 0.7, d);
    // Platillos y percusión
    c.hTune = lerp (0.75, 1.35, t);
    c.hDecay = lerp (90.0, 25.0, d);
    c.hOpenDecay = lerp (12.0, 2.5, d);
    c.hNoise = lerp (0.0, 0.8, n);
    c.percTune = lerp (0.6, 1.6, t);
    c.percDecay = lerp (40.0, 8.0, d);
    // Para todo
    c.kDrive = lerp (1.0, 3.0, p);
    c.extraDrive = s.drive * 3.0;
    c.room = s.room;
    c.roomSize = 0.6;
    const int sound = juce::jlimit (0, (int) std::size (soundIds) - 1, s.sound);
    return kits::renderWith (c, soundIds[sound], sampleRate);
}

DrumSynthPanel::DrumSynthPanel (AppContext& c) : ctx (c)
{
    addAndMakeVisible (soundBox);
    soundBox.addItemList (soundNames(), 1);
    soundBox.setSelectedId (1, juce::dontSendNotification);
    soundBox.onChange = [this] { preview(); };
    makeNonFocusing (soundBox);

    sliderNames = { txt ("Tono"), txt ("Caída"), txt ("Golpe"), txt ("Ruido"), txt ("Distorsión"), txt ("Sala") };
    const juce::StringArray tips = { txt ("Grave a la izquierda, agudo a la derecha."),
                                     txt ("Corto a la izquierda, largo a la derecha."),
                                     txt ("Cuánto \"pega\" el principio del sonido."),
                                     txt ("Cuánto ruido lleva (la arena de la caja y los platillos)."),
                                     txt ("Más sucio y fuerte."),
                                     txt ("Un poco de reverb, como si sonara en una sala.") };
    const double defaults[] = { 0.4, 0.5, 0.5, 0.5, 0.15, 0.0 };
    for (int i = 0; i < sliderNames.size(); ++i)
    {
        auto* sl = sliders.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox));
        sl->setRange (0.0, 1.0, 0.01);
        sl->setValue (defaults[i], juce::dontSendNotification);
        sl->setDoubleClickReturnValue (true, defaults[i]);
        sl->setTooltip (tips[i]);
        sl->onDragEnd = [this] { preview(); };
        makeNonFocusing (*sl);
        addAndMakeVisible (sl);
    }

    for (auto* b : { &previewButton, &addButton, &randomButton })
    {
        addAndMakeVisible (*b);
        makeNonFocusing (*b);
    }
    previewButton.setButtonText (txt ("Escuchar"));
    previewButton.onClick = [this] { preview(); };
    randomButton.setButtonText (txt ("Al azar"));
    randomButton.setTooltip (txt ("Mueve todas las ruedas al azar para descubrir sonidos nuevos."));
    randomButton.onClick = [this]
    {
        auto& rnd = juce::Random::getSystemRandom();
        for (int i = 0; i < sliders.size(); ++i)
            sliders[i]->setValue (i >= 4 ? rnd.nextDouble() * 0.5 : rnd.nextDouble(), juce::dontSendNotification);
        preview();
    };
    addButton.setButtonText (txt ("Añadir como canal"));
    addButton.setTooltip (txt ("Guarda este sonido y lo añade al Secuenciador como un canal nuevo."));
    addButton.onClick = [this] { addAsChannel(); };

    setSize (520, 230);
}

DrumSynthPanel::Settings DrumSynthPanel::current() const
{
    Settings s;
    s.sound = soundBox.getSelectedId() - 1;
    s.tone = sliders[0]->getValue();
    s.decay = sliders[1]->getValue();
    s.punch = sliders[2]->getValue();
    s.noise = sliders[3]->getValue();
    s.drive = sliders[4]->getValue();
    s.room = sliders[5]->getValue();
    return s;
}

void DrumSynthPanel::preview()
{
    auto buffer = std::make_shared<juce::AudioBuffer<float>> (render (current(), 44100.0));
    ctx.engine.playBuffer (buffer, 44100.0, 0.8f);
}

void DrumSynthPanel::addAsChannel()
{
    const auto buffer = render (current(), 44100.0);
    if (buffer.getNumSamples() == 0)
        return;
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Studoo").getChildFile ("Sonidos");
    dir.createDirectory();
    const auto name = txt ("Mi ") + soundNames()[soundBox.getSelectedId() - 1].toLowerCase();
    auto file = dir.getNonexistentChildFile (juce::File::createLegalFileName (name), ".wav", false);
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (new juce::FileOutputStream (file), 44100.0,
                                                                               (unsigned int) buffer.getNumChannels(), 24, {}, 0));
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples()))
        {
            status = txt ("No se pudo guardar el sonido.");
            repaint();
            return;
        }
    }
    ctx.project.beginTransaction();
    auto ch = ctx.project.addChannel (ChannelType::sampler, name, ctx.project.findFreeMixerTrack());
    ch.setProperty (ids::sample, file.getFullPathName(), ctx.project.um());
    ch.setProperty (ids::oneShot, true, ctx.project.um());
    ctx.project.setSelectedChannel (ch[ids::uid]);
    status = txt ("Añadido: \"") + name + txt ("\". Ya está en el Secuenciador.");
    repaint();
}

void DrumSynthPanel::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::text);
    g.setFont (Fonts::bold (15.0f));
    g.drawText (txt ("Sinte de batería"), 14, 8, 300, 20, juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (Fonts::regular (11.5f));
    g.drawText (txt ("Crea tu propio sonido girando las ruedas. Suelta una rueda para escucharlo."), 14, 28, getWidth() - 28, 16,
                juce::Justification::centredLeft);
    g.setFont (Fonts::regular (11.0f));
    for (int i = 0; i < sliders.size(); ++i)
    {
        auto r = sliders[i]->getBounds();
        g.drawText (sliderNames[i], r.getX() - 10, r.getBottom(), r.getWidth() + 20, 14, juce::Justification::centred);
    }
    if (status.isNotEmpty())
    {
        g.setColour (Colours::green);
        g.drawText (status, 14, getHeight() - 22, getWidth() - 28, 16, juce::Justification::centredLeft);
    }
}

void DrumSynthPanel::resized()
{
    auto area = getLocalBounds().reduced (14).withTrimmedTop (38);
    auto top = area.removeFromTop (28);
    soundBox.setBounds (top.removeFromLeft (170));
    top.removeFromLeft (8);
    addButton.setBounds (top.removeFromRight (150));
    top.removeFromRight (6);
    previewButton.setBounds (top.removeFromRight (90));
    top.removeFromRight (6);
    randomButton.setBounds (top.removeFromRight (80));
    area.removeFromTop (10);
    auto row = area.removeFromTop (70);
    const int w = row.getWidth() / juce::jmax (1, sliders.size());
    for (auto* sl : sliders)
        sl->setBounds (row.removeFromLeft (w).withSizeKeepingCentre (60, 60));
}
}
