#pragma once
#include "GameBase.h"

#define TH_LEDS_PER_EIGHTH  4     // LEDs que representa una corchea
#define TH_BASE_SIZE        1     // ancho de la base de cada player (= 1 corchea)
#define TH_MAX_NOTES       128
#define TH_MAX_BLOCKS       80    // bloques activos simultáneos (2 por nota: L + R)
#define TH_UPDATE_MS        16
#define TH_BASE_OFFSET     15     // LEDs desde el centro hasta la base de cada player
#define TH_HIT_OFFSET       3     // tolerancia general (miss genérico de notas nunca tapeadas, ventana ancha de ambiente, desactivación de bloques)

// Entrada del tap (ver tryHit): ventana asimétrica alrededor del instante en
// que el leading edge del bloque llega a la base — un poco más de margen
// para adelantarse que para llegar tarde.
#define TH_ENTRY_EARLY       3     // LEDs antes de la base desde donde ya cuenta
#define TH_ENTRY_LATE        2     // LEDs después de la base hasta donde todavía cuenta

// Sostenido/salida: si el bloque mide más de TH_SUSTAIN_MIN_SIZE LEDs, entrar
// bien no alcanza — además hay que volver a soltar (idle) dentro de
// TH_EXIT_WINDOW LEDs antes o después de que el bloque termine de pasar la
// base (su trailing edge cruzándola); si no, se invalida y penaliza aunque la
// entrada haya sido correcta. Un bloque de TH_SUSTAIN_MIN_SIZE LEDs o menos
// no tiene este segundo chequeo: entrar bien ya alcanza para darlo por bueno,
// sin importar cuándo (o si) se suelta después.
#define TH_SUSTAIN_MIN_SIZE  4
#define TH_EXIT_WINDOW       4
#define TH_MAX_SPARKS      48     // chispas simultáneas máximas
#define TH_SONG_GAP_MS   2000     // silencio entre el fin de una canción y el inicio de la siguiente

// Base = metrónomo visual: en reposo (sin acierto/error) titila con cada
// negra entre el color de latido (magenta o cian, según el tiltX del control
// de ese player) al 100% y ese mismo color al 20% (TH_TEMPO_DIM), apagándose
// del 100% en TH_TEMPO_FLASH_MS — así el color siempre se ve, no solo en el
// flash.
#define TH_TEMPO_FLASH_MS   100
#define TH_TEMPO_DIM          51   // ~20% de opacidad

// El click del botón está anulado: el tiltX lo reemplaza como "tap and hold".
// tiltX < -TH_TAP_THRESHOLD es magenta sostenido (como si mantuviera el botón
// apretado con ese color elegido); tiltX > TH_TAP_THRESHOLD es cian sostenido;
// entre esos 2 valores (control centrado) es blanco = soltado, como si no
// hubiera nada apretado.
//
// tiltX es el valor crudo del acelerómetro del MPU6050 (±2g de rango, con
// 1g ≈ 16384 crudo), no grados — así que el umbral se expresa como
// ±45° reales: 16384 × sen(45°) ≈ 11585. Si se quiere otro ángulo, misma
// cuenta: 16384 × sen(grados deseados).
#define TH_TAP_THRESHOLD    11585

// Sonido del control mientras sostiene magenta o cian (nunca en blanco): por
// defecto loopea un sonido "sucio" de base (alterna 2 semitonos muy rápido,
// la aproximación más cercana a ruido que da un buzzer simple), igual sea
// magenta o cian — el color ya no cambia el tono del loop de base. En cuanto
// hay un bloque pasando por la ventana de su base, ese loop se reemplaza por
// otro sonido según el color coincida o no con el bloque: si coincide
// (feedback de bien) es un agudo que titila muy rápido entre la nota y el
// silencio ("titititititi"); si no coincide (feedback de mal) es un tono
// grave plano (una sola nota sostenida, sin titilar). Vuelve solo al loop de
// base apenas el bloque sale de la ventana. Como no hay forma de "loopear" de
// verdad en el control remoto, el master reenvía el sonido vigente cada
// TH_HEART_LOOP_MS (la duración exacta del snippet) mientras se sostenga, y
// lo cambia al toque apenas cambia el estado (sin esperar el reenvío) para
// que se sienta inmediato.
#define TH_HEART_LOOP_MS      150
#define SND_HEART_LOOP "HLoop:d=32,o=3,b=200:c,c#,c,c#"      // grave, con ruido (base, sin bloque cerca)
#define SND_HEART_GOOD  "HGood:d=32,o=7,b=200:c,p,c,p,c,p,c,p" // agudo titilando rápido (acertando el bloque)
#define SND_HEART_BAD   "HBad:d=8,o=3,b=200:c"                // grave plano (fallando el bloque)

// Indicador de vidas: TH_LIFE_LEDS LEDs sólidos en el extremo de cada player
// (de donde salen sus bloques), del color según errores (ver lifeColor: 0
// verde, 1 amarillo, 2 magenta, 3 rojo = última vida). En reposo quedan a
// TH_LIFE_REST_BRI de brillo; cada vez que sale un bloque nuevo de ese
// extremo, una ola los enciende al 100% en secuencia (el más cercano al
// extremo primero, uno cada TH_LIFE_BUBBLE_STEP_MS) y se apagan de nuevo a
// su brillo de reposo en TH_LIFE_BUBBLE_DUR_MS cada uno — como burbujas que
// nacen en el extremo y van saliendo.
#define TH_LIFE_LEDS              5
#define TH_LIFE_REST_BRI         70
#define TH_LIFE_BUBBLE_STEP_MS   40
#define TH_LIFE_BUBBLE_DUR_MS   120

