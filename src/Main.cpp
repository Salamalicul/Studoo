// ============================================================================
//  Main.cpp: el punto de arranque de Studoo.
//  Aquí se crea la ventana principal cuando abres la app.
// ============================================================================
#include "Version.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "MainComponent.h"
#include <BinaryData.h>

namespace studoo
{
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, Colours::background, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setIcon (juce::ImageCache::getFromMemory (BinaryData::icon_png, BinaryData::icon_pngSize));
            content = new MainComponent();
            setContentOwned (content, true);
           #if JUCE_ANDROID || JUCE_IOS
            // Tablet: pantalla completa y en horizontal
            setFullScreen (true);
           #else
            setResizable (true, true);
            setResizeLimits (1000, 640, 6000, 4000);
            centreWithSize (getWidth(), getHeight());
           #endif
            setVisible (true);
           #if JUCE_ANDROID
            // Oculta la barra de arriba (hora, batería, wifi...) y la de abajo.
            // Si deslizas desde el borde aparecen un momento y se vuelven a esconder.
            juce::Desktop::getInstance().setKioskModeComponent (this, false);
           #endif
        }

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }

        // Si ningún control tiene el teclado, se lo pasamos a la pantalla principal
        bool keyPressed (const juce::KeyPress& key) override
        {
            return content != nullptr && content->keyPressed (key);
        }

        MainComponent* content = nullptr;
    };

    class StudooApplication : public juce::JUCEApplication
    {
    public:
        const juce::String getApplicationName() override    { return "Studoo"; }
        const juce::String getApplicationVersion() override { return STUDOO_VERSION; }
        bool moreThanOneInstanceAllowed() override          { return true; }

        void initialise (const juce::String&) override
        {
           #if JUCE_ANDROID || JUCE_IOS
            juce::Desktop::getInstance().setOrientationsEnabled (juce::Desktop::rotatedClockwise
                                                                 | juce::Desktop::rotatedAntiClockwise);
           #endif
            // Los textos que trae JUCE (ajustes de audio, elegir archivos...) también en español
            juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (juce::String::fromUTF8 (R"TR(language: Spanish
countries: es
"(no audio input channels found)" = "(no hay entradas de audio)"
"(no audio output channels found)" = "(no hay salidas de audio)"
"Active MIDI inputs:" = "Teclados MIDI activos:"
"Active input channels:" = "Entradas activas:"
"Active output channels:" = "Salidas activas:"
"Audio buffer size:" = "Tamaño del búfer:"
"Audio device type:" = "Tipo de audio:"
"Bluetooth MIDI" = "MIDI por Bluetooth"
"Control Panel" = "Panel de control"
"Device:" = "Aparato:"
"Error when trying to open audio device!" = "¡No se pudo abrir la tarjeta de sonido!"
"Input:" = "Entrada:"
"MIDI Output:" = "Salida MIDI:"
"No MIDI inputs available" = "No hay teclados MIDI conectados"
"Opens the device's own control panel" = "Abre el panel de control de la tarjeta de sonido"
"Output:" = "Salida:"
"Plays a test tone" = "Suena un pitido de prueba"
"Reset Device" = "Reiniciar"
"Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel" = "Reinicia la tarjeta de sonido (a veces hace falta después de cambiar sus ajustes)"
"Sample rate:" = "Frecuencia:"
"Scan for bluetooth MIDI devices" = "Buscar aparatos MIDI por Bluetooth"
"Show advanced settings..." = "Ver ajustes avanzados..."
"Test" = "Probar"
"none" = "ninguno"
"(no recently selected files)" = "(no hay archivos recientes)"
"Add a folder..." = "Añadir una carpeta..."
"Are you sure you want to overwrite it?" = "¿Quieres reemplazarlo?"
"Cancel" = "Cancelar"
"Change folder..." = "Cambiar de carpeta..."
"Choose a new directory" = "Elige una carpeta"
"Choose a new file" = "Elige un archivo"
"Choose" = "Elegir"
"Couldn't create the folder!" = "¡No se pudo crear la carpeta!"
"Create Folder" = "Crear carpeta"
"Desktop" = "Escritorio"
"Documents" = "Documentos"
"File already exists" = "Ese archivo ya existe"
"Go up to parent directory" = "Subir a la carpeta de arriba"
"Hard Drive" = "Disco duro"
"Home folder" = "Carpeta personal"
"Music" = "Música"
"New Folder" = "Carpeta nueva"
"No" = "No"
"OK" = "Aceptar"
"Open" = "Abrir"
"Overwrite" = "Reemplazar"
"Pictures" = "Imágenes"
"Please enter the name for the folder" = "Escribe el nombre de la carpeta"
"Save" = "Guardar"
"There's already a file called: FLNM" = "Ya hay un archivo llamado: FLNM"
"Yes" = "Sí"
"change..." = "cambiar..."
"file:" = "archivo:"
)TR"), false));
            Layout::applyModeHook() = [this] (const juce::String& mode) { applyScreenMode (mode); };
            applyScreenMode ("auto");
            mainWindow = std::make_unique<MainWindow> ("Studoo");
            mainWindow->content->applyStoredScreenMode();
        }

        // Elige entre la pantalla normal (ordenador y tablet) y el modo móvil.
        //  - Tablet: si la pantalla es más pequeña que 1320 x 800 puntos, se encoge un poco.
        //  - Móvil: pestañas grandes abajo y la interfaz reorganizada, encogida lo justo.
        //  - "auto": modo móvil si la pantalla mide menos de 600 puntos de alto.
        void applyScreenMode (const juce::String& mode)
        {
           #if JUCE_ANDROID || JUCE_IOS
            auto& desktop = juce::Desktop::getInstance();
            desktop.setGlobalScaleFactor (1.0f);
            if (auto* display = desktop.getDisplays().getPrimaryDisplay())
            {
                const auto area = display->userArea;
                const float w = (float) juce::jmax (area.getWidth(), area.getHeight());
                const float h = (float) juce::jmin (area.getWidth(), area.getHeight());
                const bool compact = mode == "movil" || (mode != "tablet" && h < 600.0f);
                Layout::compactFlag() = compact;
                desktop.setGlobalScaleFactor (compact ? juce::jlimit (0.5f, 1.0f, juce::jmin (h / 500.0f, w / 1000.0f))
                                                      : juce::jlimit (0.4f, 1.0f, juce::jmin (w / 1320.0f, h / 800.0f)));
            }
            if (mainWindow != nullptr)
                if (auto* display = desktop.getDisplays().getPrimaryDisplay())
                {
                    // Vuelve a ponerla a pantalla completa, sin las barras del sistema
                    desktop.setKioskModeComponent (nullptr);
                    mainWindow->setBounds (display->userArea);
                    desktop.setKioskModeComponent (mainWindow.get(), false);
                }
           #else
            // En el ordenador: modo móvil solo si se elige (o con STUDOO_MOVIL=1, para probar)
            Layout::compactFlag() = mode == "movil"
                                    || (mode == "auto" && juce::SystemStats::getEnvironmentVariable ("STUDOO_MOVIL", {}).isNotEmpty());
           #endif
            if (mainWindow != nullptr && mainWindow->content != nullptr)
                mainWindow->content->refreshLayout();
        }

        void shutdown() override { mainWindow = nullptr; }

        void systemRequestedQuit() override
        {
            if (mainWindow != nullptr && mainWindow->content != nullptr)
                mainWindow->content->requestQuit ([] { juce::JUCEApplication::getInstance()->quit(); });
            else
                quit();
        }

    private:
        std::unique_ptr<MainWindow> mainWindow;
    };
}

START_JUCE_APPLICATION (studoo::StudooApplication)
