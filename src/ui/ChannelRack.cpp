#include "ChannelRack.h"
#include "DrumSynth.h"
#include "PatcherEditor.h"
#include "model/Patch.h"
#include "HelpTexts.h"
#include "model/GenreBeats.h"
#include "Pro.h"

namespace studoo
{
namespace
{
    constexpr int headerHeight = 42;
    constexpr int numbersHeight = 18;
    constexpr int controlsWidth = 300;
    constexpr int panelHeight = 110;
    constexpr float cellGap = 3.0f;
    constexpr float groupGap = 6.0f;

    // Botón de "luz" verde para silenciar un canal
    class MuteLight : public juce::Button
    {
    public:
        MuteLight() : juce::Button ({})
        {
            setTooltip (txt ("Luz verde = el canal suena. Clic para silenciarlo (mute) o volver a activarlo."));
            makeNonFocusing (*this);
        }

        void paintButton (juce::Graphics& g, bool isMouseOver, bool) override
        {
            auto area = getLocalBounds().toFloat().withSizeKeepingCentre (12.0f, 12.0f);
            const bool on = getToggleState();
            if (on)
            {
                g.setColour (Colours::green.withAlpha (0.25f));
                g.fillEllipse (area.expanded (3.0f));
            }
            g.setColour (on ? Colours::green : Colours::panelLight.brighter (isMouseOver ? 0.3f : 0.1f));
            g.fillEllipse (area);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawEllipse (area, 1.0f);
        }
    };
}

// Botón del nombre del canal: clic izquierdo = seleccionar, clic derecho = menú.
// Tiene una franja con el color del tipo de canal que se ilumina cuando suena.
class ChannelRack::NameButton : public juce::TextButton
{
public:
    std::function<void()> onRightClick;
    juce::Colour colour { Colours::accent };
    juce::String typeName;
    bool selected = false;
    float activity = 0.0f;

    void setActivity (float a)
    {
        a = juce::jlimit (0.0f, 1.0f, a * 1.6f);
        if (std::abs (a - activity) > 0.02f)
        {
            activity = a;
            repaint();
        }
    }

    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float corner = 6.0f;

        auto base = Colours::panelLight;
        if (selected)          base = base.interpolatedWith (colour, 0.18f);
        if (isButtonDown)      base = base.darker (0.15f);
        else if (isMouseOver)  base = base.brighter (0.1f);

        g.setGradientFill (juce::ColourGradient (base.brighter (0.08f), 0.0f, r.getY(),
                                                 base.darker (0.2f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, corner);

        // Franja de color + luz de actividad
        auto strip = r.withWidth (5.0f).reduced (0.0f, 3.0f).translated (3.0f, 0.0f);
        if (activity > 0.03f)
            Draw::glow (g, strip, colour, 3.0f + activity * 7.0f, 2.5f);
        g.setColour (colour.withMultipliedBrightness (0.55f + 0.45f * activity));
        g.fillRoundedRectangle (strip, 2.5f);
        if (activity > 0.03f)
        {
            g.setColour (juce::Colours::white.withAlpha (activity * 0.6f));
            g.fillRoundedRectangle (strip.reduced (1.0f, 2.0f), 2.0f);
        }

        g.setColour (selected ? colour.withAlpha (0.85f) : juce::Colours::black.withAlpha (0.55f));
        g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + corner, r.getRight() - corner);

        auto textArea = r.withTrimmedLeft (14.0f).withTrimmedRight (6.0f);
        g.setColour (selected ? Colours::text : Colours::text.withAlpha (0.88f));
        g.setFont (Fonts::bold (13.0f));
        g.drawFittedText (getButtonText(), textArea.removeFromTop (r.getHeight() * 0.62f).toNearestInt(),
                          juce::Justification::bottomLeft, 1, 0.8f);
        g.setColour (colour.withAlpha (0.75f));
        g.setFont (Fonts::regular (9.5f));
        g.drawText (typeName.toUpperCase(), textArea, juce::Justification::topLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (onRightClick) onRightClick();
            return;
        }
        juce::TextButton::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            juce::TextButton::mouseUp (e);
    }
};

// Fila "+ Añadir canal" al final de la lista
class ChannelRack::AddRow : public juce::Button
{
public:
    AddRow() : juce::Button ("addRow")
    {
        setTooltip (txt ("Añadir un canal nuevo: un kit de batería, un sonido incluido, tu propio sample, un 808, "
                         "un sintetizador o un plugin."));
        makeNonFocusing (*this);
    }

    void paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown) override
    {
        auto r = getLocalBounds().toFloat().reduced (6.0f, 6.0f);
        if (isMouseOver)
        {
            g.setColour (Colours::accent.withAlpha (isButtonDown ? 0.14f : 0.08f));
            g.fillRoundedRectangle (r, 8.0f);
        }
        juce::Path outline;
        outline.addRoundedRectangle (r, 8.0f);
        juce::Path dashed;
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (isMouseOver ? Colours::accent.withAlpha (0.8f) : Colours::outline.brighter (0.25f));
        g.fillPath (dashed);

        g.setColour (isMouseOver ? Colours::accentLight : Colours::textDim);
        g.setFont (Fonts::bold (13.0f));
        g.drawText (txt ("+  Añadir canal"), r, juce::Justification::centred);
    }
};

struct ChannelRack::Row
{
    int uid = 0;
    MuteLight mute;
    NameButton name;
    Knob volume { "VOL", txt ("Volumen de este canal.") };
    Knob pan { "PAN", txt ("Panorama: izquierda o derecha. En el centro, suena por los dos lados.") };
    juce::ComboBox mixerBox;
};

// ============================================================================
//  StepGrid
// ============================================================================
StepGrid::StepGrid (AppContext& c, ChannelRack& r) : ctx (c), rack (r)
{
    setTooltip (txt ("Pasos del patrón. Clic: encender/apagar. Arrastra: pintar varios. Clic derecho: borrar. "
                     "Cada grupo de 4 cuadrados es un tiempo."));
    makeNonFocusing (*this);
}

// ============================================================================
//  Pads: tocar la batería con 16 botones grandes (y grabarlo en los pasos)
// ============================================================================
namespace
{
    class PadsPanel : public juce::Component, private juce::Timer
    {
    public:
        PadsPanel (AppContext& c, ChannelRack& r) : ctx (c), rack (r)
        {
            addAndMakeVisible (recordToggle);
            recordToggle.setButtonText (txt ("Grabar en los pasos mientras suena"));
            makeNonFocusing (recordToggle);
            setSize (440, 480);
            startTimerHz (20);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (Colours::panel);
            g.setColour (Colours::text);
            g.setFont (Fonts::bold (14.0f));
            g.drawText (txt ("Pads de batería"), 12, 6, 300, 20, juce::Justification::centredLeft);
            for (int i = 0; i < 16; ++i)
            {
                auto r = padBounds (i).toFloat();
                auto ch = channelFor (i);
                const auto colour = ch.isValid() ? channelColour (ch) : Colours::outline;
                const float glow = ch.isValid() ? juce::jmin (1.0f, ctx.engine.getChannelActivity (ch[ids::uid]) * 2.0f) : 0.0f;
                g.setColour (colour.withAlpha (0.25f + 0.6f * glow));
                g.fillRoundedRectangle (r, 8.0f);
                g.setColour (colour);
                g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.5f);
                g.setColour (Colours::text);
                g.setFont (Fonts::bold (11.0f));
                g.drawFittedText (ch.isValid() ? ch[ids::name].toString() : juce::String ("-"), r.reduced (6.0f).toNearestInt(),
                                  juce::Justification::centredBottom, 2);
            }
        }

        void resized() override { recordToggle.setBounds (12, getHeight() - 34, getWidth() - 24, 26); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            for (int i = 0; i < 16; ++i)
                if (padBounds (i).contains (e.getPosition()))
                {
                    auto ch = channelFor (i);
                    if (! ch.isValid())
                        return;
                    // Más arriba en el pad = golpe más fuerte
                    const auto r = padBounds (i);
                    const float vel = juce::jlimit (0.3f, 1.0f, 1.0f - (float) (e.y - r.getY()) / (float) r.getHeight() * 0.7f);
                    ctx.engine.previewNote (ch[ids::uid], ch.getProperty (ids::root, 60), vel, 0.5);
                    ctx.project.setSelectedChannel (ch[ids::uid]);
                    if (recordToggle.getToggleState() && ctx.engine.isPlaying() && ! ctx.engine.isSongMode())
                    {
                        const int length = rack.getPatternLength();
                        const int step = ((int) std::round (ctx.engine.getPlayPosition()) % length + length) % length;
                        ctx.project.beginTransaction();
                        ctx.project.setStep (rack.getPattern(), ch[ids::uid], step, true);
                        ctx.project.setStepValue (rack.getPattern(), ch[ids::uid], step, ids::stepVel, juce::roundToInt (vel * 100.0f));
                    }
                    return;
                }
        }

