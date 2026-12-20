#pragma once
#include "GameBase.h"

// Jugadores por equipo: 4 (arquero + 1 defensor + 2 delanteros) o 6
// (arquero + 2 defensores + 3 delanteros). La formación de cada uno está en
// begin() (ver fieldTeam/fieldRole en el .cpp).
#define MG_TEAM_SIZE     4
#define MG_MAX_PLAYERS  (MG_TEAM_SIZE * 2)

// Distancias a la mitad que en raspberry/metegolv2 (esa tira tiene 288 LEDs,
// esta 144).
#define MG_GK_OFFSET     6    // LEDs desde cada punta de la tira hasta el arquero
#define MG_BACK_LEDS     6    // recorrido de la patada: retrocede esto en el amague y avanza esto en la patada
#define MG_GK_BACK_LEDS  3    // lo mismo para los arqueros, que patean más corto (ver kickRange)

#define MG_BACKSWING_MS 150   // amague: rápido → lento
#define MG_KICK_MS      200   // patada: lento → rápido → lento
#define MG_RETURN_MS    300   // vuelta a home: lento → rápido (x2, dura el doble)

#define MG_UPDATE_MS      16  // tope de framerate (~60fps)

// Selección de grupo por inclinación (tiltY): los jugadores del grupo elegido
// (arquero+defensores o delanteros) se ven al 100%, los del otro grupo del
// equipo al 20%.
#define MG_GROUP_SELECTED_BRIGHTNESS    255  // 100%
#define MG_GROUP_UNSELECTED_BRIGHTNESS   51  // 20%
#define MG_RETURN_DIM                   128  // durante la vuelta se atenúa a la mitad del brillo de su grupo
#define MG_TILT_THRESHOLD              2000  // ~7° de zona muerta alrededor de 0 (0 = cambia con cualquier signo)

// Sonido al cambiar de grupo girando el control: distinto para cada grupo.
#define SND_MG_SELECT_DEF "SelDef:d=16,o=4,b=180:e,c"   // defensores: 2 notas graves descendentes
#define SND_MG_SELECT_ATT "SelAtt:d=16,o=6,b=180:c,e"   // atacantes: 2 notas agudas ascendentes

// ── Pelota ────────────────────────────────────────────────────────────
#define MG_BALL_KICK_SPEED    2.0f    // LEDs/tick máx.: pelota justo en el home del player que patea
#define MG_BALL_KICK_SPEED_MIN 0.6f   // LEDs/tick mín.: pelota en el límite del recorrido (±kickRange)
#define MG_BALL_DECEL         0.9767f // fricción: fracción de velocidad que conserva cada tick
#define MG_BALL_MIN_VEL       0.02f   // piso de velocidad: la fricción nunca la frena del todo
// El delantero de más adelante de cada equipo (el más cerca del arco rival)
// le pega con esta fuerza extra: multiplica la velocidad que le da a la
// pelota (ver begin() y checkKickCollisions).
#define MG_TOP_FWD_POWER      1.3f

// Sonido de patada en el master: un barrido descendente (rtttl::tone, ver
// updateKickSound) que arranca grave y cae a super grave. 2 niveles según la
// fuerza: de la mitad al máximo arranca un poco más agudo y dura más; de la
// mitad para abajo arranca más grave y es más corto. Los 2 terminan en el
// mismo timbre super grave.
#define MG_KICK_SND_END_FREQ      40   // Hz, piso de los 2 barridos
#define MG_KICK_SND_STRONG_FREQ  220   // Hz inicial, de la mitad al máximo de fuerza
#define MG_KICK_SND_STRONG_MS    113
#define MG_KICK_SND_WEAK_FREQ    140   // Hz inicial, de la mitad para abajo
#define MG_KICK_SND_WEAK_MS       80

// ── Gol ───────────────────────────────────────────────────────────────
#define MG_GOAL_GROW_MS          1200 // tiempo en que el equipo que anotó cubre toda la tira
#define MG_GOAL_RESTART_DELAY_MS 1000 // pausa entre el reinicio y la salida de la pelota
#define SND_MG_GOAL "Goal:d=16,o=5,b=160:c,e,g,c6,g,c6,e6,g6,4c7"

