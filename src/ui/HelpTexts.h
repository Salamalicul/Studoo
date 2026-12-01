#pragma once
// ============================================================================
//  HelpTexts: los textos de ayuda del botón "?" de cada sección.
//  Están todos aquí para que sea fácil corregirlos o ampliarlos.
// ============================================================================

namespace studoo::help
{
    inline constexpr const char* toolbarTitle = "Barra superior";
    inline constexpr const char* toolbarText =
        "Controla la reproducción y los ajustes generales.\n\n"
        "- Archivo (tres rayas): nuevo, abrir, guardar y exportar a WAV o MP3.\n"
        "- Deshacer / Rehacer (flechas): también con Ctrl+Z y Ctrl+Y.\n"
        "- PATRÓN / CANCIÓN: en PATRÓN se repite el patrón que estás editando. "
        "En CANCIÓN suena la playlist completa, de principio a fin (atajo: L).\n"
        "- Reproducir / Parar: también con la BARRA ESPACIADORA.\n"
        "- Grabar (círculo rojo): graba tu voz o un instrumento con el micrófono (atajo: R).\n"
        "- BPM: velocidad de la canción. Arrastra el número o haz doble clic para volver a 140.\n"
        "- Posición: en qué compás y tiempo estás.\n"
        "- Metrónomo: un \"clic\" en cada tiempo (Ctrl+M).\n"
        "- Volumen: volumen general (el mismo que el fader Master del mezclador).\n"
        "- Audio: elige tarjeta de sonido, micrófono y teclado MIDI.\n"
        "- Plugins: busca los plugins VST3 instalados en tu ordenador.";

    inline constexpr const char* rackTitle = "Secuenciador de patrones";
    inline constexpr const char* rackText =
        "Aquí se crean los ritmos. Cada FILA es un canal (un instrumento) y cada CUADRADO un paso. "
        "16 pasos = 1 compás; cada grupo de 4 pasos es un tiempo.\n\n"
        "Pasos:\n"
        "- Clic: encender/apagar. Arrastra para pintar varios. Clic derecho: borrar.\n\n"
        "Cada canal tiene:\n"
        "- Luz verde: silenciar (mute).\n"
        "- Franja de color: el tipo de canal (naranja = batería o sample, azul = sintetizador, morado = 808, "
        "verde = plugin, turquesa = grabación). Se ilumina cuando el canal suena.\n"
        "- Nombre: clic para seleccionarlo y escucharlo. Clic derecho: más opciones "
        "(piano roll, renombrar, cambiar sample, eliminar).\n"
        "- Rueda VOL: volumen. Rueda PAN: izquierda/derecha.\n"
        "- Número: a qué pista del mezclador va su sonido.\n\n"
        "Arriba puedes cambiar de patrón, crear patrones nuevos, elegir la duración (16, 32 o 64 pasos) "
        "y añadir canales: samples, kits de batería, sintetizador, 808 o plugins VST3.\n"
        "\"Swing\": retrasa un poco los pasos pares para que el ritmo baile (20-40% en boom bap y lo-fi).\n"
        "Los patrones pueden durar hasta 16 compases: si son largos, elige arriba qué 4 compases ves.\n"
        "\"Editor de pasos\" (debajo de los canales): cambia la fuerza o el tono de cada golpe del canal elegido.\n\n"
        "SONIDOS INCLUIDOS: en \"+ Añadir\" tienes 18 kits de batería (Trap, Drill, Reggaetón, Phonk, Afrobeat, House, Lo-fi...), "
        "efectos FX, 14 sonidos de sintetizador ya preparados y 6 tipos de 808. "
        "\"Usar este kit\" cambia los sonidos de tu batería por los del kit SIN perder el ritmo que ya has escrito.\n\n"
        "TRUCO: arrastra archivos WAV o MP3 desde tu explorador de archivos hasta aquí para añadirlos como canales.";

    inline constexpr const char* instrumentTitle = "Ajustes del instrumento";
    inline constexpr const char* instrumentText =
        "Aquí cambias cómo suena el canal seleccionado.\n\n"
        "SAMPLER: reproduce un archivo de audio. \"One-shot\" significa que suena entero aunque la nota sea corta "
        "(ideal para batería). \"Nota base\" es la nota en la que el sample suena a su tono original.\n\n"
        "SINTETIZADOR: crea sonido desde cero.\n"
        "- Onda: el \"color\" del sonido (sierra = brillante, cuadrada = hueca, seno = suave, triángulo = dulce).\n"
        "- Ataque, Caída, Sostenido, Relajación (ADSR): cómo empieza, baja, se mantiene y termina el sonido.\n"
        "- Filtro: quita agudos (más bajo = sonido más oscuro). Resonancia: realza la zona del filtro.\n"
        "- Desafinar: separa los dos osciladores para un sonido más ancho.\n\n"
        "808: bajo típico del trap. Caída = cuánto dura; Glide = cuánto tarda en deslizarse de una nota a otra "
        "cuando las notas se solapan; Distorsión = más fuerte y agresivo.\n\n"
        "PLUGIN: pulsa \"Abrir plugin\" para ver sus controles.";

