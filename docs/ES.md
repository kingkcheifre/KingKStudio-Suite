# Tu primera canción con KingKStudio
**Beta experimental para Windows.** Guarda con frecuencia y mantén copias independientes. Puede haber cierres inesperados, cortes de audio, incompatibilidades de controladores o complementos, funciones parciales, problemas de escala y errores al recuperar proyectos. Conserva un sistema probado para trabajos críticos. Sin afiliación con Image-Line, Focusrite, Toontrack ni Steven Slate. Lee [Instalación](INSTALL.md). Se conservan los nombres de los botones en inglés para que puedas localizarlos.

## Conectar y escuchar
Una estación de audio digital o DAW permite grabar, ordenar y mezclar sonidos. Un instrumento genera sonido a partir de notas. Un efecto procesa el sonido que recibe. La aplicación independiente controla el dispositivo. En VST3 lo controla el programa anfitrión.
1. Baja el volumen y conecta auriculares. Usa una entrada de micrófono para la voz o la entrada de instrumento con INST para la guitarra. Abre Audio Setup. Con una Scarlett selecciona Focusrite USB ASIO si está instalado, la entrada física que recibe señal y la salida estéreo de los auriculares. También puedes probar Windows Audio.
2. Empieza con 48 kHz y 256 muestras. La frecuencia indica cuántas muestras se procesan por segundo. Un búfer pequeño reduce el retardo. Si oyes chasquidos, auméntalo. Usa la misma frecuencia que la interfaz. Activa el teclado MIDI si tienes uno.
3. Elige la entrada en un canal del mezclador y ármalo para grabar. Activa la monitorización para escuchar. Evita escuchar a la vez la señal directa y la del programa. Aleja el micrófono de los altavoces y baja la ganancia antes de llegar al rojo.

## Encontrar complementos
En Plugin Manager añade rutas VST3 con + Folder. Scan folder analiza una carpeta y Scan all las analiza todas. Usa Rescan selected después de actualizar y New only para buscar novedades. Busca por nombre, edita categoría y etiquetas, guarda y marca Favorite. Desactiva los complementos problemáticos. Si falta alguno comprueba su ubicación y arquitectura, reinstálalo desde el proveedor y repite el análisis. Analizar no instala ni actualiza programas. Arrastra instrumentos al Beat Rack y efectos a las ranuras del mezclador. Guarda una copia antes de sustituir un complemento ausente.

## Ocho compases
1. Pulsa New, fija 100 BPM y selecciona 4/4 en el control de compás. Cuatro pulsos forman un compás.
2. En Beat Rack usa los sonidos iniciales o carga KingKDrums. Con filas independientes activa el bombo en 1 y 9, la caja en 5 y 13 y el charles en pasos alternos. Con KKD usa diferentes notas en Piano Roll. Selecciona Pattern. Espacio inicia o detiene. Pause conserva la posición.
3. Selecciona otro patrón y añade un piano de fábrica. Activa el teclado del ordenador, selecciona el piano y toca Z X C. En Piano Roll dibuja do, mi y sol a la vez. Alarga las notas arrastrando sus extremos. También puedes grabar con un teclado MIDI.
4. Coloca copias del patrón de batería durante ocho compases en Playlist. Coloca el piano en otra pista. Usa Song para escuchar ambos. La pista determina **cuándo** suena un clip. El número del mezclador determina **por dónde** pasa el sonido. Mover el clip a otra pista no cambia sus efectos.
5. Envía la batería al canal 1 y el piano al 2. Ajusta volumen y panorama. Arrastra los puntos del ecualizador integrado para modificar frecuencias. Un bus agrupa señales y un envío permite procesarlas en paralelo. Evita realimentar el bus.
6. Prepara otra entrada y graba voz o guitarra. Detén la grabación y haz doble clic en la onda. En Audio Clip Editor elige el canal, baja la ganancia, centra el panorama y suaviza los extremos con fundidos. Usa la escucha previa, el zoom y el desplazamiento. Start y End Cut recortan la reproducción. Velocidad, tono y estiramiento pueden producir artefactos. Compara con Bypass. Conserva el archivo original.
7. Añade un efecto de voz o guitarra al canal asignado. Equilibra el volumen sin saturar Master. Puedes cambiar el tema en ajustes. Usa Save as en una carpeta nueva. Vuelve a abrir el proyecto y escucha un fragmento. Exporta la canción en WAV o exporta pistas separadas y comprueba cada archivo.

