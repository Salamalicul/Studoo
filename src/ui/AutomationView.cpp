#include "AutomationView.h"
#include "HelpTexts.h"

namespace studoo
{
// ============================================================================
//  AutomationEditor
// ============================================================================
AutomationEditor::AutomationEditor (AppContext& c, AutomationView& v) : ctx (c), view (v)
{
    enableLongPressMenu (*this); // en tablets: mantener pulsado = clic derecho
    setTooltip (txt ("Clic en un hueco: añadir un punto. Arrastra un punto: moverlo. Clic derecho en un punto: borrarlo "
                     "o elegir la forma de la curva (recta, suave, escalón...). Arriba = valor máximo, abajo = mínimo."));
    makeNonFocusing (*this);
}

double AutomationEditor::totalSteps()  { return ctx.project.getSongLengthSteps() + 4.0 * ctx.project.getStepsPerBar(); }
float AutomationEditor::timeToX (double t) { return (float) (t / totalSteps() * getWidth()); }
double AutomationEditor::xToTime (float x) { return juce::jmax (0.0, x / (double) getWidth() * totalSteps()); }
float AutomationEditor::valueToY (float v) const { return ruler + 8.0f + (1.0f - v) * (float) (getHeight() - ruler - 16); }
float AutomationEditor::yToValue (float y) const { return juce::jlimit (0.0f, 1.0f, 1.0f - (y - ruler - 8.0f) / (float) (getHeight() - ruler - 16)); }

juce::ValueTree AutomationEditor::pointAt (juce::Point<float> p)
{
    for (auto pt : view.getLane())
        if (juce::Point<float> (timeToX (pt[ids::time]), valueToY (pt[ids::value])).getDistanceFrom (p) < 8.0f)
            return pt;
    return {};
}

void AutomationEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff22272c));

    const double total = totalSteps();
    const int barSteps = ctx.project.getStepsPerBar();
    const int bars = (int) (total / barSteps);
    g.setFont (juce::FontOptions (11.0f));
    for (int b = 0; b <= bars; ++b)
    {
        const float x = timeToX (b * barSteps);
        g.setColour (Colours::outline);
        g.drawVerticalLine ((int) x, (float) ruler, (float) getHeight());
        if (bars < 60 || b % 2 == 0)
        {
            g.setColour (Colours::textDim);
            g.drawText (juce::String (b + 1), juce::Rectangle<float> (x + 3.0f, 0.0f, 30.0f, (float) ruler), juce::Justification::centredLeft);
        }
    }

    // Zona de la canción y bloques de la playlist como referencia
    for (auto clip : ctx.project.playlist())
    {
        const float x = timeToX (clip[ids::start]);
        const float w = timeToX ((double) clip[ids::start] + (double) clip[ids::length]) - x;
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (x, (float) ruler, w, (float) getHeight() - ruler);
    }

    auto lane = view.getLane();
    if (! lane.isValid())
    {
        // Cartel de bienvenida con una curva de ejemplo
        auto card = getLocalBounds().toFloat().withSizeKeepingCentre (460.0f, 214.0f);
        Draw::shadow (g, card, 14.0f, 18);
        g.setGradientFill (juce::ColourGradient (Colours::panelLight, 0.0f, card.getY(), Colours::panel, 0.0f, card.getBottom(), false));
        g.fillRoundedRectangle (card, 14.0f);
        g.setColour (Colours::outline.brighter (0.2f));
        g.drawRoundedRectangle (card.reduced (0.5f), 14.0f, 1.0f);

        auto inner = card.reduced (24.0f, 20.0f);
        auto curveArea = inner.removeFromTop (86.0f).reduced (30.0f, 8.0f);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillRoundedRectangle (curveArea.expanded (12.0f, 6.0f), 8.0f);
        const juce::Point<float> pts[] = {
            { curveArea.getX(), curveArea.getBottom() },
            { curveArea.getX() + curveArea.getWidth() * 0.35f, curveArea.getBottom() - curveArea.getHeight() * 0.3f },
            { curveArea.getX() + curveArea.getWidth() * 0.6f, curveArea.getY() },
            { curveArea.getRight(), curveArea.getY() + curveArea.getHeight() * 0.45f } };
        juce::Path curve, fill;
        curve.startNewSubPath (pts[0]);
        for (int i = 1; i < 4; ++i) curve.lineTo (pts[i]);
        fill = curve;
        fill.lineTo (curveArea.getBottomRight());
        fill.lineTo (curveArea.getBottomLeft());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (Colours::accent.withAlpha (0.3f), 0.0f, curveArea.getY(),
                                                 Colours::accent.withAlpha (0.0f), 0.0f, curveArea.getBottom(), false));
        g.fillPath (fill);
        g.setColour (Colours::accent);
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        for (auto p : pts)
        {
            g.setColour (Colours::accentLight);
            g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (p));
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (p), 1.0f);
        }

        inner.removeFromTop (12.0f);
        g.setColour (Colours::text);
        g.setFont (Fonts::bold (17.0f));
        g.drawText (txt ("Aún no hay automatizaciones"), inner.removeFromTop (26.0f), juce::Justification::centred);
        g.setColour (Colours::textDim);
        g.setFont (Fonts::regular (13.0f));
        g.drawFittedText (txt ("Pulsa \"+ Nueva\" y elige un control (volumen, filtro, reverb...) "
                               "para que se mueva solo a lo largo de la canción."),
                          inner.toNearestInt(), juce::Justification::centredTop, 3, 1.0f);
        return;
    }

    // Etiquetas de valor
    const auto target = AutomationTarget::parse (lane[ids::target].toString());
    auto fmt = [&target] (float norm)
    {
        const float v = AutomationTarget::fromNormalised (target.param, norm);
        switch (target.param)
        {
            case AutomationTarget::Param::cutoff: return juce::String ((int) v) + " Hz";
            case AutomationTarget::Param::lfoRate: return juce::String (v, 1) + " Hz";
            case AutomationTarget::Param::bpm:     return juce::String ((int) std::round (v)) + " BPM";
            case AutomationTarget::Param::sampleTune: return (v > 0 ? "+" : "") + juce::String ((int) v) + " st";
            case AutomationTarget::Param::pan:    return std::abs (v) < 0.01f ? juce::String ("Centro") : (v < 0 ? juce::String ("Izquierda") : juce::String ("Derecha"));
            case AutomationTarget::Param::eqLow:
            case AutomationTarget::Param::eqMid:
            case AutomationTarget::Param::eqHigh: return juce::String (v, 1) + " dB";
            case AutomationTarget::Param::trackFilter:
                return std::abs (v) < 0.02f ? juce::String ("Sin filtro") : (v < 0 ? juce::String ("Quita agudos") : juce::String ("Quita graves"));
            default:                              return juce::String ((int) (v * 100.0f)) + "%";
        }
    };
    g.setColour (Colours::textDim);
    g.drawText (fmt (1.0f), juce::Rectangle<float> (4.0f, valueToY (1.0f) - 14.0f, 120.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText (fmt (0.0f), juce::Rectangle<float> (4.0f, valueToY (0.0f) + 2.0f, 120.0f, 12.0f), juce::Justification::centredLeft);

    // Curva (con sus formas y el LFO)
    const auto curve = LaneSnap::fromTree (lane);
    if (! curve.points.empty() || curve.lfoShape > 0)
    {
        juce::Path path, fill;
        fill.startNewSubPath (0.0f, (float) getHeight());
        for (float x = 0.0f; x <= (float) getWidth() + 2.0f; x += 2.0f)
        {
            const float y = valueToY (curve.localAt (xToTime (x)));
            if (x == 0.0f) path.startNewSubPath (x, y);
            else           path.lineTo (x, y);
            fill.lineTo (x, y);
        }
        fill.lineTo ((float) getWidth() + 2.0f, (float) getHeight());
        fill.closeSubPath();

        g.setColour (Colours::accent.withAlpha (0.12f));
        g.fillPath (fill);
        g.setColour (Colours::accent);
        g.strokePath (path, juce::PathStrokeType (2.0f));

        for (auto p : lane)
        {
            const float x = timeToX (p[ids::time]), y = valueToY (p[ids::value]);
            g.setColour (juce::Colours::white);
            g.fillEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f);
            g.setColour (Colours::accent);
            g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 2.0f);
        }
        if (curve.lfoShape > 0)
        {
            g.setColour (Colours::accent);
            g.setFont (Fonts::bold (11.0f));
            g.drawText ("LFO", getLocalBounds().removeFromTop (ruler).removeFromRight (60), juce::Justification::centred);
        }
    }

    if (ctx.engine.isSongMode())
    {
        g.setColour (Colours::green);
        g.fillRect (timeToX (ctx.engine.getPlayPosition()), 0.0f, 2.0f, (float) getHeight());
    }
}

