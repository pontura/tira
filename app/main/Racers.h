#pragma once
#include "GameBase.h"

// ── Nave ──────────────────────────────────────────────────────────────
// La nave ocupa RC_CAR_LEN LEDs, centrados en RC_CAR_CENTER (fija en la
// pantalla: no se mueve físicamente, es la pista la que "pasa" por abajo —
// ver trackPos). El último, el que mira hacia adelante (RC_CAR_FRONT), es
// blanco y titila marcando la velocidad actual (ver RC_FRONT_BLINK_*). Los
// otros RC_TRAIL_LEN LEDs son el "rastro" de color: el que queda justo
// detrás del blanco siempre muestra carHue, el color elegido con el tiltX en
// este instante (ver onAnalog); a medida que la nave avanza, ese color se va
// corriendo hacia los LEDs de atrás (1 lugar por cada LED de distancia
// recorrida — ver hueTrail/shiftAccum en update()), como una estela de
// pintura que va quedando atrás. Las chispas (ver abajo) siempre usan
// carHue directamente, nunca un color de la estela.
#define RC_CAR_LEN       6
#define RC_TRAIL_LEN     (RC_CAR_LEN - 1)   // = 5, LEDs de color (todos salvo el blanco del frente)
#define RC_CAR_CENTER    20
// El frente (el lado que "choca" con la pista que viene) es el extremo
// derecho del bloque: todo lo que queda más a la derecha en la tira es pista
// todavía no recorrida; lo que queda a la izquierda ya pasó por debajo.
#define RC_CAR_FRONT     (RC_CAR_CENTER + RC_CAR_LEN / 2 - 1)  // = 22

// La gama de colores jugable (y la de la pista, para que siempre se pueda
// matchear) no es la rueda completa: va de rojo (hue 0) a -90° de
// inclinación hasta azul (hue 160 en la paleta "rainbow" de FastLED) a
// +90°, pasando en el medio por amarillo y verde — un arco lineal, no un
// círculo, así que el hue no "da la vuelta" por el magenta.
#define RC_HUE_RANGE_MAX   160

// El LED del frente titila entre blanco y apagado; el período del titileo
// interpola entre estos extremos según la velocidad actual (ver update()):
// al mínimo de velocidad, titila lento (RC_FRONT_BLINK_MS_SLOW); al máximo,
// rápido (RC_FRONT_BLINK_MS_FAST).
#define RC_FRONT_BLINK_MS_SLOW   600
#define RC_FRONT_BLINK_MS_FAST    80

// ── Chispas ───────────────────────────────────────────────────────────
// Mismo patrón que las chispas de TiraHero: salen desde atrás de la nave,
// viajan hacia atrás (alejándose, nunca cruzan al frente) y se van apagando
// a medida que se alejan, hasta su maxDist. Su velocidad es propia
// (RC_SPARK_SPEED_MIN/MAX), disociada por completo de la velocidad actual
// de la nave (speed) — si escalara con speed, a velocidad alta de la nave
// las chispas saldrían demasiado rápido para verse. Salen de a una por 2
// motivos:
//  - Una rotación notoria del control (tiltX cambia de ángulo más de
//    RC_SPARK_ROTATION_DEG grados entre 2 lecturas consecutivas, no el
//    temblor normal de la mano) — ver onAnalog.
//  - Mientras la nave está dentro de un bloque (curva): ahí salen sin parar,
//    una por tick de update(), mucha más densidad que las de rotación.
#define RC_SPARK_SPEED_MIN       0.01f  // LEDs/ms
#define RC_SPARK_SPEED_MAX       0.04f  // LEDs/ms
#define RC_SPARK_ROTATION_DEG    5.0f
#define RC_MAX_SPARKS              16
#define RC_SPARK_DIST_MIN           4
#define RC_SPARK_DIST_RANGE        12   // maxDist = RC_SPARK_DIST_MIN + random(0, RC_SPARK_DIST_RANGE)

