#include "HistoryPanel.h"

namespace studoo
{
HistoryPanel::HistoryPanel (AppContext& c) : ctx (c)
{
    list.setModel (this);
    list.setRowHeight (24);
    list.setColour (juce::ListBox::backgroundColourId, Colours::panelDark);
    addAndMakeVisible (list);
    refresh();
    startTimerHz (4);
    setSize (380, 460);
}

void HistoryPanel::refresh()
{
    auto& um = ctx.project.getUndo();
    const auto u = um.getUndoDescriptions(), r = um.getRedoDescriptions();
    if (u != undo || r != redo)
    {
        undo = u;
        redo = r;
        list.updateContent();
        list.repaint();
    }
}

void HistoryPanel::timerCallback() { refresh(); }

// Filas: primero lo que se puede rehacer (de lo más lejano a lo más cercano), luego "Ahora" y luego lo hecho
int HistoryPanel::getNumRows() { return redo.size() + 1 + undo.size(); }

void HistoryPanel::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool)
{
    auto r = juce::Rectangle<int> (0, 0, width, height).reduced (8, 0);
    const auto name = [] (const juce::String& s) { return s.isEmpty() ? txt ("Cambio") : s; };
    if (row < redo.size())
    {
        g.setColour (Colours::textDim.withAlpha (0.6f));
        g.setFont (Fonts::regular (12.0f));
        g.drawText (juce::String::fromUTF8 ("\xe2\x86\xb7  ") + name (redo[redo.size() - 1 - row]), r, juce::Justification::centredLeft);
    }
    else if (row == redo.size())
    {
        g.setColour (Colours::accent.withAlpha (0.18f));
        g.fillRect (0, 0, width, height);
        g.setColour (Colours::accent);
        g.setFont (Fonts::bold (12.5f));
        g.drawText (juce::String::fromUTF8 ("\xe2\x97\x8f  ") + txt ("Ahora"), r, juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (Colours::text);
        g.setFont (Fonts::regular (12.5f));
        g.drawText (name (undo[row - redo.size() - 1]), r, juce::Justification::centredLeft);
    }
    g.setColour (Colours::outline.withAlpha (0.5f));
    g.drawHorizontalLine (height - 1, 0.0f, (float) width);
}

void HistoryPanel::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    auto& um = ctx.project.getUndo();
    if (row < redo.size())
        for (int k = 0; k < redo.size() - row; ++k) um.redo();      // hacia el futuro
    else if (row > redo.size())
        for (int k = 0; k < row - redo.size(); ++k) um.undo();      // hacia atrás: se deshace hasta antes de ese cambio
    refresh();
}

void HistoryPanel::paint (juce::Graphics& g)
{
    g.fillAll (Colours::panel);
    g.setColour (Colours::text);
    g.setFont (Fonts::bold (15.0f));
    g.drawText (txt ("Historial de cambios"), 12, 8, getWidth() - 24, 20, juce::Justification::centredLeft);
    g.setColour (Colours::textDim);
    g.setFont (Fonts::regular (11.5f));
    g.drawFittedText (txt ("Haz clic en un cambio para volver a justo antes de él. Los grises (arriba) se pueden rehacer."),
                      12, 28, getWidth() - 24, 30, juce::Justification::topLeft, 2);
}

void HistoryPanel::resized()
{
    list.setBounds (getLocalBounds().reduced (10).withTrimmedTop (52));
}
}