    private:
        void timerCallback() override { repaint(); }
        juce::Rectangle<int> padBounds (int i) const
        {
            const int size = (getWidth() - 24 - 3 * 8) / 4;
            const int row = 3 - i / 4, col = i % 4;   // el pad 1 abajo a la izquierda, como en las cajas de ritmos
            return { 12 + col * (size + 8), 32 + row * (size + 8), size, size };
        }
        juce::ValueTree channelFor (int i) const
        {
            auto chans = ctx.project.channels();
            return i < chans.getNumChildren() ? chans.getChild (i) : juce::ValueTree();
        }

        AppContext& ctx;
        ChannelRack& rack;
        juce::ToggleButton recordToggle;
    };
}

// ============================================================================
//  StepGraph: el editor de pasos
// ============================================================================
StepGraph::StepGraph (AppContext& c, ChannelRack& r, StepGrid& g) : ctx (c), rack (r), grid (g)
{
    addAndMakeVisible (modeBox);
    modeBox.addItem (txt ("Fuerza (velocity)"), 1);
    modeBox.addItem (txt ("Tono (semitonos)"), 2);
    modeBox.addItem (txt ("Mover (antes / después)"), 3);
    modeBox.setSelectedId (1, juce::dontSendNotification);
    modeBox.onChange = [this] { repaint(); };
    makeNonFocusing (modeBox);
    setTooltip (txt ("Arrastra sobre las barras para cambiar cada paso del canal elegido. En Fuerza, más alto = más fuerte "
                     "(abajo del todo = no suena). En Tono, el centro es la nota normal; arriba más agudo y abajo más grave. "
                     "En Mover, arriba el golpe va un poco más tarde y abajo un poco antes (da \"groove\")."));
}

void StepGraph::resized()
{
    modeBox.setBounds (8, 26, labelWidth - 24, 26);
}

void StepGraph::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff15181c));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    const int uid = ctx.project.getSelectedChannel();
    auto channel = ctx.project.findChannel (uid);
    g.setColour (Colours::textDim);
    g.setFont (Fonts::bold (11.0f));
    g.drawText (txt ("EDITOR DE PASOS · ") + channel[ids::name].toString(), juce::Rectangle<int> (10, 4, labelWidth - 20, 18),
                juce::Justification::centredLeft);

    auto area = getLocalBounds().toFloat().withTrimmedLeft ((float) labelWidth).reduced (0.0f, 8.0f);
    const bool pitch = pitchMode() || shiftMode();
    const int range = shiftMode() ? 50 : 24;
    if (pitch)
    {
        g.setColour (Colours::outline);
        g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());
    }
    const auto colour = channelColour (channel);
    auto pattern = rack.getPattern();
    const auto which = this->which();
    for (int s = rack.getPageStart(); s < rack.getPageStart() + rack.getVisibleSteps(); ++s)
    {
        auto cell = grid.getCellBounds (0, s);
        const float x = area.getX() + cell.getX(), w = cell.getWidth();
        const bool on = ctx.project.getStep (pattern, uid, s);
        const int v = ctx.project.getStepValue (pattern, uid, s, which);
        g.setColour (on ? colour.withAlpha (0.9f) : Colours::textDim.withAlpha (0.25f));
        if (pitch)
        {
            const float y = area.getCentreY() - (float) v / (float) range * area.getHeight() * 0.5f;
            g.fillRect (juce::Rectangle<float> (x + 2.0f, juce::jmin (y, area.getCentreY()), w - 4.0f, juce::jmax (2.0f, std::abs (y - area.getCentreY()))));
            if (on && v != 0 && w > 18.0f)
            {
                g.setFont (Fonts::regular (9.0f));
                g.drawText ((v > 0 ? "+" : "") + juce::String (v) + (shiftMode() ? "%" : ""), juce::Rectangle<float> (x, area.getY(), w, 10.0f), juce::Justification::centred);
            }
        }
        else
        {
            const float h = area.getHeight() * (float) v / 100.0f;
            g.fillRect (juce::Rectangle<float> (x + 2.0f, area.getBottom() - h, w - 4.0f, juce::jmax (1.0f, h)));
        }
    }
}

void StepGraph::mouseDown (const juce::MouseEvent& e)
{
    ctx.project.beginTransaction();
    setAt (e.position);
}

void StepGraph::mouseDrag (const juce::MouseEvent& e) { setAt (e.position); }

void StepGraph::setAt (juce::Point<float> p)
{
    auto area = getLocalBounds().toFloat().withTrimmedLeft ((float) labelWidth).reduced (0.0f, 8.0f);
    if (p.x < area.getX())
        return;
    for (int s = rack.getPageStart(); s < rack.getPageStart() + rack.getVisibleSteps(); ++s)
    {
        auto cell = grid.getCellBounds (0, s);
        if (p.x >= area.getX() + cell.getX() - 2.0f && p.x < area.getX() + cell.getRight() + 2.0f)
        {
            const int uid = ctx.project.getSelectedChannel();
            int value;
            if (pitchMode() || shiftMode())
                value = juce::roundToInt ((area.getCentreY() - p.y) / (area.getHeight() * 0.5f) * (shiftMode() ? 50.0f : 24.0f));
            else
                value = juce::roundToInt ((area.getBottom() - p.y) / area.getHeight() * 100.0f);
            ctx.project.setStepValue (rack.getPattern(), uid, s, which(), value);
            repaint();
            return;
        }
    }
}

void StepGrid::setPlayingStep (int step)
{
    if (step != playingStep)
    {
        // Solo se redibujan las dos columnas que cambian (la que se apaga y la
        // que se enciende), no toda la cuadrícula: así va mucho más fluido.
        auto column = [this] (int s)
        {
            if (s < rack.getPageStart() || s >= rack.getPageStart() + rack.getVisibleSteps())
                return juce::Rectangle<int>();
            return getCellBounds (0, s).withY (0.0f).withBottom ((float) getHeight())
                                       .expanded (12.0f, 0.0f).getSmallestIntegerContainer();
        };
        const auto oldColumn = column (playingStep);
        playingStep = step;
        repaint (oldColumn);
        repaint (column (playingStep));
    }
}

juce::Rectangle<float> StepGrid::getCellBounds (int row, int step) const
{
    const int length = rack.getVisibleSteps();
    step -= rack.getPageStart();
    const int groups = (length + 3) / 4;
    const float cellWidth = ((float) getWidth() - groupGap * (float) (groups - 1)) / (float) length;
    const float x = (float) step * cellWidth + (float) (step / 4) * groupGap;
    const float y = (float) (row * ChannelRack::rowHeight);
    return { x + cellGap * 0.5f, y + 6.0f, cellWidth - cellGap, (float) ChannelRack::rowHeight - 12.0f };
}

bool StepGrid::cellAt (juce::Point<float> pos, int& row, int& step) const
{
    row = (int) (pos.y / ChannelRack::rowHeight);
    if (! juce::isPositiveAndBelow (row, rack.getNumRows()))
        return false;

    const int first = rack.getPageStart(), last = first + rack.getVisibleSteps();
    for (int s = first; s < last; ++s)
        if (getCellBounds (row, s).expanded (cellGap * 0.5f + groupGap * 0.5f, 6.0f).contains (pos))
        {
            step = s;
            return true;
        }
    return false;
}