## KingKVox para voces
Inserta KingKVox en el canal vocal y prueba un preajuste. Observa entrada, salida y reducción de ganancia. Compara a igual volumen. Arrastra módulos y deja el limitador al final.
- Canto limpio — puerta suave, filtro de graves, pequeños recortes de EQ, compresión ligera y sala corta.
- Rap y R&B — reduce las eses con el de-esser y añade saturación suave y eco sincronizado.
- Voz melódica — elige tonalidad y escala antes de corregir. Comienza despacio conservando formantes. Una respuesta rápida acentúa el efecto.
- Metalcore — abre la puerta para conservar finales, controla picos y mezcla color o doblaje. El procesador no sustituye una técnica vocal segura ni el buen uso del micrófono.
- Ambiente — combina chorus, reverberación larga y repeticiones suaves sin perder claridad.

## KingKGuitar para guitarra y bajo
Conecta el instrumento, usa el afinador y ajusta la entrada sin saturar. Las opciones son Warden 6505, Dual Wrecktifier, Fang 5150 III, Fried-Man EB-100, Kingsman CJM800, Tangerine Rockverb, Petrol VH4, SLO Jam-100, Bender Twin Reverb, Dolan JC-120, Pegam SVT y Vøx Crown 30. Los nombres no garantizan una captura concreta. Sin el archivo correspondiente se usa procesamiento algorítmico. Arrastra pedales para insertarlos o cambiar el orden. Pulsa el interruptor para desactivarlos.
- Metal moderno — puerta de ruido, refuerzo con poca distorsión, ganancia alta y pantalla definida. Reduce la ganancia si los ataques se confunden.
- Solista de metalcore — realza medios y añade eco y reverberación corta. Ambiente limpio — amplificador limpio, chorus y reverberación larga. Rock clásico — saturación moderada y overdrive suave. Bajo — compresión, Pegam, pantalla de bajo y EQ ligera.
- NAM representa equipos mediante redes neuronales. Busca una captura mono compatible de un creador autorizado, lee su licencia y descarga el archivo .nam. Pulsa **Load NAM**, elige el modelo, comprueba el nombre y ajusta la entrada. No hace falta otro complemento NAM. Un pedal puede necesitar amplificador. Una captura solo de amplificador suele necesitar pantalla. Si ya incluye altavoz desactiva la pantalla adicional antes de escuchar. No se garantiza la detección automática.
- Una respuesta a impulsos o IR reproduce la coloración lineal del altavoz y el micrófono. Comprueba la licencia incluso en colecciones gratuitas. En Cabinet / Custom IR selecciona una pantalla local si está disponible o pulsa **Load WAV IR**, elige un WAV y ajusta Cabinet. Empieza con WAV PCM mono o estéreo a 44,1 o 48 kHz. El motor convierte la frecuencia. Otras variantes requieren comprobación. Usa Parallel Rig B y mezcla con Parallel. Guarda el equipo con Save As en formato .kkg. Si mueves una IR, vuelve a cargarla y guarda de nuevo. No se incluyen capturas ni pantallas externas.

## KingKDrums
Abre la versión independiente para tocar con ratón o MIDI o carga el instrumento VST3 en Beat Rack. Prueba la batería acústica, explora discos locales o externos, escucha muestras y arrástralas a una pieza. Guarda una copia antes de reemplazar o superponer sonidos. Para batería electrónica puedes usar tus propias muestras.
1. Selecciona una carpeta de confianza, un ZIP o un SFZ. Ejemplo de organización

    My Drum Kit/
      Kick/Velocity 01/Kick_Vel01_RR01.wav
      Kick/Velocity 02/Kick_Vel02_RR01.wav
      Snare/Center/   Snare/Rimshot/   Snare/Sidestick/
      Toms/Rack/   Toms/Floor/
      HiHat/Closed/   HiHat/Open/   HiHat/Pedal/
      Cymbals/Crash/   Cymbals/Ride/
      Room/   Overheads/