    inline constexpr const char* pianoRollTitle = "Piano roll";
    inline constexpr const char* pianoRollText =
        "Aquí escribes melodías, acordes y líneas de 808 nota a nota.\n\n"
        "- Vertical: la altura de la nota (a la izquierda tienes un piano; haz clic en sus teclas para escucharlas).\n"
        "- Horizontal: el tiempo. Las líneas fuertes marcan los tiempos.\n\n"
        "Cómo se usa:\n"
        "- Clic en un hueco vacío: añade una nota.\n"
        "- Arrastra una nota: muévela. Arrastra su borde derecho: cámbiale la duración.\n"
        "- Clic derecho en una nota: bórrala.\n"
        "- \"Ajuste\": a qué cuadrícula se pegan las notas.\n"
        "- \"Acorde\": añade un acorde completo con un solo clic (mayor = alegre, menor = triste).\n"
        "- \"Cuantizar\": coloca todas las notas del canal justo en la cuadrícula del Ajuste.\n"
        "- \"Seleccionar\" (o Ctrl + arrastrar): elige varias notas para moverlas juntas. Ctrl+C copia, Ctrl+V pega, "
        "Ctrl+B duplica, Supr borra y las flechas suben o bajan el tono.\n"
        "- \"Herramientas\": escalas (las notas que no son de la escala se ven más oscuras), arpegiador, "
        "transponer y exportar o importar MIDI.\n"
        "- \"Grabar notas\": toca un teclado MIDI (o las teclas del piano de la izquierda) mientras suena y se escribe solo.\n"
        "- Zoom: botones − y + abajo a la izquierda, o Ctrl + rueda del ratón.\n"
        "- Sin teclado MIDI: menú ☰ > \"Tocar con el teclado del ordenador\" (Z X C V... y Q W E R...).\n"
        "- Carril VELOCITY (abajo): una barra por nota. Arrástrala para que la nota suene más fuerte o más suave. "
        "Pulsa su nombre para cambiar también el PANORAMA, la AFINACIÓN fina o la MODULACIÓN de cada nota.\n"
        "- \"Slide\": las notas nuevas se deslizan desde la anterior (llevan una flecha).\n"
        "- Notas fantasma: las de los otros canales se ven en su color. Doble clic en una = editar ese canal.\n"
        "- Herramientas > Generar una idea: melodía, bajo, acordes o arpegio en tu escala. También humanizar, "
        "unir y partir notas, acordes por grados (I - V - VI - IV...), rasgueo, voltear e invertir.\n\n"
        "Arriba eliges qué canal (instrumento) estás editando. Las notas son del patrón actual.\n"
        "Para el 808: haz notas largas, y si solapas dos notas el tono se \"desliza\" (glide).";

    inline constexpr const char* playlistTitle = "Playlist (la canción)";
    inline constexpr const char* playlistText =
        "Aquí construyes la canción completa colocando patrones a lo largo del tiempo.\n\n"
        "- Cada cuadrito de la regla es un compás.\n"
        "- Elige arriba qué patrón quieres colocar y haz clic en un hueco vacío.\n"
        "- Arrastra un bloque para moverlo. Arrastra su borde derecho para alargarlo (el patrón se repite).\n"
        "- Clic derecho en un bloque: borrarlo, \"Hacer único\" o \"Convertir a audio\". Doble clic: abrir ese patrón.\n"
        "- Clic en la regla de arriba: mueve el cursor de reproducción. Clic derecho en la regla: marcadores "
        "(Intro, Estribillo...).\n"
        "- Clic en el nombre de una pista: renombrarla o agruparla. El triángulo del grupo lo pliega.\n"
        "- \"Directo\": lanza tus patrones con botones mientras suena, como un DJ.\n\n"
        "Bucle: enciéndelo y arrastra sobre la regla para elegir la zona que se repite. Si grabas con el bucle, "
        "cada vuelta se guarda como una toma (suena la última; clic derecho en otra > \"Quedarme con esta toma\").\n"
        "Editor de audio: clic derecho en una grabación > Editar el audio > Abrir el editor.\n"
        "Bloques de automatización: en \"Colocar\" elige una automatización y haz clic en un hueco. El bloque repite "
        "su curva donde lo pongas; muévelo, alárgalo o cópialo como un patrón. Doble clic: editar la curva.\n\n"
        "IMPORTANTE: para escuchar la playlist pulsa CANCIÓN en la barra superior (o la tecla L).\n\n"
        "Las grabaciones de voz aparecen aquí como bloques verdes, con su forma de onda. Para editarlas:\n"
        "- Arrastra su borde izquierdo para quitar el principio (o el derecho para quitar el final).\n"
        "- Clic derecho (o mantener pulsado): cortar en dos, duplicar, volumen, fundidos, seguir el tempo "
        "(estirar sin cambiar el tono) y cambiar el tono.\n\n"
        "Idea de estructura: Intro (4 compases) - Estribillo (8) - Estrofa (16) - Estribillo (8) - Final (4).";