void StepGrid::paint (juce::Graphics& g)
{
    auto pattern = rack.getPattern();
    const int first = rack.getPageStart(), length = rack.getVisibleSteps(), last = first + length;

    // Columna de luz del paso que está sonando
    if (playingStep >= first && playingStep < last && rack.getNumRows() > 0)
    {
        auto col = getCellBounds (0, playingStep).withBottom ((float) getHeight()).withY (0.0f).expanded (2.0f, 0.0f);
        g.setGradientFill (juce::ColourGradient (Colours::accent.withAlpha (0.16f), col.getCentreX(), 0.0f,
                                                 Colours::accent.withAlpha (0.04f), col.getCentreX(), (float) getHeight(), false));
        g.fillRoundedRectangle (col, 5.0f);
    }

    // Zona que hay que redibujar: lo que quede fuera no se pinta
    const auto clip = g.getClipBounds().toFloat();

    for (int row = 0; row < rack.getNumRows(); ++row)
    {
        if ((float) ((row + 1) * ChannelRack::rowHeight) < clip.getY() - 12.0f
            || (float) (row * ChannelRack::rowHeight) > clip.getBottom() + 12.0f)
            continue;

        const int uid = rack.getRowUid (row);
        auto channel = ctx.project.findChannel (uid);
        const bool muted = channel[ids::muted];
        const bool isAudio = channel[ids::type].toString() == "audio";
        const auto colour = channelColour (channel);
        const bool orange = colour == Colours::accent;

        juce::String data;
        for (auto item : pattern)
            if (item.hasType (ids::STEPSET) && (int) item[ids::channel] == uid)
                data = item[ids::data].toString();

        for (int s = first; s < last; ++s)
        {
            auto cell = getCellBounds (row, s);
            if (! cell.expanded (10.0f).intersects (clip))
                continue;
            const bool on = s < data.length() && data[s] == '1';
            const bool playing = (s == playingStep);
            const float corner = juce::jmin (6.0f, cell.getWidth() * 0.25f);

            if (on && ! muted && ! isAudio)
            {
                // Paso encendido: LED naranja con brillo (más intenso si está sonando)
                Draw::glow (g, cell, colour, playing ? 9.0f : 4.0f, corner);
                if (orange) Draw::accentFill (g, cell, corner);
                else        Draw::colourFill (g, cell, colour, corner);
                if (playing)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.35f));
                    g.fillRoundedRectangle (cell, corner);
                }
                g.setColour ((orange ? Colours::accentDeep : colour).darker (0.6f));
                g.drawRoundedRectangle (cell.reduced (0.5f), corner, 1.0f);
                continue;
            }

            // Paso apagado
            juce::Colour base = ((s / 4) % 2 == 0) ? Colours::stepOffA : Colours::stepOffB;
            if (on) base = colour.withMultipliedSaturation (0.3f).withMultipliedBrightness (0.5f); // en mute
            if (playing) base = base.brighter (0.25f);
            if (isAudio) base = base.withAlpha (0.35f);

            g.setGradientFill (juce::ColourGradient (base.brighter (0.12f), 0.0f, cell.getY(),
                                                     base.darker (0.25f), 0.0f, cell.getBottom(), false));
            g.fillRoundedRectangle (cell, corner);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawRoundedRectangle (cell.reduced (0.5f), corner, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawHorizontalLine ((int) cell.getY() + 1, cell.getX() + corner, cell.getRight() - corner);
        }

        // Vista previa de las notas del piano roll de este canal
        juce::Array<juce::ValueTree> notes;
        int lo = 127, hi = 0;
        for (auto item : pattern)
            if (item.hasType (ids::NOTE) && (int) item[ids::channel] == uid)
            {
                notes.add (item);
                lo = juce::jmin (lo, (int) item[ids::pitch]);
                hi = juce::jmax (hi, (int) item[ids::pitch]);
            }

        if (! notes.isEmpty())
        {
            const auto rowArea = juce::Rectangle<float> (0.0f, (float) (row * ChannelRack::rowHeight) + 8.0f,
                                                         (float) getWidth(), (float) ChannelRack::rowHeight - 16.0f);
            const float range = (float) juce::jmax (1, hi - lo);
            const float pxPerStep = (getCellBounds (0, last - 1).getRight() + cellGap) / (float) length;
            g.setColour (colour.brighter (0.3f).withAlpha (0.95f));
            for (auto& n : notes)
            {
                const double start = n[ids::start];
                if (start + (double) n[ids::length] < first || start >= last)
                    continue;
                const float x = (float) (start - first) * pxPerStep;
                const float w = juce::jmax (2.0f, (float) (double) n[ids::length] * pxPerStep - 1.0f);
                const float y = rowArea.getBottom() - ((float) ((int) n[ids::pitch] - lo) / range) * (rowArea.getHeight() - 3.0f) - 3.0f;
                g.fillRoundedRectangle (x, y, w, 3.0f, 1.0f);
            }
        }
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    int row = 0, step = 0;
    if (! cellAt (e.position, row, step))
    {
        paintRow = -1;
        return;
    }

    ctx.project.beginTransaction();
    paintRow = row;
    paintValue = e.mods.isPopupMenu() ? false : ! ctx.project.getStep (rack.getPattern(), rack.getRowUid (row), step);
    ctx.project.setSelectedChannel (rack.getRowUid (row));
    applyPaint (e);
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (paintRow >= 0)
        applyPaint (e);
}

void StepGrid::mouseUp (const juce::MouseEvent&)
{
    paintRow = -1;
}

void StepGrid::applyPaint (const juce::MouseEvent& e)
{
    int row = 0, step = 0;
    const juce::Point<float> pos (e.position.x, getCellBounds (paintRow, 0).getCentreY());
    if (cellAt (pos, row, step))
    {
        const int uid = rack.getRowUid (row);
        auto pattern = rack.getPattern();
        if (ctx.project.getStep (pattern, uid, step) != paintValue)
        {
            ctx.project.setStep (pattern, uid, step, paintValue);
            if (paintValue && ! ctx.engine.isPlaying())
            {
                auto ch = ctx.project.findChannel (uid);
                ctx.engine.previewNote (uid, ch.getProperty (ids::root, 60), 0.8f, 0.25);
            }
        }
    }
}