// Chispas blancas del festejo de gol: salen del arco donde entró la pelota
// hacia el centro, por encima de todo lo demás del frame.
#define MG_GOAL_SPARK_COUNT      6
#define MG_GOAL_SPARK_SPEED_MIN  1.0f
#define MG_GOAL_SPARK_SPEED_MAX  2.5f
#define MG_GOAL_SPARK_DECEL      0.92f
#define MG_GOAL_SPARK_MIN_VEL    0.05f
#define MG_GOAL_SPARK_FADE_MS    250

// ── IA (cuando al entrar solo hay 1 control conectado) ──────────────────
#define MG_AI_THINK_MS       80   // cada cuánto "reacciona" la IA (tiempo de reacción)
#define MG_AI_REACTION_LEDS  7    // qué tan cerca debe estar la pelota de su home para que reaccione
#define MG_AI_ACCURACY       0.9f // probabilidad de patear al tenerla en rango: no es infalible

// ── Marcador ──────────────────────────────────────────────────────────
#define MG_SCORE_TO_WIN       5    // goles para ganar el partido
#define MG_SCORE_SLOT_WIDTH   5    // LEDs de ancho de cada slot del marcador
#define MG_SCORE_SLOT_GAP     3    // LEDs de separación entre slots
#define MG_SCOREBOARD_MS      3000 // cuánto se muestra el marcador tras un gol que no cierra el partido
#define MG_GAMEOVER_SCORE_MS  4000 // cuánto se muestra el marcador al llegar a MG_SCORE_TO_WIN
#define MG_SCORE_BLINK_MS     200  // medio período del titileo del último gol anotado

// Sonido cortito que acompaña cada titileo del marcador: barrido descendente
// (empieza grave y baja de tono todavía más mientras suena).
#define MG_SCORE_BLINK_TONE_FREQ_START 150
#define MG_SCORE_BLINK_TONE_FREQ_END   50
#define MG_SCORE_BLINK_TONE_MS         40

// Wave final de game over: recorre toda la tira en MG_GAMEOVER_WAVE_MS y
// vuelve a arrancar del principio (loop infinito) hasta que se aprieta un
// botón (recién habilitado después del primer ciclo).
#define MG_GAMEOVER_WAVE_WIDTH  25   // ancho de la wave, en LEDs
#define MG_GAMEOVER_WAVE_MS   3000   // tiempo en recorrer toda la tira una vez
#define MG_GAMEOVER_WAVE_BASE    8   // nivel "casi apagado" fuera de la wave (~3% de 255)

// ── Intro de arranque de partido ─────────────────────────────────────────
// Solo corre en begin() (marcador 0-0): los jugadores salen caminando desde
// el centro hasta su lugar, y al final la pelota rebota en el centro entre
// los 2 jugadores más cercanos hasta que alguno la patea.
#define MG_INTRO_STAGGER_MS   200  // cada cuánto sale el siguiente jugador
#define MG_INTRO_PLAYER_MS   1400  // duración de la caminata de cada jugador (> stagger: se superponen)
#define MG_INTRO_BALL_SPEED   1.0f // LEDs/tick del rebote de la pelota en el centro
#define SND_MG_INTRO "Dallas:o=5,d=8,b=125,b=125:e,4a.,e,4e6.,a,4c#6,b,c#6,4a,4e,4a,4f#6,4e6,c#6,d6,2e6."

enum MG_Role  { MG_ROLE_GK, MG_ROLE_DEF, MG_ROLE_FWD };
enum MG_State { MG_STATE_IDLE, MG_STATE_BACKSWING, MG_STATE_KICK, MG_STATE_RETURN };
enum MG_Phase {
  MG_PHASE_INTRO_PLAYERS,    // los jugadores van saliendo del centro a su lugar
  MG_PHASE_INTRO_BALL,       // pelota rebotando en el centro hasta que alguien la patea
  MG_PHASE_PLAY,
  MG_PHASE_GOAL,             // el color del que anotó crece hasta cubrir toda la tira
  MG_PHASE_SCOREBOARD,       // muestra los 5+5 slots del marcador ya actualizado
  MG_PHASE_GAMEOVER_SWEEP,   // wave en loop con el color del ganador
  MG_PHASE_RESTART_WAIT      // pausa antes de sacar de nuevo (gol que no cerró el partido)
};