void AutomationEditor::updatePlayhead()
{
    const int x = ctx.engine.isSongMode() ? (int) timeToX (ctx.engine.getPlayPosition()) : -1000;
    if (x == lastPlayheadX)
        return;
    repaint (lastPlayheadX - 4, 0, 10, getHeight());
    repaint (x - 4, 0, 10, getHeight());
    lastPlayheadX = x;
}

void AutomationEditor::mouseDown (const juce::MouseEvent& e)
{
    auto lane = view.getLane();
    if (! lane.isValid())
        return;

    ctx.project.beginTransaction();
    auto point = pointAt (e.position);

    if (e.mods.isPopupMenu())
    {
        if (! point.isValid())
            return;
        // Menú del punto: borrarlo o elegir la forma del tramo hasta el siguiente punto
        juce::PopupMenu menu;
        menu.addItem (1, txt ("Borrar este punto"), lane.getNumChildren() > 1);
        menu.addSectionHeader (txt ("Forma hasta el siguiente punto"));
        const int current = point.getProperty (ids::shape, 0);
        const char* names[] = { "Recta", "Suave (curva en S)", "Escalón (salta de golpe)", "Rápida (cambia al principio)", "Lenta (cambia al final)" };
        for (int i = 0; i < 5; ++i)
            menu.addItem (10 + i, txt (names[i]), true, i == current);
        juce::Component::SafePointer<AutomationEditor> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options(), [safe, lane, point] (int r) mutable
        {
            if (safe == nullptr || r <= 0)
                return;
            auto& project = safe->ctx.project;
            project.beginTransaction();
            if (r == 1 && lane.getNumChildren() > 1)
                lane.removeChild (point, project.um());
            else if (r >= 10 && r < 15)
            {
                if (r == 10) point.removeProperty (ids::shape, project.um());
                else         point.setProperty (ids::shape, r - 10, project.um());
            }
            safe->repaint();
        });
        return;
    }

    if (! point.isValid())
    {
        point = juce::ValueTree (ids::POINT);
        point.setProperty (ids::time, std::round (xToTime (e.position.x)), nullptr);
        point.setProperty (ids::value, yToValue (e.position.y), nullptr);
        lane.appendChild (point, ctx.project.um());
    }
    dragPoint = point;
}

void AutomationEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragPoint.isValid())
        return;
    dragPoint.setProperty (ids::time, std::round (xToTime (e.position.x)), ctx.project.um());
    dragPoint.setProperty (ids::value, yToValue (e.position.y), ctx.project.um());
}

void AutomationEditor::mouseUp (const juce::MouseEvent&)
{
    dragPoint = {};
}

// ============================================================================
//  AutomationView
// ============================================================================
AutomationView::AutomationView (AppContext& c)
    : ctx (c), helpButton (txt (help::automationTitle), txt (help::automationText)), editor (c, *this)
{
    addAndMakeVisible (helpButton);

    addAndMakeVisible (laneBox);
    laneBox.setTooltip (txt ("La automatización que estás editando."));
    laneBox.setTextWhenNothingSelected (txt ("(todavía no hay ninguna)"));
    laneBox.setTextWhenNoChoicesAvailable (txt ("(todavía no hay ninguna)"));
    laneBox.onChange = [this]
    {
        auto lane = ctx.project.automation().getChild (laneBox.getSelectedId() - 1);
        if (lane.isValid())
            ctx.project.getState().setProperty (ids::selectedLane, lane[ids::uid], nullptr);
    };
    makeNonFocusing (laneBox);

    addAndMakeVisible (newButton);
    newButton.setButtonText (txt ("+ Nueva"));
    newButton.setTooltip (txt ("Crear una automatización nueva: elige qué control quieres mover."));
    newButton.onClick = [this] { showNewLaneMenu(); };
    makeNonFocusing (newButton);

    addAndMakeVisible (lfoButton);
    lfoButton.setButtonText ("LFO");
    lfoButton.setTooltip (txt ("LFO: el control sube y baja solo, a ritmo (como una ola). Elige la forma, la velocidad y cuánto se mueve."));
    lfoButton.onClick = [this] { showLfoPanel(); };
    makeNonFocusing (lfoButton);

    addAndMakeVisible (deleteButton);
    deleteButton.setButtonText ("Eliminar");
    deleteButton.setTooltip (txt ("Elimina la automatización seleccionada."));
    deleteButton.onClick = [this]
    {
        auto lane = getLane();
        if (lane.isValid())
        {
            ctx.project.beginTransaction();
            // También sus bloques de la Playlist
            auto playlist = ctx.project.playlist();
            for (int i = playlist.getNumChildren(); --i >= 0;)
                if (playlist.getChild (i)[ids::kind].toString() == "automation" && (int) playlist.getChild (i)[ids::ref] == (int) lane[ids::uid])
                    playlist.removeChild (i, ctx.project.um());
            ctx.project.automation().removeChild (lane, ctx.project.um());
        }
    };
    makeNonFocusing (deleteButton);

    addAndMakeVisible (infoLabel);
    infoLabel.setColour (juce::Label::textColourId, Colours::textDim);
    infoLabel.setText (txt ("La automatización solo actúa en modo CANCIÓN."), juce::dontSendNotification);

    addAndMakeVisible (editor);
    ctx.project.addChangeListener (this);
    refresh();
    startTimerHz (20);
}