// ── Pista ────────────────────────────────────────────────────────────
// La pista es infinita y se representa cromáticamente: cada RC_CURVE_PERIOD
// LEDs de distancia recorrida arranca una curva (el resto del período, hasta
// completar RC_CURVE_PERIOD, es recta). Todo se genera de forma
// determinística a partir del índice de la curva (ver curveLenFor/curveHue/
// curveEndHue en el .cpp), así no hace falta guardar historial para que la
// pista siga para siempre.
#define RC_CURVE_PERIOD      200
// Largo de cada curva: al azar entre estos dos, distinto para cada curva.
#define RC_CURVE_LEN_MIN      10
#define RC_CURVE_LEN_MAX     100
// Una curva de RC_CURVE_FLAT_MAX_LEN LEDs o menos queda de un solo color
// (plana, sin degradé) en vez de ir cambiando de un hue a otro.
#define RC_CURVE_FLAT_MAX_LEN 20
// Qué tan pronunciado es el cambio de color dentro de una curva (la
// distancia de hue entre su principio y su final, 0-RC_HUE_RANGE_MAX):
// empieza chico (RC_HUE_SPREAD_MIN) en las primeras curvas y crece hasta RC_HUE_SPREAD_MAX
// a lo largo de RC_HUE_SPREAD_RAMP_CURVES curvas, quedando ahí de ahí en más
// — así al principio las curvas son suaves y más adelante se ponen bruscas.
#define RC_HUE_SPREAD_MIN        6
#define RC_HUE_SPREAD_MAX      110
#define RC_HUE_SPREAD_RAMP_CURVES 15

// Los primeros RC_TRACK_SAFE_START LEDs virtuales de cada carrera (desde
// trackPos=0) no tienen ningún bloque jugable: toda la gama de curvas se
// corre ese mismo tramo hacia adelante (ver trackHueAt/straightGapAt en el
// .cpp), así que la primera curva real arranca justo en esta posición, no
// antes. Las marcas de distancia (ver abajo) siguen apareciendo igual que
// siempre en este tramo — nunca dependieron del índice de curva, y nunca
// provocan un choque.
#define RC_TRACK_SAFE_START     300

// Marcas de distancia: aparecen solo en la recta entre una curva y la
// siguiente (nunca dentro de una curva, ver straightGapAt en el .cpp) —
// sirven sobre todo ahí, donde si no la pista queda sin ninguna referencia
// visual de movimiento. Ni la distancia entre una y la siguiente ni su
// opacidad son fijas: cada marca cae en un "bin" de RC_MARKER_BIN LEDs (uno
// por bin, ver markerOffsetForBin en el .cpp) en un offset al azar entre 0 y
// RC_MARKER_OFFSET_RANGE — así la distancia real entre 2 marcas consecutivas
// queda siempre entre (RC_MARKER_BIN - RC_MARKER_OFFSET_RANGE) y
// (RC_MARKER_BIN + RC_MARKER_OFFSET_RANGE), o sea 20 y 60. Su opacidad
// también es al azar, independiente por marca, entre RC_MARKER_BRIGHT_MIN_PCT
// y RC_MARKER_BRIGHT_MAX_PCT por ciento. Su color interpola entre el hue con
// que terminó la curva anterior y el hue con que arranca la próxima, según
// la posición dentro de la recta — así anuncia de a poco el color que viene.
#define RC_MARKER_BIN             40
#define RC_MARKER_OFFSET_RANGE    20
#define RC_MARKER_BRIGHT_MIN_PCT  3.0f
#define RC_MARKER_BRIGHT_MAX_PCT  8.0f

// ── Velocidad ────────────────────────────────────────────────────────
// Arranca lento y acelera solo en las rectas (RC_BASE_ACCEL). En las curvas
// la aceleración depende de qué tan cerca está carHue del color de la pista
// justo en el frente de la nave (ver update() en el .cpp), centrada en la
// mitad de camino (ni cerca ni lejos) como punto neutro, sin acelerar ni
// frenar: de ahí para mejor, acelera hasta RC_CURVE_ACCEL_GOOD en la
// coincidencia perfecta; de ahí para peor, frena hasta
// -RC_CURVE_ACCEL_BAD_MAG en el extremo opuesto de la gama (rojo contra
// azul, lo más lejos cromáticamente posible dentro del arco jugable) — así
// cualquier color peor que "a mitad de camino" realmente frena, no solo el
// opuesto exacto. A propósito RC_CURVE_ACCEL_BAD_MAG es muchísimo más grande
// que RC_CURVE_ACCEL_GOOD (40x): acertar acelera muy poco y de forma suave,
// pero desviarse del color frena fuerte — castiga mucho más de lo que
// premia. La velocidad nunca baja de RC_MIN_SPEED (siempre sigue avanzando,
// aunque sea muy despacio) ni supera RC_MAX_SPEED.
#define RC_START_SPEED         0.002f  // LEDs/ms al arrancar
#define RC_MIN_SPEED           0.002f  // piso: nunca se detiene del todo
#define RC_MAX_SPEED           0.15f   // techo
#define RC_BASE_ACCEL          0.000005f  // LEDs/ms² en recta — más lenta
#define RC_CURVE_ACCEL_GOOD    0.00001f // LEDs/ms² en el mejor caso (coincidencia perfecta) — muy suave
#define RC_CURVE_ACCEL_BAD_MAG 0.0008f   // LEDs/ms² (magnitud) en el peor caso (extremo opuesto) — mucho más empinada que GOOD: castiga mucho más de lo que premia