// ============================================================================
//  ChannelRack
// ============================================================================
ChannelRack::ChannelRack (AppContext& c)
    : ctx (c), helpButton (txt (help::rackTitle), txt (help::rackText)), grid (c, *this), instrumentPanel (c)
{
    addAndMakeVisible (helpButton);

    addAndMakeVisible (patternBox);
    patternBox.setTooltip (txt ("Patrón que estás editando. Cada patrón es un trozo de música (por ejemplo, el "
                                "estribillo) que luego colocas en la playlist."));
    patternBox.onChange = [this]
    {
        auto p = ctx.project.patterns().getChild (patternBox.getSelectedId() - 1);
        if (p.isValid())
            ctx.project.setCurrentPattern (p[ids::uid]);
    };
    makeNonFocusing (patternBox);

    addAndMakeVisible (patternMenuButton);
    patternMenuButton.setButtonText (txt ("Patrón..."));
    patternMenuButton.setTooltip (txt ("Crear un patrón nuevo, duplicar, renombrar o eliminar el patrón actual."));
    patternMenuButton.onClick = [this] { showPatternMenu(); };
    makeNonFocusing (patternMenuButton);

    addAndMakeVisible (lengthBox);
    lengthBox.addItem (txt ("12 pasos (1 compás de 3/4 o 6/8)"), 12);
    lengthBox.addItem (txt ("24 pasos (2 compases de 3/4)"), 24);
    lengthBox.addItem (txt ("48 pasos (4 compases de 3/4)"), 48);
    lengthBox.addSeparator();
    lengthBox.addItem (txt ("16 pasos (1 compás)"), 16);
    lengthBox.addItem (txt ("32 pasos (2 compases)"), 32);
    lengthBox.addItem (txt ("64 pasos (4 compases)"), 64);
    lengthBox.addItem (txt ("128 pasos (8 compases)"), 128);
    lengthBox.addItem (txt ("256 pasos (16 compases)"), 256);

    addChildComponent (pageBox);
    pageBox.setTooltip (txt ("El patrón es largo: elige qué 4 compases ves en los pasos."));
    pageBox.onChange = [this]
    {
        page = juce::jmax (0, pageBox.getSelectedId() - 1);
        grid.repaint();
        if (stepGraph != nullptr) stepGraph->repaint();
        repaint();
    };
    makeNonFocusing (pageBox);
    lengthBox.setTooltip (txt ("Duración del patrón."));
    lengthBox.onChange = [this]
    {
        ctx.project.beginTransaction();
        getPattern().setProperty (ids::length, lengthBox.getSelectedId(), ctx.project.um());
    };
    makeNonFocusing (lengthBox);

    addAndMakeVisible (swingBox);
    for (int pc = 0; pc <= 70; pc += 10)
        swingBox.addItem ("Swing " + juce::String (pc) + "%", pc + 1);
    swingBox.setTooltip (txt ("Swing: retrasa un poco los pasos pares (2, 4, 6...) para que el ritmo \"baile\" en vez de sonar a robot. "
                              "Muy usado en hip hop, lo-fi y house. 0% = recto."));
    swingBox.onChange = [this]
    {
        ctx.project.beginTransaction();
        ctx.project.getState().setProperty (ids::swing, (swingBox.getSelectedId() - 1) / 100.0, ctx.project.um());
    };
    makeNonFocusing (swingBox);

    addAndMakeVisible (addButton);
    addButton.setButtonText (txt ("+ Añadir"));
    addButton.setTooltip (txt ("Añadir un canal: tu propio sample, un kit de batería, un sintetizador, un 808 o un plugin VST3."));
    addButton.onClick = [this] { showAddMenu(); };
    makeNonFocusing (addButton);

    addAndMakeVisible (filterBox);
    filterBox.setTooltip (txt ("Muestra solo unos canales (la batería, los sintes, un grupo tuyo...). Los demás siguen sonando."));
    filterBox.onChange = [this]
    {
        static const char* types[] = { "", "type:sampler", "type:synth", "type:808", "type:plugin", "type:audio" };
        const int id = filterBox.getSelectedId();
        if (id >= 1 && id <= 6)
            filter = types[id - 1];
        else if (id >= 100)
            filter = "group:" + filterBox.getItemText (filterBox.indexOfItemId (id)).fromFirstOccurrenceOf (": ", false, false);
        rebuildRows();
    };
    makeNonFocusing (filterBox);

    addAndMakeVisible (exampleButton);
    exampleButton.setButtonText (txt ("Beat de ejemplo"));
    exampleButton.setTooltip (txt ("Rellena el patrón actual con un beat de ejemplo o con la base de un género (trap, house, reggaetón...). Luego cámbialo a tu gusto."));
    exampleButton.onClick = [this]
    {
        juce::PopupMenu menu;
        menu.addItem (1, txt ("Beat sencillo (batería + 808)"));
        menu.addSectionHeader (txt ("Bases de géneros (batería, bajo y acordes)"));
        int item = 100;
        for (auto& genre : genres::all())
            menu.addItem (item++, txt (genre.name) + "  (" + juce::String (juce::roundToInt (genre.bpm)) + " BPM)"
                                      + (pro::isGenreFree (genre.id) ? juce::String() : txt ("  · Pro")));
        juce::Component::SafePointer<ChannelRack> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&exampleButton),
                            [safe] (int result)
                            {
                                if (safe == nullptr || result == 0)
                                    return;
                                safe->ctx.project.beginTransaction();
                                if (result == 1)
                                    safe->ctx.project.loadExampleBeat (safe->getPattern());
                                else if (result >= 100 && result - 100 < (int) genres::all().size())
                                {
                                    const auto& genre = genres::all()[(size_t) (result - 100)];
                                    if (! pro::isGenreFree (genre.id))
                                    {
                                        if (safe->ctx.showPro)
                                            safe->ctx.showPro (txt ("La base de ") + txt (genre.name) + txt (" es de Studoo Pro"));
                                        return;
                                    }
                                    genres::load (safe->ctx.project, safe->getPattern(), genre.id);
                                }
                            });
    };
    makeNonFocusing (exampleButton);

    addAndMakeVisible (clearButton);
    clearButton.setButtonText ("Limpiar");
    clearButton.setTooltip (txt ("Borra todos los pasos y notas del patrón actual (puedes deshacerlo con Ctrl+Z)."));
    clearButton.onClick = [this]
    {
        ctx.project.beginTransaction();
        ctx.project.clearPattern (getPattern());
    };
    makeNonFocusing (clearButton);

    addChildComponent (soundButton);
    soundButton.setButtonText (txt ("Sonido"));
    soundButton.setTooltip (txt ("Abre o cierra los ajustes del sonido del canal seleccionado."));
    soundButton.onClick = [this]
    {
        panelOpen = ! panelOpen;
        resized();
    };
    makeNonFocusing (soundButton);

    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    content.addAndMakeVisible (grid);
    addRow = std::make_unique<AddRow>();
    addRow->onClick = [this] { showAddMenu(); };
    content.addAndMakeVisible (*addRow);

    content.addAndMakeVisible (graphButton);
    graphButton.setButtonText (txt ("Editor de pasos"));
    graphButton.setClickingTogglesState (true);
    graphButton.setTooltip (txt ("Muestra debajo una barra por paso del canal elegido: cambia la fuerza (velocity) "
                                 "o el tono de cada golpe. Ideal para hi-hats con ritmo y bombos que cambian de nota."));
    graphButton.onClick = [this] { stepGraph->setVisible (graphButton.getToggleState()); resized(); };
    makeNonFocusing (graphButton);
    stepGraph = std::make_unique<StepGraph> (ctx, *this, grid);

    content.addAndMakeVisible (padsButton);
    padsButton.setButtonText (txt ("Pads"));
    padsButton.setTooltip (txt ("Toca tus 16 primeros canales con pads grandes (como una caja de ritmos). "
                                "Puedes grabar lo que tocas en los pasos mientras suena."));
    padsButton.onClick = [this]
    {
        auto* top = getTopLevelComponent();
        juce::CallOutBox::launchAsynchronously (std::make_unique<PadsPanel> (ctx, *this),
                                                top->getLocalArea (&content, padsButton.getBounds()), top);
    };
    makeNonFocusing (padsButton);
    addChildComponent (*stepGraph);
    content.onPaint = [this] (juce::Graphics& g)
    {
        const int selected = ctx.project.getSelectedChannel();
        for (int r = 0; r < rows.size(); ++r)
        {
            auto rowArea = juce::Rectangle<int> (0, r * rowHeight, content.getWidth(), rowHeight);
            if (r % 2 == 1)
            {
                g.setColour (juce::Colours::white.withAlpha (0.015f));
                g.fillRect (rowArea);
            }
            if (rows[r]->uid == selected)
            {
                const auto rowColour = rows[r]->name.colour;
                g.setGradientFill (juce::ColourGradient (rowColour.withAlpha (0.16f), 0.0f, 0.0f,
                                                         rowColour.withAlpha (0.0f), (float) controlsWidth + 120.0f, 0.0f, false));
                g.fillRect (rowArea);
                auto bar = rowArea.removeFromLeft (3).toFloat().reduced (0.0f, 6.0f);
                Draw::glow (g, bar, rowColour, 5.0f, 1.5f);
                Draw::colourFill (g, bar, rowColour, 1.5f);
            }
            g.setColour (juce::Colours::black.withAlpha (0.3f));
            g.drawHorizontalLine ((r + 1) * rowHeight - 1, 0.0f, (float) content.getWidth());
        }
    };

    addAndMakeVisible (instrumentPanel);
    instrumentPanel.onLoadSample = [this] (juce::ValueTree ch) { loadSampleInto (ch); };

    ctx.project.addChangeListener (this);
    changeListenerCallback (nullptr);
    startTimerHz (30);
}

ChannelRack::~ChannelRack()
{
    ctx.project.removeChangeListener (this);
}

int ChannelRack::getRowUid (int row) const
{
    return juce::isPositiveAndBelow (row, rows.size()) ? rows[row]->uid : 0;
}

juce::Component* ChannelRack::getRowNameButton (int row)
{
    return juce::isPositiveAndBelow (row, rows.size()) ? &rows[row]->name : nullptr;
}

juce::ValueTree ChannelRack::getPattern()
{
    return ctx.project.getCurrentPattern();
}

int ChannelRack::getPageStart()
{
    const int pages = (getPatternLength() + stepsPerPage - 1) / stepsPerPage;
    return juce::jlimit (0, juce::jmax (0, pages - 1), page) * stepsPerPage;
}

int ChannelRack::getVisibleSteps()
{
    return juce::jmin (stepsPerPage, getPatternLength() - getPageStart());
}

int ChannelRack::getPatternLength()
{
    return Project::getPatternLength (getPattern());
}

juce::String ChannelRack::computeStructureKey()
{
    juce::String key (filter + "|");
    for (auto ch : ctx.project.channels())
        key << (int) ch[ids::uid] << ch[ids::type].toString() << ch[ids::colour].toString() << ch[ids::chGroup].toString() << ",";
    return key;
}

bool ChannelRack::passesFilter (const juce::ValueTree& ch) const
{
    if (filter.isEmpty())
        return true;
    if (filter.startsWith ("group:"))
        return ch[ids::chGroup].toString() == filter.fromFirstOccurrenceOf ("group:", false, false);
    const auto type = ch[ids::type].toString();
    const auto want = filter.fromFirstOccurrenceOf ("type:", false, false);
    return want == "synth" ? (type == "synth" || type == "patcher") : type == want;
}

void ChannelRack::refreshFilterBox()
{
    filterBox.clear (juce::dontSendNotification);
    filterBox.addItem (txt ("Ver: todos"), 1);
    filterBox.addItem (txt ("Ver: batería y samples"), 2);
    filterBox.addItem (txt ("Ver: sintes"), 3);
    filterBox.addItem ("Ver: 808", 4);
    filterBox.addItem (txt ("Ver: plugins"), 5);
    filterBox.addItem (txt ("Ver: grabaciones"), 6);
    juce::StringArray groups;
    for (auto ch : ctx.project.channels())
        if (ch[ids::chGroup].toString().isNotEmpty())
            groups.addIfNotAlreadyThere (ch[ids::chGroup].toString());
    for (int i = 0; i < groups.size(); ++i)
        filterBox.addItem (txt ("Ver grupo: ") + groups[i], 100 + i);
    static const char* types[] = { "", "type:sampler", "type:synth", "type:808", "type:plugin", "type:audio" };
    int id = 1;
    for (int i = 0; i < 6; ++i)
        if (filter == types[i]) id = i + 1;
    for (int i = 0; i < groups.size(); ++i)
        if (filter == "group:" + groups[i]) id = 100 + i;
    if (filter.startsWith ("group:") && id == 1)
        filter.clear();   // ese grupo ya no existe
    filterBox.setSelectedId (id, juce::dontSendNotification);
}

void ChannelRack::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (computeStructureKey() != structureKey || ctx.project.getGeneration() != lastGeneration)
        rebuildRows();
    if (stepGraph != nullptr && stepGraph->isVisible())
        stepGraph->repaint();

    // Actualizamos nombres, mute y pista del mezclador
    for (auto* row : rows)
    {
        auto ch = ctx.project.findChannel (row->uid);
        row->name.setButtonText (ch[ids::name].toString());
        row->name.selected = (row->uid == ctx.project.getSelectedChannel());
        row->mute.setToggleState (! (bool) ch[ids::muted], juce::dontSendNotification);
        row->mixerBox.setSelectedId ((int) ch[ids::mixer] + 1, juce::dontSendNotification);
    }

    const int selected = ctx.project.getSelectedChannel();
    if (selected != lastSelected)
    {
        lastSelected = selected;
        instrumentPanel.setChannel (ctx.project.findChannel (selected));
    }
    else
    {
        instrumentPanel.refresh();
    }

    refreshHeader();
    content.repaint();
    grid.repaint();
}

