#pragma once
#include "GameBase.h"

// ── Posición inicial ───────────────────────────────────────────────────
#define BV_SERVE_POS         6    // posición de saque (LEDs desde el extremo)

// ── Equipos ──────────────────────────────────────────────────────────
// Equipo 0 (izquierda) = azul, equipo 1 (derecha) = rojo. Cada equipo tiene 2
// jugadores, los 4 dibujados como un bloque de BV_PLAYER_HIT_LEDS LEDs: el
// "manejado" (el que controla el player con el tilt, igual que en tenis —
// titila rápido para distinguirlo) y un compañero fijo cerca de la red,
// siempre quieto y sólido (nunca titila), que arma automáticamente (nunca
// falla) el segundo toque de cada punto (ver "Secuencia de un punto" abajo).
#define BV_TEAMMATE_OFFSET    5    // LEDs desde la red hasta el compañero fijo de cada equipo
#define BV_BLINK_PERIOD_MS  200    // ciclo completo del titileo del jugador manejado
#define BV_BLINK_DIM         60    // brillo del manejado en la fase "apagada" del titileo (de 255)
#define BV_PLAYER_HIT_LEDS    2    // ancho (en LEDs) de los 4 players; también la zona de pique válida del manejado fuera de la recepción (ver BV_RECEIVE_LEDS)

// ── Recepción (toque 1, ver "Secuencia de un punto" abajo) ──────────────
// El manejado del equipo que recibe puede apretar su botón mientras la
// pelota viaja hacia su lado (BV_FLIGHT, flightStage 0) para "tirarse" a
// recibir: por BV_RECEIVE_MS su zona de pique crece de BV_PLAYER_HIT_LEDS a
// BV_RECEIVE_LEDS, sólida (no titila, para que se note que está
// "comprometido" a esa posición) y sin poder moverse — ver receiving[]/
// receiveStart[] y el gateo en onInput/updateFlight. Pasado ese segundo sin
// que llegue la pelota, vuelve solo a su ancho y titileo normales y puede
// volver a intentarlo. Fuera de esa ventana (o si no la usa), la zona de
// pique válida sigue siendo la base, BV_PLAYER_HIT_LEDS — más chica y más
// exigente que antes.
#define BV_RECEIVE_LEDS       6
#define BV_RECEIVE_MS      1000

// ── Movimiento del jugador ─────────────────────────────────────────────
// Mismos valores y mismo modelo que TiraZombies (TZ_*), donde el movimiento
// se siente fluido: velocidad en LEDs/ms, integrada con dt real.
#define BV_TILT_DEAD         800     // raw units por debajo de las cuales se ignora el tilt
#define BV_MAX_SPEED         0.12f   // LEDs por ms
#define BV_ACCEL             0.001f  // velocidad sumada por ms por unidad de tilt normalizado
#define BV_FRICTION          0.80f   // velocidad multiplicada cada frame mientras se acelera
#define BV_BRAKE             0.80f   // frena rápido cuando el control está quieto

// ── Saque ──────────────────────────────────────────────────────────────
// El saque es igual que en TiraTenis: golpe animado (retroceso/pegada/vuelta,
// ver más abajo) contra una pelota que oscila cerca del sacador. Una vez
// conectado, arranca la "Secuencia de un punto".
#define BV_SERVE_PERIOD_MS   1600
#define BV_SERVE_TRAVEL      20

// ── Golpe animado (swing) ────────────────────────────────────────────────
// Misma animación y mismas aceleraciones que la patada de Metegol, y
// compartida por los 2 golpes que la usan — el saque y el remate (toque 3,
// ver "Secuencia de un punto" abajo) — cada uno con su propia distancia de
// retroceso (triggerSwing recibe backLeds, guardado en swingBackLeds[]):
// al apretar el botón sale un segundo LED que retrocede backLeds hacia el
// propio extremo (rápido→lento, la pelota no impacta), después avanza
// 2×backLeds hacia la red pasando por la posición del player
// (lento→rápido→lento, ahí sí impacta — más cerca de home el contacto, más
// fuerte sale, ver checkServeCollision/checkSpikeCollision). Si conecta, el
// led queda congelado en el punto de contacto durante BV_HIT_PAUSE_MS y se
// resetea directo a reposo; si no conecta, vuelve de la forma normal. El
// saque usa BV_BACK_LEDS; el remate, BV_SPIKE_BACK_LEDS (retrocede menos,
// un golpe más corto y seco). La recepción (toque 1) no usa esta animación:
// se resuelve solo con la zona de pique (ver BV_RECEIVE_LEDS arriba).
#define BV_BACK_LEDS          10
#define BV_SPIKE_BACK_LEDS     5
#define BV_BACKSWING_MS      150
#define BV_STROKE_MS         200
#define BV_HIT_PAUSE_MS      200
#define BV_RETURN_MS         300