// ── Sonido de choque con la pista ───────────────────────────────────────
// Mientras la nave está dentro de un bloque (curva), cada vez que la
// posición virtual del frente cruza al siguiente LED entero de la pista
// suena un blip corto en el buzzer del master (ver updateCollisionTone en
// el .cpp): cuanto más cerca esté carHue del color de la pista justo ahí,
// más agudo (RC_TONE_FREQ_MAX); cuanto más lejos, más grave
// (RC_TONE_FREQ_MIN). Cada blip dura poco — la mitad del tiempo que tarda la
// nave en recorrer 1 LED a la velocidad actual, acotado entre
// RC_TONE_BLIP_MS_MIN y RC_TONE_BLIP_MS_MAX — y se corta antes de que llegue
// el siguiente, dejando un pequeño silencio en el medio: así se escucha
// "led por led" y no como un tono continuo.
#define RC_TONE_FREQ_MIN      120   // Hz, lejos del color (grave)
#define RC_TONE_FREQ_MAX     1800   // Hz, color exacto (agudo)
#define RC_TONE_BLIP_MS_MIN     12
#define RC_TONE_BLIP_MS_MAX     55

#define RC_UPDATE_MS         16

// ── Choque ───────────────────────────────────────────────────────────
// Si en una curva el color de la nave (carHue, el del LED justo detrás del
// blanco) queda demasiado lejos del color de la pista justo en el frente
// (más de RC_CRASH_HUE_THRESHOLD de distancia), no alcanza con frenar: se
// produce un choque (ver startCrash/updateCrash en el .cpp), con esta
// secuencia (RC_CRASH_TOTAL_MS en total, hasta que se pasa al ranking):
//  1) Shock (RC_CRASH_STUN_MS): el juego queda totalmente congelado — ni la
//     pista avanza ni la nave frena o acelera — y la nave titila
//     RC_CRASH_STUN_BLINKS veces en su propio color, sin responder al
//     tiltX (ver el gateo por estado en onAnalog). Suena en el buzzer del
//     master una interferencia bien aguda y rota, como estática de radio
//     (ver updateCrash en el .cpp): frecuencia muy alta con mucho ruido, y
//     cortes al azar a silencio, todo el tiempo que dura el shock.
//  2) Flash (RC_CRASH_FLASH_MS, 0.1s): recién ahí descongela — el scroll
//     empieza a desacelerar a toda velocidad (RC_CRASH_DECEL_FACTOR por
//     tick) — y toda la tira se pone blanca de punta a punta, salvo la
//     nave (los RC_CAR_LEN LEDs que ocupa), que se pinta sólida en rojo —
//     el contraste es lo que se lee como flash. Ahí también suena el
//     efecto de explosión (RC_SND_CRASH).
//  3) Explosión: la nave ya no está — se borra todo (la pista de fondo
//     tampoco se dibuja desde este punto en más) y solo se ven los restos
//     rojos (muchos: RC_MAX_DEBRIS en total), pero solo durante los
//     primeros RC_CRASH_DEBRIS_SPAWN_WINDOW_MS de esta fase — van saliendo
//     de a tandas chicas (RC_CRASH_DEBRIS_BURST_SIZE) a destiempo, cada
//     tanda a un intervalo al azar de la anterior (ver
//     RC_CRASH_DEBRIS_SPAWN_GAP_MIN/RANGE), en vez de todos de una. Cada
//     resto nace rápido y va frenando solo (RC_CRASH_DEBRIS_DECAY_PER_MS por
//     ms, geométrico — rápido al principio, lento después) hasta quedar
//     quieto, con la opacidad siguiendo esa misma desaceleración: 100% recién
//     nacido, 0% ya detenido (ver renderDebris en el .cpp) — así quedan
//     "vivos" bastante más tiempo que si se apagaran de golpe a una
//     distancia fija. Salta hacia alguno de los 2 lados al azar; una
//     fracción (RC_CRASH_DEBRIS_FAR_CHANCE_PCT%) nace mucho más rápido y
//     siempre hacia adelante (RC_CRASH_DEBRIS_FAR_SPEED_*), así que por la
//     misma física les toma mucho más recorrido frenar del todo.
//  4) A los RC_CRASH_TOTAL_MS totales desde el choque, se guarda el puntaje
//     y se pasa a la pantalla de ranking (ver updateCrash()).
#define RC_CRASH_HUE_THRESHOLD    45    // distancia de hue a partir de la cual el desvío ya es choque, no solo frenada
#define RC_CRASH_STUN_MS         1000    // cuánto dura el shock inicial, todo congelado
#define RC_CRASH_STUN_BLINKS        5    // veces que titila la nave durante el shock
#define RC_CRASH_STUN_SOUND_FREQ_MIN  2500  // Hz, piso de la interferencia (ya bien agudo)
#define RC_CRASH_STUN_SOUND_FREQ_MAX  4200  // Hz, techo
#define RC_CRASH_STUN_SOUND_SILENCE_PCT 25  // % de probabilidad, cada tick, de cortar a silencio (como estática entrando y saliendo)
#define RC_CRASH_FLASH_MS        100    // cuánto dura el flash (tira blanca, nave roja) antes de estallar (ya descongelado)
#define RC_CRASH_TOTAL_MS       3000    // duración total del choque (shock + flash + explosión), hasta pasar al ranking
#define RC_CRASH_DECEL_FACTOR    0.80f  // multiplicador de speed (de la nave/pista) por tick una vez descongelado (desacelera rápido, nunca de un frenazo)
#define RC_MAX_DEBRIS              80
#define RC_CRASH_DEBRIS_SPAWN_WINDOW_MS 500    // solo nacen restos nuevos en esta ventana, al principio de la explosión
#define RC_CRASH_DEBRIS_BURST_SIZE       6     // restos que aparecen juntos en cada tanda
#define RC_CRASH_DEBRIS_SPAWN_GAP_MIN   80     // ms mínimos entre una tanda y la siguiente
#define RC_CRASH_DEBRIS_SPAWN_GAP_RANGE 120    // + al azar hasta este tanto más
#define RC_CRASH_DEBRIS_SPEED_MIN  0.05f // LEDs/ms, al nacer
#define RC_CRASH_DEBRIS_SPEED_MAX  0.25f
#define RC_CRASH_DEBRIS_FAR_CHANCE_PCT  20   // % de restos que, en vez del rango normal, nacen mucho más rápido y van siempre hacia adelante
#define RC_CRASH_DEBRIS_FAR_SPEED_MIN 0.50f  // LEDs/ms, al nacer — mucho más que el rango normal
#define RC_CRASH_DEBRIS_FAR_SPEED_MAX 0.90f
#define RC_CRASH_DEBRIS_DECAY_PER_MS 0.997f  // qué fracción de su velocidad conserva cada resto por cada ms (así frena solo, geométrico)
#define RC_CRASH_DEBRIS_STOP_RATIO   0.02f   // por debajo de esta fracción de su velocidad inicial, se considera detenido (ya invisible) y se desactiva
#define RC_SND_CRASH "Crash:d=8,o=2,b=200:a,g,f,e,d,c,4c"

