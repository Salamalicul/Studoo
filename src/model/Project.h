#pragma once
// ============================================================================
//  Project: todos los datos de tu canción.
//
//  - Canales (instrumentos): bombo, caja, 808, sintetizador, samples, plugins...
//  - Patrones: los pasos del secuenciador y las notas del piano roll.
//  - Playlist: dónde se coloca cada patrón a lo largo de la canción.
//  - Mezclador: volumen, panorama y efectos de cada pista.
//  - Automatización: cambios de un control a lo largo del tiempo.
//
//  Todo se guarda en un árbol (juce::ValueTree). Gracias a eso:
//    * Guardar/abrir es convertir el árbol a un archivo y al revés.
//    * Deshacer/rehacer lo hace el "UndoManager", que recuerda cada cambio.
// ============================================================================
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>
#include "Ids.h"
#include "audio/Kits.h"

namespace studoo
{
    enum class ChannelType { sampler, synth, bass808, plugin, audio, patcher };

    juce::String channelTypeToString (ChannelType);
    ChannelType  channelTypeFromString (const juce::String&);

    constexpr int numMixerTracks    = 33; // 0 = Master, 1..32 = pistas
    constexpr int numFxSlots        = 10; // huecos de plugins de efecto en cada pista
    constexpr int numSends          = 3;  // envíos de cada pista

    // Dónde se guarda cada envío (el envío 0 usa los nombres de siempre)
    constexpr int numEqBands        = 4;  // bandas del EQ paramétrico
    inline juce::Identifier peqId (const char* what, int band) { return juce::Identifier (juce::String ("peq") + what + juce::String (band + 1)); }

    inline juce::Identifier sendToId (int i)    { return i == 0 ? juce::Identifier ("sendTo")    : juce::Identifier ("sendTo" + juce::String (i + 1)); }
    inline juce::Identifier sendLevelId (int i) { return i == 0 ? juce::Identifier ("sendLevel") : juce::Identifier ("sendLevel" + juce::String (i + 1)); }

    // Dónde se guarda el plugin de cada hueco (el hueco 0 usa los nombres de siempre)
    inline juce::Identifier fxDescId (int slot)  { return slot == 0 ? juce::Identifier ("pluginDesc")  : juce::Identifier ("pluginDesc" + juce::String (slot)); }
    inline juce::Identifier fxStateId (int slot) { return slot == 0 ? juce::Identifier ("pluginState") : juce::Identifier ("pluginState" + juce::String (slot)); }
    constexpr int numPlaylistTracks = 32;
    constexpr int stepsPerBar       = 16; // 16 semicorcheas = 1 compás
    constexpr int stepsPerBeat      = 4;

    // ------------------------------------------------------------------------
    //  Destino de una automatización, por ejemplo "mixer:3:volume"
    // ------------------------------------------------------------------------
    struct AutomationTarget
    {
        enum class Kind { mixer, channel, project, invalid };
        enum class Param { volume, pan, reverbMix, delayMix, cutoff, eqLow, eqHigh,
                           eqMid, trackFilter, distortion, chorusMix,
                           resonance, lfoRate, lfoAmount, drive, sampleTune, sendLevel, bpm,
                           // Ruedas de la superficie del Patcher (canal patcher o patcher de efectos de una pista)
                           macro1, macro2, macro3, macro4, macro5, macro6, macro7, macro8,
                           invalid };

        static bool isMacro (Param p)  { return (int) p >= (int) Param::macro1 && (int) p <= (int) Param::macro8; }
        static int macroIndex (Param p) { return juce::jlimit (0, 7, (int) p - (int) Param::macro1); }

        // ¿Es un control del instrumento (sinte, 808, sampler, patcher) y no del volumen/pan del canal?
        static bool isInstrumentParam (Param p)
        {
            return p == Param::cutoff || p == Param::resonance || p == Param::lfoRate || p == Param::lfoAmount
                || p == Param::drive || p == Param::sampleTune || isMacro (p);
        }

        Kind kind = Kind::invalid;
        int index = 0;  // número de pista del mezclador o uid del canal
        Param param = Param::invalid;

