#include "PatcherEditor.h"
#include "model/Patch.h"
#include <map>
#include <set>

namespace studoo
{
using namespace patch;

namespace
{
    constexpr float nodeW = 156.0f, headerH = 26.0f, rowH = 18.0f, footH = 22.0f;
    const juce::Colour controlColour { 0xffffd54f };

    juce::Colour portColour (PortType t)
    {
        switch (t)
        {
            case PortType::audio:   return Colours::teal;
            case PortType::midi:    return Colours::purple;
            case PortType::control: return controlColour;
            default: break;
        }
        return Colours::textDim;
    }

    juce::Colour categoryColour (Category c)
    {
        switch (c)
        {
            case Category::io:      return juce::Colour (0xff8d95a0);
            case Category::notes:   return Colours::purple;
            case Category::sound:   return Colours::blue;
            case Category::effect:  return Colours::accent;
            case Category::mix:     return Colours::green;
            case Category::control: return controlColour;
        }
        return Colours::textDim;
    }

    juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

    const KindDef* defOf (const juce::ValueTree& node) { return kindDef (kindIndex (node[ids::kind].toString())); }

    juce::Rectangle<float> boundsOf (const juce::ValueTree& node, const KindDef& d)
    {
        const int rows = juce::jmax (1, d.numInputs(), d.numOutputs());
        return { (float) node[ids::px], (float) node[ids::py], nodeW, headerH + rows * rowH + footH + 6.0f };
    }
    juce::Point<float> inPos (juce::Rectangle<float> r, int i)  { return { r.getX(), r.getY() + headerH + rowH * 0.5f + 4.0f + i * rowH }; }
    juce::Point<float> outPos (juce::Rectangle<float> r, int i) { return { r.getRight(), r.getY() + headerH + rowH * 0.5f + 4.0f + i * rowH }; }
    juce::Point<float> modPos (juce::Rectangle<float> r)        { return { r.getCentreX(), r.getBottom() }; }

    juce::String inputLabel (const KindDef& d, int i)
    {
        if (i < d.audioIns)
        {
            if (d.audioIns == 2) return i == 0 ? "A" : "B";
            if (d.audioIns > 2)  return juce::String (i + 1);
            return U ("Sonido");
        }
        return "Notas";
    }
    juce::String outputLabel (const KindDef& d, int i)
    {
        switch (outputType (d, i))
        {
            case PortType::audio:   return "Sonido";
            case PortType::midi:    return "Notas";
            case PortType::control: return "Control";
            default: break;
        }
        return {};
    }

    juce::Path cablePath (juce::Point<float> a, juce::Point<float> b, bool toTop)
    {
        juce::Path p;
        p.startNewSubPath (a);
        const float dx = juce::jmax (40.0f, std::abs (b.x - a.x) * 0.5f);
        if (toTop)
        {
            const float dy = juce::jmax (40.0f, std::abs (b.y - a.y) * 0.5f);
            p.cubicTo (a.translated (dx, 0.0f), b.translated (0.0f, dy), b);
        }
        else
            p.cubicTo (a.translated (dx, 0.0f), b.translated (-dx, 0.0f), b);
        return p;
    }
}

// ============================================================================
//  Pizarra: las cajas y los cables
// ============================================================================
class PatcherEditor::Canvas : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Canvas (PatcherEditor& e) : ed (e)
    {
        setWantsKeyboardFocus (true);
        enableLongPressMenu (*this);
    }

    void resized() override
    {
        if (! fitted && getWidth() > 200)
        {
            fitted = true;
            fitAll();
        }
    }
    bool fitted = false;

    juce::Point<float> toWorld (juce::Point<float> s) const  { return s / zoom + origin; }
    juce::Point<float> toScreen (juce::Point<float> w) const { return (w - origin) * zoom; }

    void fitAll()
    {
        juce::Rectangle<float> all;
        bool any = false;
        for (auto n : ed.patch)
            if (auto* d = n.hasType (ids::PNODE) ? defOf (n) : nullptr)
            {
                all = any ? all.getUnion (boundsOf (n, *d)) : boundsOf (n, *d);
                any = true;
            }
        if (! any || getWidth() <= 0)
        {
            origin = {};
            zoom = 1.0f;
            repaint();
            return;
        }
        all = all.expanded (40.0f);
        // Que se pueda leer: si no cabe todo, se ve desde la izquierda y te mueves arrastrando
        zoom = juce::jlimit (0.8f, 1.2f, juce::jmin (getWidth() / all.getWidth(), getHeight() / all.getHeight()));
        origin = all.getCentre() - juce::Point<float> (getWidth() * 0.5f, getHeight() * 0.5f) / zoom;
        origin.x = juce::jmin (origin.x, all.getX());
        origin.y = juce::jmin (origin.y, all.getY());
        repaint();
    }

    // --- Lo que hay bajo el ratón --------------------------------------------------------
    struct Hit
    {
        enum class What { none, node, input, output, mod, cable } what = What::none;
        juce::ValueTree node, cable;
        int port = 0;
    };

    Hit find (juce::Point<float> w) const
    {
        Hit h;
        const float r = 9.0f / juce::jmax (0.5f, zoom);
        // Primero los puntos de conexión (las cajas de arriba ganan)
        for (int i = ed.patch.getNumChildren(); --i >= 0;)
        {
            auto n = ed.patch.getChild (i);
            const auto* d = n.hasType (ids::PNODE) ? defOf (n) : nullptr;
            if (d == nullptr) continue;
            const auto b = boundsOf (n, *d);
            for (int p = 0; p < d->numOutputs(); ++p)
                if (outPos (b, p).getDistanceFrom (w) <= r) { h.what = Hit::What::output; h.node = n; h.port = p; return h; }
            for (int p = 0; p < d->numInputs(); ++p)
                if (inPos (b, p).getDistanceFrom (w) <= r) { h.what = Hit::What::input; h.node = n; h.port = p; return h; }
            if (! d->params.empty() && modPos (b).getDistanceFrom (w) <= r) { h.what = Hit::What::mod; h.node = n; return h; }
        }
        for (int i = ed.patch.getNumChildren(); --i >= 0;)
        {
            auto n = ed.patch.getChild (i);
            const auto* d = n.hasType (ids::PNODE) ? defOf (n) : nullptr;
            if (d != nullptr && boundsOf (n, *d).contains (w)) { h.what = Hit::What::node; h.node = n; return h; }
        }
        // Cables
        for (auto c : ed.patch)
            if (c.hasType (ids::CABLE))
            {
                juce::Point<float> a, b;
                bool top = false;
                if (! cableEnds (c, a, b, top)) continue;
                juce::Point<float> nearest;
                cablePath (a, b, top).getNearestPoint (w, nearest);
                if (nearest.getDistanceFrom (w) <= 6.0f / zoom) { h.what = Hit::What::cable; h.cable = c; return h; }
            }
        return h;
    }