// ── Pantalla de inicio ───────────────────────────────────────────────────
// Solo la primera vez que se entra al juego (ver begin()) se muestra la
// nave quieta en la plataforma de despegue (ver renderIntro en el .cpp):
// toda blanca, con la plataforma (los LEDs de abajo, hasta el 0) en azul y
// el cielo (los LEDs de arriba) ya mostrando las estrellas quietas con las
// que va a arrancar la pista. Al apretar cualquier botón de cualquier
// control (ver onInput), ese jugador queda al mando (activePlayer) y la
// nave despega: tira una ráfaga de chispas hacia abajo (el mismo efecto de
// siempre, de su color actual) y arranca a acelerar despacio, como el resto
// de la carrera. De ahí en más, cada carrera nueva (al cerrar la pantalla
// de ranking, ver onInput) despega directo, sin volver a pasar por la
// plataforma de despegue ni esperar un segundo botón.
#define RC_LAUNCH_SPARK_COUNT    10

// ── Ranking ──────────────────────────────────────────────────────────
// Un solo hiscore por sesión (la mayor distancia recorrida, 0 al principio
// — ver highscore). Al terminar la secuencia de choque (ver arriba) se
// muestra una pantalla de ranking (ver renderRanking en el .cpp) sobre toda
// la tira: LED 0 = distancia 0, LED numLeds-1 = el hiscore vigente. Un LED
// blanco, siempre quieto, titila en la posición del hiscore (si la partida
// recién jugada no lo superó, eso es el mismo LED numLeds-1; si lo superó,
// el hiscore pasa a ser la distancia de esta partida y el blanco muestra
// dónde quedaba el anterior, relativo al nuevo). Un LED verde viaja desde el
// LED 0 hasta la posición relativa a la distancia de la partida recién
// jugada — entre RC_RANK_ANIM_MS_MIN y _MAX según qué tan lejos tenga que
// viajar (ver rankAnimDurationMs más abajo), con easing de más velocidad a menos (rápido
// al salir, frenando de a poco) — y una vez ahí se queda quieto, titilando;
// así se aprecia qué porcentaje del hiscore hizo esa partida (si lo igualó
// o lo superó, el verde termina titilando en el mismo LED numLeds-1). Blanco
// y verde nunca terminan en el mismo LED: si por lo parecidas que fueron las
// 2 distancias les tocaría la misma posición redondeada, se corre 1 LED el
// que representa el valor más chico (ver renderRanking en el .cpp), para
// que siempre se puedan distinguir los 2. A medida que el verde avanza, va
// dejando pintada la tira detrás suyo (desde el LED 0) en verde al 6% de
// opacidad — así se ve de un vistazo cuánto recorrido ya cubrió. Esa
// pantalla queda así hasta que se aprieta cualquier botón de cualquier
// control (ver onInput) — en ese momento despega directo la siguiente
// carrera, con ese control al mando (sin pasar de nuevo por la plataforma
// de despegue: eso es solo para la primera vez, ver sección anterior).
#define RC_RANKING_BLINK_MS   250
// Cuánto tarda el LED verde en llegar a su posición: relativo a qué tan
// lejos tiene que viajar (la distancia de esta partida contra el hiscore,
// ver rankAnimDurationMs en updateCrash) — RC_RANK_ANIM_MS_MIN si el
// recorrido es corto (cerca del LED 0), hasta RC_RANK_ANIM_MS_MAX si
// recorre toda la tira (empató o superó el hiscore).
#define RC_RANK_ANIM_MS_MIN   2000
#define RC_RANK_ANIM_MS_MAX   4000
// Mientras el verde viaja, suena en el buzzer del master un barrido
// ascendente (ver updateRankingSound en el .cpp): grave al arrancar, agudo
// justo al llegar, siguiendo el mismo progreso (con el mismo easing) que la
// animación visual. Tiene un poco de "ruido" — un jitter al azar sobre la
// frecuencia en cada tick, para que no sea un tono limpio sino algo más
// áspero. Al llegar, el barrido corta y suena una melodía corta de victoria
// (RC_SND_VICTORY), una sola vez.
#define RC_RANK_SOUND_FREQ_MIN     80    // Hz, grave, al arrancar el barrido
#define RC_RANK_SOUND_FREQ_MAX   2200    // Hz, agudo, justo al llegar
#define RC_RANK_SOUND_NOISE_HZ     25    // jitter al azar (±Hz) sobre la frecuencia, para el efecto de ruido
#define RC_SND_VICTORY "Victory:d=4,o=5,b=140:8c,8e,8g,c6"

