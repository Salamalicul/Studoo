#pragma once
#include "model/AutomationRecorder.h"
#include <optional>
#include <map>
// ============================================================================
//  MainComponent: todo lo que hay dentro de la ventana principal.
//  Une el proyecto, el motor de audio, la tarjeta de sonido y las pantallas.
// ============================================================================
#include <juce_audio_utils/juce_audio_utils.h>
#if JUCE_ANDROID
 #include <juce_opengl/juce_opengl.h>
#endif
#include <set>

#include "model/Project.h"
#include "audio/AudioEngine.h"
#include "audio/PluginHost.h"
#include "audio/SampleCache.h"
#include "ui/AppContext.h"
#include "ui/AutomationView.h"
#include "ui/ChannelRack.h"
#include "ui/LearnView.h"
#include "ui/MixerView.h"
#include "ui/PianoRoll.h"
#include "ui/Browser.h"
#include "ui/Playlist.h"
#include "ui/StudooLookAndFeel.h"
#include "ui/Toolbar.h"
#include "ui/Tutorial.h"
#include "ui/ProScreen.h"
#include "Pro.h"
#include "Updater.h"

namespace studoo
{
    class MainComponent : public juce::Component,
                          private juce::ChangeListener,
                          private juce::Timer
    {
    public:
        MainComponent();
        ~MainComponent() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;
        bool keyStateChanged (bool isKeyDown) override;
        void exportStems();

        // --- Controles MIDI conectados a ruedas (clic derecho en una rueda) ------------------
        struct MidiLearnInput : juce::MidiInputCallback
        {
            std::function<void (int cc, int value)> onController;
            void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
            {
                if (m.isController() && onController)
                    onController (m.getControllerNumber(), m.getControllerValue());
            }
        };
        MidiLearnInput midiLearnInput;
        struct LearnTarget { juce::String kind; int index = 0; juce::String param; double min = 0.0, max = 1.0; };
        std::optional<LearnTarget> pendingLearn;
        void handleController (int cc, int value);
        static std::optional<LearnTarget> targetForKnob (const Knob&);

        // Tocar con el teclado del ordenador (Z S X D C... y Q 2 W 3 E...)
        bool typingPiano = false;
        int typingOctave = 4;
        std::map<int, int> typingHeld;   // tecla -> nota que suena
        int typingNoteForKey (int keyCode) const;
        void releaseTypingNotes();
        void parentHierarchyChanged() override;

        // Tamaño de pantalla (ordenador/tablet o móvil)
        void applyStoredScreenMode();
        void refreshLayout();
        void askScreenMode (std::function<void()> then);

        // Al cerrar la ventana: pregunta si quieres guardar y luego llama a 'quit'
        void requestQuit (std::function<void()> quit);

    private:
        // --- Archivo -----------------------------------------------------------
        void showFileMenu();
        void newProject();
        void openProject();
        void saveProject (std::function<void()> then = {});
        void saveProjectAs (std::function<void()> then = {});
        void checkUnsavedThen (std::function<void()> action);
        // maxSeconds: < 0 = decidir (versión gratis: 1 minuto), 0 = sin límite
        void exportSong (int format, double maxSeconds = -1.0);   // 0 WAV, 1 MP3, 2 FLAC
        void exportSongMidi();
        void exportVideo (int style, juce::Colour colour, int width, int height);
        void showVisualizer();
        void showHistory();
        void exportZip();
        bool loadProjectOrZip (const juce::File&, juce::String& error);
        void recoverPlayed();                 // "Recuperar lo que tocaste"
        void newFromTemplate (const juce::String& id);
        static juce::File findLame();
        void afterProjectLoaded();
        void storePluginStates();
        void restorePlugins();

        // --- Otros ----------------------------------------------------------------
        void showView (View);
        void showAudioSettings();
        void toggleRecording();
        void showMixerPluginMenu (int track);
        void startTutorial();
        void checkAutosaveRecovery();
        void writeAutosave();
        void updateTitle();
        void setStatus (const juce::String&);
        juce::File getAutosaveFile() const;

        // --- Tablets (Android) ------------------------------------------------------
        void shareFile (const juce::File&);
        void importProject();
        juce::Image backgroundCache;            // fondo ya pintado (más rápido)
       #if JUCE_ANDROID
        juce::OpenGLContext openGL;             // dibujar con la tarjeta gráfica
       #endif
        LongPressRightClick longPress;          // mantener pulsado = clic derecho
        juce::ScopedMessageBox shareBox;

        // --- Actualizaciones automáticas ----------------------------------------
        void checkForUpdates (bool userAsked);
        void offerUpdate (const updater::ReleaseInfo&);
        void downloadAndInstall (const updater::ReleaseInfo&);

        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void timerCallback() override;

        StudooLookAndFeel lookAndFeel;
        juce::TooltipWindow tooltipWindow { this, 900 };

        std::unique_ptr<juce::PropertiesFile> settings;
        Project project;
        SampleCache samples;
        AudioEngine engine;
        std::unique_ptr<AutomationRecorder> automationRecorder;   // graba los movimientos de las ruedas
        juce::AudioDeviceManager deviceManager;
        std::unique_ptr<PluginHost> pluginHost;
        std::unique_ptr<AppContext> ctx;

        std::unique_ptr<Toolbar> toolbar;
        juce::OwnedArray<juce::TextButton> viewButtons;
        std::unique_ptr<ChannelRack> channelRack;
        std::unique_ptr<PianoRoll> pianoRoll;
        std::unique_ptr<juce::DocumentWindow> pianoRollWindow;   // el piano roll en una ventana aparte
        int pianoRollChildIndex = -1;
        void setPianoRollFloating (bool);
        std::unique_ptr<BrowserPanel> browser;
        juce::TextButton browserButton;
        bool browserOpen = false;
        void toggleBrowser();
        std::unique_ptr<Playlist> playlist;
        std::unique_ptr<MixerView> mixerView;
        std::unique_ptr<AutomationView> automationView;
        std::unique_ptr<LearnView> learnView;
        std::array<juce::Component*, (size_t) View::numViews> views {};
        View currentView = View::channelRack;
        TutorialOverlay tutorial;
        ProScreen proScreen;

        std::unique_ptr<juce::FileChooser> chooser;
        std::set<int> pendingPlugins, failedPlugins;
        juce::uint32 lastAutosaveVersion = 0, lastGeneration = 0;
        int autosaveCounter = 0;
        juce::String statusMessage;
        int statusTimeout = 0;
        bool updateBusy = false;
        juce::Rectangle<int> statusArea, viewBarArea;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
}