    bool cableEnds (const juce::ValueTree& c, juce::Point<float>& a, juce::Point<float>& b, bool& toTop) const
    {
        auto s = findNode (ed.patch, c[ids::src]), d = findNode (ed.patch, c[ids::dst]);
        const auto* sd = defOf (s);
        const auto* dd = defOf (d);
        if (sd == nullptr || dd == nullptr) return false;
        a = outPos (boundsOf (s, *sd), c[ids::srcPort]);
        const int dp = c[ids::dstPort];
        toTop = dp >= modBase;
        b = toTop ? modPos (boundsOf (d, *dd)) : inPos (boundsOf (d, *dd), dp);
        return true;
    }

    // --- Dibujo ----------------------------------------------------------------------------
    void paint (juce::Graphics& g) override
    {
        g.fillAll (Colours::panelDark);

        // Puntitos de la pizarra
        {
            const float step = 24.0f * zoom;
            if (step > 6.0f)
            {
                g.setColour (Colours::outline.withAlpha (0.7f));
                const float ox = std::fmod (-origin.x * zoom, step), oy = std::fmod (-origin.y * zoom, step);
                for (float x = ox; x < getWidth(); x += step)
                    for (float y = oy; y < getHeight(); y += step)
                        g.fillRect (x, y, 1.5f, 1.5f);
            }
        }

        if (ed.patch.getNumChildren() == 0)
        {
            g.setColour (Colours::textDim);
            g.setFont (Fonts::regular (15.0f));
            g.drawText (U ("La pizarra está vacía. Pulsa \"Añadir caja\" o haz doble clic aquí."), getLocalBounds(), juce::Justification::centred);
        }

        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::translation (-origin.x, -origin.y).scaled (zoom));

        // Cables
        for (auto c : ed.patch)
            if (c.hasType (ids::CABLE))
            {
                juce::Point<float> a, b;
                bool top = false;
                if (! cableEnds (c, a, b, top)) continue;
                auto s = findNode (ed.patch, c[ids::src]);
                const auto type = outputType (*defOf (s), c[ids::srcPort]);
                const bool sel = c == ed.selectedCable;
                const bool linked = ed.selectedNode != 0 && ((int) c[ids::src] == ed.selectedNode || (int) c[ids::dst] == ed.selectedNode);
                auto colour = portColour (type);
                if (! sel && ed.selectedNode != 0 && ! linked) colour = colour.withAlpha (0.45f);
                const auto path = cablePath (a, b, top);
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.strokePath (path, juce::PathStrokeType (sel ? 6.0f : 4.5f));
                g.setColour (sel ? colour.brighter (0.4f) : colour);
                g.strokePath (path, juce::PathStrokeType (sel ? 3.5f : 2.2f));

                // Cables de control: qué rueda mueven y cuánto
                if (top)
                {
                    auto d = findNode (ed.patch, c[ids::dst]);
                    const int param = (int) c[ids::dstPort] - modBase;
                    if (const auto* dd = defOf (d); dd != nullptr && param < (int) dd->params.size())
                    {
                        const float amount = c[ids::amount];
                        const auto text = U (dd->params[(size_t) param].name) + " " + (amount >= 0 ? "+" : "")
                                          + juce::String ((int) std::round (amount * 100.0f)) + "%";
                        g.setFont (Fonts::bold (10.5f));
                        // Las etiquetas de los cables que llegan a la misma caja, una debajo de otra
                        int k = 0;
                        for (auto other : ed.patch)
                        {
                            if (other == c) break;
                            if (other.hasType (ids::CABLE) && (int) other[ids::dst] == (int) c[ids::dst] && (int) other[ids::dstPort] >= modBase) ++k;
                        }
                        const auto box = juce::Rectangle<float> (b.x + 10.0f, b.y + 6.0f + k * 17.0f,
                                                                 juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 10.0f, 16.0f);
                        g.setColour (Colours::panelDark.withAlpha (0.85f));
                        g.fillRoundedRectangle (box, 4.0f);
                        g.setColour (controlColour);
                        g.drawText (text, box, juce::Justification::centred);
                    }
                }
                else if (type == PortType::audio && std::abs ((float) c[ids::amount] - 1.0f) > 0.01f)
                {
                    const auto at = path.getPointAlongPath (path.getLength() * 0.5f);
                    g.setFont (Fonts::regular (10.0f));
                    g.setColour (Colours::teal);
                    g.drawText (juce::String ((int) std::round ((float) c[ids::amount] * 100.0f)) + "%",
                                juce::Rectangle<float> (at.x - 20.0f, at.y - 16.0f, 40.0f, 12.0f), juce::Justification::centred);
                }
            }

        // Cable que estás arrastrando
        if (mode == Mode::cable)
        {
            auto s = findNode (ed.patch, cableSrc);
            if (const auto* sd = defOf (s))
            {
                const auto a = outPos (boundsOf (s, *sd), cablePort);
                g.setColour (portColour (cableType).withAlpha (0.9f));
                g.strokePath (cablePath (a, cableEnd, false), juce::PathStrokeType (2.5f));
            }
        }