// ── Chispas al conectar un golpe ───────────────────────────────────────
// Mismo patrón que las chispas de gol de Metegol: salen del punto de contacto
// en sentido contrario a la nueva dirección de la pelota, frenan y se apagan.
#define BV_HIT_SPARK_COUNT     4
#define BV_HIT_SPARK_SPEED_MIN 1.0f
#define BV_HIT_SPARK_SPEED_MAX 2.5f
#define BV_HIT_SPARK_DECEL     0.92f
#define BV_HIT_SPARK_MIN_VEL   0.05f
#define BV_HIT_SPARK_FADE_MS   250

// ── Secuencia de un punto ────────────────────────────────────────────────
// Después del saque, la pelota viaja (ver easeAccel en el .cpp: arranca
// lenta y se va acelerando todo el recorrido, con la sombra viajando a
// velocidad lineal y "pisando" a la pelota justo al llegar) de un lado al
// otro de la cancha. El único que puede recibirla es el jugador manejado
// del equipo receptor, en su zona de pique válida — BV_PLAYER_HIT_LEDS de
// base, o BV_RECEIVE_LEDS durante 1 segundo si apretó su botón para
// "tirarse" (ver BV_RECEIVE_LEDS arriba). Si el pique cae ahí, la recepción
// (toque 1) se da por buena sin más trámite; si cae fuera, pierde el punto.
//
// Tras la recepción, la pelota viaja automáticamente — toque 2, siempre
// exitoso, sin chequear nada — hacia el compañero fijo de ese mismo equipo,
// cerca de la red (lento a propósito, ver BV_SET_FLIGHT_MS, así suele salir
// de globo — ver BV_BALL_SPEED_SLOW/FAST). Apenas llega (el compañero nunca
// falla este toque), arma automáticamente un segundo pase — toque 2.5,
// también siempre exitoso en sí mismo — hacia un punto al azar en la propia
// mitad, entre BV_TEAMMATE_SET_BACK LEDs detrás de su posición y la mitad del
// propio campo. Recién cuando ESE pase llega es que se chequea si el jugador
// manejado llegó a tiempo a esa zona (tuvo todo el viaje del toque 2 + el del
// 2.5 para moverse desde donde recibió, con su zona de pique base, sin
// recepción): si no llegó, pierde el punto; si sí, la pelota queda quieta
// ahí esperando su swing (ver "Remate" más abajo). Un remate exitoso dispara
// un nuevo viaje hacia el equipo rival, que pasa a ser el receptor — y así
// sigue el punto.
#define BV_SET_FLIGHT_MS    1500   // duración de los pases automáticos (toques 2 y 2.5) — lentos a propósito, dan tiempo a reposicionarse
#define BV_TEAMMATE_SET_BACK   2   // LEDs detrás del compañero donde puede arrancar el rango del toque 2.5

// ── Remate (toque 3) ─────────────────────────────────────────────────────
// Ya no es un potenciómetro: es el mismo golpe animado que el saque (ver
// "Golpe animado" arriba), con BV_SPIKE_BACK_LEDS de retroceso. La pelota
// queda quieta, esperando, en el punto donde llegó el armado (ballPos, ver
// updateFlight); al apretar el botón arranca el swing (ver meterPlayer/
// updateMeter/checkSpikeCollision) y, si en la fase de pegada el swing pasa
// por esa posición, conecta — igual de exigente que el saque: si no conecta
// (o nunca se aprieta el botón), la pelota se queda ahí esperando, no hay
// timeout ni pérdida automática.
//
// ── Trayectoria del remate (toque 3, cruza al otro lado) ─────────────────
// El destino es siempre un LED al azar en la mitad de atrás de la cancha
// rival (entre la mitad de su campo y el extremo de ese lado) — la fuerza
// del contacto no cambia adónde llega, cambia cuánto tarda en llegar
// (interpolando entre estos mínimos y máximos): floja (contacto lejos del
// centro de la pegada) = más tiempo = un globito bien desfasado de su
// sombra; fuerte (contacto justo en el centro) = menos tiempo = casi sin
// desfasaje, un golpe directo. Mismo mapeo (y mismos tiempos) para el saque.
#define BV_BALL_TIME_MAX_MS  2500   // ms con la potencia más floja (más lento = más globito)
#define BV_BALL_TIME_MIN_MS  1800   // ms con la potencia más fuerte (más rápido = casi directo)
#define BV_SERVE_LEDS_MAX    200    // LEDs totales al 100% de potencia (saque)
#define BV_SERVE_LEDS_MIN     80    // LEDs totales al 10% de potencia (saque)

