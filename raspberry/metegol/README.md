# Metegol (Raspberry Pi Pico)

Puerto de Metegol para correr standalone en el mismo mueble físico que ya
tiene `raspberry/tira` (TiraColors), reusando exactamente su hardware:
Raspberry Pi Pico + MicroPython, sin ESP-NOW ni joysticks inalámbricos — acá
los 2 jugadores usan los botones cableados directo al mueble.

## Hardware reusado del mueble (de `raspberry/tira`)

- **Tira WS2812B**: GPIO15, mismo programa PIO (timing 8MHz, T1=2/T2=5/T3=3)
  que `raspberry/tira/leds.py`. Metegol usa su propia tira de 2 metros / 288
  LEDs (el doble de densidad que la de 144 del mueble de TiraColors) — todas
  las distancias de la cancha (arquero, recorrido de patada, slots del
  marcador) y la velocidad de la pelota están escaladas x2 respecto del
  puerto ESP32 (144 LEDs) para que la cancha se vea proporcionalmente igual y
  la pelota/animaciones se muevan a la misma velocidad real en los mismos 2
  metros. Además, cada jugador ahora ocupa `PLAYER_WIDTH_LEDS = 2` LEDs
  consecutivos en vez de 1 (la pelota sigue ocupando 1 solo LED); la
  detección de choque con la pelota también se ensanchó para cubrir esos 2
  LEDs, así no se puede "atravesar" al jugador por el LED que antes no se
  chequeaba.
- **Botones**: los mismos 4 GPIO que usa TiraColors, remapeados a los 2
  botones lógicos de Metegol por equipo:
  - Equipo 0 (jugador 1 del mueble): GPIO12 → botón 0 (arquero+defensores),
    GPIO9 → botón 1 (delanteros).
  - Equipo 1 (jugador 2 del mueble): GPIO19 → botón 0, GPIO22 → botón 1.
  - Misma polaridad que el original (`value()==1` = presionado) y mismo
    filtro anti-rebote (`bfilter=1`).
  - Dentro de cada equipo, los 2 grupos (arquero+defensores / delanteros) se
    bloquean entre sí: si uno está pateando, el botón del otro no hace nada
    hasta que termine toda su animación (amague+patada+vuelta) y vuelva a
    reposo.
- **`lightSignals` (tira secundaria de 23 LEDs en GPIO14)**: a diferencia de
  TiraColors (indicador de "atraso" + luces de victoria por color), acá se
  usa como marca fija de qué color es cada player: los 9 LEDs de la
  izquierda (índices 0-8) quedan del color del equipo 0, los 9 de la derecha
  (14-22) del equipo 1, y los 5 del centro (9-13) siempre en blanco. No
  reacciona al estado del juego — se pone una sola vez al arrancar
  (`light_signals.py`).

## Diferencias respecto al puerto original de esta sesión

- **Lados invertidos**: acá el equipo 0 (GPIO12/9) defiende el arco
  **derecho** y ataca hacia la izquierda; el equipo 1 (GPIO19/22) defiende el
  **izquierdo** y ataca hacia la derecha — al revés que en `Metegol.cpp`
  (ESP32), donde el equipo 0 defiende la izquierda. El cableado de botones no
  cambió, solo qué lado de la cancha le toca a cada equipo. El marcador seguí
  la misma regla ("cada equipo en su propio arco"), así que sus slots también
  quedaron invertidos: equipo 0 a la derecha, equipo 1 a la izquierda.
- **Bloqueo entre grupos** (arriba): esta regla solo está en este puerto de
  Raspberry, no en `app/main/Metegol.cpp` — ahí los dos grupos de un mismo
  equipo pueden patear en simultáneo.
- **Vuelta más lenta y más tenue**: la 3ra fase de la patada (volver al home)
  dura el doble (`MG_RETURN_MS = 300`, era 150) y se dibuja más apagada que
  el reposo/amague normal (`MG_RETURN_BRIGHTNESS = 6`, contra
  `MG_IDLE_BRIGHTNESS = 13`). Tampoco está en la versión ESP32, donde las 3
  fases comparten el mismo brillo tenue.
- **LED lejano 100% opaco en reposo**: mientras un jugador está quieto
  (`MG_STATE_IDLE`, no en amague/patada/vuelta), de sus 2 LEDs el que está
  más lejos de la pelota se dibuja a full brillo y el más cercano queda tenue
  como siempre. Tampoco está en el ESP32 (ahí el jugador es 1 solo LED).
- **Fondo verde muy tenue**: `BG_COLOR = (0, 1, 0)` en vez de negro puro — acá
  no hay un brillo global tipo `FastLED.setBrightness()` que lo atenúe de
  nuevo, así que ese mínimo valor ya se ve como un verde apenas perceptible.
- **Marca de los arcos**: el primer y el último LED de la tira quedan
  siempre en blanco 100% opaco (`GOALPOST_COLOR = (255, 255, 255)`), como
  referencia visual de dónde están los arcos. Se dibuja en `render_frame()`
  y en la intro de arranque; las pantallas de gol/marcador/game over pintan
  toda la tira por su cuenta y no lo incluyen.