        // Cajas
        for (auto n : ed.patch)
            if (n.hasType (ids::PNODE))
                if (const auto* d = defOf (n))
                    paintNode (g, n, *d);
    }

    void paintNode (juce::Graphics& g, const juce::ValueTree& n, const KindDef& d)
    {
        const auto b = boundsOf (n, d);
        const int nid = n[ids::nid];
        const bool sel = nid == ed.selectedNode;
        const auto colour = categoryColour (d.category);

        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (b.translated (0.0f, 3.0f), 8.0f);
        g.setColour (Colours::panelLight);
        g.fillRoundedRectangle (b, 8.0f);
        {
            juce::Path head;
            head.addRoundedRectangle (b.getX(), b.getY(), b.getWidth(), headerH, 8.0f, 8.0f, true, true, false, false);
            g.setColour (colour.withAlpha (0.85f));
            g.fillPath (head);
        }
        g.setColour (sel ? Colours::text : Colours::outline);
        g.drawRoundedRectangle (b, 8.0f, sel ? 2.0f : 1.0f);

        g.setColour (juce::Colour (0xff111317));
        g.setFont (Fonts::bold (12.5f));
        g.drawText (U (d.name), b.withHeight (headerH).reduced (10.0f, 0.0f), juce::Justification::centredLeft, true);

        // Entradas (izquierda) y salidas (derecha)
        g.setFont (Fonts::regular (10.5f));
        for (int p = 0; p < d.numInputs(); ++p)
        {
            const auto pos = inPos (b, p);
            const auto type = inputType (d, p);
            g.setColour (portColour (type));
            g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (pos));
            g.setColour (Colours::panelDark);
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (pos));
            g.setColour (Colours::textDim);
            g.drawText (inputLabel (d, p), juce::Rectangle<float> (pos.x + 10.0f, pos.y - 8.0f, 70.0f, 16.0f), juce::Justification::centredLeft);
        }
        for (int p = 0; p < d.numOutputs(); ++p)
        {
            const auto pos = outPos (b, p);
            g.setColour (portColour (outputType (d, p)));
            g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (pos));
            g.setColour (Colours::textDim);
            g.drawText (outputLabel (d, p), juce::Rectangle<float> (pos.x - 80.0f, pos.y - 8.0f, 70.0f, 16.0f), juce::Justification::centredRight);
        }
        // Entrada de control (rombo amarillo abajo)
        if (! d.params.empty())
        {
            const auto m = modPos (b);
            juce::Path diamond;
            diamond.addQuadrilateral (m.x, m.y - 6.0f, m.x + 6.0f, m.y, m.x, m.y + 6.0f, m.x - 6.0f, m.y);
            g.setColour (controlColour);
            g.fillPath (diamond);
            g.setColour (juce::Colour (0xff111317));
            g.strokePath (diamond, juce::PathStrokeType (1.0f));
        }

        // Resumen: el valor de sus ruedas principales
        g.setColour (Colours::text.withAlpha (0.8f));
        g.setFont (Fonts::regular (10.5f));
        g.drawText (summary (n, d), juce::Rectangle<float> (b.getX() + 8.0f, b.getBottom() - footH - 4.0f, b.getWidth() - 16.0f, footH),
                    juce::Justification::centredLeft, true);
    }

    juce::String summary (const juce::ValueTree& n, const KindDef& d) const
    {
        const juce::String id = d.id;
        if (id == "macro")
        {
            const int m = juce::jlimit (0, numMacros - 1, (int) n[paramId (0)]);
            const auto name = ed.patch[macroNameId (m)].toString();
            return name.isNotEmpty() ? name : "Rueda " + juce::String (m + 1);
        }
        if (id == "lfo" && (int) n[paramId (2)] > 0)
            return formatParam (d.params[0], (float) n[paramId (0)]) + "  " + formatParam (d.params[2], (float) n[paramId (2)]);
        if (id == "notes")   return U ("Lo que tocas");
        if (id == "audioIn") return U ("El sonido de la pista");
        if (id == "steps")
        {
            juce::String s;
            for (int i = 0; i < 8; ++i) s << juce::String::charToString ((juce::juce_wchar) ((float) n[paramId (i)] > 0.5f ? 0x25A0 : 0x25A1));
            return s;
        }
        juce::String s;
        for (size_t i = 0; i < d.params.size() && i < 2; ++i)
        {
            if (i > 0) s << "  ";
            s << formatParam (d.params[i], (float) n.getProperty (paramId ((int) i), d.params[i].def));
        }
        return s;
    }

    // --- Ratón -----------------------------------------------------------------------------
    void mouseDown (const juce::MouseEvent& e) override
    {
        grabKeyboardFocus();
        const auto w = toWorld (e.position);
        const auto hit = find (w);

        if (e.mods.isPopupMenu())
        {
            if (hit.what == Hit::What::cable)       { ed.select (0, hit.cable); showCableMenu (hit.cable); }
            else if (hit.node.isValid())            { ed.select (hit.node[ids::nid]); showNodeMenu (hit.node); }
            else                                    ed.showAddMenu (w, this);
            return;
        }

        switch (hit.what)
        {
            case Hit::What::output:
                startCable (hit.node[ids::nid], hit.port, w);
                return;
            case Hit::What::input:
            {
                // Coger un cable que ya llega aquí: se suelta de esta entrada y lo llevas a otra
                const int nid = hit.node[ids::nid];
                for (int i = ed.patch.getNumChildren(); --i >= 0;)
                {
                    auto c = ed.patch.getChild (i);
                    if (c.hasType (ids::CABLE) && (int) c[ids::dst] == nid && (int) c[ids::dstPort] == hit.port)
                    {
                        const int src = c[ids::src], port = c[ids::srcPort];
                        ed.ctx.project.beginTransaction();
                        ed.patch.removeChild (c, ed.ctx.project.um());
                        startCable (src, port, w, false);
                        return;
                    }
                }
                ed.select (nid);
                return;
            }
            case Hit::What::mod:
            case Hit::What::node:
                ed.select (hit.node[ids::nid]);
                mode = Mode::node;
                dragNode = hit.node[ids::nid];
                grab = w - juce::Point<float> ((float) hit.node[ids::px], (float) hit.node[ids::py]);
                moved = false;
                return;
            case Hit::What::cable:
                ed.select (0, hit.cable);
                return;
            case Hit::What::none:
                break;
        }
        ed.select (0);
        mode = Mode::pan;
        panStart = e.position;
        originStart = origin;
    }

    void startCable (int src, int port, juce::Point<float> w, bool newTransaction = true)
    {
        auto s = findNode (ed.patch, src);
        if (const auto* d = defOf (s))
        {
            if (newTransaction) ed.ctx.project.beginTransaction();
            mode = Mode::cable;
            cableSrc = src;
            cablePort = port;
            cableType = outputType (*d, port);
            cableEnd = w;
            repaint();
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto w = toWorld (e.position);
        if (mode == Mode::pan)
        {
            origin = originStart - (e.position - panStart) / zoom;
            repaint();
        }
        else if (mode == Mode::node)
        {
            auto n = findNode (ed.patch, dragNode);
            if (! n.isValid()) return;
            if (! moved) { ed.ctx.project.beginTransaction(); moved = true; }
            auto pos = w - grab;
            if (! e.mods.isShiftDown())   // se pega a la rejilla (Mayús = libre)
                pos = { std::round (pos.x / 12.0f) * 12.0f, std::round (pos.y / 12.0f) * 12.0f };
            n.setProperty (ids::px, juce::jlimit (-5000.0f, 5000.0f, pos.x), ed.ctx.project.um());
            n.setProperty (ids::py, juce::jlimit (-5000.0f, 5000.0f, pos.y), ed.ctx.project.um());
        }
        else if (mode == Mode::cable)
        {
            cableEnd = w;
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (mode == Mode::cable)
        {
            mode = Mode::none;
            finishCable (toWorld (e.position), e);
            repaint();
        }
        mode = Mode::none;
    }

    void finishCable (juce::Point<float> w, const juce::MouseEvent& e)
    {
        const auto hit = find (w);
        if (! hit.node.isValid())
            return;   // soltado en la nada: no se une
        const int dst = hit.node[ids::nid];
        const auto* dd = defOf (hit.node);
        if (dd == nullptr || dst == cableSrc) return;

        if (cableType == PortType::control)
        {
            // ¿Qué rueda mueve? (menú con las ruedas de esa caja)
            if (dd->params.empty())
            {
                ed.setStatus (U ("Esa caja no tiene ruedas que mover."), true);
                return;
            }
            juce::PopupMenu m;
            m.addSectionHeader (U ("¿Qué rueda de \"") + U (dd->name) + U ("\" quieres mover?"));
            for (size_t p = 0; p < dd->params.size(); ++p)
                m.addItem ((int) p + 1, U (dd->params[p].name));
            const int src = cableSrc, port = cablePort;
            juce::Component::SafePointer<Canvas> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (juce::Rectangle<int> (1, 1).withPosition (e.getScreenPosition())),
                             [safe, src, port, dst] (int r)
            {
                if (safe != nullptr && r > 0)
                    safe->tryConnect (src, port, dst, modBase + r - 1);
            });
            return;
        }

        int port = -1;
        if (hit.what == Hit::What::input && inputType (*dd, hit.port) == cableType)
            port = hit.port;
        else
        {
            // Soltado encima de la caja: la primera entrada que encaje (mejor si está libre)
            for (int p = 0; p < dd->numInputs() && port < 0; ++p)
                if (inputType (*dd, p) == cableType)
                {
                    bool busy = false;
                    for (auto c : ed.patch)
                        busy = busy || (c.hasType (ids::CABLE) && (int) c[ids::dst] == dst && (int) c[ids::dstPort] == p);
                    if (! busy) port = p;
                }
            for (int p = 0; p < dd->numInputs() && port < 0; ++p)
                if (inputType (*dd, p) == cableType) port = p;
        }
        if (port < 0)
        {
            ed.setStatus (cableType == PortType::midi
                              ? U ("Los cables de notas (morados) van a los instrumentos y a las cajas de notas.")
                              : U ("Esa caja no tiene entrada de sonido. Los cables de sonido (turquesa) van a efectos, mezcladores y a la Salida."), true);
            return;
        }
        tryConnect (cableSrc, cablePort, dst, port);
    }

    void tryConnect (int src, int srcPort, int dst, int dstPort)
    {
        if (wouldCreateCycle (ed.patch, src, dst))
        {
            ed.setStatus (U ("Así el sonido volvería a la misma caja (un círculo) y no se puede."), true);
            return;
        }
        auto c = connect (ed.patch, src, srcPort, dst, dstPort, ed.ctx.project.um());
        if (c.isValid())
        {
            ed.select (0, c);
            ed.setStatus (U ("Unidas: ") + ed.describeNode (src) + U (" → ") + ed.describeNode (dst));
        }
        else
            ed.setStatus (U ("Ese cable ya existe o no encaja ahí."), true);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto w = toWorld (e.position);
        if (find (w).what == Hit::What::none)
            ed.showAddMenu (w, this);
    }

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const auto before = toWorld (e.position);
        zoom = juce::jlimit (0.35f, 2.0f, zoom * (1.0f + wheel.deltaY * 0.6f));
        origin = before - e.position / zoom;
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const auto hit = find (toWorld (e.position));
        juce::String tip;
        if (hit.what == Hit::What::output)      tip = U ("Arrastra desde aquí hasta otra caja para unirlas con un cable.");
        else if (hit.what == Hit::What::input)  tip = U ("Entrada. Arrastra desde aquí para soltar el cable que llega.");
        else if (hit.what == Hit::What::mod)    tip = U ("Entrada de control: une aquí un LFO, una envolvente o una rueda de la superficie para mover una rueda de esta caja.");
        else if (hit.what == Hit::What::node)   tip = U (defOf (hit.node)->help);
        else if (hit.what == Hit::What::cable)  tip = U ("Cable. Clic para elegirlo; clic derecho para cambiar cuánto pasa o quitarlo.");
        if (tip != getTooltip()) setTooltip (tip);
        setMouseCursor (hit.what == Hit::What::output || hit.what == Hit::What::input ? juce::MouseCursor::CrosshairCursor
                        : hit.what == Hit::What::node ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void showNodeMenu (juce::ValueTree n)
    {
        juce::PopupMenu m;
        m.addItem (1, U ("Duplicar"));
        m.addItem (2, U ("Quitar sus cables"));
        m.addSeparator();
        m.addItem (3, U ("Borrar caja"));
        const int nid = n[ids::nid];
        juce::Component::SafePointer<Canvas> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, nid] (int r)
        {
            if (safe == nullptr) return;
            auto& editor = safe->ed;
            if (r == 1) editor.duplicateNode (nid);
            else if (r == 2)
            {
                editor.ctx.project.beginTransaction();
                for (int i = editor.patch.getNumChildren(); --i >= 0;)
                {
                    auto c = editor.patch.getChild (i);
                    if (c.hasType (ids::CABLE) && ((int) c[ids::src] == nid || (int) c[ids::dst] == nid))
                        editor.patch.removeChild (i, editor.ctx.project.um());
                }
            }
            else if (r == 3) { editor.select (nid); editor.deleteSelection(); }
        });
    }

    void showCableMenu (juce::ValueTree c)
    {
        auto s = findNode (ed.patch, c[ids::src]);
        const auto type = outputType (*defOf (s), c[ids::srcPort]);
        juce::PopupMenu m;
        if (type == PortType::audio)
        {
            for (int v : { 25, 50, 75, 100, 150 })
                m.addItem (v, U ("Volumen del cable: ") + juce::String (v) + "%", true, std::abs ((float) c[ids::amount] * 100.0f - v) < 1.0f);
            m.addSeparator();
        }
        else if (type == PortType::control)
        {
            for (int v : { -100, -50, -25, 10, 25, 50, 100 })
                m.addItem (1000 + v, U ("Cuánto mueve: ") + (v > 0 ? "+" : "") + juce::String (v) + "%", true,
                           std::abs ((float) c[ids::amount] * 100.0f - v) < 1.0f);
            m.addSeparator();
        }
        m.addItem (1, U ("Quitar cable"));
        juce::Component::SafePointer<Canvas> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options(), [safe, c] (int r) mutable
        {
            if (safe == nullptr || r == 0) return;
            auto& editor = safe->ed;
            editor.ctx.project.beginTransaction();
            if (r == 1) { editor.patch.removeChild (c, editor.ctx.project.um()); editor.select (0); }
            else if (r >= 900)  c.setProperty (ids::amount, (r - 1000) / 100.0f, editor.ctx.project.um());
            else                c.setProperty (ids::amount, r / 100.0f, editor.ctx.project.um());
        });
    }

    PatcherEditor& ed;
    juce::Point<float> origin { -20.0f, -40.0f };
    float zoom = 1.0f;