struct RC_Spark {
  float   pos;
  float   vel;      // LEDs/ms; con signo: siempre negativa (hacia atrás, alejándose del frente)
  float   start;     // posición de origen, para medir cuánto recorrió (fabsf(pos-start))
  CRGB    col;
  uint8_t maxDist;
  bool    active;
};

// Restos del choque: a diferencia de las chispas (velocidad constante hasta
// una distancia fija, ver RC_Spark), frenan solos con el tiempo — ver
// RC_CRASH_DEBRIS_DECAY_PER_MS — y su opacidad sigue esa desaceleración, no
// una distancia recorrida (ver updateDebris/renderDebris en el .cpp).
struct RC_Debris {
  float   pos;
  float   vel;       // LEDs/ms; con signo (izquierda o derecha); decae geométricamente hacia 0
  float   speedAtBirth; // |vel| al nacer, para la opacidad relativa (ratio = |vel| actual / este)
  CRGB    col;
  bool    active;
};

enum RcState { RC_STATE_INTRO, RC_STATE_RACING, RC_STATE_CRASHED, RC_STATE_RANKING };

class Racers : public GameBase {
public:
  Racers(CRGB* leds, int numLeds, U8G2* display);
  void begin()   override;
  void update()  override;
  void onAnalog(int player, int16_t tiltX, int16_t tiltY, int16_t tiltZ) override;
  void onInput(int player, int button) override;

private:
  RcState       state;         // RC_STATE_RACING, RC_STATE_CRASHED o RC_STATE_RANKING
  int           activePlayer;  // jugador que maneja la nave con su tiltX — el que apretó el botón para arrancar esta carrera
  uint8_t       carHue;        // color elegido ahora mismo con el tiltX (0-255) — también el que usan las chispas
  uint8_t       hueTrail[RC_TRAIL_LEN]; // estela de color de la nave; [0] = LED junto al blanco (el más nuevo), [RC_TRAIL_LEN-1] = el de más atrás
  float         shiftAccum;    // LEDs de distancia acumulados desde el último corrimiento de hueTrail
  float         lastAngleDeg;  // último ángulo real (grados) leído del tiltX, para detectar rotaciones notorias
  bool          angleInit;     // false hasta la primera lectura (evita una chispa falsa al arrancar)
  float         trackPos;      // distancia recorrida en LEDs virtuales (crece sin límite)
  float         speed;         // LEDs por ms, actual
  unsigned long lastUpdate;