void ChannelRack::refreshHeader()
{
    patternBox.clear (juce::dontSendNotification);
    int i = 1;
    for (auto p : ctx.project.patterns())
        patternBox.addItem (p[ids::name].toString(), i++);
    patternBox.setSelectedId (ctx.project.patterns().indexOf (getPattern()) + 1, juce::dontSendNotification);
    lengthBox.setSelectedId (getPatternLength(), juce::dontSendNotification);
    const int pages = (getPatternLength() + stepsPerPage - 1) / stepsPerPage;
    pageBox.clear (juce::dontSendNotification);
    for (int p = 0; p < pages; ++p)
        pageBox.addItem (txt ("Compases ") + juce::String (p * 4 + 1) + "-" + juce::String (p * 4 + 4), p + 1);
    page = juce::jlimit (0, juce::jmax (0, pages - 1), page);
    pageBox.setSelectedId (page + 1, juce::dontSendNotification);
    if (pageBox.isVisible() != (pages > 1))
    {
        pageBox.setVisible (pages > 1);
        resized();
    }
    const int swingPc = juce::jlimit (0, 70, (int) std::round ((double) ctx.project.getState().getProperty (ids::swing, 0.0) * 10.0) * 10);
    swingBox.setSelectedId (swingPc + 1, juce::dontSendNotification);
}

void ChannelRack::rebuildRows()
{
    refreshFilterBox();
    structureKey = computeStructureKey();
    lastGeneration = ctx.project.getGeneration();
    rows.clear();

    for (auto ch : ctx.project.channels())
    {
        if (! passesFilter (ch))
            continue;
        auto* row = rows.add (new Row());
        row->uid = ch[ids::uid];
        const int uid = row->uid;

        content.addAndMakeVisible (row->mute);
        row->mute.setToggleState (! (bool) ch[ids::muted], juce::dontSendNotification);
        row->mute.onClick = [this, uid]
        {
            auto c = ctx.project.findChannel (uid);
            ctx.project.beginTransaction();
            c.setProperty (ids::muted, ! (bool) c[ids::muted], ctx.project.um());
        };

        content.addAndMakeVisible (row->name);
        row->name.setButtonText (ch[ids::name].toString());
        row->name.colour = channelColour (ch);
        row->name.typeName = Colours::channelTypeName (ch[ids::type].toString());
        if (ch[ids::type].toString() == "sampler" && ch[ids::sample].toString().startsWith ("builtin:"))
            row->name.typeName = txt ("Batería");
        row->name.setTooltip (txt ("Clic: seleccionar y escuchar este canal. Clic derecho: más opciones "
                                   "(piano roll, renombrar, cambiar sample, eliminar)."));
        row->name.onClick = [this, uid]
        {
            ctx.project.setSelectedChannel (uid);
            auto c = ctx.project.findChannel (uid);
            ctx.engine.previewNote (uid, c.getProperty (ids::root, 60), 0.8f, 0.4);
        };
        row->name.onRightClick = [this, uid] { showChannelMenu (uid); };
        enableLongPressMenu (row->name);
        makeNonFocusing (row->name);

        for (auto* k : { &row->volume, &row->pan })
            k->getSlider().setColour (juce::Slider::rotarySliderFillColourId, row->name.colour);
        content.addAndMakeVisible (row->volume);
        row->volume.bind (ch, ids::volume, ctx.project.um(), 0.0, 1.0, 0.8);
        content.addAndMakeVisible (row->pan);
        row->pan.bind (ch, ids::pan, ctx.project.um(), -1.0, 1.0, 0.0);
        row->pan.setDisplayFunction ([] (double v)
        {
            if (std::abs (v) < 0.02) return juce::String ("Centro");
            return juce::String ((int) std::abs (v * 100.0)) + (v < 0 ? "% izq." : "% der.");
        });

        content.addAndMakeVisible (row->mixerBox);
        row->mixerBox.addItem ("Master", 1);
        for (int t = 1; t < numMixerTracks; ++t)
            row->mixerBox.addItem ("Pista " + juce::String (t), t + 1);
        row->mixerBox.setSelectedId ((int) ch[ids::mixer] + 1, juce::dontSendNotification);
        row->mixerBox.setTooltip (txt ("A qué pista del mezclador va el sonido de este canal. Cada sonido en su propia "
                                       "pista te permite ponerle efectos por separado."));
        row->mixerBox.onChange = [this, uid, box = &row->mixerBox]
        {
            ctx.project.beginTransaction();
            ctx.project.findChannel (uid).setProperty (ids::mixer, box->getSelectedId() - 1, ctx.project.um());
        };
        makeNonFocusing (row->mixerBox);
    }

    lastSelected = -1;
    refreshHeader();
    resized();
}

void ChannelRack::timerCallback()
{
    const bool showPlayhead = ctx.engine.isPlaying() && ! ctx.engine.isSongMode();
    grid.setPlayingStep (showPlayhead ? (int) ctx.engine.getPlayPosition() : -1);

    if (isShowing())
        for (auto* row : rows)
            row->name.setActivity (ctx.engine.getChannelActivity (row->uid));
}

void ChannelRack::paint (juce::Graphics& g)
{
    auto area = Layout::compact() ? getLocalBounds() : getLocalBounds().withTrimmedBottom (panelHeight + 8);
    drawPanel (g, area, headerArea, Layout::compact() ? juce::String() : txt ("Secuenciador de patrones"));

    // Números de los pasos encima de la cuadrícula
    const int length = getVisibleSteps(), firstStep = getPageStart();
    g.setFont (juce::FontOptions (11.0f));
    const auto gridInRack = getLocalArea (&grid, grid.getLocalBounds());
    for (int s = firstStep; s < firstStep + length; ++s)
    {
        if (length > 32 && s % 2 == 1)
            continue;
        auto cell = grid.getCellBounds (0, s);
        g.setColour (s % 4 == 0 ? Colours::text : Colours::textDim);
        g.drawText (juce::String (s + 1),
                    juce::Rectangle<float> ((float) gridInRack.getX() + cell.getX(), (float) (headerArea.getBottom() + 2),
                                            cell.getWidth(), (float) numbersHeight),
                    juce::Justification::centred);
    }

    g.setColour (Colours::textDim);
    g.drawText ("Canal", juce::Rectangle<int> (60, headerArea.getBottom() + 2, 100, numbersHeight), juce::Justification::centredLeft);
}

