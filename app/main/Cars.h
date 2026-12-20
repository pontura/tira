#pragma once
#include "GameBase.h"

// ── Cancha ───────────────────────────────────────────────────────────
// 2 jugadores, cada uno con su propia mitad de la tira (playLen =
// numLeds/2 LEDs cada uno): player 1 en la primera mitad, del LED 0 hacia
// el centro; player 2 en la segunda, espejado — del último LED hacia el
// centro (ver setPlayerLed en el .cpp). Cada uno tiene su propio auto,
// velocidad y botón (ver CS_Player), pero la pista es la misma para los 2:
// curvas y marcas salen de hashes determinísticos por posición, así que
// ambos se encuentran exactamente las mismas cosas en los mismos lugares.
// Arrancan a la misma velocidad y se van desfasando según cuán bien lo
// haga cada uno. Dentro de su mitad, el auto no está fijo en pantalla (a
// diferencia de Racers): su posición es la propia velocidad actual, como
// un velocímetro — ver "Auto" abajo.
#define CS_NUM_PLAYERS 2

// ── Auto ──────────────────────────────────────────────────────────────
// El auto ocupa CS_CAR_LEN LEDs (uno solo), siempre blanco sólido — el
// verde/rojo del botón se ve en las chispas y el trazo, nunca en el auto
// (ver "Botón" abajo). A diferencia de Racers, acá no hay ninguna mecánica
// de color, solo velocidad. En vez de quedar fijo en pantalla mientras la
// pista "pasa" por abajo, es el auto el que se desliza: a velocidad 0 su
// primer LED está en la posición 0 de su mitad (el extremo de la tira); a CS_MAX_SPEED
// (100%) lo mismo pero corrido hasta quedar en CS_CAR_LEFT (con el centro
// en CS_CAR_CENTER, la posición "de siempre") — interpolando linealmente
// para cualquier velocidad intermedia (ver carLeftFor() en el .cpp). El
// frente (el extremo que "mira" hacia la pista todavía no recorrida, usado
// como referencia para que la pista "pase" por abajo) es el lado derecho
// del bloque, y se mueve junto con el resto del auto.
#define CS_CAR_LEN       1
#define CS_CAR_CENTER   20
#define CS_CAR_LEFT     (CS_CAR_CENTER - CS_CAR_LEN / 2)  // posición (del LED izquierdo) a CS_MAX_SPEED

// ── Largo de la pista / llegada ─────────────────────────────────────────
// La pista es finita: CS_TRACK_LEN LEDs virtuales — más allá del final no
// hay marcas ni curvas, no se dibuja nada. El auto sigue normal (con
// control) hasta que ese final pasa el extremo de su mitad (o sea, ya no
// queda ninguna marca a la vista); ahí deja de responder al botón
// (CS_STATE_FINISHING) y se desliza solo hasta el centro de la tira en
// CS_FINISH_ANIM_MS, con un ease-out de potencia CS_FINISH_EASE_POWER
// (arranca muy rápido y termina muy lento), mientras su opacidad baja de
// 100% a 0%. En el centro queda esperando al otro (CS_STATE_FINISHED).
// Cuando los 2 llegaron, el próximo botón de cualquiera reinicia la
// carrera desde cero para ambos (ver onInput en el .cpp).
#define CS_TRACK_LEN 2000
#define CS_FINISH_ANIM_MS     2500
#define CS_FINISH_EASE_POWER  4.0f   // ease-out: 1 - (1-t)^power — más alto, más brusco al arrancar

