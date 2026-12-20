#pragma once
#include "GameBase.h"

// ── Posición inicial ───────────────────────────────────────────────────
#define TT_SERVE_POS         6    // posición de saque (LEDs desde el extremo)

// ── Fondo ─────────────────────────────────────────────────────────────
#define TT_BG_DIM            13   // ~5% de opacidad: rojo casi apagado en vez de negro

// ── Movimiento del jugador ─────────────────────────────────────────────
// Mismos valores y mismo modelo que TiraZombies (TZ_*), donde el movimiento
// se siente fluido: velocidad en LEDs/ms, integrada con dt real.
#define TT_TILT_DEAD         800     // raw units por debajo de las cuales se ignora el tilt
#define TT_MAX_SPEED         0.12f   // LEDs por ms
#define TT_ACCEL             0.001f  // velocidad sumada por ms por unidad de tilt normalizado
#define TT_FRICTION          0.80f   // velocidad multiplicada cada frame mientras se acelera
#define TT_BRAKE             0.80f   // frena rápido cuando el control está quieto

// ── Saque ──────────────────────────────────────────────────────────────
#define TT_SERVE_PERIOD_MS   1600
#define TT_SERVE_TRAVEL      20

// ── Golpe ────────────────────────────────────────────────────────────
// Misma animación y mismas aceleraciones que la patada de Metegol (ver
// MG_BACK_LEDS/MG_BACKSWING_MS/MG_KICK_MS/MG_RETURN_MS), a esta escala: al
// apretar el botón sale un segundo LED que retrocede TT_BACK_LEDS hacia el
// propio extremo (rápido→lento, la pelota no impacta), después avanza
// 2×TT_BACK_LEDS hacia la red pasando por la posición del player
// (lento→rápido→lento, ahí sí impacta). Si conecta con la pelota, el led
// queda congelado justo en el punto de contacto durante TT_HIT_PAUSE_MS y
// ahí se resetea directo a reposo (sin la vuelta suave); si no conecta, sigue
// el recorrido normal y después sí hace la vuelta (lento→rápido). Mientras
// dura toda la animación el player queda inactivo: no se mueve ni puede
// iniciar otro golpe. Tampoco puede volver a conectar con la pelota hasta
// que no le pegue el otro player (ver lastHitter en checkSwingCollisions).
#define TT_BACK_LEDS          10
#define TT_BACKSWING_MS      150
#define TT_STROKE_MS         200
#define TT_HIT_PAUSE_MS      200
#define TT_RETURN_MS         300

// ── Chispas al conectar un golpe ───────────────────────────────────────
// Mismo patrón que las chispas de gol de Metegol: salen del punto de contacto
// en sentido contrario a la nueva dirección de la pelota, frenan y se apagan.
// El color (verde drive / azul globo) es lo que indica qué tipo de golpe fue.
#define TT_HIT_SPARK_COUNT     4
#define TT_HIT_SPARK_SPEED_MIN 1.0f
#define TT_HIT_SPARK_SPEED_MAX 2.5f
#define TT_HIT_SPARK_DECEL     0.92f
#define TT_HIT_SPARK_MIN_VEL   0.05f
#define TT_HIT_SPARK_FADE_MS   250