void ChannelRack::resized()
{
    auto area = getLocalBounds();
    const bool compact = Layout::compact();
    if (compact)
    {
        // Modo móvil: el panel del sonido se abre encima, con el botón "Sonido"
        instrumentPanel.setBounds (area.withTop (area.getBottom() - panelHeight));
        instrumentPanel.setVisible (panelOpen);
        soundButton.setVisible (true);
        soundButton.setToggleState (panelOpen, juce::dontSendNotification);
    }
    else
    {
        auto panel = area.removeFromBottom (panelHeight);
        instrumentPanel.setBounds (panel);
        instrumentPanel.setVisible (true);
        area.removeFromBottom (8);
        soundButton.setVisible (false);
    }

    headerArea = area.removeFromTop (headerHeight);
    {
        auto h = headerArea.reduced (8, 7);
        helpButton.setBounds (h.removeFromLeft (26));
        h.removeFromLeft (compact ? 8 : 192);
        patternBox.setBounds (h.removeFromLeft (150)); h.removeFromLeft (4);
        patternMenuButton.setBounds (h.removeFromLeft (84)); h.removeFromLeft (8);
        lengthBox.setBounds (h.removeFromLeft (170));
        if (pageBox.isVisible())
        {
            h.removeFromLeft (8);
            pageBox.setBounds (h.removeFromLeft (compact ? 120 : 140));
        }
        const bool swingFits = h.getWidth() > (compact ? 528 : 448);
        if (swingFits) h.removeFromLeft (8);
        swingBox.setBounds (swingFits ? h.removeFromLeft (120) : juce::Rectangle<int>());
        swingBox.setVisible (swingFits);
        clearButton.setBounds (h.removeFromRight (80)); h.removeFromRight (6);
        // The "Ver" filter matters more than a long button label: on normal
        // screens the example button gets a short name so the filter fits.
        const int extra = compact ? 96 : 0; // the sound button
        const bool filterFits = h.getWidth() >= 130 + 6 + 86 + 6 + 100 + extra;
        filterBox.setVisible (filterFits);
        if (filterFits) { filterBox.setBounds (h.removeFromRight (130)); h.removeFromRight (6); }
        const bool longLabel = ! filterFits || h.getWidth() >= 130 + 6 + 100 + extra;
        exampleButton.setButtonText (longLabel ? txt ("Beat de ejemplo") : txt ("Ejemplo"));
        exampleButton.setBounds (h.removeFromRight (longLabel ? 130 : 86)); h.removeFromRight (6);
        addButton.setBounds (h.removeFromRight (100));
        if (compact)
        {
            h.removeFromRight (6);
            soundButton.setBounds (h.removeFromRight (90));
        }
    }

    area.removeFromTop (numbersHeight + 2);
    area.reduce (8, 0);
    area.removeFromBottom (6);
    if (stepGraph != nullptr && stepGraph->isVisible())
    {
        stepGraph->setBounds (area.removeFromBottom (juce::jmin (110, area.getHeight() / 2)));
        area.removeFromBottom (4);
    }
    viewport.setBounds (area);

    const int width = viewport.getWidth() - viewport.getScrollBarThickness();
    content.setSize (width, rows.size() * rowHeight + rowHeight + 4);
    addRow->setBounds (0, rows.size() * rowHeight + 2, controlsWidth - 4, rowHeight);
    graphButton.setBounds (controlsWidth, rows.size() * rowHeight + 8, 150, rowHeight - 12);
    padsButton.setBounds (controlsWidth + 158, rows.size() * rowHeight + 8, 80, rowHeight - 12);
    grid.setBounds (controlsWidth, 0, width - controlsWidth - 4, rows.size() * rowHeight);

    for (int r = 0; r < rows.size(); ++r)
    {
        auto row = juce::Rectangle<int> (6, r * rowHeight, controlsWidth - 10, rowHeight).reduced (0, 4);
        auto* rw = rows[r];
        rw->mute.setBounds (row.removeFromLeft (22));
        row.removeFromLeft (4);
        rw->mixerBox.setBounds (row.removeFromRight (82).withSizeKeepingCentre (82, 26));
        row.removeFromRight (4);
        rw->pan.setBounds (row.removeFromRight (34).expanded (0, 4));
        rw->volume.setBounds (row.removeFromRight (34).expanded (0, 4));
        row.removeFromRight (4);
        rw->name.setBounds (row);
    }
    repaint();
}

// ----------------------------------------------------------------------------
//  Menús
// ----------------------------------------------------------------------------
int ChannelRack::findFreeMixerTrack()
{
    return ctx.project.findFreeMixerTrack();
}

void ChannelRack::addSampleChannels (const juce::Array<juce::File>& files)
{
    ctx.project.beginTransaction();
    int lastUid = 0;
    for (auto& f : files)
    {
        if (! SampleCache::isAudioFile (f))
            continue;
        const int track = findFreeMixerTrack();
        auto ch = ctx.project.addChannel (ChannelType::sampler, f.getFileNameWithoutExtension(), track);
        ch.setProperty (ids::sample, f.getFullPathName(), ctx.project.um());
        if (track > 0)
            ctx.project.getMixerTrack (track).setProperty (ids::name, f.getFileNameWithoutExtension().substring (0, 12), ctx.project.um());
        lastUid = ch[ids::uid];
    }
    if (lastUid != 0)
        ctx.project.setSelectedChannel (lastUid);
}

void ChannelRack::loadSampleInto (juce::ValueTree channel)
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Elige un sample"), juce::File(), ctx.samples.getSupportedWildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, channel] (const juce::FileChooser& fc) mutable
    {
        auto chosen = chosenFiles (fc, juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                           .getChildFile ("Studoo").getChildFile ("Samples"));
        if (chosen.isEmpty())
            return;
        auto f = chosen[0];
        ctx.project.beginTransaction();
        channel.setProperty (ids::sample, f.getFullPathName(), ctx.project.um());
        channel.setProperty (ids::name, f.getFileNameWithoutExtension(), ctx.project.um());
    });
}