AutomationView::~AutomationView()
{
    ctx.project.removeChangeListener (this);
}

juce::ValueTree AutomationView::getLane()
{
    auto lanes = ctx.project.automation();
    auto lane = lanes.getChildWithProperty (ids::uid, ctx.project.getState()[ids::selectedLane]);
    return lane.isValid() ? lane : lanes.getChild (0);
}

void AutomationView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

void AutomationView::refresh()
{
    laneBox.clear (juce::dontSendNotification);
    int i = 1;
    for (auto lane : ctx.project.automation())
        laneBox.addItem (lane[ids::name].toString(), i++);
    laneBox.setSelectedId (ctx.project.automation().indexOf (getLane()) + 1, juce::dontSendNotification);
    deleteButton.setEnabled (getLane().isValid());
    editor.repaint();
}

void AutomationView::timerCallback()
{
    if (isShowing())
        editor.updatePlayhead();
}

void AutomationView::showNewLaneMenu()
{
    using P = AutomationTarget::Param;
    juce::PopupMenu menu;
    std::vector<AutomationTarget> targets;

    auto add = [&] (juce::PopupMenu& m, AutomationTarget::Kind kind, int index, P param)
    {
        AutomationTarget t;
        t.kind = kind;
        t.index = index;
        t.param = param;
        targets.push_back (t);
        m.addItem ((int) targets.size(), AutomationTarget::paramName (param));
    };

    menu.addSectionHeader (txt ("Canción"));
    add (menu, AutomationTarget::Kind::project, 0, P::bpm);
    menu.addSectionHeader (txt ("Mezclador"));
    for (int track = 0; track < numMixerTracks; ++track)
    {
        juce::PopupMenu sub;
        for (auto p : { P::volume, P::pan, P::reverbMix, P::delayMix, P::eqLow, P::eqMid, P::eqHigh,
                        P::trackFilter, P::distortion, P::chorusMix, P::sendLevel })
            add (sub, AutomationTarget::Kind::mixer, track, p);
        // Ruedas del patcher de efectos (si la pista lo tiene)
        if (auto pt = ctx.project.getMixerTrack (track).getChildWithName (ids::PATCH); pt.isValid())
            for (int m = 0; m < 8; ++m)
            {
                const auto name = pt[juce::Identifier ("macroName" + juce::String (m + 1))].toString();
                AutomationTarget t;
                t.kind = AutomationTarget::Kind::mixer;
                t.index = track;
                t.param = (P) ((int) P::macro1 + m);
                targets.push_back (t);
                sub.addItem ((int) targets.size(), txt ("Patcher: ") + (name.isNotEmpty() ? name : "Rueda " + juce::String (m + 1)));
            }
        const auto name = track == 0 ? juce::String ("Master")
                                     : "Pista " + juce::String (track) + " (" + ctx.project.getMixerTrack (track)[ids::name].toString() + ")";
        menu.addSubMenu (name, sub);
    }

    menu.addSectionHeader ("Canales");
    for (auto ch : ctx.project.channels())
    {
        juce::PopupMenu sub;
        add (sub, AutomationTarget::Kind::channel, ch[ids::uid], P::volume);
        add (sub, AutomationTarget::Kind::channel, ch[ids::uid], P::pan);
        const auto type = ch[ids::type].toString();
        if (type == "synth")
            for (auto p : { P::cutoff, P::resonance, P::lfoRate, P::lfoAmount })
                add (sub, AutomationTarget::Kind::channel, ch[ids::uid], p);
        else if (type == "808")
            add (sub, AutomationTarget::Kind::channel, ch[ids::uid], P::drive);
        else if (type == "sampler")
            add (sub, AutomationTarget::Kind::channel, ch[ids::uid], P::sampleTune);
        else if (type == "patcher")
        {
            const auto pt = ch.getChildWithName (ids::PATCH);
            for (int m = 0; m < 8; ++m)
            {
                const auto name = pt[juce::Identifier ("macroName" + juce::String (m + 1))].toString();
                AutomationTarget t;
                t.kind = AutomationTarget::Kind::channel;
                t.index = ch[ids::uid];
                t.param = (P) ((int) P::macro1 + m);
                targets.push_back (t);
                sub.addItem ((int) targets.size(), name.isNotEmpty() ? name : "Rueda " + juce::String (m + 1));
            }
        }
        menu.addSubMenu (ch[ids::name].toString(), sub);
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&newButton), [this, targets] (int result)
    {
        if (result > 0 && result <= (int) targets.size())
        {
            ctx.project.beginTransaction();
            ctx.project.addAutomationLane (targets[(size_t) result - 1]);
        }
    });
}