// ── Curvas ────────────────────────────────────────────────────────────
// La pista es una secuencia de tramos que se van encadenando uno tras otro
// hasta el final (ver CS_SegType/CS_Segment y ensureSegments() en el .cpp;
// una curva que quedaría pasando el final se corta ahí):
//  1) Recta inicial: CS_INITIAL_STRAIGHT_LEN LEDs antes de la primera
//     curva, solo para arrancar.
//  2) Curva: un bloque de entre CS_CURVE_LEN_MIN y CS_CURVE_LEN_MAX LEDs
//     (al azar), encendido entero en blanco al CS_CURVE_BRIGHT_PCT% para
//     que se note de lejos. Es el único tramo donde hay que mantener el
//     botón presionado (ver "Botón" abajo).
//  3) Recta: entre CS_STRAIGHT_LEN_MIN y CS_STRAIGHT_LEN_MAX LEDs (al
//     azar) hasta la próxima curva — y vuelve al paso 2, hasta el final.
#define CS_CURVE_BRIGHT_PCT       5.0f  // % de opacidad del bloque de la curva (blanco, casi transparente)
#define CS_INITIAL_STRAIGHT_LEN 200      // recta antes de la primera curva
#define CS_CURVE_LEN_MIN          5      // largo mínimo de una curva
#define CS_CURVE_LEN_MAX         30      // largo máximo
#define CS_STRAIGHT_LEN_MIN      30      // recta mínima entre una curva y la próxima
#define CS_STRAIGHT_LEN_MAX     100      // recta máxima

// ── Marcas de distancia ───────────────────────────────────────────────
// Una marca fija cada CS_MARKER_SPACING LEDs, independientes de las curvas
// (si una cae dentro de una curva, no se dibuja). Son cromáticas: su
// color depende de en qué parte de la pista están, recorriendo todo el
// espectro (hue 0→255) de punta a punta de los CS_TRACK_LEN LEDs — así a
// lo largo de la carrera la pista pasa en fade por todos los colores.
// Siempre al CS_MARKER_BRIGHT_PCT% de opacidad.
#define CS_MARKER_SPACING      5     // en posiciones virtuales de pista
#define CS_MARKER_BRIGHT_PCT   4.0f

// ── Perspectiva ───────────────────────────────────────────────────────
// La pista se ve en perspectiva, desde el centro de la tira (lejos, el
// horizonte) hacia los extremos (cerca, donde está el auto): en el
// extremo, 2 marcas consecutivas quedan a CS_PERSP_NEAR_GAP LEDs de
// distancia, y esa escala máxima se mantiene fija en los primeros
// CS_PERSP_FLAT_LEDS LEDs; de ahí al centro se achica exponencialmente
// hasta CS_PERSP_FAR_GAP (juntas, una al lado de la otra) — ver
// perspDist en el .cpp. Las curvas siguen la misma escala: en el extremo se ven largas,
// en el centro cortas. El auto, sus chispas y su posición de velocímetro
// siguen en LEDs de pantalla, sin perspectiva.
#define CS_PERSP_NEAR_GAP  10   // LEDs entre marcas en el extremo
#define CS_PERSP_FAR_GAP    1   // LEDs entre marcas en el centro
#define CS_PERSP_FLAT_LEDS 20   // LEDs desde el extremo con la escala máxima fija

// ── Generación de la pista (buffer de tramos) ────────────────────────────
// Como la curva y la recta de cada "vuelta" tienen largos variables (al
// azar), no se puede ubicar un tramo por
// simple módulo como en Racers — en cambio, se van generando de a uno,
// siempre hacia adelante, en un buffer chico (ver CS_Segment/segs[] y
// ensureSegments()/evictOldSegments() en el .cpp) que se mantiene cubriendo
// siempre un poco antes y bastante después de trackPos (lo necesario para
// dibujar toda la pantalla).
#define CS_SEG_BUF             20   // con la perspectiva se ven ~150 posiciones virtuales hacia adelante: muchos tramos a la vez
#define CS_LOOKBEHIND_MARGIN   30   // cuánto antes de trackPos se mantienen tramos vivos en el buffer
#define CS_LOOKAHEAD_MARGIN     90   // cuánto después de trackPos se generan tramos nuevos