- **Pelota con sub-pixel**: en vez de redondear la posición de la pelota a un
  único LED, `draw_ball()` reparte el brillo entre los 2 LEDs vecinos según
  la parte fraccionaria de `ball_pos` — el LED hacia el que se dirige se va
  "alfeando" (crece de 0% a 100%) y el que deja atrás se va apagando (de
  100% a 0%). Se nota sobre todo a velocidad baja, donde antes se veía
  saltar de LED en LED; a velocidad alta no cambia mucho la percepción.
  (Se probó antes un efecto de chispas verdes al patear y se sacó por
  completo: no quedó nada de esa lógica en el código.)
- **Marcador**: dura el doble que al principio (`MG_SCOREBOARD_MS = 3000`,
  `MG_GAMEOVER_SCORE_MS = 4000`); los slots vacíos ahora quedan
  completamente apagados (`EMPTY_SLOT_COLOR = (0, 0, 0)`, antes un gris
  blancuzco) en vez de visibles, y el slot del gol recién anotado titila
  entre su color y apagado mientras se muestra el marcador. Cada vez que ese
  slot se enciende (cada "titileo") suena un tonito corto y descendente
  (`MG_SCORE_BLINK_TONE_FREQ_START = 150` → `MG_SCORE_BLINK_TONE_FREQ_END = 50`
  en `MG_SCORE_BLINK_TONE_MS = 40`, vía `Buzzer.play_sweep()`) en el buzzer
  del equipo que anotó. Cada slot también es el doble de ancho que al
  principio (`MG_SCORE_SLOT_WIDTH = 20`, la separación entre slots no
  cambió).
- **Festejo final (game over) totalmente distinto al ESP32**: en vez de un
  crecimiento desde el centro que termina en una pausa fija y reinicio
  automático, acá una wave de `MG_GAMEOVER_WAVE_WIDTH = 50` LEDs del color
  del ganador recorre la tira en `MG_GAMEOVER_WAVE_MS = 3000` ms — del primer
  al último LED si ganó el equipo azul, del último al primero si ganó el
  rojo — y en cuanto llega al final vuelve a arrancar desde el principio en
  loop infinito. La PRIMERA pasada arranca con toda la tira apagada: la wave
  va "revelando" los LEDs a su paso (quedan en el nivel "casi apagado"
  `MG_GAMEOVER_WAVE_BASE = 8` una vez que ya pasó por ahí) y los que todavía
  no alcanzó se quedan negros; de la segunda pasada en adelante ese revelado
  ya no se resetea — toda la tira arranca directo en ese nivel tenue y la
  wave solo viaja por encima, sin volver a apagarse. Dentro de la wave el
  brillo va de ese mismo "casi apagado" en sus bordes a 100% opaco en el
  centro. Los botones quedan totalmente inactivos durante ese primer ciclo
  (3 segundos); pasado ese primer ciclo, cualquier botón de cualquier equipo
  arranca un partido nuevo (ya no hay reinicio automático por tiempo).
- **Melodía de gol**: `GOAL_NOTES` (unos 660ms), suena en cada gol vía
  `Jingle`, en los 2 buzzers a la vez. Como dura bastante menos que
  `MG_GOAL_GROW_MS = 1200` (el crecimiento del festejo, antes de pasar al
  marcador), siempre termina antes de que arranque el titileo del marcador.
  Igual, por las dudas, `draw_scoreboard()` no deja sonar el tonito del
  titileo mientras `jingle.is_playing()` sea verdadero, así nunca se pisan
  aunque se cambien las duraciones más adelante.
- **Buzzers**: 2 PWM, uno por equipo — GPIO0 (equipo 0) y GPIO1 (equipo 1),
  igual que `raspberry/tira/audioSource.py`. Estos 2 pines comparten el
  mismo slice de PWM del RP2040 (`slice = gpio // 2`), y ahí la frecuencia
  es una propiedad de todo el slice, no de cada pin por separado: **no
  pueden sonar 2 tonos con frecuencias distintas al mismo tiempo** en estos
  2 pines (se probó una intro con 2 melodías simultáneas —una por buzzer— y
  una le pisaba la frecuencia a la otra; se descartó esa idea por esta
  limitación de hardware, no de código).
- **Intro de arranque de partido**: exclusiva de este puerto, no está en el
  ESP32. `MG_PHASE_INTRO_PLAYERS` solo corre dentro de `begin()` (al
  arrancar la Pico y cada vez que se reinicia un partido completo con el
  marcador en 0-0 — nunca entre gol y gol); con la cancha ya visible (grass
  + arcos), los 12 jugadores van saliendo del centro de la tira a su lugar:
  primero los 2 arqueros, y después el resto de los jugadores de campo del
  más lejano al más cercano al centro de la tira (los delanteros de cada
  extremo salen antes que los defensores, que terminan siendo los últimos).
  Sale un jugador nuevo cada `MG_INTRO_STAGGER_MS = 200` ms sin esperar a
  que el anterior haya llegado — como cada caminata individual dura
  `MG_INTRO_PLAYER_MS = 1400` ms (bien lento y bastante más que el
  stagger), quedan varios caminando superpuestos a la vez. La pelota no se
  dibuja todavía. Mientras tanto suena `INTRO_NOTES` (la RTTTL "Dallas",
  traducida con el nuevo helper `rtttl_to_notes()`, ver abajo) en los 2
  buzzers a la vez, como toda melodía en este puerto.