// ── Trayectoria de la pelota ───────────────────────────────────────────
// El drive viaja casi en línea recta (velocidad casi constante); el globo
// acelera fuerte durante todo el vuelo (ver easeLob/easeDrive en el .cpp).
// TT_DRIVE_EASE_POW apenas por encima de 1.0 es lo que le da al drive ese
// arranque sutil, casi imperceptible, sin dejar de sentirse parejo.
#define TT_DRIVE_EASE_POW    1.1f
#define TT_BALL_LEDS_MAX     260    // LEDs totales al 100% de potencia (drive)
#define TT_BALL_LEDS_MIN     25     // LEDs totales al 10% de potencia (drive)
#define TT_BALL_TIME_MAX_MS  2500   // ms al 100% de potencia (drive)
#define TT_BALL_TIME_MIN_MS  1800   // ms al 10% de potencia (drive)
#define TT_SERVE_LEDS_MAX    200    // LEDs totales al 100% de potencia (saque)
#define TT_SERVE_LEDS_MIN    80    // LEDs totales al 10% de potencia (saque)
#define TT_LOB_LEDS_MAX      150    // LEDs totales al 100% de potencia (lob)
#define TT_LOB_LEDS_MIN      30    // LEDs totales al 10% de potencia (lob)
#define TT_LOB_TIME_MAX_MS   4400   // ms al 100% de potencia (lob)
#define TT_LOB_TIME_MIN_MS   2500   // ms al 10% de potencia (lob)

// ── Pelota muerta ─────────────────────────────────────────────────────
#define TT_DEAD_BALL_MS       250    // fase 1: pelota roja moviéndose
#define TT_DEAD_COURT_MS      250    // fase 2: cancha del perdedor roja (la mitad que antes)
#define TT_DEAD_ERASE_MS       7     // fase 3: ms por LED borrado aleatorio (el doble de rápido que antes)
#define TT_WIN_SCORE          5
#define TT_GO_STEP_MS         30
#define TT_GO_WAIT_MS         3000

// ── Pantalla de resultados ──────────────────────────────────────────────
// Igual que el marcador de Metegol (TT_WIN_SCORE slots por player, se llenan
// desde cada extremo hacia el centro, el último punto titila con un tonito
// descendente), pero se muestra la mitad de tiempo. Se ve después de cada
// punto, antes de seguir con el próximo saque o, si ya se ganó el partido,
// con la wave final.
#define TT_SCOREBOARD_MS               1500  // mitad de MG_SCOREBOARD_MS
#define TT_SCORE_SLOT_WIDTH               5
#define TT_SCORE_SLOT_GAP                 3
#define TT_SCORE_BLINK_MS                200
#define TT_SCORE_BLINK_TONE_FREQ_START   150
#define TT_SCORE_BLINK_TONE_FREQ_END      50
#define TT_SCORE_BLINK_TONE_MS            40

#define SND_HIT      "Hit:d=32,o=6,b=220:c6,c7"
#define SND_LOB      "Lob:d=16,o=4,b=180:c4,g4"
#define SND_GAMEOVER "game over:o=5,d=32,b=400:c#,d,4e,4c#,4d,4b4,4c#,4a4,4b4,4p"

// ── IA (cuando al entrar solo hay 1 control conectado) ──────────────────
#define TT_AI_THINK_MS       80   // cada cuánto "reacciona" la IA (tiempo de reacción)
#define TT_AI_ACCURACY       0.85f // probabilidad de intentar el golpe al tenerlo cerca: no es infalible
#define TT_AI_MOVE_RANGE     40.0f // LEDs de diferencia con la pelota que corresponden a velocidad máxima
#define TT_AI_REACTION_LEDS  14   // qué tan cerca debe estar la pelota para que la IA intente el golpe

// ── Timing ────────────────────────────────────────────────────────────
#define TT_UPDATE_MS         16

enum TennisState { TT_SERVING, TT_RALLY, TT_BALL_DEAD, TT_SCOREBOARD, TT_GAME_OVER };
enum TT_SwingState { TT_SWING_IDLE, TT_SWING_BACK, TT_SWING_STROKE, TT_SWING_HIT_PAUSE, TT_SWING_RETURN };

struct TT_HitSpark {
  float         pos;
  float         vel;
  CRGB          col;
  bool          fading;
  unsigned long fadeStart;
  bool          dead;
};