// ── Altura visual de un globo ────────────────────────────────────────────
// El juego está filmado desde arriba: un globo que toma altura se ve más
// grande (más ancho), no más alto en la tira. La pelota crece y decrece con
// una parábola a lo largo del vuelo (1 LED al salir y al picar, el máximo a
// mitad de camino), y cuánto crece (flightArc, 0..1) se calcula solo según
// la velocidad promedio de ESE vuelo (LEDs recorridos / flightDurMs, ver
// startFlight): más lento = más "globo" = más ancho, hasta
// 1+BV_BALL_MAX_GROW LEDs en el punto más alto de un vuelo bien lento; más
// rápido que BV_BALL_SPEED_FAST ya no crece nada (vuelo raso).
#define BV_BALL_MAX_GROW       4      // LEDs extra de ancho en el punto más alto de un globito al máximo
#define BV_BALL_SPEED_SLOW   0.02f    // LEDs/ms o más lento: arco máximo
#define BV_BALL_SPEED_FAST   0.08f    // LEDs/ms o más rápido: sin arco (vuelo raso)

// ── Falla (la pelota pica sin que coincida con un player) ────────────────
// El juego se congela BV_FAULT_FREEZE_MS: el LED donde picó (o donde se
// invalidó) queda marcado — la pelota ahí se pinta como un LED rojo que
// titila — y los 2 jugadores (manejado y compañero) del equipo que perdió el
// punto se pintan de rojo sólido. Pasado ese segundo, se otorga el punto y
// sigue la pantalla de resultados de siempre.
#define BV_FAULT_FREEZE_MS  1000
#define BV_FAULT_BLINK_MS    150    // medio ciclo del titileo de la pelota durante la falla

#define BV_WIN_SCORE          5
#define BV_GO_STEP_MS         30
#define BV_GO_WAIT_MS         3000

// ── Pantalla de resultados ──────────────────────────────────────────────
// Igual que el marcador de Metegol (BV_WIN_SCORE slots por player, se llenan
// desde cada extremo hacia el centro, el último punto titila con un tonito
// descendente), pero se muestra la mitad de tiempo. Se ve después de cada
// punto, antes de seguir con el próximo saque o, si ya se ganó el partido,
// con la wave final.
#define BV_SCOREBOARD_MS               1500  // mitad de MG_SCOREBOARD_MS
#define BV_SCORE_SLOT_WIDTH               5
#define BV_SCORE_SLOT_GAP                 3
#define BV_SCORE_BLINK_MS                200
#define BV_SCORE_BLINK_TONE_FREQ_START   150
#define BV_SCORE_BLINK_TONE_FREQ_END      50
#define BV_SCORE_BLINK_TONE_MS            40

#define SND_BV_HIT      "Hit:d=32,o=6,b=220:c6,c7"
#define SND_BV_GAMEOVER "game over:o=5,d=32,b=400:c#,d,4e,4c#,4d,4b4,4c#,4a4,4b4,4p"

// ── IA (cuando al entrar solo hay 1 control conectado) ──────────────────
#define BV_AI_THINK_MS       80    // cada cuánto "reacciona" la IA (tiempo de reacción)
#define BV_AI_ACCURACY       0.85f // probabilidad de intentar el swing del remate en cada chequeo (si no, no lo intenta todavía — vuelve a probar en el siguiente BV_AI_THINK_MS)
#define BV_AI_MOVE_RANGE     40.0f // LEDs de diferencia con la pelota que corresponden a velocidad máxima

// ── Timing ────────────────────────────────────────────────────────────
#define BV_UPDATE_MS         16

// BV_SERVING: saque (igual que tenis, vía swing). BV_FLIGHT: la pelota viaja
// (de lado a lado o del receptor a su compañero) y se chequea el pique al
// llegar. BV_METER: la pelota quedó quieta esperando el swing del remate
// (ver meterPlayer/checkSpikeCollision) — ya no es un potenciómetro.
enum VolleyState { BV_SERVING, BV_FLIGHT, BV_METER, BV_BALL_DEAD, BV_SCOREBOARD, BV_GAME_OVER };
enum BV_SwingState { BV_SWING_IDLE, BV_SWING_BACK, BV_SWING_STROKE, BV_SWING_HIT_PAUSE, BV_SWING_RETURN };

struct BV_HitSpark {
  float         pos;
  float         vel;
  CRGB          col;
  bool          fading;
  unsigned long fadeStart;
  bool          dead;
};