// ── Aceleración automática ────────────────────────────────────────────
// El auto acelera solo, a un ritmo constante (CS_AUTO_ACCEL), hasta
// CS_MAX_SPEED — el giroscopio ya no se usa. Lo único que lo frena es un
// castigo (ver "Botón" abajo).
#define CS_MAX_SPEED       0.08f     // LEDs/ms, techo
#define CS_AUTO_ACCEL      0.00002f  // LEDs/ms², siempre que no esté castigado

// ── Botón (hold en curvas) ────────────────────────────────────────────
// El único control: hay que mantener el botón presionado mientras el
// frente del auto está dentro de una curva, y soltarlo fuera de ella.
//  - Hold dentro de la curva: bien — las chispas y la pista que va
//    pisando se pintan de verde, y sigue acelerando.
//  - Sin hold dentro de la curva: castigo.
//  - Hold fuera de la curva (apretar antes de tiempo, o seguir apretando
//    después de salir de la curva): castigo, todo el tiempo que siga el
//    hold fuera de la curva. Solo importa dónde está el auto ahora: no
//    importa si el press empezó dentro o fuera — si un hold que arrancó
//    afuera entra en la curva, ahí pasa a verde.
// Mientras dura el castigo el auto no acelera: desacelera a
// CS_PENALTY_DECEL (hasta el piso de velocidad, ver abajo), y las chispas
// y la pista que va pisando se pintan de rojo. El auto en sí queda siempre
// blanco.
#define CS_PENALTY_DECEL   (0.00005f * 4.0f / 3.0f)  // LEDs/ms², mientras está castigado

// ── Trazo en la pista ─────────────────────────────────────────────────
// Cada posición virtual que pisa el frente del auto queda pintada del
// color del botón en ese momento (rojo si estaba castigado, verde si hacía
// bien el hold en la curva; nada si iba normal), al CS_TRAIL_BRIGHT_PCT%,
// y se queda ahí mientras siga en pantalla (detrás del auto). Se guarda en
// un buffer circular de CS_TRAIL_BUF posiciones (tiene que ser más grande
// que lo que entra detrás del auto, CS_CAR_LEFT + CS_CAR_LEN).
#define CS_TRAIL_BUF        64
#define CS_TRAIL_BRIGHT_PCT 40.0f

// ── Piso de velocidad ─────────────────────────────────────────────────
// Una vez que la velocidad pasó CS_SPEED_FLOOR_TRIGGER (50% de
// CS_MAX_SPEED) en la carrera actual, ya no puede volver a bajar de
// CS_SPEED_FLOOR (40%) por más castigo que reciba (ver update() en el .cpp) — hasta el próximo choque o reinicio, que lo desactiva de nuevo
// (ver resetCar()). El trigger tiene que quedar por encima del piso, si no
// la velocidad salta de golpe al piso al activarse.
#define CS_SPEED_FLOOR_TRIGGER_PCT  50.0f  // % de CS_MAX_SPEED que activa el piso
#define CS_SPEED_FLOOR_PCT          40.0f  // % de CS_MAX_SPEED, el piso en sí
#define CS_SPEED_FLOOR_TRIGGER      (CS_MAX_SPEED * CS_SPEED_FLOOR_TRIGGER_PCT / 100.0f)
#define CS_SPEED_FLOOR              (CS_MAX_SPEED * CS_SPEED_FLOOR_PCT / 100.0f)

// ── Chispas ───────────────────────────────────────────────────────────
// Salen de atrás del auto todo el tiempo que esté en movimiento, con
// velocidad propia proporcional a la velocidad actual del auto
// (CS_SPARK_SPEED_FACTOR veces) — a velocidad 0 no sale ninguna. Su color
// es el mismo que el del auto en ese instante: blanco normalmente, verde
// haciendo bien el hold en una curva, rojo castigado (ver "Botón" arriba).
#define CS_SPARK_SPEED_FACTOR   1.0f
#define CS_MAX_SPARKS             16
#define CS_SPARK_DIST_MIN          4
#define CS_SPARK_DIST_RANGE       12   // maxDist = CS_SPARK_DIST_MIN + random(0, CS_SPARK_DIST_RANGE)

