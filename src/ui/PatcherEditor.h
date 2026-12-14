#pragma once
// ============================================================================
//  PatcherEditor: la pantalla del Patcher.
//
//   ┌──────────────────────────────────────────────┬──────────────┐
//   │ Añadir caja · Montajes · Ordenar · Ver todo  │              │
//   ├──────────────────────────────────────────────┤  Ruedas de   │
//   │                                              │  la caja     │
//   │   [Notas] ──► [Sinte] ──► [Filtro] ──► [Salida]   elegida  │
//   │                   ▲                          │              │
//   │                 [LFO]                        │              │
//   ├──────────────────────────────────────────────┴──────────────┤
//   │  Superficie: 8 ruedas (se ven en el canal y se automatizan)  │
//   └──────────────────────────────────────────────────────────────┘
//
//  Arrastra desde una salida (círculo de la derecha) hasta una entrada
//  (círculo de la izquierda) para unir dos cajas. Los cables de control
//  (amarillos) van al rombo de debajo de la caja: eliges qué rueda mueven.
// ============================================================================
#include "AppContext.h"
#include "Widgets.h"

namespace studoo
{
    class PatcherEditor : public juce::Component,
                          private juce::ValueTree::Listener,
                          private juce::Timer
    {
    public:
        // owner: el canal patcher o la pista del mezclador (effect = true)
        PatcherEditor (AppContext&, juce::ValueTree owner, bool effect);
        ~PatcherEditor() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        std::function<void()> onOwnerGone;   // el canal o la pista ya no existe (cerrar la ventana)

        class Canvas;
        class Inspector;
        class Surface;

        AppContext& ctx;
        juce::ValueTree owner, patch;
        const bool effect;

        // Selección (una caja o un cable)
        int selectedNode = 0;
        juce::ValueTree selectedCable;
        void select (int nodeId, juce::ValueTree cable = {});
        void setStatus (const juce::String& text, bool warning = false);

        // Acciones (con deshacer)
        void showAddMenu (juce::Point<float> worldPos, juce::Component* target);
        void showPresetMenu();
        void autoLayout();
        void deleteSelection();
        void duplicateNode (int nid);
        juce::String describeNode (int nid) const;

    private:
        void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override;
        void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override;
        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
        void timerCallback() override;

        std::unique_ptr<Canvas> canvas;
        std::unique_ptr<Inspector> inspector;
        std::unique_ptr<Surface> surface;
        juce::TextButton addButton, presetButton, layoutButton, fitButton, testButton;
        juce::ToggleButton onButton;
        juce::Label status;
        juce::Rectangle<int> header;
    };

    // Abre (o trae delante) la ventana del Patcher de un canal o de una pista
    void openPatcherWindow (AppContext&, juce::ValueTree owner, bool effect);
    void closeAllPatcherWindows();   // al cerrar Studoo
}