2. Revisa cada asignación sugerida por nombre y carpeta. Escucha y corrige micrófono, articulación, intensidad MIDI de 1 a 127 y orden de variación antes de importar. Round robin alterna tomas. Prueba CC4 para la apertura del charles y un golpe cerrado para cortar el abierto. Guarda el kit y conserva los originales.
3. Ajusta notas en Mapping o MIDI Learn. El subconjunto SFZ lee group, region, key o lokey numéricos, lovel, hivel, seq_position y rutas relativas. Los perfiles parciales de Superior 3, EZdrummer 3 y SSD5/GM traducen notas. No se admiten contenedores protegidos EZX, SDX ni SSD. Usa el instrumento original autorizado en el anfitrión o exportaciones WAV permitidas.
4. En Grooves elige un estilo y prueba las flechas. Edita golpes, importa o exporta MIDI y ajusta la humanización. Conserva la semilla para repetir la interpretación o cámbiala para crear otra. Asigna teclas o el teclado numérico, selecciona la batería y graba un redoble. Algunos teclados y anfitriones limitan las teclas simultáneas.
5. Abre el mezclador inferior. Ajusta afinación, envolventes, EQ, panorama, silencios y niveles. Stereo mezcla todo. Para separar canales selecciona varias salidas y **Split KKD to Mixer** en KKS. Escucha por separado bombo, caja y ambiente. Procesa cada canal y exporta la mezcla o las pistas. En otros anfitriones activa los pares adicionales.

## Archivos y otros programas
Usa Save para cambios y Save as para versiones. Copia junto al proyecto las grabaciones, muestras, preajustes, IR y modelos cuando esté permitido. El proyecto por sí solo no garantiza portabilidad. Si falta un archivo restaura su ruta original, vuelve a vincular la muestra o selecciónala otra vez y guarda una copia. Si falla, recupera una copia fechada. El MIDI de KKD contiene eventos y no audio.

Instala VST3 y vuelve a analizar. En FL Studio busca Manage plugins, en Live las preferencias de Plug-Ins, en Cubase VST Plug-in Manager, en REAPER Preferences > VST, en Studio One Locations > VST Plug-Ins, en Bitwig Locations, en Mixcraft las preferencias de complementos y en versiones compatibles de Reason el administrador de complementos. Los menús dependen de la versión. KKD va en una pista de instrumento y KKG o KKV en una ranura de audio. Son orientaciones sin certificación de compatibilidad. No se incluyen AU ni AAX.

## Licencias
El software original se distribuye bajo AGPL-3.0-only. El nombre y el logotipo de KingKStudio se reservan por separado. Consulta Notices/TRADEMARKS.md y Notices/COPYRIGHT.md en la instalación.


## Playlist v1.0.1
En Select, pulsa un patrón o clip de audio y después un espacio vacío para colocar otra instancia. Arrastra el clip para moverlo o su borde derecho para ajustar la duración. Usa la rueda para ampliar alrededor del puntero y las barras inferior y derecha para desplazarte.

## v1.0.2 beta — Flujo de trabajo y contenido
216 muestras originales de KingKStudio bajo AGPL-3.0-only, incluidas 16 nuevas de síntesis propia. Consulte Notices/SampleManifest.json y MDA-LICENSE.txt. Sin voces ni bancos comerciales. Un clic reproduce hasta 30 segundos. Auto, volumen y Stop controlan la escucha. Arrastre al Playlist o Beat Rack. Soltar sobre el nombre de un canal de muestras sustituye su sonido. Escape cancela. Búsqueda en segundo plano hasta 5000 coincidencias en ocho niveles.
El componente opcional MIT incluye mda JX10 y mda Limiter de Paul Kellett. Omítalo si ya tiene mda. Requiere Visual C++ x64 de Microsoft. Explore KingKStudio Extras en VST3 desde Plugin Manager. NEW identifica novedades. Mark reviewed confirma la revisión. Doble clic para insertar.
Export Audio admite WAV de 16/24 bits o flotante de 32 bits y OGG Vorbis sin campo de copyright. Sin codificador MP3. Indique inicio y fin en segundos, frecuencia, mono o estéreo, pistas separadas y metadatos. La normalización por archivo usa espacio temporal. El pico se mide antes de codificar. La pantalla de inicio dura un segundo más.
Pruebas de grabación simuladas. Pendientes ASIO físico y actualización real con administrador. Instalador sin firma. Si Avast CyberCapture interrumpe la instalación, mantenga la protección, espere el análisis, verifique SHA256SUMS.txt y comunique el bloqueo. Haga copias de seguridad antes de actualizar.