// ── Choque ───────────────────────────────────────────────────────────
// Por ahora no se dispara nunca: antes chocaba al pasar una curva
// demasiado rápido, y con los controles de hold eso se reemplazó por el
// castigo (ver "Botón" arriba). La secuencia queda lista por si se vuelve
// a usar — misma secuencia completa que en Racers (ver startCrash/
// updateCrash en el .cpp), con esta línea de tiempo (CS_CRASH_TOTAL_MS en
// total):
//  1) Shock (CS_CRASH_STUN_MS): el juego queda totalmente congelado — ni la
//     pista avanza ni el auto acelera, frena o choca de nuevo — y el auto
//     titila en blanco CS_CRASH_STUN_BLINKS veces. Suena en el buzzer del
//     master una interferencia bien aguda y rota, como estática de radio
//     (ver updateCrash en el .cpp): frecuencia muy alta con mucho ruido, y
//     cortes al azar a silencio, todo el tiempo que dura el shock.
//  2) Flash (CS_CRASH_FLASH_MS, 0.1s): recién ahí descongela — el scroll
//     empieza a desacelerar a toda velocidad (CS_CRASH_DECEL_FACTOR por
//     tick) — y toda la tira se pone blanca de punta a punta, salvo el
//     auto (los CS_CAR_LEN LEDs que ocupa), que se pinta sólido en rojo —
//     el contraste es lo que se lee como flash. Ahí también suena el
//     efecto de explosión (CS_SND_CRASH).
//  3) Explosión: el auto ya no está — se borra todo (la pista de fondo
//     tampoco se dibuja desde este punto en más) y solo se ven los restos
//     rojos (muchos: CS_MAX_DEBRIS en total), pero solo durante los
//     primeros CS_CRASH_DEBRIS_SPAWN_WINDOW_MS de esta fase — van saliendo
//     de a tandas chicas (CS_CRASH_DEBRIS_BURST_SIZE) a destiempo, cada
//     tanda a un intervalo al azar de la anterior (ver
//     CS_CRASH_DEBRIS_SPAWN_GAP_MIN/RANGE), en vez de todos de una. Cada
//     resto nace rápido y va frenando solo (CS_CRASH_DEBRIS_DECAY_PER_MS
//     por ms, geométrico) hasta quedar quieto, con la opacidad siguiendo
//     esa misma desaceleración: 100% recién nacido, 0% ya detenido (ver
//     renderDebris en el .cpp). Salta hacia alguno de los 2 lados al azar;
//     una fracción (CS_CRASH_DEBRIS_FAR_CHANCE_PCT%) nace mucho más rápido
//     y siempre hacia adelante (CS_CRASH_DEBRIS_FAR_SPEED_*).
//  4) A los CS_CRASH_TOTAL_MS totales desde el choque, la carrera arranca
//     de nuevo desde el principio (ver resetCar()).
#define CS_CRASH_STUN_MS         1000
#define CS_CRASH_STUN_BLINKS        5
#define CS_CRASH_STUN_SOUND_FREQ_MIN  2500  // Hz, piso de la interferencia (ya bien agudo)
#define CS_CRASH_STUN_SOUND_FREQ_MAX  4200  // Hz, techo
#define CS_CRASH_STUN_SOUND_SILENCE_PCT 25  // % de probabilidad, cada tick, de cortar a silencio
#define CS_CRASH_FLASH_MS        100    // cuánto dura el flash (tira blanca, auto rojo) antes de estallar
#define CS_CRASH_TOTAL_MS       3000    // duración total del choque (shock + flash + explosión)
#define CS_CRASH_DECEL_FACTOR    0.80f  // multiplicador de speed por tick una vez descongelado
#define CS_MAX_DEBRIS              80
#define CS_CRASH_DEBRIS_SPAWN_WINDOW_MS 500    // solo nacen restos nuevos en esta ventana, al principio de la explosión
#define CS_CRASH_DEBRIS_BURST_SIZE       6     // restos que aparecen juntos en cada tanda
#define CS_CRASH_DEBRIS_SPAWN_GAP_MIN   80     // ms mínimos entre una tanda y la siguiente
#define CS_CRASH_DEBRIS_SPAWN_GAP_RANGE 120    // + al azar hasta este tanto más
#define CS_CRASH_DEBRIS_SPEED_MIN  0.05f // LEDs/ms, al nacer
#define CS_CRASH_DEBRIS_SPEED_MAX  0.25f
#define CS_CRASH_DEBRIS_FAR_CHANCE_PCT  20   // % de restos que, en vez del rango normal, nacen mucho más rápido y van siempre hacia adelante
#define CS_CRASH_DEBRIS_FAR_SPEED_MIN 0.50f  // LEDs/ms, al nacer — mucho más que el rango normal
#define CS_CRASH_DEBRIS_FAR_SPEED_MAX 0.90f
#define CS_CRASH_DEBRIS_DECAY_PER_MS 0.997f  // qué fracción de su velocidad conserva cada resto por cada ms
#define CS_CRASH_DEBRIS_STOP_RATIO   0.02f   // por debajo de esta fracción de su velocidad inicial, se considera detenido y se desactiva
#define CS_SND_CRASH "Crash:d=8,o=2,b=200:a,g,f,e,d,c,4c"