void ChannelRack::showAddMenu()
{
    juce::PopupMenu menu;
    // Kits de batería y efectos incluidos
    const auto& kitList = kits::all();
    juce::PopupMenu drumKits, effects;
    for (size_t k = 0; k < kitList.size(); ++k)
    {
        const auto& kit = kitList[k];
        if (kit.isEffects)
        {
            for (size_t i = 0; i < kit.sounds.size(); ++i)
                effects.addItem (1000 + (int) k * 50 + (int) i, txt (kit.sounds[i].name));
            continue;
        }
        juce::PopupMenu sub;
        sub.addSectionHeader (txt (kit.description));
        sub.addItem (200 + (int) k * 2, txt ("Usar este kit (cambia los sonidos de tu batería y conserva el ritmo)"));
        sub.addItem (201 + (int) k * 2, txt ("Añadir todos sus sonidos como canales nuevos"));
        sub.addSeparator();
        for (size_t i = 0; i < kit.sounds.size(); ++i)
            sub.addItem (1000 + (int) k * 50 + (int) i, txt ("Añadir solo: ") + txt (kit.sounds[i].name));
        drumKits.addSubMenu (txt (kit.name) + "  (" + juce::String ((int) kit.sounds.size()) + ")"
                                 + (pro::isKitFree (kit.id) ? juce::String() : txt ("  · Pro")), sub);
    }

    juce::PopupMenu synths;
    synths.addItem (3, txt ("Sintetizador básico"));
    synths.addSeparator();
    synths.addSectionHeader (txt ("Sonidos ya preparados"));
    for (size_t i = 0; i < kits::synthPresets().size(); ++i)
        synths.addItem (3000 + (int) i, txt (kits::synthPresets()[i].name) + "  -  " + txt (kits::synthPresets()[i].description)
                                            + (pro::isSynthPresetFree ((int) i) ? juce::String() : txt ("  · Pro")));

    juce::PopupMenu basses;
    for (size_t i = 0; i < kits::bass808Presets().size(); ++i)
        basses.addItem (4000 + (int) i, txt (kits::bass808Presets()[i].name) + "  -  " + txt (kits::bass808Presets()[i].description)
                                            + (pro::is808PresetFree ((int) i) ? juce::String() : txt ("  · Pro")));

    menu.addSectionHeader (txt ("Sonidos incluidos en Studoo"));
    menu.addSubMenu (txt ("Kits de batería"), drumKits);
    menu.addSubMenu ("808", basses);
    menu.addSubMenu (txt ("Sintetizador"), synths);
    menu.addSubMenu (txt ("Efectos (FX)") + (pro::isKitFree ("fx") ? juce::String() : txt ("  · Pro")), effects);
    menu.addItem (6, txt ("Sinte de batería (crea tu propio bombo, caja...)"));
    {
        juce::PopupMenu patcherMenu;
        patcherMenu.addItem (6000, txt ("Vacío (Notas, un sinte y la Salida)"));
        patcherMenu.addSeparator();
        patcherMenu.addSectionHeader (txt ("Montajes ya preparados"));
        const auto& all = patch::presets();
        for (size_t i = 0; i < all.size(); ++i)
            if (! all[i].effect)
                patcherMenu.addItem (6001 + (int) i, txt (all[i].name) + "  -  " + txt (all[i].description));
        menu.addSubMenu (txt ("Patcher (cajas y cables)"), patcherMenu);
    }
    menu.addSeparator();
    menu.addSectionHeader (txt ("Tus propios sonidos"));
    menu.addItem (1, txt ("Sample (WAV, MP3...)"));
    const auto instruments = ctx.plugins.getInstruments();
   #if ! JUCE_ANDROID
    // (En los tablets no hay carpetas normales ni plugins VST3)
    menu.addItem (2, txt ("Kit de batería (todos los samples de una carpeta)"));
    menu.addSeparator();

    juce::PopupMenu plugins;
    for (int i = 0; i < instruments.size(); ++i)
        plugins.addItem (100 + i, instruments[i].name + "  (" + instruments[i].manufacturerName + ")");
    if (instruments.isEmpty())
        plugins.addItem (-1, txt ("No hay plugins: pulsa \"Plugins\" arriba para buscarlos"), false);
    menu.addSubMenu ("Plugin VST3", plugins);
   #endif

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addButton), [this, instruments] (int result)
    {
        // Versión gratis: lo que es de Studoo Pro abre su pantalla
        {
            juce::String locked;
            const auto& all = kits::all();
            if (result >= 200 && result < 200 + (int) all.size() * 2 && ! pro::isKitFree (all[(size_t) (result - 200) / 2].id))
                locked = txt ("El kit ") + txt (all[(size_t) (result - 200) / 2].name) + txt (" es de Studoo Pro");
            else if (result >= 1000 && result < 3000 && (size_t) (result - 1000) / 50 < all.size()
                     && ! pro::isKitFree (all[(size_t) (result - 1000) / 50].id))
                locked = txt ("Los sonidos del kit ") + txt (all[(size_t) (result - 1000) / 50].name) + txt (" son de Studoo Pro");
            else if (result >= 3000 && result < 4000 && ! pro::isSynthPresetFree (result - 3000))
                locked = txt ("Este sonido de sintetizador es de Studoo Pro");
            else if (result >= 4000 && result < 5000 && ! pro::is808PresetFree (result - 4000))
                locked = txt ("Este tipo de 808 es de Studoo Pro");
            if (locked.isNotEmpty())
            {
                if (ctx.showPro) ctx.showPro (locked);
                return;
            }
        }
        if (result >= 6000 && result <= 6000 + (int) patch::presets().size())
        {
            ctx.project.beginTransaction();
            auto ch = ctx.project.addPatcherChannel (result - 6001);
            ctx.project.setSelectedChannel (ch[ids::uid]);
            openPatcherWindow (ctx, ch, false);
            return;
        }
        if (result == 6)
        {
            auto panel = std::make_unique<DrumSynthPanel> (ctx);
            auto* top = getTopLevelComponent();
            juce::CallOutBox::launchAsynchronously (std::move (panel), top->getLocalArea (this, addButton.getBounds()), top);
            return;
        }

        if (result == 1)
        {
            chooser = std::make_unique<juce::FileChooser> (txt ("Elige uno o varios samples"), juce::File(),
                                                           ctx.samples.getSupportedWildcard());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                      | juce::FileBrowserComponent::canSelectMultipleItems,
                                  [this] (const juce::FileChooser& fc)
            {
                addSampleChannels (chosenFiles (fc, juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                                                        .getChildFile ("Studoo").getChildFile ("Samples")));
            });
        }
        else if (result == 2)
        {
            chooser = std::make_unique<juce::FileChooser> (txt ("Elige la carpeta del kit de batería"));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                  [this] (const juce::FileChooser& fc)
            {
                auto dir = fc.getResult();
                if (! dir.isDirectory())
                    return;
                auto files = dir.findChildFiles (juce::File::findFiles, false, "*.wav;*.mp3;*.aif;*.aiff;*.flac;*.ogg");
                files.sort();
                if (files.size() > 32)
                    files.removeRange (32, files.size() - 32);
                addSampleChannels (files);
            });
        }
        else if (result == 3 || result == 4)
        {
            ctx.project.beginTransaction();
            const int track = findFreeMixerTrack();
            auto ch = ctx.project.addChannel (result == 3 ? ChannelType::synth : ChannelType::bass808,
                                              result == 3 ? "Sintetizador" : "808", track);
            ctx.project.setSelectedChannel (ch[ids::uid]);
        }
        else if (result >= 200 && result < 200 + (int) kits::all().size() * 2)
        {
            const auto& kit = kits::all()[(size_t) (result - 200) / 2];
            ctx.project.beginTransaction();
            if ((result - 200) % 2 == 0)
                ctx.project.useKit (kit);
            else
                ctx.project.addKit (kit);
        }
        else if (result >= 3000 && result < 3000 + (int) kits::synthPresets().size())
        {
            ctx.project.beginTransaction();
            auto ch = ctx.project.addSynthPreset (kits::synthPresets()[(size_t) (result - 3000)]);
            ctx.project.setSelectedChannel (ch[ids::uid]);
            ctx.engine.previewNote (ch[ids::uid], ch[ids::root], 0.8f, 0.6);
        }
        else if (result >= 4000 && result < 4000 + (int) kits::bass808Presets().size())
        {
            ctx.project.beginTransaction();
            auto ch = ctx.project.add808Preset (kits::bass808Presets()[(size_t) (result - 4000)]);
            ctx.project.setSelectedChannel (ch[ids::uid]);
            ctx.engine.previewNote (ch[ids::uid], 36, 0.8f, 0.8);
        }
        else if (result >= 1000 && result < 3000)
        {
            const auto k = (size_t) (result - 1000) / 50, i = (size_t) (result - 1000) % 50;
            if (k < kits::all().size() && i < kits::all()[k].sounds.size())
            {
                ctx.project.beginTransaction();
                auto ch = ctx.project.addKitSound (kits::all()[k], kits::all()[k].sounds[i]);
                ctx.project.setSelectedChannel (ch[ids::uid]);
                ctx.engine.previewNote (ch[ids::uid], 60, 0.85f, 0.4);
            }
        }
        else if (result >= 100 && result - 100 < instruments.size())
        {
            const auto desc = instruments[result - 100];
            ctx.plugins.createInstance (desc, ctx.engine.getSampleRate(), ctx.engine.getBlockSize(),
                [this, desc] (std::unique_ptr<juce::AudioPluginInstance> instance, const juce::String& error)
            {
                if (instance == nullptr)
                {
                    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("Plugin")
                                                      .withMessage (txt ("No se pudo abrir el plugin: ") + error)
                                                      .withButton ("Vale"), nullptr);
                    return;
                }
                ctx.project.beginTransaction();
                auto ch = ctx.project.addChannel (ChannelType::plugin, desc.name, findFreeMixerTrack());
                if (auto xml = desc.createXml())
                    ch.setProperty (ids::pluginDesc, xml->toString (juce::XmlElement::TextFormat().singleLine()), nullptr);
                const int uid = ch[ids::uid];
                auto* raw = instance.get();
                ctx.engine.setChannelPlugin (uid, std::move (instance));
                ctx.project.setSelectedChannel (uid);
                PluginWindows::show (raw, desc.name);
            });
        }
    });
}

