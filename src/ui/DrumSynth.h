#pragma once
// ============================================================================
//  DrumSynth: el sinte de batería. Fabrica tu propio bombo, caja, palmada,
//  hi-hat, tom o percusión girando ruedas, lo escuchas y lo añades como canal.
// ============================================================================
#include "AppContext.h"
#include "Widgets.h"
#include "audio/Kits.h"

namespace studoo
{
    class DrumSynthPanel : public juce::Component
    {
    public:
        explicit DrumSynthPanel (AppContext&);
        void paint (juce::Graphics&) override;
        void resized() override;

        // Fabrica el sonido con los ajustes (0..1 cada uno). Público para las pruebas.
        struct Settings { int sound = 0; double tone = 0.5, decay = 0.5, punch = 0.5, noise = 0.5, drive = 0.2, room = 0.0; };
        static juce::AudioBuffer<float> render (const Settings&, double sampleRate);
        static juce::StringArray soundNames();

    private:
        void preview();
        void addAsChannel();
        Settings current() const;

        AppContext& ctx;
        juce::ComboBox soundBox;
        juce::OwnedArray<juce::Slider> sliders;
        juce::StringArray sliderNames;
        juce::TextButton previewButton, addButton, randomButton;
        juce::String status;
    };
}