    inline constexpr const char* mixerTitle = "Mezclador";
    inline constexpr const char* mixerText =
        "El mezclador junta el sonido de todos los canales. Cada canal envía su sonido a una pista "
        "(lo eliges en el secuenciador). Todas las pistas acaban en el MASTER, que es lo que oyes.\n\n"
        "En cada pista, de arriba a abajo:\n"
        "- EQ: sube o baja graves, medios y agudos.\n"
        "- Compresor: iguala el volumen (lo fuerte baja). Umbral = a partir de dónde actúa; "
        "Ratio = cuánto comprime.\n"
        "- Delay: eco sincronizado con el BPM. Tiempo en tiempos de compás (0,75 = corchea con puntillo).\n"
        "- Reverb: sensación de sala o espacio.\n"
        "- Filtro: a la izquierda quita agudos, a la derecha quita graves. Sucio (Distor.): satura el sonido. "
        "Chorus: lo hace más ancho.\n"
        "- Sidechain: elige la pista del bombo y sube la Bajada; esta pista se agachará con cada golpe (el \"bombeo\").\n"
        "- Limitador: no deja que el sonido pase del máximo. El Master lo trae encendido.\n"
        "- FX+: autotune con afinador, puerta de ruido, maximizador, efectos de ritmo (half-time, tartamudeo...), "
        "EQ paramétrico de 4 bandas y envíos 2 y 3.\n"
        "- Clic derecho en cualquier rueda: conectarla a un control MIDI de tu teclado.\n"
        "- \"Analizador\" (arriba): las frecuencias de tu canción.\n"
        "- Envío: manda una copia del sonido a otra pista (por ejemplo, una pista solo con reverb). "
        "Con \"Solo envío\" la pista suena únicamente a través de la otra: así agrupas, por ejemplo, toda la batería.\n"
        "- Plugin: añade un efecto VST3.\n"
        "- PAN: izquierda/derecha. M = silenciar. S = escuchar solo esa pista.\n"
        "- Fader: el volumen. La barra de color muestra el nivel. Si llega arriba del todo, baja el volumen.";

    inline constexpr const char* automationTitle = "Automatización";
    inline constexpr const char* automationText =
        "La automatización mueve un control solo, a lo largo de la canción. Por ejemplo: que la reverb "
        "aumente en el estribillo, que el volumen baje al final (fade out) o que el filtro del "
        "sintetizador se abra poco a poco.\n\n"
        "- Pulsa \"Nueva\" y elige qué control quieres automatizar.\n"
        "- La línea naranja es el valor: arriba = máximo, abajo = mínimo.\n"
        "- Clic en un hueco: añade un punto. Arrastra un punto para moverlo. Clic derecho: borrarlo.\n\n"
        "IMPORTANTE: la automatización solo actúa en modo CANCIÓN.";

    inline constexpr const char* learnTitle = "Aprende";
    inline constexpr const char* learnText =
        "Todo para aprender a producir, de cero a terminar canciones. Tiene cuatro pestañas:\n\n"
        "- Ruta: 61 lecciones en 9 niveles, con ilustraciones animadas, retos que Studoo comprueba solo, "
        "un test al final y bases de 11 géneros para cargar y cambiar.\n"
        "- Juegos: entrena el oído (instrumentos, notas, acordes y géneros).\n"
        "- Logros: tu racha de días practicando, tus estadísticas y tus medallas.\n"
        "- Diccionario: busca cualquier palabra (808, reverb, sidechain...) y la lección donde se explica.\n\n"
        "Practica un poco cada día para no perder la racha. "
        "El botón \"Tutorial guiado\" te lleva paso a paso por Studoo para hacer tu primer beat.";

    inline constexpr const char* shortcutsTitle = "Atajos de teclado";
    inline constexpr const char* shortcutsText =
        "Espacio: reproducir / parar\n"
        "L: cambiar entre PATRÓN y CANCIÓN\n"
        "R: grabar\n"
        "Ctrl+M: metrónomo\n\n"
        "Ctrl+Z: deshacer\n"
        "Ctrl+Y (o Ctrl+Mayús+Z): rehacer\n\n"
        "Ctrl+N: proyecto nuevo\n"
        "Ctrl+O: abrir proyecto\n"
        "Ctrl+S: guardar\n"
        "Ctrl+Mayús+S: guardar como\n"
        "Ctrl+E: exportar a WAV\n\n"
        "F5: playlist\n"
        "F6: secuenciador\n"
        "F7: piano roll\n"
        "F8: automatización\n"
        "F9: mezclador\n"
        "\nPiano roll: Ctrl+A seleccionar todo, Ctrl+C copiar, Ctrl+X cortar, Ctrl+V pegar, Ctrl+B duplicar, "
        "Supr borrar, flechas arriba/abajo transponer, Ctrl + rueda zoom.\n"
        "Teclado como piano (menú ☰): Z X C V B N M y Q W E R T Y U son notas; flechas izquierda/derecha cambian la octava.\n"
        "F1: aprende";
}