private:
    enum class Mode { none, pan, node, cable } mode = Mode::none;
    int dragNode = 0;
    bool moved = false;
    juce::Point<float> grab, panStart, originStart;
    int cableSrc = 0, cablePort = 0;
    PortType cableType = PortType::audio;
    juce::Point<float> cableEnd;
};

// ============================================================================
//  Panel de la derecha: las ruedas de la caja elegida
// ============================================================================
class PatcherEditor::Inspector : public juce::Component
{
public:
    explicit Inspector (PatcherEditor& e) : ed (e)
    {
        addAndMakeVisible (viewport);
        viewport.setViewedComponent (&content, false);
        viewport.setScrollBarsShown (true, false);
        rebuild();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Colours::panel);
        g.setColour (Colours::outline);
        g.drawVerticalLine (0, 0.0f, (float) getHeight());
    }

    void resized() override
    {
        viewport.setBounds (getLocalBounds().withTrimmedLeft (1));
        layout();
    }

    void rebuild()
    {
        widgets.clear();
        combos.clear();
        auto addLabel = [this] (const juce::String& text, juce::FontOptions font, juce::Colour colour, int height)
        {
            auto* l = new juce::Label ({}, text);
            l->setFont (font);
            l->setColour (juce::Label::textColourId, colour);
            l->setJustificationType (juce::Justification::topLeft);
            l->setMinimumHorizontalScale (1.0f);
            l->getProperties().set ("h", height);
            widgets.add (l);
            content.addAndMakeVisible (l);
            return l;
        };
        auto textHeight = [] (const juce::String& t) { return 16 * (1 + t.length() / 36) + 6; };

        auto node = findNode (ed.patch, ed.selectedNode);
        const auto* d = defOf (node);
        if (d != nullptr)
        {
            addLabel (U (d->name), Fonts::bold (16.0f), categoryColour (d->category), 26);
            const auto help = U (d->help);
            addLabel (help, Fonts::regular (12.0f), Colours::textDim, textHeight (help));

            for (size_t p = 0; p < d->params.size(); ++p)
            {
                const auto& pd = d->params[p];
                const auto& pid = paramId ((int) p);
                if (pd.style == Style::choice)
                {
                    addLabel (U (pd.name), Fonts::regular (11.5f), Colours::text, 16);
                    auto* box = new juce::ComboBox();
                    box->addItemList (choicesOf (pd), 1);
                    box->setSelectedId ((int) node.getProperty (pid, pd.def) + 1, juce::dontSendNotification);
                    box->getProperties().set ("h", 30);
                    juce::ValueTree n = node;
                    auto* um = ed.ctx.project.um();
                    auto& project = ed.ctx.project;
                    box->onChange = [box, n, pid, um, &project] () mutable
                    {
                        project.beginTransaction();
                        n.setProperty (pid, box->getSelectedId() - 1, um);
                    };
                    makeNonFocusing (*box);
                    widgets.add (box);
                    combos.push_back ({ (int) p, box });
                    content.addAndMakeVisible (box);
                }
            }
            // Ruedas (de 3 en 3)
            for (size_t p = 0; p < d->params.size(); ++p)
            {
                const auto& pd = d->params[p];
                if (pd.style == Style::choice) continue;
                auto* k = new Knob (U (pd.name), U (pd.name));
                const double mid = pd.style == Style::log && pd.min > 0.0f ? std::sqrt ((double) pd.min * pd.max) : 0.0;
                k->bind (node, paramId ((int) p), ed.ctx.project.um(), pd.min, pd.max, pd.def, mid);
                if (pd.style == Style::integer || pd.style == Style::note)
                    k->getSlider().setRange (pd.min, pd.max, 1.0);
                const ParamDef def = pd;
                k->setDisplayFunction ([def] (double v) { return formatParam (def, (float) v); });
                k->getProperties().set ("knob", true);
                widgets.add (k);
                content.addAndMakeVisible (k);
            }

            // Lo que mueve sus ruedas (cables de control que llegan)
            bool header = false;
            for (auto c : ed.patch)
            {
                if (! c.hasType (ids::CABLE) || (int) c[ids::dst] != ed.selectedNode || (int) c[ids::dstPort] < modBase)
                    continue;
                const int param = (int) c[ids::dstPort] - modBase;
                if (param >= (int) d->params.size()) continue;
                if (! header)
                {
                    addLabel (U ("Movida por"), Fonts::bold (12.5f), controlColour, 22);
                    header = true;
                }
                addLabel (ed.describeNode (c[ids::src]) + U (" → ") + U (d->params[(size_t) param].name), Fonts::regular (11.5f), Colours::text, 16);
                addAmount (c, -1.0, 1.0);
            }

            auto* dup = new juce::TextButton (U ("Duplicar"));
            auto* del = new juce::TextButton (U ("Borrar caja"));
            const int nid = ed.selectedNode;
            dup->onClick = [this, nid] { ed.duplicateNode (nid); };
            del->onClick = [this] { ed.deleteSelection(); };
            for (auto* b : { dup, del })
            {
                makeNonFocusing (*b);
                b->getProperties().set ("half", true);
                widgets.add (b);
                content.addAndMakeVisible (b);
            }
        }
        else if (ed.selectedCable.isValid() && ed.selectedCable.getParent() == ed.patch)
        {
            auto c = ed.selectedCable;
            auto s = findNode (ed.patch, c[ids::src]);
            const auto* sd = defOf (s);
            const auto type = sd != nullptr ? outputType (*sd, c[ids::srcPort]) : PortType::none;
            addLabel (type == PortType::control ? U ("Cable de control") : type == PortType::midi ? U ("Cable de notas") : U ("Cable de sonido"),
                      Fonts::bold (16.0f), portColour (type), 26);
            juce::String what = ed.describeNode (c[ids::src]) + U (" → ") + ed.describeNode (c[ids::dst]);
            const int dp = c[ids::dstPort];
            if (dp >= modBase)
                if (const auto* dd = defOf (findNode (ed.patch, c[ids::dst])); dd != nullptr && dp - modBase < (int) dd->params.size())
                    what << " (" << U (dd->params[(size_t) (dp - modBase)].name) << ")";
            addLabel (what, Fonts::regular (12.0f), Colours::text, textHeight (what));
            if (type == PortType::audio)
            {
                addLabel (U ("Volumen del cable"), Fonts::regular (11.5f), Colours::textDim, 16);
                addAmount (c, 0.0, 2.0);
            }
            else if (type == PortType::control)
            {
                const auto t = U ("Cuánto mueve la rueda (negativo = al revés)");
                addLabel (t, Fonts::regular (11.5f), Colours::textDim, textHeight (t));
                addAmount (c, -1.0, 1.0);
            }
            auto* del = new juce::TextButton (U ("Quitar cable"));
            del->onClick = [this] { ed.deleteSelection(); };
            makeNonFocusing (*del);
            widgets.add (del);
            content.addAndMakeVisible (del);
        }
        else
        {
            addLabel (U ("Cómo se usa"), Fonts::bold (16.0f), Colours::accent, 26);
            const auto t = U ("1. Añade cajas (botón \"Añadir caja\", doble clic o clic derecho en la pizarra).\n\n"
                              "2. Arrastra desde un círculo de la derecha (salida) hasta un círculo de la izquierda (entrada).\n"
                              "   · Turquesa = sonido\n   · Morado = notas\n   · Amarillo = control\n\n"
                              "3. Los cables amarillos (LFO, envolvente, ruedas de la superficie...) van al rombo amarillo de debajo "
                              "de una caja: eliges qué rueda mueven.\n\n"
                              "4. Clic en una caja para ver sus ruedas aquí. Supr borra lo elegido. Ctrl+Z deshace.\n\n"
                              "5. Las 8 ruedas de abajo (superficie) se ven en el canal y se pueden automatizar.\n\n"
                              "Arrastra la pizarra para moverte y usa la rueda del ratón para acercar o alejar.");
            addLabel (t, Fonts::regular (12.0f), Colours::textDim, textHeight (t) + 60);
        }
        layout();
    }

    void addAmount (juce::ValueTree cable, double lo, double hi)
    {
        auto* s = new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
        s->setRange (lo, hi, 0.01);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        s->textFromValueFunction = [] (double v) { return juce::String ((int) std::round (v * 100.0)) + "%"; };
        s->valueFromTextFunction = [] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getDoubleValue() / 100.0; };
        s->getValueObject().referTo (cable.getPropertyAsValue (ids::amount, ed.ctx.project.um()));
        s->setDoubleClickReturnValue (true, lo < 0.0 ? 0.5 : 1.0);
        s->getProperties().set ("h", 26);
        makeNonFocusing (*s);
        widgets.add (s);
        content.addAndMakeVisible (s);
    }

    void updateCombos()
    {
        auto node = findNode (ed.patch, ed.selectedNode);
        for (auto& [p, box] : combos)
            box->setSelectedId ((int) node[paramId (p)] + 1, juce::dontSendNotification);
    }

    void layout()
    {
        const int w = juce::jmax (100, getWidth() - 14);
        int y = 12, col = 0;
        const int knobW = (w - 12) / 3;
        int x = 12;
        bool halfRow = false;
        for (auto* c : widgets)
        {
            if (c->getProperties().contains ("knob"))
            {
                c->setBounds (x + col * knobW, y, knobW, 76);
                if (++col == 3) { col = 0; y += 82; }
                continue;
            }
            if (col != 0) { col = 0; y += 82; }
            if (c->getProperties().contains ("half"))
            {
                c->setBounds (halfRow ? x + (w - 12) / 2 + 4 : x, y + 6, (w - 12) / 2 - 4, 28);
                if (halfRow) y += 40;
                halfRow = ! halfRow;
                continue;
            }
            const int h = c->getProperties().contains ("h") ? (int) c->getProperties()["h"] : 30;
            c->setBounds (x, y, w - 12, h);
            y += h + 4;
        }
        if (col != 0) y += 82;
        if (halfRow) y += 40;
        content.setSize (w, y + 12);
    }