class BeachVolley : public GameBase {
public:
  BeachVolley(CRGB* leds, int numLeds, U8G2* display);
  void begin()                            override;
  void update()                           override;
  void onInput(int player, int button)    override;
  void onAnalog(int player, int16_t tiltX, int16_t tiltY, int16_t tiltZ) override;

private:
  VolleyState   state;
  int           servingPlayer;
  unsigned long serveStart;
  float         pos[2];
  float         vel[2];
  float         tilt[2];
  int           netPos;
  unsigned long lastUpdate;
  unsigned long frameDt;       // ms reales del último tick, para integrar el movimiento

  // ── Golpe animado: 3 fases (retroceso/pegada/vuelta), compartido por el
  // saque y el remate ─────────────────────────────────────────────────────
  BV_SwingState swingState[2];
  float         swingPos[2];          // posición actual del led de swing
  float         swingPrevPos[2];      // posición al inicio del frame anterior (detecta solape con la pelota)
  unsigned long swingPhaseStart[2];
  float         swingPhaseFrom[2];
  float         swingPhaseTo[2];
  unsigned long swingPhaseDurMs[2];
  bool          swingHasHitBall[2];   // ya conectó en este swing (máx. 1 golpe por animación)
  float         swingBackLeds[2];     // distancia de retroceso de ESTE swing (BV_BACK_LEDS para el saque, BV_SPIKE_BACK_LEDS para el remate)

  // ── Recepción (toque 1): ver BV_RECEIVE_LEDS/MS en BeachVolley.h ────────
  bool          receiving[2];
  unsigned long receiveStart[2];

  // ── Pelota ────────────────────────────────────────────────────────
  float         ballPos;
  float         shadowPos;
  int           ballSize;      // ancho actual de la pelota en LEDs (crece con la altura, ver flightArc)
  int           lastHitter;     // último equipo que le pegó (bookkeeping/depuración)

  // ── Vuelo actual (reemplaza el "segmento" de tenis): de flightFrom a
  // flightTo con easeAccel, sombra lineal, terminan juntas en flightTo ──────
  float         flightFrom;
  float         flightTo;
  unsigned long flightStartMs;
  float         flightDurMs;
  int           flightHitter;      // equipo que originó este vuelo (para culpar si sale de la cancha)
  int           flightCheckTeam;   // equipo contra el que se chequea el pique al llegar
  // 0 = vuelo normal (saque o remate cruzando la red): al llegar se chequea
  //     la zona del manejado de flightCheckTeam, si no está pierde el punto.
  // 1 = toque 2, del receptor hacia el compañero fijo: siempre exitoso, no
  //     chequea nada — al llegar dispara automáticamente el toque 2.5 (stage 2).
  // 2 = toque 2.5, el "armado" del compañero hacia un punto al azar en la
  //     propia mitad: al llegar recién ahí se chequea la zona del manejado
  //     (igual que stage 0) y, si está, la pelota queda quieta esperando el
  //     swing del remate (ver meterPlayer).
  int           flightStage;
  float         flightArc;         // 0 = vuelo raso, 1 = globito al máximo (ver BV_BALL_MAX_GROW) — calculado solo de la velocidad, ver startFlight

  // ── Remate (toque 3): la pelota espera quieta el swing de meterPlayer ───
  int           meterPlayer;    // equipo esperando su swing de remate (-1 = inactivo)

  // Marca de pique
  float         bounceMarkPos;
  unsigned long bounceMarkTime;

  // Falla (congelado BV_FAULT_FREEZE_MS, ver enterDead/updateDead/renderFrame)
  unsigned long deadStart;
  int           loserPlayer;

  // Chispas de un golpe conectado
  BV_HitSpark   hitSparks[BV_HIT_SPARK_COUNT];

  int           score[2];
  int           winner;
  int           goPhase;
  unsigned long goTimer;
  int           goFillStep;
  int           goEraseArr[144];
  int           goEraseCount;

  // Pantalla de resultados (ver drawScoreboard/updateScoreboard)
  int           lastScorer;        // quién anotó el punto que se está mostrando
  bool          matchWon;          // true si ese punto llegó a BV_WIN_SCORE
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
  void  updateFlight();
  void  updateMeter();
  void  updateDead();
  void  drawScoreboard();
  void  updateScoreboard();
  void  startFlight(float from, float to, float durMs, int hitterTeam, int checkTeam, int stage);
  void  startMeter(int team);
  void  enterDead(int loserTeam);
  void  triggerSwing(int p, float backLeds);
  void  updateSwing(int p);
  bool  swingHitBallThisFrame(int p, float prevBallPos, float curBallPos, int& outLed);
  void  checkServeCollision(float prevBallPos);
  void  checkSpikeCollision();
  void  spawnHitSparks(float origin, int dir, CRGB color);
  void  drawHitSparks();
  void  renderFrame();
  float serveBallFraction(unsigned long elapsed);
};