        static AutomationTarget parse (const juce::String&);
        juce::String toString() const;
        bool isValid() const { return kind != Kind::invalid && param != Param::invalid; }

        static juce::String paramName (Param);
        static juce::Identifier paramId (Param);

        // Convierte un valor 0..1 de la curva al valor real del parámetro y al revés
        static float fromNormalised (Param, float normalised);
        static float toNormalised (Param, float realValue);
    };

    class Project : public juce::ChangeBroadcaster,
                    private juce::ValueTree::Listener
    {
    public:
        Project();
        ~Project() override;

        juce::ValueTree& getState()        { return state; }

        // Compás de la canción (4/4, 3/4, 6/8...): cuántos pasos (semicorcheas) tiene un compás
        static int stepsPerBarOf (const juce::ValueTree& projectState);
        int getStepsPerBar() const         { return stepsPerBarOf (state); }
        juce::UndoManager& getUndo()       { return undoManager; }
        juce::UndoManager* um()            { return &undoManager; }
        void beginTransaction()            { undoManager.beginNewTransaction(); transactionNamed = false; }

        // --- Proyecto completo ----------------------------------------------
        void resetToDefault();
        bool loadFromFile (const juce::File&, juce::String& error);
        bool saveToFile (const juce::File&);
        bool loadFromXmlString (const juce::String& xml, juce::String& error);
        juce::String toXmlString() const;

        // Proyecto con todos sus sonidos en un .zip (para llevarlo a otro ordenador o pasárselo a alguien)
        bool exportZip (const juce::File& zip, juce::String& error);
        // Descomprime un .zip de Studoo en 'folder' y devuelve el proyecto que trae (o nada si no es válido)
        static juce::File extractZip (const juce::File& zip, const juce::File& folder, juce::String& error);

        juce::File getFile() const          { return file; }
        void setFile (const juce::File& f)  { file = f; }
        bool hasUnsavedChanges() const      { return dirty; }
        void markSaved()                    { dirty = false; }
        juce::uint32 getVersion() const     { return version; }
        // Cambia cada vez que se carga un proyecto nuevo (las vistas deben reconectarse)
        juce::uint32 getGeneration() const  { return generation; }
        juce::String getDisplayName() const;

        // --- Secciones del árbol ---------------------------------------------
        juce::ValueTree channels()   { return state.getChildWithName (ids::CHANNELS); }
        juce::ValueTree patterns()   { return state.getChildWithName (ids::PATTERNS); }
        juce::ValueTree playlist()   { return state.getChildWithName (ids::PLAYLIST); }
        juce::ValueTree mixer()      { return state.getChildWithName (ids::MIXER); }
        juce::ValueTree automation() { return state.getChildWithName (ids::AUTOMATION); }

        int newUid();

        // --- Canales -----------------------------------------------------------
        juce::ValueTree addChannel (ChannelType, const juce::String& name, int mixerTrack = 0);
        void removeChannel (int uid);
        juce::ValueTree findChannel (int uid);
        int getChannelIndex (int uid);
        juce::ValueTree findChannelByBuiltin (const juce::String& builtinName);
        juce::ValueTree findChannelByType (ChannelType);

        int  findFreeMixerTrack();

        // --- Kits incluidos ------------------------------------------------------
        juce::ValueTree addKitSound (const kits::KitInfo&, const kits::SoundInfo&);
        void addKit (const kits::KitInfo&);       // añade todos sus sonidos como canales nuevos
        void useKit (const kits::KitInfo&);       // cambia los sonidos de la batería actual (conserva los pasos)
        juce::ValueTree addSynthPreset (const kits::SynthPreset&);
        juce::ValueTree add808Preset (const kits::Bass808Named&);
        // Patcher: un canal con cajas y cables (preset < 0 = uno básico)
        juce::ValueTree addPatcherChannel (int preset);
        // El montaje (PATCH) de un canal patcher o de una pista del mezclador; lo crea si no existe
        juce::ValueTree getOrCreatePatch (juce::ValueTree owner, bool effect);
        // Cambia el montaje entero por un preset (con deshacer)
        void loadPatchPreset (juce::ValueTree owner, int preset, bool effect);

        int  getSelectedChannel();
        void setSelectedChannel (int uid);

        // --- Patrones ----------------------------------------------------------
        juce::ValueTree addPattern (const juce::String& name = {});
        juce::ValueTree duplicatePattern (int uid);
        void removePattern (int uid);
        juce::ValueTree findPattern (int uid);
        juce::ValueTree getCurrentPattern();
        int  getCurrentPatternUid();
        void setCurrentPattern (int uid);

        static int getPatternLength (const juce::ValueTree& pattern);
        bool getStep (const juce::ValueTree& pattern, int channelUid, int step);
        void setStep (juce::ValueTree pattern, int channelUid, int step, bool on);
        // Herramientas de pasos (como en FL Studio)
        void fillSteps (juce::ValueTree pattern, int channelUid, int every);        // enciende 1 de cada 'every'
        void shiftSteps (juce::ValueTree pattern, int channelUid, int delta);       // mueve todo (lo que sale vuelve por el otro lado)
        void randomizeSteps (juce::ValueTree pattern, int channelUid, juce::Random&);
        void clearSteps (juce::ValueTree pattern, int channelUid);
        // Copia un canal (sonido, ajustes, montaje del Patcher...) justo debajo, sin sus notas
        juce::ValueTree cloneChannel (int uid);
        // Editor de pasos: un valor por paso (fuerza 0..100 o tono -24..24)
        int getStepValue (const juce::ValueTree& pattern, int channelUid, int step, const juce::Identifier& which);
        void setStepValue (juce::ValueTree pattern, int channelUid, int step, const juce::Identifier& which, int value);
        static int stepValueDefault (const juce::Identifier& which) { return which == ids::stepVel ? 85 : 0; }
        static int clampStepValue (const juce::Identifier& which, int v)
        {
            return which == ids::stepVel ? juce::jlimit (0, 100, v) : which == ids::stepShift ? juce::jlimit (-50, 50, v) : juce::jlimit (-24, 24, v);
        }
        static int parseStepValue (const juce::String& list, int step, const juce::Identifier& which);
        void clearPattern (juce::ValueTree pattern);
        void loadExampleBeat (juce::ValueTree pattern);

        juce::ValueTree addNote (juce::ValueTree pattern, int channelUid, double start,
                                 double length, int pitch, float velocity = 0.8f);
        static bool patternHasNotes (const juce::ValueTree& pattern, int channelUid);

        // --- Playlist ------------------------------------------------------------
        juce::ValueTree addClip (const juce::String& kind, int ref, int track,
                                 double start, double length, double offset = 0.0);
        double getSongLengthSteps();

        // --- Versiones de la canción (arreglos): varias playlists en el mismo proyecto ---
        juce::String getArrangementName();
        juce::StringArray getArrangementNames();          // la actual primero
        void switchArrangement (const juce::String& name);
        void addArrangement (const juce::String& name, bool copyCurrent);
        void renameArrangement (const juce::String& newName);
        void deleteArrangement (const juce::String& name);  // no se puede borrar la actual

        // --- Mezclador -----------------------------------------------------------
        juce::ValueTree getMixerTrack (int index);

        // --- Automatización ------------------------------------------------------
        juce::ValueTree addAutomationLane (const AutomationTarget&);
        juce::String describeTarget (const AutomationTarget&);

    private:
        void setState (juce::ValueTree newState);
        void ensureStructure();
        static juce::ValueTree createMixerTrack (int index, const juce::String& name);
        juce::ValueTree getStepSet (juce::ValueTree pattern, int channelUid, bool create);

        void changed (bool affectsSavedData);
        void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;
        void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree& child) override       { nameChange (child, {}, true); changed (true); }
        void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree& child, int) override { nameChange (child, {}, false); changed (true); }
        // Historial: le pone nombre al cambio que se está haciendo ("Nota añadida", "Tempo"...)
        void nameChange (const juce::ValueTree& tree, const juce::Identifier& property, bool added);
        void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override        { changed (true); }

        juce::ValueTree state;
        juce::UndoManager undoManager;
        bool transactionNamed = false;   // el cambio actual ya tiene nombre para el historial
        juce::File file;
        bool dirty = false;
        juce::uint32 version = 0, generation = 0;
    };
}