private:
    PatcherEditor& ed;
    juce::Viewport viewport;
    juce::Component content;
    juce::OwnedArray<juce::Component> widgets;
    std::vector<std::pair<int, juce::ComboBox*>> combos;
};

// ============================================================================
//  Superficie: las 8 ruedas que se ven fuera (en el canal) y se automatizan
// ============================================================================
class PatcherEditor::Surface : public juce::Component
{
public:
    explicit Surface (PatcherEditor& e) : ed (e)
    {
        names.setButtonText (U ("Nombres..."));
        names.setTooltip (U ("Pon nombre a cada rueda (por ejemplo \"Brillo\" o \"Espacio\")."));
        names.onClick = [this] { showNamesMenu(); };
        makeNonFocusing (names);
        addAndMakeVisible (names);
        rebuild();
    }

    void rebuild()
    {
        knobs.clear();
        for (int m = 0; m < numMacros; ++m)
        {
            auto name = ed.patch[macroNameId (m)].toString();
            if (name.isEmpty()) name = "Rueda " + juce::String (m + 1);
            auto* k = new Knob (name, U ("Rueda de la superficie. Úsala en la pizarra con la caja \"Rueda de la superficie\". "
                                         "También sale en el canal y se puede automatizar."));
            k->bind (ed.owner, macroId (m), ed.ctx.project.um(), 0.0, 1.0, 0.0);
            k->setDisplayFunction ([] (double v) { return juce::String ((int) std::round (v * 100.0)) + "%"; });
            knobs.add (k);
            addAndMakeVisible (k);
        }
        resized();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Colours::header);
        g.setColour (Colours::outline);
        g.drawHorizontalLine (0, 0.0f, (float) getWidth());
        g.setColour (Colours::accent);
        g.setFont (Fonts::bold (12.0f));
        g.drawText (U ("SUPERFICIE"), 14, 8, 120, 16, juce::Justification::centredLeft);
        g.setColour (Colours::textDim);
        g.setFont (Fonts::regular (11.0f));
        g.drawFittedText (U ("Ruedas que se ven en el canal y se pueden automatizar"), 14, 26, 150, 40, juce::Justification::topLeft, 3);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (8, 6);
        auto left = area.removeFromLeft (170);
        names.setBounds (left.removeFromBottom (28).withWidth (110).translated (6, 0));
        const int w = juce::jmin (92, area.getWidth() / juce::jmax (1, numMacros));
        for (auto* k : knobs)
            k->setBounds (area.removeFromLeft (w));
    }

    void showNamesMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < numMacros; ++i)
        {
            auto name = ed.patch[macroNameId (i)].toString();
            m.addItem (i + 1, "Rueda " + juce::String (i + 1) + (name.isNotEmpty() ? ": " + name : juce::String()));
        }
        juce::Component::SafePointer<Surface> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&names), [safe] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            const int idx = r - 1;
            askForText (U ("Nombre de la rueda"), U ("¿Cómo se llama la rueda ") + juce::String (r) + "?",
                        safe->ed.patch[macroNameId (idx)].toString(), [safe, idx] (const juce::String& text)
            {
                if (safe == nullptr) return;
                safe->ed.ctx.project.beginTransaction();
                safe->ed.patch.setProperty (macroNameId (idx), text.trim().substring (0, 24), safe->ed.ctx.project.um());
            });
        });
    }