struct MG_Ball {
  float pos;
  float vel;  // LEDs/tick; + hacia la derecha, - hacia la izquierda
};

struct MG_Player {
  int   team;      // 0 = amarillo, 1 = cian
  int   role;      // MG_Role: define qué botón lo mueve
  int   dir;       // +1 (amarillo, ataca hacia la derecha) o -1 (cian, ataca hacia la izquierda)
  int   homeLed;   // posición de reposo

  MG_State      state;
  float         pos;          // posición actual animada (float, LEDs)
  float         prevPos;      // posición al inicio del frame anterior (para detectar el tramo recorrido)
  unsigned long phaseStart;
  float         phaseFrom;
  float         phaseTo;
  unsigned long phaseDurMs;
  bool          hasHitBall;   // ya le pegó a la pelota en esta patada (máx. 1 golpe por animación)
  float         power;        // multiplicador de la fuerza de su patada (ver MG_TOP_FWD_POWER)
};

struct MG_GoalSpark {
  float         pos;
  float         vel;
  bool          fading;
  unsigned long fadeStart;
  bool          dead;
};

class Metegol : public GameBase {
public:
  Metegol(CRGB* leds, int numLeds, U8G2* display);
  void begin()  override;
  void update() override;
  void onInput(int player, int button) override;
  void onAnalog(int player, int16_t tiltX, int16_t tiltY, int16_t tiltZ) override;

private:
  MG_Player     players[MG_MAX_PLAYERS];
  MG_Ball       ball;
  int           selectedGroup[2];  // grupo elegido por equipo al girar el control: 0 = arquero+defensores, 1 = delanteros
  unsigned long lastUpdate;

  MG_Phase      phase;
  unsigned long goalPhaseStart;  // millis() al entrar en la fase de gol/marcador/game over vigente
  int           scoringTeam;     // equipo que anotó el gol vigente (también el ganador en game over)
  bool          goalWasLeft;     // true si la pelota entró por el extremo izquierdo
  float         goalMaxRadius;   // radio necesario para que el equipo que anotó cubra toda la tira
  MG_GoalSpark  goalSparks[MG_GOAL_SPARK_COUNT];

  int           score[2];  // goles anotados por cada equipo en el partido vigente
  bool          gameOver;  // true si el gol vigente llegó a MG_SCORE_TO_WIN

  int           blinkWasOn;         // -1 = todavía no arrancó el marcador, 0/1 = estado previo del titileo
  unsigned long blinkSweepStart;    // millis() al empezar el barrido de tono del titileo actual
  bool          blinkSweepActive;
  bool          gameoverFirstPassDone;  // la wave final ya dio una vuelta completa

  bool          kickSndActive;     // barrido del sonido de patada en curso (ver updateKickSound)
  unsigned long kickSndStart;
  int           kickSndFromFreq;
  unsigned long kickSndDurMs;

  int           introOrder[MG_MAX_PLAYERS];  // orden de aparición (índices en players[])
  unsigned long introStartTime;
  float         introBallLo, introBallHi;    // rango del rebote de la pelota en el centro

  int           aiTeam;      // equipo que juega la IA (-1 si los 2 tienen control humano)
  unsigned long aiLastThink; // millis() de la última vez que la IA evaluó patear

  int  kickRange(const MG_Player& p);  // recorrido de la patada (arqueros más corto)
  void triggerKick(MG_Player& p);
  void startKickSound(bool strong);
  void updateKickSound();
  void updatePlayer(MG_Player& p);
  uint8_t baseBrightness(const MG_Player& p);  // 100% si su grupo está elegido, 20% si no
  bool checkKickCollisions(unsigned long now, float prevPos);  // true si algún player conectó la patada
  bool updateBall();  // true si la pelota llegó a un extremo (gol) en este frame
  void triggerGoal(bool leftGoal);
  void updateGoalCelebration();
  void drawGoalSparks();
  void drawScoreboard();
  void updateScoreboard();
  void updateGameOverSweep();
  void resetForKickoff();
  void updateIntroPlayers();
  void startIntroBall();
  void updateIntroBall();
  void updateAI();
  void drawBall();
  void renderFrame();
};
