#pragma once
// ============================================================================
//  StudooLookAndFeel: el "aspecto" de la app (colores, fuentes, botones,
//  ruedas, faders, menús...). Cambiando este archivo cambia el estilo de
//  toda la interfaz a la vez.
// ============================================================================
#include <juce_gui_basics/juce_gui_basics.h>

namespace studoo
{
    // Convierte texto con tildes y ñ (UTF-8) al formato de JUCE
    inline juce::String txt (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    namespace Colours
    {
        inline juce::Colour background   { 0xff111317 };
        inline juce::Colour panelDark    { 0xff15181c };
        inline juce::Colour panel        { 0xff1b1e23 };
        inline juce::Colour panelLight   { 0xff252a31 };
        inline juce::Colour header       { 0xff171a1f };
        inline juce::Colour outline      { 0xff2d323a };
        inline juce::Colour text         { 0xffe9ecf0 };
        inline juce::Colour textDim      { 0xff8d95a0 };
        inline juce::Colour accent       { 0xffff8a1f }; // naranja
        inline juce::Colour accentLight  { 0xffffb04d };
        inline juce::Colour accentDeep   { 0xffff6a00 };
        inline juce::Colour accentDim    { 0xff7a4310 };
        inline juce::Colour green        { 0xff52d273 };
        inline juce::Colour blue         { 0xff4fc3f7 };
        inline juce::Colour stepOffA     { 0xff272c33 }; // pasos grupo 1 y 3
        inline juce::Colour stepOffB     { 0xff302a2c }; // pasos grupo 2 y 4 (tono cálido, como FL)
        inline juce::Colour stepOn       { 0xffff8a1f };
        inline juce::Colour purple       { 0xffb47cff };
        inline juce::Colour teal         { 0xff2ee6c5 };
        inline juce::Colour red          { 0xffff4f5e };

        // Temas: color principal (0 naranja, 1 azul, 2 morado, 3 verde, 4 rosa, 5 rojo)
        // y fondo (0 oscuro, 1 negro, 2 gris azulado). Se llama al arrancar, antes de crear las pantallas.
        inline void applyTheme (int accentIndex, int baseIndex)
        {
            static const juce::uint32 accents[] = { 0xffff8a1f, 0xff3fa9f5, 0xffa77bff, 0xff3ddc84, 0xffff5fa2, 0xffff4f4f };
            const auto a = juce::Colour (accents[juce::jlimit (0, 5, accentIndex)]);
            accent = a;
            accentLight = a.brighter (0.35f);
            accentDeep = a.darker (0.15f);
            accentDim = a.darker (1.3f).withMultipliedSaturation (0.8f);
            stepOn = a;
            switch (juce::jlimit (0, 2, baseIndex))
            {
                case 1:   // negro
                    background = juce::Colour (0xff060708); panelDark = juce::Colour (0xff0b0c0e); panel = juce::Colour (0xff101215);
                    panelLight = juce::Colour (0xff1a1d22); header = juce::Colour (0xff0c0d10); outline = juce::Colour (0xff24282e);
                    break;
                case 2:   // gris azulado
                    background = juce::Colour (0xff1a2029); panelDark = juce::Colour (0xff1e2530); panel = juce::Colour (0xff242c38);
                    panelLight = juce::Colour (0xff2f3946); header = juce::Colour (0xff202733); outline = juce::Colour (0xff3a4554);
                    break;
                default:
                    background = juce::Colour (0xff111317); panelDark = juce::Colour (0xff15181c); panel = juce::Colour (0xff1b1e23);
                    panelLight = juce::Colour (0xff252a31); header = juce::Colour (0xff171a1f); outline = juce::Colour (0xff2d323a);
                    break;
            }
        }

        // Color de cada tipo de canal: batería/samples naranja, sintetizador azul,
        // 808 morado, plugins verde y grabaciones turquesa.
        inline juce::Colour forChannelType (const juce::String& type)
        {
            if (type == "synth")  return blue;
            if (type == "808")    return purple;
            if (type == "plugin") return green;
            if (type == "audio")  return teal;
            if (type == "patcher") return juce::Colour (0xffffd54f);
            return accent;
        }

        inline juce::String channelTypeName (const juce::String& type)
        {
            if (type == "synth")  return "Sinte";
            if (type == "808")    return "808";
            if (type == "plugin") return "Plugin";
            if (type == "patcher") return "Patcher";
            if (type == "audio")  return "Audio";
            return "Sampler";
        }
    }

    // Modo móvil: pantallas pequeñas (móviles en horizontal). Se decide al arrancar.
    namespace Layout
    {
        inline bool& compactFlag() { static bool compact = false; return compact; }
        inline bool compact()      { return compactFlag(); }

        // Cambia el tamaño de pantalla: "auto", "movil" o "tablet" (lo hace Main.cpp)
        inline std::function<void (const juce::String&)>& applyModeHook()
        {
            static std::function<void (const juce::String&)> hook;
            return hook;
        }
    }

    // Fuentes incluidas en la app (Inter)
    namespace Fonts
    {
        juce::FontOptions regular (float height);
        juce::FontOptions bold (float height);
        juce::FontOptions display (float height); // para el logo y títulos grandes
    }

    // Utilidades de dibujo con el estilo de Studoo
    namespace Draw
    {
        // Brillo suave alrededor de un rectángulo
        void glow (juce::Graphics&, juce::Rectangle<float>, juce::Colour, float radius, float corner);
        // Sombra debajo de un panel
        void shadow (juce::Graphics&, juce::Rectangle<float>, float corner, int radius = 14);
        // Relleno naranja con degradado
        void accentFill (juce::Graphics&, juce::Rectangle<float>, float corner);
        // Relleno con degradado de cualquier color (como accentFill)
        void colourFill (juce::Graphics&, juce::Rectangle<float>, juce::Colour, float corner);
        // Pantalla LCD (BPM, posición)
        void lcd (juce::Graphics&, juce::Rectangle<float>);
    }

    class StudooLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        StudooLookAndFeel();
        void refreshColours();   // vuelve a leer los colores del tema

        juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;

        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                                   bool isMouseOver, bool isButtonDown) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool isMouseOver, bool isButtonDown) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool isMouseOver, bool isButtonDown) override;

        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override;

        void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPos, float minSliderPos, float maxSliderPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        juce::Label* createSliderTextBox (juce::Slider&) override;

        void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                           int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

        void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
        juce::Font getPopupMenuFont() override;

        void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height,
                            bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                            bool isMouseOver, bool isMouseDown) override;
        int getDefaultScrollbarWidth() override { return 10; }

        void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
        juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                               juce::Rectangle<int> parentArea) override;

        void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea,
                           juce::TextLayout&) override;
        juce::Font getAlertWindowTitleFont() override   { return Fonts::bold (19.0f); }
        juce::Font getAlertWindowMessageFont() override { return Fonts::regular (15.0f); }
        juce::Font getAlertWindowFont() override        { return Fonts::regular (14.0f); }

        void fillTextEditorBackground (juce::Graphics&, int width, int height, juce::TextEditor&) override;
        void drawTextEditorOutline (juce::Graphics&, int width, int height, juce::TextEditor&) override;

    private:
        juce::Typeface::Ptr regularFace, boldFace;
    };
}