private:
    PatcherEditor& ed;
    juce::OwnedArray<Knob> knobs;
    juce::TextButton names;
};

// ============================================================================
//  PatcherEditor
// ============================================================================
PatcherEditor::PatcherEditor (AppContext& c, juce::ValueTree o, bool isEffect)
    : ctx (c), owner (o), effect (isEffect)
{
    patch = ctx.project.getOrCreatePatch (owner, effect);
    patch.addListener (this);

    canvas = std::make_unique<Canvas> (*this);
    inspector = std::make_unique<Inspector> (*this);
    surface = std::make_unique<Surface> (*this);
    addAndMakeVisible (*canvas);
    addAndMakeVisible (*inspector);
    addAndMakeVisible (*surface);

    addButton.setButtonText (U ("+ Añadir caja"));
    addButton.setTooltip (U ("Añade un instrumento, un efecto, una caja de notas o de control."));
    addButton.onClick = [this] { showAddMenu (canvas->toWorld ({ canvas->getWidth() * 0.4f, canvas->getHeight() * 0.4f }), &addButton); };
    presetButton.setButtonText (U ("Montajes"));
    presetButton.setTooltip (U ("Montajes ya preparados para aprender o empezar (cambian todo lo de la pizarra; Ctrl+Z lo deshace)."));
    presetButton.onClick = [this] { showPresetMenu(); };
    layoutButton.setButtonText (U ("Ordenar"));
    layoutButton.setTooltip (U ("Coloca las cajas en orden, de izquierda a derecha, según por dónde va el sonido."));
    layoutButton.onClick = [this] { autoLayout(); };
    fitButton.setButtonText (U ("Ver todo"));
    fitButton.onClick = [this] { canvas->fitAll(); };
    testButton.setButtonText (U ("Probar"));
    testButton.setTooltip (U ("Toca un acorde con este canal para oír cómo suena."));
    testButton.onClick = [this]
    {
        for (int n : { 60, 64, 67 })
            ctx.engine.previewNote (owner[ids::uid], n, 0.8f, 1.2);
    };
    onButton.setButtonText (U ("Encendido"));
    onButton.setTooltip (U ("Enciende o apaga el patcher de efectos de esta pista."));
    if (effect)
        onButton.getToggleStateValue().referTo (owner.getPropertyAsValue (ids::patchOn, ctx.project.um()));

    for (auto* b : std::initializer_list<juce::Component*> { &addButton, &presetButton, &layoutButton, &fitButton, &testButton, &onButton })
    {
        makeNonFocusing (*b);
        addAndMakeVisible (b);
    }
    testButton.setVisible (! effect);
    onButton.setVisible (effect);
    status.setFont (Fonts::regular (12.0f));
    status.setColour (juce::Label::textColourId, Colours::textDim);
    addAndMakeVisible (status);
    setStatus (effect ? U ("El sonido de la pista entra por \"Sonido de la pista\" y sale por \"Salida\".")
                      : U ("Las notas entran por \"Notas\". Une cajas con cables y pulsa \"Probar\"."));

    setWantsKeyboardFocus (true);
    setSize (1200, 760);
    startTimerHz (2);
}

