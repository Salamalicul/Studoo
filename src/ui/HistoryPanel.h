#pragma once
// ============================================================================
//  HistoryPanel: el historial de cambios. Muestra todo lo que has hecho y
//  con un clic vuelves a cualquier momento (es como pulsar Ctrl+Z varias veces).
// ============================================================================
#include "AppContext.h"
#include "Widgets.h"

namespace studoo
{
    class HistoryPanel : public juce::Component, private juce::ListBoxModel, private juce::Timer
    {
    public:
        explicit HistoryPanel (AppContext&);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        int getNumRows() override;
        void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent&) override;
        void timerCallback() override;
        void refresh();

        AppContext& ctx;
        juce::ListBox list;
        juce::StringArray undo, redo;   // undo: el más reciente primero; redo: el siguiente primero
    };
}