#define CS_UPDATE_MS   16

struct CS_Spark {
  float   pos;
  float   vel;      // LEDs/ms; siempre negativa (hacia atrás, alejándose del frente), proporcional a la velocidad del auto al nacer
  float   start;    // posición de origen, para medir cuánto recorrió (fabsf(pos-start))
  uint8_t maxDist;
  bool    active;
};

// Restos del choque: a diferencia de las chispas (velocidad constante hasta
// una distancia fija), frenan solos con el tiempo — ver
// CS_CRASH_DEBRIS_DECAY_PER_MS — y su opacidad sigue esa desaceleración, no
// una distancia recorrida.
struct CS_Debris {
  float pos;
  float vel;           // LEDs/ms; con signo (izquierda o derecha); decae geométricamente hacia 0
  float speedAtBirth;  // |vel| al nacer, para la opacidad relativa (ratio = |vel| actual / este)
  CRGB  col;
  bool  active;
};

// Tipo de cada tramo de la pista — se alternan, en loop (ver "Curvas"
// arriba y ensureSegments() en el .cpp): CS_SEG_STRAIGHT (recta, incluye la
// inicial) → CS_SEG_CURVE (la curva, único tramo donde hay que hacer hold)
// → de nuevo CS_SEG_STRAIGHT.
enum CS_SegType { CS_SEG_STRAIGHT, CS_SEG_CURVE };

struct CS_Segment {
  CS_SegType type;
  int        start;  // posición virtual donde arranca
  int        len;
};

// Ver "Largo de la pista / llegada": CS_STATE_FINISHING mientras el auto
// hace su recorrido final hacia el centro (ya sin control);
// CS_STATE_FINISHED una vez que llegó, esperando al otro / al reinicio.
enum CarsState { CS_STATE_DRIVING, CS_STATE_CRASHED, CS_STATE_FINISHING, CS_STATE_FINISHED };