void ChannelRack::showChannelMenu (int uid)
{
    auto ch = ctx.project.findChannel (uid);
    if (! ch.isValid())
        return;

    ctx.project.setSelectedChannel (uid);
    const auto type = channelTypeFromString (ch[ids::type].toString());

    juce::PopupMenu menu;
    menu.addSectionHeader (ch[ids::name].toString());
    if (type != ChannelType::audio)
        menu.addItem (1, txt ("Abrir en el piano roll"));
    menu.addItem (2, txt ("Renombrar..."));
    if (type == ChannelType::sampler)
        menu.addItem (3, txt ("Cambiar sample..."));
    if (type == ChannelType::plugin)
        menu.addItem (4, txt ("Abrir plugin"));
    if (type == ChannelType::patcher)
        menu.addItem (8, txt ("Abrir el Patcher (cajas y cables)"));
    {
        juce::PopupMenu steps;
        steps.addItem (1102, txt ("Rellenar 1 de cada 2 pasos"));
        steps.addItem (1104, txt ("Rellenar 1 de cada 4 pasos"));
        steps.addItem (1108, txt ("Rellenar 1 de cada 8 pasos"));
        steps.addSeparator();
        steps.addItem (1110, txt ("Mover todo 1 paso a la izquierda"));
        steps.addItem (1111, txt ("Mover todo 1 paso a la derecha"));
        steps.addItem (1112, txt ("Pasos al azar"));
        steps.addItem (1113, txt ("Borrar los pasos de este canal"));
        if (type != ChannelType::audio)
            menu.addSubMenu (txt ("Pasos (rellenar, mover, al azar...)"), steps);
    }
    if (type != ChannelType::plugin && type != ChannelType::audio)
        menu.addItem (1120, txt ("Clonar canal (una copia con el mismo sonido)"));
    menu.addItem (5, txt ("Mover arriba"));
    menu.addItem (6, txt ("Mover abajo"));

    // Capas: este canal hace sonar también otros canales con sus mismas notas
    const auto layers = juce::StringArray::fromTokens (ch[ids::layers].toString(), ",", "");
    juce::PopupMenu layerMenu;
    int item = 0;
    for (auto other : ctx.project.channels())
    {
        const int otherUid = other[ids::uid];
        ++item;
        if (otherUid == uid || channelTypeFromString (other[ids::type].toString()) == ChannelType::audio)
            continue;
        layerMenu.addItem (500 + item, other[ids::name].toString(), true, layers.contains (juce::String (otherUid)));
    }
    {
        juce::PopupMenu colours, groupMenu;
        static const juce::uint32 palette[] = { 0xffff8a1f, 0xffffd54a, 0xff69f0ae, 0xff2ee6c5, 0xff4fc3f7, 0xffb47cff, 0xffff6fa8, 0xffff4f5e };
        static const char* paletteNames[] = { "Naranja", "Amarillo", "Verde", "Turquesa", "Azul", "Morado", "Rosa", "Rojo" };
        colours.addItem (700, txt ("Color normal (el de su tipo)"), true, ! ch.hasProperty (ids::colour));
        for (int i = 0; i < 8; ++i)
            colours.addColouredItem (710 + i, txt (paletteNames[i]), juce::Colour (palette[i]), true,
                                     ch.hasProperty (ids::colour) && (juce::uint32) (juce::int64) ch[ids::colour] == palette[i]);
        juce::StringArray groups;
        for (auto c : ctx.project.channels())
            if (c[ids::chGroup].toString().isNotEmpty())
                groups.addIfNotAlreadyThere (c[ids::chGroup].toString());
        groupMenu.addItem (800, txt ("Nuevo grupo..."));
        groupMenu.addItem (801, txt ("Sin grupo"), ch[ids::chGroup].toString().isNotEmpty());
        for (int i = 0; i < groups.size(); ++i)
            groupMenu.addItem (810 + i, groups[i], true, ch[ids::chGroup].toString() == groups[i]);
        menu.addSeparator();
        menu.addSubMenu (txt ("Color del canal"), colours);
        menu.addSubMenu (txt ("Grupo (para el filtro \"Ver\")"), groupMenu);
        juce::PopupMenu midiMenu;
        midiMenu.addItem (900, txt ("Enviar sus notas por MIDI (a un teclado o sinte de verdad)"), true, (bool) ch.getProperty (ids::midiOut, false));
        for (int c = 1; c <= 16; ++c)
            midiMenu.addItem (910 + c, txt ("Canal MIDI ") + juce::String (c), true, (int) ch.getProperty (ids::midiChannel, 1) == c);
        menu.addSubMenu (txt ("Salida MIDI"), midiMenu);
    }
    if (type != ChannelType::audio)
    {
        menu.addSeparator();
        menu.addSubMenu (txt ("Capas: sonar junto con...") + (layers.isEmpty() ? juce::String() : "  (" + juce::String (layers.size()) + ")"),
                         layerMenu);
    }
    menu.addSeparator();
    menu.addItem (7, txt ("Eliminar canal"));

    menu.showMenuAsync (juce::PopupMenu::Options(), [this, uid, ch] (int result) mutable
    {
        if (result == 8)
        {
            openPatcherWindow (ctx, ch, false);
            return;
        }
        if (result >= 1100 && result <= 1120)
        {
            auto pattern = ctx.project.getCurrentPattern();
            ctx.project.beginTransaction();
            if (result >= 1102 && result <= 1108) ctx.project.fillSteps (pattern, uid, result - 1100);
            else if (result == 1110)              ctx.project.shiftSteps (pattern, uid, -1);
            else if (result == 1111)              ctx.project.shiftSteps (pattern, uid, 1);
            else if (result == 1112)              { juce::Random r; ctx.project.randomizeSteps (pattern, uid, r); }
            else if (result == 1113)              ctx.project.clearSteps (pattern, uid);
            else if (result == 1120)
            {
                auto copy = ctx.project.cloneChannel (uid);
                if (copy.isValid())
                    ctx.project.setSelectedChannel (copy[ids::uid]);
            }
            return;
        }
        if (result >= 700 && result < 720)
        {
            static const juce::uint32 palette[] = { 0xffff8a1f, 0xffffd54a, 0xff69f0ae, 0xff2ee6c5, 0xff4fc3f7, 0xffb47cff, 0xffff6fa8, 0xffff4f5e };
            ctx.project.beginTransaction();
            if (result == 700) ch.removeProperty (ids::colour, ctx.project.um());
            else               ch.setProperty (ids::colour, (juce::int64) palette[result - 710], ctx.project.um());
            return;
        }
        if (result >= 900 && result <= 926)
        {
            ctx.project.beginTransaction();
            if (result == 900) ch.setProperty (ids::midiOut, ! (bool) ch.getProperty (ids::midiOut, false), ctx.project.um());
            else               ch.setProperty (ids::midiChannel, result - 910, ctx.project.um());
            if (result == 900 && (bool) ch[ids::midiOut] && ! ctx.engine.hasMidiOutput())
                juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle (txt ("Salida MIDI"))
                                                  .withMessage (txt ("Elige el aparato en el menú ☰ > Salida MIDI para que las notas salgan."))
                                                  .withButton ("OK"), nullptr);
            return;
        }
        if (result >= 800 && result < 900)
        {
            juce::StringArray groups;
            for (auto c : ctx.project.channels())
                if (c[ids::chGroup].toString().isNotEmpty())
                    groups.addIfNotAlreadyThere (c[ids::chGroup].toString());
            if (result == 800)
            {
                askForText (txt ("Grupo"), txt ("Nombre del grupo (por ejemplo: Batería, Melodías):"), txt ("Batería"), [this, ch] (const juce::String& g) mutable
                {
                    if (g.trim().isEmpty()) return;
                    ctx.project.beginTransaction();
                    ch.setProperty (ids::chGroup, g.trim().substring (0, 24), ctx.project.um());
                });
            }
            else
            {
                ctx.project.beginTransaction();
                if (result == 801)                                 ch.removeProperty (ids::chGroup, ctx.project.um());
                else if (result - 810 < groups.size())             ch.setProperty (ids::chGroup, groups[result - 810], ctx.project.um());
            }
            return;
        }
        if (result > 500)
        {
            auto other = ctx.project.channels().getChild (result - 501);
            if (! other.isValid())
                return;
            auto list = juce::StringArray::fromTokens (ch[ids::layers].toString(), ",", "");
            const auto key = other[ids::uid].toString();
            if (list.contains (key)) list.removeString (key);
            else                     list.add (key);
            ctx.project.beginTransaction();
            if (list.isEmpty()) ch.removeProperty (ids::layers, ctx.project.um());
            else                ch.setProperty (ids::layers, list.joinIntoString (","), ctx.project.um());
            return;
        }
        auto channels = ctx.project.channels();
        const int index = channels.indexOf (ch);
        switch (result)
        {
            case 1: if (ctx.showView) ctx.showView (View::pianoRoll); break;
            case 2:
                askForText (txt ("Renombrar canal"), txt ("Nuevo nombre:"), ch[ids::name].toString(), [this, ch] (const juce::String& name) mutable
                {
                    ctx.project.beginTransaction();
                    ch.setProperty (ids::name, name, ctx.project.um());
                });
                break;
            case 3: loadSampleInto (ch); break;
            case 4: PluginWindows::show (ctx.engine.getChannelPlugin (uid), ch[ids::name].toString()); break;
            case 5:
                if (index > 0) { ctx.project.beginTransaction(); channels.moveChild (index, index - 1, ctx.project.um()); }
                break;
            case 6:
                if (index < channels.getNumChildren() - 1) { ctx.project.beginTransaction(); channels.moveChild (index, index + 1, ctx.project.um()); }
                break;
            case 7:
                ctx.project.beginTransaction();
                ctx.project.removeChannel (uid);
                break;
            default: break;
        }
    });
}

void ChannelRack::showPatternMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, txt ("Nuevo patrón"));
    menu.addItem (2, txt ("Duplicar este patrón"));
    menu.addItem (3, txt ("Renombrar..."));
    menu.addSeparator();
    menu.addItem (4, txt ("Eliminar este patrón"), ctx.project.patterns().getNumChildren() > 1);
    if (! swingBox.isVisible())   // en pantallas estrechas el Swing está aquí
    {
        juce::PopupMenu swing;
        const int current = swingBox.getSelectedId() - 1;
        for (int pc = 0; pc <= 70; pc += 10)
            swing.addItem (100 + pc, juce::String (pc) + "%", true, pc == current);
        menu.addSeparator();
        menu.addSubMenu (txt ("Swing (el ritmo baila)"), swing);
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&patternMenuButton), [this] (int result)
    {
        auto current = getPattern();
        ctx.project.beginTransaction();
        if (result == 1)
            ctx.project.setCurrentPattern (ctx.project.addPattern()[ids::uid]);
        else if (result == 2)
            ctx.project.setCurrentPattern (ctx.project.duplicatePattern (current[ids::uid])[ids::uid]);
        else if (result == 3)
            askForText (txt ("Renombrar patrón"), txt ("Nuevo nombre (por ejemplo: Estribillo, Estrofa, Intro):"),
                        current[ids::name].toString(), [this, current] (const juce::String& name) mutable
            {
                ctx.project.beginTransaction();
                current.setProperty (ids::name, name, ctx.project.um());
            });
        else if (result == 4)
            ctx.project.removePattern (current[ids::uid]);
        else if (result >= 100 && result <= 170)
            swingBox.setSelectedId (result - 100 + 1);   // dispara onChange: guarda el swing
    });
}

// ----------------------------------------------------------------------------
//  Arrastrar archivos
// ----------------------------------------------------------------------------
bool ChannelRack::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (SampleCache::isAudioFile (juce::File (f)))
            return true;
    return false;
}

void ChannelRack::filesDropped (const juce::StringArray& files, int x, int y)
{
    juce::Array<juce::File> list;
    for (auto& f : files)
        list.add (juce::File (f));

    // Si sueltas UN archivo sobre un sampler, se cambia su sonido
    const auto local = content.getLocalPoint (this, juce::Point<int> (x, y));
    const int row = local.y / rowHeight;
    if (list.size() == 1 && juce::isPositiveAndBelow (row, rows.size()) && content.getLocalBounds().contains (local))
    {
        auto ch = ctx.project.findChannel (rows[row]->uid);
        if (channelTypeFromString (ch[ids::type].toString()) == ChannelType::sampler)
        {
            ctx.project.beginTransaction();
            ch.setProperty (ids::sample, list[0].getFullPathName(), ctx.project.um());
            ch.setProperty (ids::name, list[0].getFileNameWithoutExtension(), ctx.project.um());
            return;
        }
    }
    addSampleChannels (list);
}
}