PatcherEditor::~PatcherEditor()
{
    patch.removeListener (this);
}

void PatcherEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::header);
    g.fillRect (header);
    g.setColour (Colours::outline);
    g.drawHorizontalLine (header.getBottom(), 0.0f, (float) getWidth());
}

void PatcherEditor::resized()
{
    auto area = getLocalBounds();
    header = area.removeFromTop (44);
    auto h = header.reduced (10, 8);
    addButton.setBounds (h.removeFromLeft (130)); h.removeFromLeft (6);
    presetButton.setBounds (h.removeFromLeft (100)); h.removeFromLeft (6);
    layoutButton.setBounds (h.removeFromLeft (84)); h.removeFromLeft (6);
    fitButton.setBounds (h.removeFromLeft (84)); h.removeFromLeft (12);
    if (effect) onButton.setBounds (h.removeFromRight (110));
    else        testButton.setBounds (h.removeFromRight (90));
    h.removeFromRight (8);
    status.setBounds (h);

    surface->setBounds (area.removeFromBottom (104));
    inspector->setBounds (area.removeFromRight (juce::jlimit (240, 290, getWidth() / 4)));
    canvas->setBounds (area);
}

bool PatcherEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        deleteSelection();
        return true;
    }
    if (key == juce::KeyPress::spaceKey)
    {
        if (ctx.engine.isPlaying()) ctx.engine.stop();
        else                        ctx.engine.play();
        return true;
    }
    const auto upper = juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) key.getKeyCode());
    const bool cmd = key.getModifiers().isCommandDown();
    if (cmd && upper == 'Z')
    {
        if (key.getModifiers().isShiftDown()) ctx.project.getUndo().redo();
        else                                  ctx.project.getUndo().undo();
        return true;
    }
    if (cmd && upper == 'Y')
    {
        ctx.project.getUndo().redo();
        return true;
    }
    if (cmd && upper == 'D' && selectedNode != 0)
    {
        duplicateNode (selectedNode);
        return true;
    }
    return false;
}

void PatcherEditor::select (int nodeId, juce::ValueTree cable)
{
    selectedNode = nodeId;
    selectedCable = cable;
    inspector->rebuild();
    canvas->repaint();
}

void PatcherEditor::setStatus (const juce::String& text, bool warning)
{
    status.setText (text, juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, warning ? Colours::accentLight : Colours::textDim);
}

juce::String PatcherEditor::describeNode (int nid) const
{
    auto n = findNode (patch, nid);
    const auto* d = defOf (n);
    if (d == nullptr) return "?";
    if (juce::String (d->id) == "macro")
    {
        const int m = juce::jlimit (0, numMacros - 1, (int) n[paramId (0)]);
        const auto name = patch[macroNameId (m)].toString();
        return name.isNotEmpty() ? name : "Rueda " + juce::String (m + 1);
    }
    return U (d->name);
}

void PatcherEditor::showAddMenu (juce::Point<float> worldPos, juce::Component* target)
{
    juce::PopupMenu menu;
    const auto& all = kinds();
    for (auto cat : { Category::sound, Category::effect, Category::notes, Category::control, Category::mix, Category::io })
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].category == cat)
            {
                // En un canal no tiene sentido el sonido de la pista (y al revés no hay notas)
                const juce::String id = all[i].id;
                const bool useless = (effect && (id == "notes")) || (! effect && id == "audioIn");
                sub.addItem ((int) i + 1, U (all[i].name) + (useless ? U ("  (aquí no hace nada)") : juce::String()));
            }
        menu.addSubMenu (categoryName (cat), sub);
    }
    juce::Component::SafePointer<PatcherEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target).withMousePosition(), [safe, worldPos] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        safe->ctx.project.beginTransaction();
        auto n = addNode (safe->patch, kinds()[(size_t) r - 1].id, std::round (worldPos.x / 12.0f) * 12.0f,
                          std::round (worldPos.y / 12.0f) * 12.0f, safe->ctx.project.um());
        if (n.isValid())
        {
            safe->select (n[ids::nid]);
            safe->setStatus (U ("Caja añadida. Únela con cables: arrastra desde un círculo de la derecha."));
        }
        else
            safe->setStatus (U ("Has llegado al máximo de cajas (") + juce::String (maxNodes) + ").", true);
    });
}

void PatcherEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& all = presets();
    menu.addSectionHeader (effect ? U ("Efectos ya montados") : U ("Instrumentos ya montados"));
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].effect == effect)
            menu.addItem ((int) i + 1, U (all[i].name) + "  -  " + U (all[i].description));
    // Tus montajes
    const auto mine = userPatches (effect);
    juce::PopupMenu mineMenu;
    for (int i = 0; i < mine.size(); ++i)
        mineMenu.addItem (1000 + i, mine[i].getFileNameWithoutExtension());
    if (mine.isEmpty())
        mineMenu.addItem (-1, U ("(todavía no has guardado ninguno)"), false);
    menu.addSeparator();
    menu.addSubMenu (U ("Mis montajes"), mineMenu);
    menu.addItem (999, U ("Guardar este montaje en \"Mis montajes\"..."));
    juce::Component::SafePointer<PatcherEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton), [safe, mine] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 999)
        {
            askForText (U ("Guardar montaje"), U ("Nombre del montaje (lo tendrás en todos tus proyectos):"),
                        safe->owner[ids::name].toString(), [safe] (const juce::String& name)
            {
                if (safe == nullptr) return;
                if (saveUserPatch (safe->patch, name, safe->effect))
                    safe->setStatus (U ("Guardado en \"Mis montajes\": ") + name.trim());
                else
                    safe->setStatus (U ("No se pudo guardar el montaje."), true);
            });
            return;
        }
        if (r >= 1000 && r - 1000 < mine.size())
        {
            auto loaded = loadUserPatch (mine[r - 1000]);
            if (! loaded.isValid())
            {
                safe->setStatus (U ("Ese archivo no es un montaje válido."), true);
                return;
            }
            safe->ctx.project.beginTransaction();
            safe->patch.copyPropertiesAndChildrenFrom (loaded, safe->ctx.project.um());
            safe->select (0);
            safe->surface->rebuild();
            safe->canvas->fitAll();
            safe->setStatus (U ("Montaje cargado: ") + mine[r - 1000].getFileNameWithoutExtension() + U (". Ctrl+Z lo deshace."));
            return;
        }
        safe->ctx.project.beginTransaction();
        safe->ctx.project.loadPatchPreset (safe->owner, r - 1, safe->effect);
        safe->select (0);
        safe->surface->rebuild();
        safe->canvas->fitAll();
        safe->setStatus (U ("Montaje cargado: ") + U (presets()[(size_t) r - 1].name) + U (". Ctrl+Z lo deshace."));
    });
}