// Dificultad progresiva: en los primeros niveles se filtran (quedan en silencio)
// las notas jugables de un mismo player que caigan demasiado seguidas, para que
// el juego arranque más tranqui. El mínimo permitido arranca en
// TH_MIN_GAP_START_MS en el nivel 0 y baja linealmente hasta TH_MIN_GAP_END_MS
// en TH_MIN_GAP_LEVELS niveles (uno por canción completada); de ahí en más
// queda fijo en el piso.
#define TH_MIN_GAP_START_MS  700
#define TH_MIN_GAP_END_MS    100
#define TH_MIN_GAP_LEVELS      8

struct TH_Note {
  uint16_t freq;       // Hz (0 = silencio real, de la canción)
  int      size;       // LEDs del bloque
  uint32_t spawnMs;    // ms desde songStartMs para spawear
  uint32_t durMs;      // duración real del sonido en ms
  bool     playable;   // false = el filtro de dificultad la sacó del gameplay, pero igual suena
  int8_t   dir;        // +1 = P1 (izquierda), -1 = P2 (derecha); alterna solo entre notas reales (los silencios no cuentan)
};

struct TH_Spark {
  float   pos;      // posición actual (float para movimiento suave)
  float   vel;      // LEDs por ms
  CRGB    col;      // color fijado al spawnearla (cian/magenta del control, o rojo si no coincidía con la nota)
  uint8_t maxDist;  // distancia máxima en LEDs (4-16)
  int8_t  dir;      // +1 o -1
  uint8_t player;   // 0=P1, 1=P2
  uint8_t flags;    // bit0: active
};

struct TH_Block {
  float    leftEdge;
  int      dir;        // +1 = derecha, -1 = izquierda
  int      size;
  CRGB     color;
  uint16_t freq;
  uint32_t durMs;
  bool     active;
  bool     fired;
  bool     visible;   // false = suena pero no se dibuja ni se puede presionar
  bool     missed;    // true = llegó a la base sin ser presionada → roja, sin sonido
  bool     hit;       // true = el player la presionó a tiempo (persiste aunque suelte el botón)
  bool     playable;  // false = filtrada del gameplay (ver TH_Note::playable): no se puede presionar ni falla
  int8_t   colorSide; // -1 = magenta, +1 = cian (mismo color que b.color, en código); se compara contra heartSide en el momento de presionar (ver onInput)
};

class TiraHero : public GameBase {
public:
  TiraHero(CRGB* leds, int numLeds, U8G2* display);
  void begin()   override;
  void update()  override;
  // El click físico del botón está anulado (ver TH_TAP_THRESHOLD): onInput/
  // onButtonUp quedan en el no-op por defecto de GameBase, todo pasa por
  // onAnalog().
  void onAnalog(int player, int16_t tiltX, int16_t tiltY, int16_t tiltZ) override;

private:
  TH_Note       notes[TH_MAX_NOTES];
  int           noteCount;
  TH_Block      blocks[TH_MAX_BLOCKS];
  TH_Spark      sparks[TH_MAX_SPARKS];

  float         speed;        // LEDs por ms
  float         quarterMs;   // duración de una negra en ms (para el titileo de tempo de la base)
  uint32_t      travelMs;    // tiempo de viaje centro→base (ms)
  unsigned long songStartMs;
  int           songIdx;
  int           level;      // canciones completadas desde que arrancó la partida (no cicla como songIdx); define el filtro de notas seguidas
  int           nextNote;
  bool          inGap;      // true durante el silencio entre canciones
  unsigned long gapUntil;   // millis() en que termina el silencio
  unsigned long lastUpdate;
  unsigned long buzzerOffAt;   // millis() en que hay que cortar el tono actual (0 = ninguno pendiente);
                               // evita tone(pin,freq,dur) para no agotar el timer interno del core de ESP32

  // Estado de hit por player (índice 0=P1, 1=P2)
  bool goodHold[2];       // entró al tap dentro de la ventana de offset de un bloque correcto y todavía no se invalidó por salir tarde (ver tryHit/update)
  int8_t heartSide[2];    // -1 = magenta, 0 = blanco (centro, soltado), +1 = cian: lado vigente del tiltX (ver onAnalog)
  unsigned long heartLoopNextMs[2]; // millis() en que hay que reenviar el sonido vigente del control (ver update)
  uint8_t       heartSoundState[2]; // 0=mudo, 1=loop de base, 2=agudo titilando (bien), 3=grave plano (mal) — ver update
  int           noteInWindow[2];   // índice en blocks[] del bloque jugable en la ventana ancha de esa base ahora mismo (-1 si no hay); alimenta chispas, fondo de pista y sonido
  int           activeHitBlock[2]; // índice en blocks[] del bloque siendo sostenido
  int           penaltyCount[2];   // errores acumulados por player (0-4): no se ve en las notas, solo define cuándo queda eliminado
  bool          playerOut[2];      // true = eliminado (4 errores)
  bool          gameOver;          // ambos eliminados, esperando restart
  unsigned long endMs;             // millis en que termina la pantalla roja de game over
  unsigned long lifeBubbleStart[2]; // millis() de la última vez que salió un bloque de ese extremo (ver spawnNote/renderFrame)

  void     parseRTTTL(const char* rtttl);
  int      findFreeBlock();
  void     spawnNote(int ni);
  void     addPenalty(int p);
  void     renderFrame();
  void     tryHit(int p);      // chequea la entrada del tap: lo dispara onAnalog() al tapear un lado
  void     releaseHold(int p); // corta un hold correcto en curso: lo dispara onAnalog() al volver al centro o cambiar de lado
};