class TiraTenis : public GameBase {
public:
  TiraTenis(CRGB* leds, int numLeds, U8G2* display);
  void begin()                            override;
  void update()                           override;
  void onInput(int player, int button)    override;
  void onAnalog(int player, int16_t tiltX, int16_t tiltY, int16_t tiltZ) override;

private:
  TennisState   state;
  int           servingPlayer;
  unsigned long serveStart;
  float         pos[2];
  float         vel[2];
  float         tilt[2];
  int           netPos;
  unsigned long lastUpdate;
  unsigned long frameDt;       // ms reales del último tick, para integrar el movimiento

  // ── Golpe: animación de 3 fases (retroceso/pegada/vuelta), igual que la
  // patada de Metegol, aplicada al segundo LED de cada player ────────────
  TT_SwingState swingState[2];
  float         swingPos[2];          // posición actual del led de swing
  float         swingPrevPos[2];      // posición al inicio del frame anterior (detecta solape con la pelota)
  unsigned long swingPhaseStart[2];
  float         swingPhaseFrom[2];
  float         swingPhaseTo[2];
  unsigned long swingPhaseDurMs[2];
  bool          swingHasHitBall[2];   // ya conectó en este swing (máx. 1 golpe por animación)
  bool          swingFromServe[2];    // este swing es el saque (usa el rango de potencia del saque)

  // ── Pelota ────────────────────────────────────────────────────────
  float         ballPos;
  float         shadowPos;
  int           ballDir;        // +1 o -1

  // Trayectoria pendiente (se guarda al golpear)
  float         pendingBallStart;
  float         pendingTotalLeds;
  float         pendingTotalMs;
  int           lastHitter;
  bool          isLob;
  unsigned long rallyStartTime;

  // Segmento actual de la trayectoria
  int           ballSeg;          // 0 o 1
  float         segStartPos;      // posición del inicio del segmento
  float         segLen;           // LEDs del segmento (sin signo)
  float         segMs;            // duración del segmento
  unsigned long segStartTime;
  float         shadowSegStart;   // posición inicial de la sombra en este segmento

  // Marca de pique
  float         bounceMarkPos;
  unsigned long bounceMarkTime;

  // Pelota muerta
  unsigned long deadStart;
  int           loserPlayer;
  float         deadBallVel;
  int           deadEraseArr[144]; // índices de LEDs restantes en fase 3
  int           deadEraseCount;    // -1=no iniciada, ≥0=LEDs restantes
  unsigned long deadEraseTimer;

  // Chispas de un golpe conectado
  TT_HitSpark   hitSparks[TT_HIT_SPARK_COUNT];

  int           score[2];
  int           winner;
  int           goPhase;
  unsigned long goTimer;
  int           goFillStep;
  int           goEraseArr[144];
  int           goEraseCount;

  // Pantalla de resultados (ver drawScoreboard/updateScoreboard)
  int           lastScorer;        // quién anotó el punto que se está mostrando
  bool          matchWon;          // true si ese punto llegó a TT_WIN_SCORE
  unsigned long scoreboardStart;
  int           blinkWasOn;        // -1 = recién arrancó, 0/1 = estado previo del titileo
  unsigned long blinkSweepStart;
  bool          blinkSweepActive;

  bool          introActive;
  int           introPhase;        // 0=approach, 1=walkin
  unsigned long introStart;
  unsigned long introPhaseStart;

  int           aiPlayer;      // jugador que controla la IA (-1 si los 2 son humanos)
  unsigned long aiLastThink;   // millis() de la última vez que la IA evaluó qué hacer
  unsigned long aiCheckLastMs; // millis() de la última vez que se re-chequeó la conexión

  void  updateIntro();
  void  updateAI();
  void  updateGameOver();
  void  updateServe();
  void  updateRally();
  void  updateDead();
  void  drawScoreboard();
  void  updateScoreboard();
  void  startSegment(int seg);
  void  triggerSwing(int p, bool fromServe);
  void  updateSwing(int p);
  void  checkSwingCollisions(float prevBallPos);
  void  spawnHitSparks(float origin, int dir, CRGB color);
  void  drawHitSparks();
  void  renderFrame();
  float serveBallFraction(unsigned long elapsed);
};