- **Pelota rebotando en el centro al reanudar**: `MG_PHASE_INTRO_BALL` ya no
  es exclusiva del arranque de partido — se reutiliza también después de
  cada gol. En cuanto termina la intro de jugadores (o, tras un gol, en
  cuanto termina la pausa `MG_PHASE_RESTART_WAIT`), la pelota aparece en el
  centro y rebota sola (sin fricción, sin ser gol) entre los homes de los 2
  jugadores más cercanos al centro (uno de cada equipo) a
  `MG_INTRO_BALL_SPEED` LEDs/tick. Los botones ya funcionan normal acá; en
  cuanto algún jugador la conecta, esa patada le da su velocidad real (misma
  fórmula de fuerza de siempre) y el juego pasa a `MG_PHASE_PLAY` como una
  jugada más. Ya no existe el saque clásico hacia un lado fijo
  (`launch_from_center`/`next_kickoff_dir` del arranque de partido y
  `relaunch_toward_goal`/`MG_BALL_GOAL_PCT` del saque post-gol se sacaron
  los dos): todo saque, sea al principio del partido o después de un gol,
  sale de este mismo rebote en el centro.
- **`rtttl_to_notes(rtttl)`**: parser RTTTL chico agregado en `main.py` que
  traduce un string RTTTL completo (nombre, `d=`/`o=`/`b=`, notas con
  duración/sostenido/octava/puntillo) a una lista de `(freq_hz, dur_ms)`
  reproducible con `Jingle` — evita traducir a mano cada RTTTL que se quiera
  usar (como se había hecho antes para `GOAL_NOTES`).
- **Chispas blancas en el festejo de gol**: `trigger_goal()` larga
  `MG_GOAL_SPARK_COUNT = 6` partículas blancas desde el arco donde entró la
  pelota, viajando hacia el centro (frenando con `MG_GOAL_SPARK_DECEL = 0.92`,
  bastante más brusco que la fricción de la pelota); al casi detenerse se
  van fundiendo a negro en `MG_GOAL_SPARK_FADE_MS = 250` ms. Se dibujan en
  `draw_goal_sparks()`, llamado al final de `update_goal_celebration()` —
  por encima de todo lo demás del frame (el crecimiento del color del que
  anotó y el fade de los jugadores del equipo que lo recibió).

## Qué NO se reusó

- **Motor RTTTL en vivo**: el ESP32 usa la librería `NonBlockingRTTTL`, que
  interpreta y reproduce un RTTTL nota a nota en tiempo real. Acá no existe
  algo así: `rtttl_to_notes()` resuelve todo el string a una lista de
  `(freq_hz, dur_ms)` una sola vez (al importar el módulo), y de ahí en más
  todos los sonidos de Metegol —incluidos los que no vienen de un RTTTL,
  como los 5 niveles de golpe— son tonos PWM directos (`freq()`/`duty_u16()`
  vía `Buzzer`/`Jingle`), en la misma línea que ya usa `audioSource.py`.
- **Modo 1 jugador / IA**: en el ESP32 se activa detectando si un joystick
  inalámbrico dejó de mandar paquetes. Acá los 2 controles son botones
  cableados siempre presentes — no hay forma de "detectar" que falta un
  jugador — así que ese modo no se portó. Si se quiere un modo 1P, habría que
  agregar un gesto o botón dedicado para activarlo a mano.

## Lógica del juego

Es una traducción directa de `app/main/Metegol.cpp`/`.h`: misma formación
(arqueros a 5 LEDs de cada punta, resto de los jugadores intercalados),
misma animación de patada en 3 fases (amague/patada/vuelta), misma física de
pelota con fricción y piso de velocidad, mismo marcador de 5+5 slots y mismo
festejo de gol / game over a los 5 goles. Ver `docs/Metegol.md` en la raíz
del repo para el detalle completo de las reglas — son las mismas acá.

## Archivos

- `leds.py` — driver WS2812 (PIO), API en RGB directo.
- `buzzer.py` — wrapper de PWM por buzzer con apagado no bloqueante por timer.
- `light_signals.py` — tira secundaria (GPIO14): marca fija de color por
  player + centro blanco.
- `main.py` — lógica completa del juego + loop principal (leer botones,
  actualizar juego, actualizar sonido).

## Instalar en la Pico

Copiar los 4 archivos (`leds.py`, `buzzer.py`, `light_signals.py`,
`main.py`) a la raíz del sistema de archivos de la Raspberry Pi Pico (por
ejemplo con Thonny), igual que se hace con los archivos de `raspberry/tira`
para correr TiraColors. MicroPython ejecuta `main.py` automáticamente al
bootear.