void AutomationView::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds(), headerArea, txt ("Automatización"));
}

void AutomationView::resized()
{
    auto area = getLocalBounds();
    headerArea = area.removeFromTop (42);
    auto h = headerArea.reduced (8, 7);
    helpButton.setBounds (h.removeFromLeft (26));
    h.removeFromLeft (150);
    laneBox.setBounds (h.removeFromLeft (300)); h.removeFromLeft (8);
    newButton.setBounds (h.removeFromLeft (90)); h.removeFromLeft (6);
    deleteButton.setBounds (h.removeFromLeft (90)); h.removeFromLeft (6);
    lfoButton.setBounds (h.removeFromLeft (70)); h.removeFromLeft (12);
    infoLabel.setBounds (h);
    editor.setBounds (area.reduced (8));
}

// ----------------------------------------------------------------------------
//  LFO de la automatización
// ----------------------------------------------------------------------------
namespace
{
    class LfoPanel : public juce::Component
    {
    public:
        LfoPanel (AppContext& c, juce::ValueTree l) : ctx (c), lane (l)
        {
            addAndMakeVisible (shapeBox);
            const char* shapes[] = { "Apagado", "Seno (ola suave)", "Triángulo", "Sierra (sube y cae)", "Cuadrada (salta)" };
            for (int i = 0; i < 5; ++i)
                shapeBox.addItem (txt (shapes[i]), i + 1);
            shapeBox.setSelectedId ((int) lane.getProperty (ids::lfoShape, 0) + 1, juce::dontSendNotification);
            shapeBox.onChange = [this] { set (ids::lfoShape, shapeBox.getSelectedId() - 1); };

            addAndMakeVisible (rateBox);
            const std::pair<int, const char*> rates[] = { { 1, "1/16 (muy rápido)" }, { 2, "1/8" }, { 4, "1 tiempo" }, { 8, "2 tiempos" },
                                                          { 16, "1 compás" }, { 32, "2 compases" }, { 64, "4 compases" }, { 128, "8 compases" } };
            const int current = juce::roundToInt ((double) lane.getProperty (ids::lfoSteps, 16.0));
            for (auto& [steps, name] : rates)
                rateBox.addItem (txt ("Una vuelta cada ") + txt (name), steps);
            rateBox.setSelectedId (current, juce::dontSendNotification);
            if (rateBox.getSelectedId() == 0) rateBox.setSelectedId (16, juce::dontSendNotification);
            rateBox.onChange = [this] { set (ids::lfoSteps, rateBox.getSelectedId()); };

            addAndMakeVisible (depth);
            depth.setSliderStyle (juce::Slider::LinearHorizontal);
            depth.setRange (0.0, 0.5, 0.01);
            depth.setValue ((double) lane.getProperty (ids::lfoDepth, 0.25), juce::dontSendNotification);
            depth.setTextValueSuffix ("");
            depth.textFromValueFunction = [] (double v) { return juce::String ((int) (v * 200.0)) + "%"; };
            depth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 50, 20);
            depth.updateText();
            depth.onDragStart = [this] { ctx.project.beginTransaction(); };
            depth.onValueChange = [this] { lane.setProperty (ids::lfoDepth, depth.getValue(), ctx.project.um()); };
            for (auto* c2 : { (juce::Component*) &shapeBox, (juce::Component*) &rateBox, (juce::Component*) &depth })
                makeNonFocusing (*c2);
            setSize (340, 170);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (Colours::panel);
            g.setColour (Colours::text);
            g.setFont (Fonts::bold (14.0f));
            g.drawText ("LFO", 12, 6, 200, 18, juce::Justification::centredLeft);
            g.setColour (Colours::textDim);
            g.setFont (Fonts::regular (11.0f));
            g.drawText (txt ("Cuánto se mueve"), 12, 122, 200, 14, juce::Justification::centredLeft);
            g.drawFittedText (txt ("Se suma a tu curva (sin puntos, oscila alrededor del centro)."), 12, 24, getWidth() - 24, 14,
                              juce::Justification::centredLeft, 1);
        }

        void resized() override
        {
            shapeBox.setBounds (12, 44, getWidth() - 24, 26);
            rateBox.setBounds (12, 78, getWidth() - 24, 26);
            depth.setBounds (12, 136, getWidth() - 24, 24);
        }

    private:
        void set (const juce::Identifier& id, int value)
        {
            ctx.project.beginTransaction();
            lane.setProperty (id, value, ctx.project.um());
        }
        AppContext& ctx;
        juce::ValueTree lane;
        juce::ComboBox shapeBox, rateBox;
        juce::Slider depth;
    };
}

void AutomationView::showLfoPanel()
{
    auto lane = getLane();
    if (! lane.isValid())
        return;
    auto panel = std::make_unique<LfoPanel> (ctx, lane);
    auto* top = getTopLevelComponent();
    juce::CallOutBox::launchAsynchronously (std::move (panel), top->getLocalArea (this, lfoButton.getBounds()), top);
}
}