  RC_Spark      sparks[RC_MAX_SPARKS];

  int           lastToneLed;   // floor(trackPos) del último blip disparado; -1 = ninguno todavía (trackPos nunca es negativo)
  bool          toneActive;    // true mientras el blip actual sigue sonando
  unsigned long toneOffAt;     // millis() en el que hay que cortarlo (rtttl::noTone)

  unsigned long crashStart;        // millis() en el que se disparó el choque actual
  bool          crashSoundPlayed;  // true ya sonado el efecto de explosión de este choque (una sola vez, al pasar el flash)
  bool          explosionStarted;  // true ya arrancó la fase de explosión (para programar la primera tanda de restos)
  unsigned long nextDebrisSpawnAt; // millis() en el que debe salir la próxima tanda de restos
  float         crashScore;        // trackPos capturado al momento del choque — la distancia recorrida en esta partida
  RC_Debris     debris[RC_MAX_DEBRIS];

  float         highscore;      // mayor distancia recorrida en toda la sesión; 0 hasta que se juegue la primera partida
  float         rankWhiteValue; // distancia que representa el LED blanco de la pantalla de ranking (quieto)
  float         rankGreenValue; // distancia que representa el LED verde (hacia el que viaja la animación)
  unsigned long rankAnimStart;    // millis() en el que arrancó la pantalla de ranking actual (referencia para la animación del verde)
  unsigned long rankAnimDurationMs; // duración de esta animación en particular (entre RC_RANK_ANIM_MS_MIN y _MAX, ver updateCrash)
  bool          rankArrivedSoundPlayed; // true ya cortado el barrido y sonada la melodía de victoria de esta pantalla (una sola vez)

  void spawnSpark(CRGB col);
  void updateParticles(RC_Spark* arr, int count, float dt);
  void renderParticles(RC_Spark* arr, int count);
  void updateDebris(float dt);
  void renderDebris();
  void updateCollisionTone(bool inCurve, float matchFrac);
  void startCrash(unsigned long now);
  void updateCrash(unsigned long now, float dt);
  void spawnDebrisBurst();
  int  rankPositionFor(float value);
  void updateRankingSound();
  void resetRace();
  void launchRace();
  void renderFrame();
  void renderRanking();
  void renderIntro();
};