// Todo el estado de un jugador (ver "Cancha"): cada uno avanza por su
// cuenta sobre la misma pista.
struct CS_Player {
  CarsState     state;       // CS_STATE_DRIVING o CS_STATE_CRASHED
  float         trackPos;    // distancia recorrida en LEDs virtuales (crece sin límite)
  float         speed;       // LEDs por ms, actual
  bool          holding;     // true mientras el botón está presionado
  bool          carInCurve;  // true si el frente del auto está dentro de una curva (actualizado en update())
  bool          speedFloorActive; // true una vez que se pasó CS_SPEED_FLOOR_TRIGGER en esta carrera (ver "Piso de velocidad")
  unsigned long finishStart;      // millis() en el que arrancó el recorrido final hacia el centro
  int           finishFromPos;    // posición (en LEDs de su mitad) desde la que arranca ese recorrido

  CS_Spark      sparks[CS_MAX_SPARKS];

  // Trazo en la pista (ver "Trazo en la pista"): buffer circular indexado
  // por posición virtual % CS_TRAIL_BUF; trailIv guarda a qué posición
  // corresponde cada entrada, para no confundir una vieja con una nueva.
  CRGB          trailCol[CS_TRAIL_BUF];
  int           trailIv[CS_TRAIL_BUF];
  int           lastPaintedIv;  // última posición virtual ya pintada (se pintan todas las que se pasaron desde ahí)

  // Cada jugador tiene su propio buffer de tramos (se descartan según su
  // propio trackPos), pero como se generan por hash del índice de vuelta,
  // los tramos son idénticos para los 2.
  CS_Segment    segs[CS_SEG_BUF]; // tramos ya generados, el más viejo en [0] (ver ensureSegments/evictOldSegments)
  int           segCount;
  int           genCycleIdx;      // índice de la próxima vuelta (curva+recta) a generar — hash para su curva/recta

  unsigned long crashStart;        // millis() en el que se disparó el choque actual
  bool          crashSoundPlayed;  // true ya sonado el efecto de explosión de este choque (una sola vez, al pasar el flash)
  bool          explosionStarted;  // true ya arrancó la fase de explosión (para programar la primera tanda de restos)
  unsigned long nextDebrisSpawnAt; // millis() en el que debe salir la próxima tanda de restos
  int           crashCarLeft;      // posición (ver carLeftFor) del auto capturada al momento del choque — queda congelada ahí durante todo el shock/flash
  CS_Debris     debris[CS_MAX_DEBRIS];
};

class Cars : public GameBase {
public:
  Cars(CRGB* leds, int numLeds, U8G2* display);
  void begin()  override;
  void update() override;
  void onInput(int player, int button)    override;
  void onButtonUp(int player, int button) override;

private:
  int           playLen;     // numLeds/2: LEDs de la mitad de cada jugador
  unsigned long lastUpdate;
  CS_Player     players[CS_NUM_PLAYERS];  // [0] = player 1, [1] = player 2

  void setPlayerLed(int pi, int pos, CRGB col);
  bool allFinished();
  float perspDist(float x);
  bool markerIn(CS_Player& p, float a, float b, CRGB& colOut);
  void spawnSpark(CS_Player& p);
  void updateSparks(CS_Player& p, float dt);
  void renderSparks(int pi, CRGB col);
  bool isPenalized(const CS_Player& p);
  CRGB carColor(const CS_Player& p);
  void paintTrail(CS_Player& p, int untilIv, CRGB col);
  void ensureSegments(CS_Player& p, int untilIv);
  void appendNextSegment(CS_Player& p);
  void evictOldSegments(CS_Player& p, int beforeIv);
  bool inCurveAt(CS_Player& p, int iv);
  void startCrash(CS_Player& p, unsigned long now);
  void updateCrash(CS_Player& p, unsigned long now, float dt);
  void spawnDebrisBurst(CS_Player& p);
  void updateDebris(CS_Player& p, float dt);
  void renderDebris(int pi);
  void updatePlayer(CS_Player& p, unsigned long now, float dt);
  void resetCar(CS_Player& p);
  void renderPlayer(int pi, unsigned long now);
  void renderFrame();
};