void PatcherEditor::autoLayout()
{
    // Columna de cada caja = el camino más largo desde una caja sin entradas
    std::map<int, int> level;
    for (auto n : patch)
        if (n.hasType (ids::PNODE)) level[(int) n[ids::nid]] = 0;
    for (size_t pass = 0; pass < level.size(); ++pass)
        for (auto c : patch)
            if (c.hasType (ids::CABLE) && (int) c[ids::dstPort] < modBase)
            {
                const int s = c[ids::src], d = c[ids::dst];
                if (level.count (s) && level.count (d) && level[d] < level[s] + 1)
                    level[d] = level[s] + 1;
            }
    // Las cajas de control van debajo de la caja que mueven
    std::map<int, int> columnFill;
    ctx.project.beginTransaction();
    std::vector<juce::ValueTree> controls;
    for (auto n : patch)
    {
        if (! n.hasType (ids::PNODE)) continue;
        const auto* d = defOf (n);
        if (d != nullptr && d->category == Category::control) { controls.push_back (n); continue; }
        const int col = level[(int) n[ids::nid]];
        const int row = columnFill[col]++;
        n.setProperty (ids::px, 24.0f + col * 216.0f, ctx.project.um());
        n.setProperty (ids::py, 36.0f + row * 156.0f, ctx.project.um());
    }
    int maxRows = 1;
    for (auto& [col, rows] : columnFill) maxRows = juce::jmax (maxRows, rows);
    std::map<int, int> controlFill;
    for (auto& n : controls)
    {
        int col = 0;
        for (auto c : patch)
            if (c.hasType (ids::CABLE) && (int) c[ids::src] == (int) n[ids::nid])
                col = juce::jmax (col, level[(int) c[ids::dst]]);
        const int row = controlFill[col]++;
        n.setProperty (ids::px, 24.0f + col * 216.0f, ctx.project.um());
        n.setProperty (ids::py, 36.0f + (maxRows + row) * 156.0f + 20.0f, ctx.project.um());
    }
    canvas->fitAll();
}

void PatcherEditor::deleteSelection()
{
    if (selectedNode != 0)
    {
        ctx.project.beginTransaction();
        removeNode (patch, selectedNode, ctx.project.um());
        select (0);
        setStatus (U ("Caja borrada (Ctrl+Z la recupera)."));
    }
    else if (selectedCable.isValid() && selectedCable.getParent() == patch)
    {
        ctx.project.beginTransaction();
        patch.removeChild (selectedCable, ctx.project.um());
        select (0);
    }
}

void PatcherEditor::duplicateNode (int nid)
{
    auto n = findNode (patch, nid);
    if (! n.isValid()) return;
    ctx.project.beginTransaction();
    auto copy = addNode (patch, n[ids::kind].toString(), (float) n[ids::px] + 24.0f, (float) n[ids::py] + 24.0f, ctx.project.um());
    if (! copy.isValid()) return;
    for (int p = 0; p < maxParams; ++p)
        if (n.hasProperty (paramId (p)))
            copy.setProperty (paramId (p), n[paramId (p)], ctx.project.um());
    select (copy[ids::nid]);
}

void PatcherEditor::valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree&)
{
    if (parent == patch)
    {
        canvas->repaint();
        if (selectedNode != 0) inspector->rebuild();
    }
}

void PatcherEditor::valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree& child, int)
{
    if (parent == patch)
    {
        if ((child.hasType (ids::PNODE) && (int) child[ids::nid] == selectedNode) || child == selectedCable)
            select (0);
        else if (selectedNode != 0)
            inspector->rebuild();
        canvas->repaint();
    }
}

void PatcherEditor::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& id)
{
    if (tree == patch && id.toString().startsWith ("macroName"))
    {
        surface->rebuild();
        canvas->repaint();
        return;
    }
    if (tree.getParent() == patch)
    {
        canvas->repaint();
        if (tree.hasType (ids::PNODE) && (int) tree[ids::nid] == selectedNode && id.toString().startsWith ("p")
            && id != ids::px && id != ids::py)
            inspector->updateCombos();
        if (tree.hasType (ids::PNODE) && id == ids::kind)
            inspector->rebuild();
    }
}

void PatcherEditor::timerCallback()
{
    // ¿Siguen existiendo el canal o la pista? (borrado, o se abrió otro proyecto)
    if (owner.getRoot() != ctx.project.getState() || patch.getParent() != owner)
    {
        stopTimer();
        if (onOwnerGone) onOwnerGone();
    }
}

// ============================================================================
//  Ventana
// ============================================================================
#if ! JUCE_ANDROID
namespace
{
    class PatcherWindow : public juce::DocumentWindow
    {
    public:
        PatcherWindow (AppContext& c, juce::ValueTree o, bool effect, const juce::String& title)
            : DocumentWindow (title, Colours::panel, DocumentWindow::closeButton | DocumentWindow::maximiseButton), owner (o)
        {
            setUsingNativeTitleBar (true);
            auto* editor = new PatcherEditor (c, o, effect);
            juce::Component::SafePointer<PatcherWindow> self (this);
            editor->onOwnerGone = [self]
            {
                juce::MessageManager::callAsync ([self] { if (self != nullptr) self->closeButtonPressed(); });
            };
            setContentOwned (editor, true);
            setResizable (true, false);
            setResizeLimits (820, 520, 4000, 3000);
            if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            {
                const auto area = d->userArea.reduced (40);
                centreWithSize (juce::jmin (1280, area.getWidth()), juce::jmin (800, area.getHeight()));
            }
            setVisible (true);
            editor->grabKeyboardFocus();
        }

        void closeButtonPressed() override;
        juce::ValueTree owner;
    };

    juce::OwnedArray<PatcherWindow>& patcherWindows()
    {
        static juce::OwnedArray<PatcherWindow> list;
        return list;
    }

    void PatcherWindow::closeButtonPressed()
    {
        patcherWindows().removeObject (this);
    }
}
#endif

void openPatcherWindow (AppContext& ctx, juce::ValueTree owner, bool effect)
{
    if (! owner.isValid())
        return;
#if JUCE_ANDROID
    // En las tablets: una ventana a pantalla completa por encima de todo
    juce::DialogWindow::LaunchOptions options;
    auto* editor = new PatcherEditor (ctx, owner, effect);
    options.content.setOwned (editor);
    options.dialogTitle = effect ? U ("Patcher de efectos") : U ("Patcher");
    options.dialogBackgroundColour = Colours::panel;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = false;
    options.resizable = true;
    if (auto* window = options.launchAsync())
        editor->onOwnerGone = [window] { window->exitModalState (0); };
#else
    for (auto* w : patcherWindows())
        if (w->owner == owner)
        {
            w->toFront (true);
            return;
        }
    const auto title = effect ? "Patcher de efectos - " + owner[ids::name].toString()
                              : "Patcher - " + owner[ids::name].toString();
    patcherWindows().add (new PatcherWindow (ctx, owner, effect, title));
#endif
}

void closeAllPatcherWindows()
{
#if ! JUCE_ANDROID
    patcherWindows().clear();
#endif
}
}
