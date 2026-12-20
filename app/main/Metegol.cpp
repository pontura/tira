#include "Metegol.h"
#include <math.h>
#include <NonBlockingRtttl.h>  // rtttl::tone/noTone para el barrido del titileo del marcador

extern bool isPlayerConnected(int player);  // definido en main.ino

Metegol::Metegol(CRGB* leds, int numLeds, U8G2* display)
  : GameBase(leds, numLeds, display) {}

// Arqueros a MG_GK_OFFSET LEDs de cada punta. Los jugadores de campo se
// reparten parejos entre los dos arqueros. Cada arquero tiene pegado a un
// defensor propio, y recién después arranca la alternancia entre equipos
// (mismo criterio que raspberry/metegolv2). De izquierda a derecha (L =
// equipo 0, arco izquierdo; R = equipo 1, arco derecho):
//   4 por equipo: L L R L R L R R — arquero + 1 defensor (el pegado a su
//                 arquero) + 2 delanteros.
//   6 por equipo: L L R L R L R L R L R R — arquero + 2 defensores (los 2
//                 más cerca de su propio arco) + 3 delanteros.
void Metegol::begin() {
  int gkYellow = MG_GK_OFFSET;
  int gkCyan   = numLeds - 1 - MG_GK_OFFSET;
  float step   = (float)(gkCyan - gkYellow) / (float)(MG_TEAM_SIZE * 2 - 1);

  // team: 0 = amarillo, 1 = cian. Jugadores de campo, de izquierda (arco
  // amarillo) a derecha (arco cian).
#if MG_TEAM_SIZE == 4
  static const int fieldTeam[MG_MAX_PLAYERS - 2] = { 0, 1, 0, 1, 0, 1 };
  static const int fieldRole[MG_MAX_PLAYERS - 2] = {
    MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_FWD, MG_ROLE_FWD, MG_ROLE_FWD, MG_ROLE_DEF
  };
#elif MG_TEAM_SIZE == 6
  static const int fieldTeam[MG_MAX_PLAYERS - 2] = { 0, 1, 0, 1, 0, 1, 0, 1, 0, 1 };
  static const int fieldRole[MG_MAX_PLAYERS - 2] = {
    MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_FWD,
    MG_ROLE_FWD, MG_ROLE_FWD, MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_DEF
  };
#else
#error "MG_TEAM_SIZE tiene que ser 4 o 6"
#endif

  int idx = 0;
  auto setup = [&](int team, int role, int dir, int home) {
    MG_Player& p = players[idx++];
    p.team       = team;
    p.role       = role;
    p.dir        = dir;
    p.homeLed    = home;
    p.state      = MG_STATE_IDLE;
    p.pos        = (float)home;
    p.prevPos    = (float)home;
    p.phaseStart = 0;
    p.phaseFrom  = (float)home;
    p.phaseTo    = (float)home;
    p.phaseDurMs = 0;
    p.hasHitBall = false;
    p.power      = 1.0f;
  };

  setup(0, MG_ROLE_GK, +1, gkYellow);
  setup(1, MG_ROLE_GK, -1, gkCyan);

  for (int i = 1; i <= MG_TEAM_SIZE * 2 - 2; i++) {
    int led  = gkYellow + (int)roundf(step * (float)i);
    int team = fieldTeam[i - 1];
    int dir  = (team == 0) ? +1 : -1;
    setup(team, fieldRole[i - 1], dir, led);
  }

  // El delantero de más adelante de cada equipo (el más avanzado en su
  // dirección de ataque) patea más fuerte.
  for (int team = 0; team < 2; team++) {
    int top = -1;
    for (int i = 0; i < MG_MAX_PLAYERS; i++) {
      MG_Player& p = players[i];
      if (p.team != team || p.role != MG_ROLE_FWD) continue;
      if (top < 0 || p.homeLed * p.dir > players[top].homeLed * players[top].dir) top = i;
    }
    if (top >= 0) players[top].power = MG_TOP_FWD_POWER;
  }

  score[0]  = 0;
  score[1]  = 0;
  gameOver  = false;

  // Si al entrar solo hay un control conectado, el equipo del control ausente
  // pasa a jugarlo la IA. Con los 2 conectados (o ninguno) se juega normal.
  bool p1On = isPlayerConnected(1);
  bool p2On = isPlayerConnected(2);
  if      (p1On && !p2On) aiTeam = 1;
  else if (p2On && !p1On) aiTeam = 0;
  else                     aiTeam = -1;
  aiLastThink = 0;

  // Orden de la intro: primero los 2 arqueros; después el resto de los
  // jugadores de campo, del más lejano al más cercano al centro de la tira
  // (o sea, los delanteros de cada extremo salen antes que los defensores,
  // que son los que terminan más cerca del centro). Insertion sort simple:
  // son pocos elementos.
  const int fieldCount = MG_MAX_PLAYERS - 2;
  introOrder[0] = 0;
  introOrder[1] = 1;
  int fieldIdx[fieldCount];
  for (int i = 0; i < fieldCount; i++) fieldIdx[i] = i + 2;
  float center = numLeds / 2.0f;
  for (int i = 1; i < fieldCount; i++) {
    int key = fieldIdx[i];
    float keyDist = fabsf((float)players[key].homeLed - center);
    int j = i - 1;
    while (j >= 0 && fabsf((float)players[fieldIdx[j]].homeLed - center) < keyDist) {
      fieldIdx[j + 1] = fieldIdx[j];
      j--;
    }
    fieldIdx[j + 1] = key;
  }
  for (int i = 0; i < fieldCount; i++) introOrder[i + 2] = fieldIdx[i];

  ball.pos = numLeds / 2.0f;
  ball.vel = 0.0f;

  blinkWasOn            = -1;
  blinkSweepActive      = false;
  gameoverFirstPassDone = false;
  kickSndActive         = false;
  selectedGroup[0]      = 0;  // arranca en arquero+defensores; se corrige con el primer paquete analógico
  selectedGroup[1]      = 0;

  introStartTime = millis();
  phase          = MG_PHASE_INTRO_PLAYERS;
  lastUpdate     = introStartTime;
  playSound(SND_MG_INTRO);

  clearLeds();
}

// Cualquiera de los 2 botones patea con el grupo que esté elegido en ese
// momento (selectedGroup, que se cambia girando el control, ver onAnalog):
// arquero+defensores o los delanteros. Los 2 grupos son independientes: se
// puede patear con uno mientras el otro todavía está en su animación. Fuera de
// MG_PHASE_PLAY el juego queda congelado, con 2 excepciones: en
// MG_PHASE_INTRO_BALL (pelota rebotando en el centro al arrancar el partido)
// los botones ya funcionan normal, para que alguien pueda patearla y arrancar
// a jugar; y en MG_PHASE_GAMEOVER_SWEEP (la wave final), los botones quedan
// totalmente inactivos durante el primer ciclo de la wave y, pasado ese
// primer ciclo, cualquier botón arranca un partido nuevo.
void Metegol::onInput(int player, int button) {
  if (phase == MG_PHASE_GAMEOVER_SWEEP) {
    if (millis() - goalPhaseStart >= MG_GAMEOVER_WAVE_MS) begin();
    return;
  }
  if (phase != MG_PHASE_PLAY && phase != MG_PHASE_INTRO_BALL) return;
  if (player < 1 || player > 2) return;
  int team  = player - 1;
  int group = selectedGroup[team];  // 0 = arquero+defensores, 1 = delanteros

  for (int i = 0; i < MG_MAX_PLAYERS; i++) {
    MG_Player& p = players[i];
    if (p.team != team) continue;
    bool matchesGroup = (group == 0) ? (p.role == MG_ROLE_GK || p.role == MG_ROLE_DEF)
                                      : (p.role == MG_ROLE_FWD);
    if (matchesGroup) triggerKick(p);
  }
}

// Elige el grupo con la inclinación adelante/atrás del control (tiltY), como
// una palanca de cambios automática: inclinado hacia adelante (> umbral)
// queda elegido arquero+defensores, hacia atrás (< -umbral) los delanteros; en
// la zona muerta de MG_TILT_THRESHOLD alrededor de 0 se mantiene el grupo que
// ya estaba (así el ruido del acelerómetro no hace titilar la selección).
// Cada cambio de grupo suena distinto en el master (solo durante el juego
// para no pisar la música de la intro ni los festejos).
void Metegol::onAnalog(int player, int16_t tiltX, int16_t tiltY, int16_t tiltZ) {
  if (player < 1 || player > 2) return;
  int team = player - 1;

  int newGroup = selectedGroup[team];
  if      (tiltY >  MG_TILT_THRESHOLD) newGroup = 0;
  else if (tiltY < -MG_TILT_THRESHOLD) newGroup = 1;
  if (newGroup == selectedGroup[team]) return;

  selectedGroup[team] = newGroup;
  if (phase == MG_PHASE_PLAY || phase == MG_PHASE_INTRO_BALL) {
    playSound(newGroup == 0 ? SND_MG_SELECT_DEF : SND_MG_SELECT_ATT);
  }
}

// Brillo de un player en reposo/amague: los del grupo elegido (por la
// inclinación del control) al 100%, los del otro grupo del equipo al 20%. El equipo
// que juega la IA no elige grupo (patea con cualquiera) así que va todo al 100%.
uint8_t Metegol::baseBrightness(const MG_Player& p) {
  if (p.team == aiTeam) return MG_GROUP_SELECTED_BRIGHTNESS;
  int group = (p.role == MG_ROLE_FWD) ? 1 : 0;
  return (group == selectedGroup[p.team]) ? MG_GROUP_SELECTED_BRIGHTNESS
                                          : MG_GROUP_UNSELECTED_BRIGHTNESS;
}

// Recorrido de la patada de un jugador (para atrás y para adelante): los
// arqueros patean más corto que el resto.
int Metegol::kickRange(const MG_Player& p) {
  return (p.role == MG_ROLE_GK) ? MG_GK_BACK_LEDS : MG_BACK_LEDS;
}

void Metegol::triggerKick(MG_Player& p) {
  if (p.state != MG_STATE_IDLE) return;
  p.state      = MG_STATE_BACKSWING;
  p.phaseStart = millis();
  p.phaseFrom  = (float)p.homeLed;
  p.phaseTo    = (float)p.homeLed - (float)(p.dir * kickRange(p));
  p.phaseDurMs = MG_BACKSWING_MS;
  p.hasHitBall = false;
}

// Amague (rápido→lento) → patada (lento→rápido→lento, 100% opaco) → vuelta a
// home (lento→rápido).
void Metegol::updatePlayer(MG_Player& p) {
  p.prevPos = p.pos;

  if (p.state == MG_STATE_IDLE) { p.pos = (float)p.homeLed; return; }

  unsigned long now = millis();
  float t = (float)(now - p.phaseStart) / (float)p.phaseDurMs;
  t = constrain(t, 0.0f, 1.0f);

  float eased;
  if      (p.state == MG_STATE_BACKSWING) eased = 1.0f - (1.0f - t) * (1.0f - t);   // ease-out
  else if (p.state == MG_STATE_KICK)      eased = t * t * (3.0f - 2.0f * t);        // ease-in-out
  else                                    eased = t * t;                             // ease-in (RETURN)

  p.pos = p.phaseFrom + (p.phaseTo - p.phaseFrom) * eased;
  if (t < 1.0f) return;

  if (p.state == MG_STATE_BACKSWING) {
    p.state      = MG_STATE_KICK;
    p.phaseStart = now;
    p.phaseFrom  = p.phaseTo;
    p.phaseTo    = (float)p.homeLed + (float)(p.dir * kickRange(p));
    p.phaseDurMs = MG_KICK_MS;
  } else if (p.state == MG_STATE_KICK) {
    p.state      = MG_STATE_RETURN;
    p.phaseStart = now;
    p.phaseFrom  = p.phaseTo;
    p.phaseTo    = (float)p.homeLed;
    p.phaseDurMs = MG_RETURN_MS;
  } else {  // RETURN completo
    p.state = MG_STATE_IDLE;
    p.pos   = (float)p.homeLed;
  }
}

// Un player solo afecta a la pelota si en ese instante está en MG_STATE_KICK,
// todavía no le pegó en esta misma animación (hasHitBall) y el tramo que
// recorrió en este frame se solapa con el tramo que recorrió la pelota; le
// imprime velocidad hacia el arco rival (su propio "dir", el lado contrario
// al de su arquero). El flag hasHitBall se resetea al iniciar cada patada
// (triggerKick) y garantiza que un player nunca golpee la pelota más de una
// vez por animación, aunque ambos se solapen varios frames seguidos. La
// fuerza del golpe depende de qué tan cerca esté la pelota del home del
// player en el momento de la colisión: justo en el home sale a
// MG_BALL_KICK_SPEED, y va bajando linealmente hasta MG_BALL_KICK_SPEED_MIN
// al llegar a los extremos del recorrido de patada (±kickRange), multiplicado
// por el power del player (ver MG_TOP_FWD_POWER). Si la
// pelota ya viaja en la misma dirección que patea el player, esa fuerza se
// suma a la velocidad que ya traía (nunca se la resta); si viene detenida o
// en dirección contraria, la patada directamente le fija esa velocidad. Cada
// patada suena en el master con un barrido descendente, fuerte o débil según
// esa misma distancia (ver startKickSound). Se usa tanto en el juego normal
// (updateBall) como en el rebote de la pelota en el centro durante la intro
// (updateIntroBall). Devuelve true si algún player conectó la patada en este
// frame.
bool Metegol::checkKickCollisions(unsigned long now, float prevPos) {
  int loLed = (int)roundf(fminf(prevPos, ball.pos));
  int hiLed = (int)roundf(fmaxf(prevPos, ball.pos));
  bool hit  = false;

  for (int i = 0; i < MG_MAX_PLAYERS; i++) {
    MG_Player& p = players[i];
    if (p.state != MG_STATE_KICK || p.hasHitBall) continue;

    int pLed = (int)roundf(p.pos);
    int loP  = (int)roundf(fminf(p.prevPos, p.pos));
    int hiP  = (int)roundf(fmaxf(p.prevPos, p.pos));
    if (hiLed < loP || loLed > hiP) continue;  // sin solape entre los 2 tramos

    float dist    = fabsf((float)pLed - (float)p.homeLed);
    float t       = constrain(dist / (float)kickRange(p), 0.0f, 1.0f);
    float speed   = (MG_BALL_KICK_SPEED - (MG_BALL_KICK_SPEED - MG_BALL_KICK_SPEED_MIN) * t) * p.power;
    bool  sameDir = (p.dir > 0 && ball.vel > 0.0f) || (p.dir < 0 && ball.vel < 0.0f);
    if (sameDir) ball.vel += (float)p.dir * speed;
    else         ball.vel  = (float)p.dir * speed;
    ball.pos      = (float)pLed;  // el contacto ocurre justo en el LED del player
    p.hasHitBall  = true;         // un solo golpe por animación de patada
    hit           = true;

    // t = 0 es fuerza máxima (en el home), t = 1 la mínima.
    startKickSound(t <= 0.5f);
  }

  return hit;
}

// Arranca el barrido del sonido de patada (ver MG_KICK_SND_*). Corta
// cualquier RTTTL que estuviera sonando en el master (como antes, cuando la
// patada era un RTTTL con playSound): comparten el mismo canal.
void Metegol::startKickSound(bool strong) {
  SoundManager::stop();
  kickSndActive   = true;
  kickSndStart    = millis();
  kickSndFromFreq = strong ? MG_KICK_SND_STRONG_FREQ : MG_KICK_SND_WEAK_FREQ;
  kickSndDurMs    = strong ? MG_KICK_SND_STRONG_MS   : MG_KICK_SND_WEAK_MS;
  rtttl::tone(BUZZER_PIN, kickSndFromFreq);
}

// Avanza el barrido en curso: baja la frecuencia linealmente hasta
// MG_KICK_SND_END_FREQ y corta el tono al cumplirse su duración. Se llama en
// cada frame (ver update()), en cualquier fase, para que el tono nunca quede
// colgado aunque la patada haya terminado en gol. Si mientras tanto arrancó
// un RTTTL (el gol, el cambio de grupo), el barrido se abandona sin tocar el
// canal, para no pisarlo.
void Metegol::updateKickSound() {
  if (!kickSndActive) return;
  if (SoundManager::isPlaying()) { kickSndActive = false; return; }
  unsigned long elapsed = millis() - kickSndStart;
  if (elapsed >= kickSndDurMs) {
    rtttl::noTone(BUZZER_PIN);
    kickSndActive = false;
    return;
  }
  float t = (float)elapsed / (float)kickSndDurMs;
  rtttl::tone(BUZZER_PIN, (unsigned int)(kickSndFromFreq + (MG_KICK_SND_END_FREQ - kickSndFromFreq) * t));
}

// Devuelve true si la pelota llegó a un extremo (gol) en este frame. Fuera de
// eso, la pelota sigue solo por inercia, perdiendo velocidad por fricción
// hasta un piso mínimo (MG_BALL_MIN_VEL): nunca llega a quedar completamente
// quieta.
bool Metegol::updateBall() {
  float prevPos = ball.pos;

  ball.pos += ball.vel;
  ball.vel *= MG_BALL_DECEL;
  if (fabsf(ball.vel) < MG_BALL_MIN_VEL) ball.vel = (ball.vel < 0.0f) ? -MG_BALL_MIN_VEL : MG_BALL_MIN_VEL;
  ball.pos = constrain(ball.pos, 0.0f, (float)(numLeds - 1));

  checkKickCollisions(millis(), prevPos);

  return ball.pos <= 0.0f || ball.pos >= (float)(numLeds - 1);
}

// El equipo que anotó es el dueño del arco opuesto al extremo donde entró la
// pelota (dir +1 ataca el extremo derecho, dir -1 el izquierdo). Se suma el
// gol al marcador y, si con eso llega a MG_SCORE_TO_WIN, se marca gameOver
// para que la fase de marcador (más adelante) derive al festejo final en vez
// de a un reinicio normal. El radio necesario para que ese equipo cubra toda
// la tira se calcula una sola vez acá (no en cada frame de la animación): es
// la mayor distancia, entre todos los LEDs, al jugador de ese equipo más
// cercano. También larga las chispas blancas desde el arco donde entró la
// pelota hacia el centro.
void Metegol::triggerGoal(bool leftGoal) {
  scoringTeam = leftGoal ? 1 : 0;
  goalWasLeft = leftGoal;

  score[scoringTeam]++;
  gameOver = (score[scoringTeam] >= MG_SCORE_TO_WIN);

  float maxNeeded = 0.0f;
  for (int led = 0; led < numLeds; led++) {
    float minDist = 1e9f;
    for (int i = 0; i < MG_MAX_PLAYERS; i++) {
      if (players[i].team != scoringTeam) continue;
      float d = fabsf((float)led - (float)players[i].homeLed);
      if (d < minDist) minDist = d;
    }
    if (minDist > maxNeeded) maxNeeded = minDist;
  }
  goalMaxRadius = maxNeeded;

  float edge    = leftGoal ? 0.0f : (float)(numLeds - 1);
  int   sparkDir = leftGoal ? 1 : -1;
  for (int i = 0; i < MG_GOAL_SPARK_COUNT; i++) {
    float speed = MG_GOAL_SPARK_SPEED_MIN +
                  (float)random(0, 1000) / 1000.0f * (MG_GOAL_SPARK_SPEED_MAX - MG_GOAL_SPARK_SPEED_MIN);
    goalSparks[i].pos       = edge;
    goalSparks[i].vel       = (float)sparkDir * speed;
    goalSparks[i].fading    = false;
    goalSparks[i].fadeStart = 0;
    goalSparks[i].dead      = false;
  }

  phase          = MG_PHASE_GOAL;
  goalPhaseStart = millis();
  playSound(SND_MG_GOAL);
}

// Festejo de gol: el equipo que anotó se agranda desde el home de cada uno de
// sus jugadores hasta cubrir toda la tira (ease-out), mientras los LEDs del
// equipo que lo recibió (los que todavía no quedaron tapados por ese avance)
// se apagan en fade. En cuanto termina de cubrir toda la tira (MG_GOAL_GROW_MS)
// se pasa a mostrar el marcador.
void Metegol::updateGoalCelebration() {
  unsigned long now     = millis();
  unsigned long elapsed = now - goalPhaseStart;

  float growT  = constrain((float)elapsed / (float)MG_GOAL_GROW_MS, 0.0f, 1.0f);
  float eased  = 1.0f - (1.0f - growT) * (1.0f - growT);  // ease-out
  float radius = eased * goalMaxRadius;  // llega exactamente a cubrir todo al final de MG_GOAL_GROW_MS

  const CRGB teamColor[2] = { CRGB::Red, CRGB::Blue };
  CRGB scoreColor = teamColor[scoringTeam];

  fill_solid(leds, numLeds, CRGB(0, 7, 0));

  for (int led = 0; led < numLeds; led++) {
    float minDist = 1e9f;
    for (int i = 0; i < MG_MAX_PLAYERS; i++) {
      if (players[i].team != scoringTeam) continue;
      float d = fabsf((float)led - (float)players[i].homeLed);
      if (d < minDist) minDist = d;
    }
    if (minDist <= radius) leds[led] = scoreColor;
  }

  for (int i = 0; i < MG_MAX_PLAYERS; i++) {
    MG_Player& p = players[i];
    if (p.team == scoringTeam) continue;
    int ledIdx = constrain((int)roundf(p.pos), 0, numLeds - 1);

    bool covered = false;
    for (int j = 0; j < MG_MAX_PLAYERS; j++) {
      if (players[j].team != scoringTeam) continue;
      if (fabsf((float)ledIdx - (float)players[j].homeLed) <= radius) { covered = true; break; }
    }
    if (!covered) {
      CRGB col = teamColor[p.team];
      col.nscale8((uint8_t)(255.0f * (1.0f - growT)));
      leds[ledIdx] = col;
    }
  }

  drawGoalSparks();  // por encima de todo lo anterior

  showLeds();

  if (elapsed >= MG_GOAL_GROW_MS) {
    phase                 = MG_PHASE_SCOREBOARD;
    goalPhaseStart        = millis();
    blinkWasOn            = -1;
    blinkSweepActive      = false;
  }
}

// Chispas blancas que salen del arco donde entró la pelota hacia el centro
// (larganas 1 vez por gol en triggerGoal). Sin fricción de la pelota: frenan
// más rápido (MG_GOAL_SPARK_DECEL) y en cuanto casi se detienen se van
// fundiendo a negro durante MG_GOAL_SPARK_FADE_MS antes de descartarse.
void Metegol::drawGoalSparks() {
  unsigned long now = millis();
  for (int i = 0; i < MG_GOAL_SPARK_COUNT; i++) {
    MG_GoalSpark& s = goalSparks[i];
    if (s.dead) continue;

    if (!s.fading) {
      s.pos += s.vel;
      s.vel *= MG_GOAL_SPARK_DECEL;
      if (fabsf(s.vel) < MG_GOAL_SPARK_MIN_VEL) {
        s.fading    = true;
        s.fadeStart = now;
      }
    }

    float scale = 1.0f;
    if (s.fading) {
      float t = constrain((float)(now - s.fadeStart) / (float)MG_GOAL_SPARK_FADE_MS, 0.0f, 1.0f);
      if (t >= 1.0f) { s.dead = true; continue; }
      scale = 1.0f - t;
    }

    int  led = constrain((int)roundf(s.pos), 0, numLeds - 1);
    CRGB col = CRGB::White;
    col.nscale8((uint8_t)(255.0f * scale));
    leds[led] = col;
  }
}

// Marcador: 5 slots de MG_SCORE_SLOT_WIDTH LEDs por equipo, separados
// MG_SCORE_SLOT_GAP LEDs entre sí, pegados a cada extremo de la tira (el
// equipo 0 del lado de su propio arco, en el extremo izquierdo; el equipo 1
// en el derecho). Se van llenando desde el extremo hacia el centro, uno por
// gol; los que faltan quedan apagados. El slot del gol recién anotado titila
// entre su color y apagado, acompañado de un tonito corto y descendente cada
// vez que se enciende.
void Metegol::drawScoreboard() {
  fill_solid(leds, numLeds, CRGB::Black);

  const CRGB teamColor[2] = { CRGB::Red, CRGB::Blue };
  const int  pitch = MG_SCORE_SLOT_WIDTH + MG_SCORE_SLOT_GAP;

  unsigned long now     = millis();
  bool          blinkOn = ((now / MG_SCORE_BLINK_MS) % 2) == 0;
  int           lastSlot = score[scoringTeam] - 1;

  if (blinkWasOn >= 0 && blinkOn && blinkWasOn == 0 && !SoundManager::isPlaying()) {
    blinkSweepStart  = now;
    blinkSweepActive = true;
  }
  blinkWasOn = blinkOn ? 1 : 0;

  if (blinkSweepActive) {
    unsigned long elapsed = now - blinkSweepStart;
    if (elapsed >= MG_SCORE_BLINK_TONE_MS) {
      rtttl::noTone(BUZZER_PIN);
      blinkSweepActive = false;
    } else {
      float t    = (float)elapsed / (float)MG_SCORE_BLINK_TONE_MS;
      int   freq = (int)(MG_SCORE_BLINK_TONE_FREQ_START +
                          (MG_SCORE_BLINK_TONE_FREQ_END - MG_SCORE_BLINK_TONE_FREQ_START) * t);
      rtttl::tone(BUZZER_PIN, freq);
    }
  }

  for (int team = 0; team < 2; team++) {
    for (int s = 0; s < MG_SCORE_TO_WIN; s++) {
      CRGB col;
      if (s >= score[team])                                       col = CRGB::Black;
      else if (team == scoringTeam && s == lastSlot && !blinkOn)   col = CRGB::Black;
      else                                                         col = teamColor[team];

      int startLed, endLed;
      if (team == 0) {
        startLed = s * pitch;
        endLed   = startLed + MG_SCORE_SLOT_WIDTH - 1;
      } else {
        endLed   = (numLeds - 1) - s * pitch;
        startLed = endLed - MG_SCORE_SLOT_WIDTH + 1;
      }

      for (int led = startLed; led <= endLed; led++) {
        if (led >= 0 && led < numLeds) leds[led] = col;
      }
    }
  }

  showLeds();
}

// Si el gol no cerró el partido, tras MG_SCOREBOARD_MS se reinician
// posiciones y se pasa a la pausa previa al próximo saque (como antes). Si
// llegó a MG_SCORE_TO_WIN, tras MG_GAMEOVER_SCORE_MS se pasa al festejo final.
void Metegol::updateScoreboard() {
  unsigned long elapsed = millis() - goalPhaseStart;
  drawScoreboard();

  unsigned long showMs = gameOver ? MG_GAMEOVER_SCORE_MS : MG_SCOREBOARD_MS;
  if (elapsed < showMs) return;

  if (gameOver) {
    phase                 = MG_PHASE_GAMEOVER_SWEEP;
    goalPhaseStart        = millis();
    gameoverFirstPassDone = false;
  } else {
    resetForKickoff();
    phase          = MG_PHASE_RESTART_WAIT;
    goalPhaseStart = millis();
  }
}

// Festejo final: una wave de MG_GAMEOVER_WAVE_WIDTH LEDs del color del
// ganador recorre la tira en MG_GAMEOVER_WAVE_MS y, en cuanto llega al final,
// vuelve a arrancar desde el principio (loop infinito). Si ganó el equipo
// azul (1) va del primer al último LED; si ganó el rojo (0), del último al
// primero. La PRIMERA pasada arranca con todos los LEDs apagados: la wave los
// va "revelando" a su paso (quedan en el nivel "casi apagado"
// MG_GAMEOVER_WAVE_BASE una vez que ella ya pasó) y los que todavía no
// alcanzó quedan negros. De la segunda pasada en adelante ese "revelado" ya
// no se resetea: toda la tira arranca directamente en ese nivel tenue y la
// wave solo viaja por encima. Los botones quedan totalmente inactivos durante
// el primer ciclo (ver onInput); después de esos primeros
// MG_GAMEOVER_WAVE_MS, cualquier botón arranca un partido nuevo.
void Metegol::updateGameOverSweep() {
  unsigned long now     = millis();
  unsigned long elapsed = now - goalPhaseStart;
  if (elapsed >= MG_GAMEOVER_WAVE_MS) gameoverFirstPassDone = true;
  float cycleT = (float)(elapsed % MG_GAMEOVER_WAVE_MS) / (float)MG_GAMEOVER_WAVE_MS;

  float halfWidth = MG_GAMEOVER_WAVE_WIDTH / 2.0f;
  float base      = MG_GAMEOVER_WAVE_BASE / 255.0f;

  const CRGB teamColor[2] = { CRGB::Red, CRGB::Blue };
  CRGB winColor = teamColor[scoringTeam];

  bool  forward    = (scoringTeam == 1);  // azul: primer->ultimo led; rojo: al reves
  float waveCenter = forward ? (cycleT * numLeds) : ((float)(numLeds - 1) - cycleT * numLeds);

  for (int led = 0; led < numLeds; led++) {
    if (!gameoverFirstPassDone) {
      if (forward && led > waveCenter + halfWidth)      { leds[led] = CRGB::Black; continue; }
      if (!forward && led < waveCenter - halfWidth)     { leds[led] = CRGB::Black; continue; }
    }

    float d     = fabsf((float)led - waveCenter);
    float level = (d >= halfWidth) ? base : (base + (1.0f - base) * (1.0f - d / halfWidth));
    CRGB  col   = winColor;
    col.nscale8((uint8_t)(255.0f * level));
    leds[led] = col;
  }

  showLeds();
}

// Vuelve a dejar a todos los jugadores en reposo sobre su home y la pelota
// quieta en el centro, sin lanzarla todavía (eso pasa MG_GOAL_RESTART_DELAY_MS
// más tarde, con startIntroBall() desde MG_PHASE_RESTART_WAIT).
void Metegol::resetForKickoff() {
  for (int i = 0; i < MG_MAX_PLAYERS; i++) {
    MG_Player& p = players[i];
    p.state      = MG_STATE_IDLE;
    p.pos        = (float)p.homeLed;
    p.prevPos    = (float)p.homeLed;
    p.phaseStart = 0;
    p.phaseFrom  = (float)p.homeLed;
    p.phaseTo    = (float)p.homeLed;
    p.phaseDurMs = 0;
    p.hasHitBall = false;
  }
  ball.pos = numLeds / 2.0f;
  ball.vel = 0.0f;
}

// Intro de arranque (solo en begin(), marcador 0-0): los jugadores van
// saliendo del centro de la tira hacia su lugar, en el orden de introOrder
// (arqueros primero, después el resto de campo del más lejano al más cercano
// al centro). Salen de a uno cada MG_INTRO_STAGGER_MS sin esperar a que el
// anterior haya llegado (MG_INTRO_PLAYER_MS, la duración de cada caminata, es
// mayor que el stagger, así que se superponen varios a la vez). Mientras
// tanto la pelota no se dibuja. Cuando el último termina de llegar, arranca
// la pelota rebotando (startIntroBall).
void Metegol::updateIntroPlayers() {
  unsigned long now = millis();

  fill_solid(leds, numLeds, CRGB(0, 7, 0));
  setLed(0, CRGB::White);
  setLed(numLeds - 1, CRGB::White);

  float center    = numLeds / 2.0f;
  const CRGB teamColor[2] = { CRGB::Red, CRGB::Blue };

  for (int i = 0; i < MG_MAX_PLAYERS; i++) {
    MG_Player& p = players[introOrder[i]];
    unsigned long startAt = introStartTime + (unsigned long)(i * MG_INTRO_STAGGER_MS);
    if (now < startAt) continue;  // todavía no le toca salir
    unsigned long elapsed = now - startAt;

    CRGB col = teamColor[p.team];
    if (elapsed >= MG_INTRO_PLAYER_MS) {
      col.nscale8(baseBrightness(p));
      setLed(p.homeLed, col);
    } else {
      float t      = (float)elapsed / (float)MG_INTRO_PLAYER_MS;
      float eased  = t * t * (3.0f - 2.0f * t);  // ease-in-out
      float pos    = center + ((float)p.homeLed - center) * eased;
      setLed(constrain((int)roundf(pos), 0, numLeds - 1), col);
    }
  }

  showLeds();

  unsigned long totalMs = (unsigned long)(MG_MAX_PLAYERS - 1) * MG_INTRO_STAGGER_MS + MG_INTRO_PLAYER_MS;
  if (now - introStartTime >= totalMs) startIntroBall();
}

// Ubica a los 2 jugadores más cercanos al centro (uno de cada equipo) y deja
// a la pelota rebotando entre sus 2 homes hasta que alguno la patee.
void Metegol::startIntroBall() {
  float center = numLeds / 2.0f;
  int   closestIdx[2]  = { -1, -1 };
  float closestDist[2] = { 1e9f, 1e9f };
  for (int i = 0; i < MG_MAX_PLAYERS; i++) {
    int   t = players[i].team;
    float d = fabsf((float)players[i].homeLed - center);
    if (d < closestDist[t]) { closestDist[t] = d; closestIdx[t] = i; }
  }

  float homeA = (float)players[closestIdx[0]].homeLed;
  float homeB = (float)players[closestIdx[1]].homeLed;
  introBallLo = fminf(homeA, homeB);
  introBallHi = fmaxf(homeA, homeB);

  ball.pos = center;
  ball.vel = MG_INTRO_BALL_SPEED;
  phase    = MG_PHASE_INTRO_BALL;
}

// La pelota rebota sola entre introBallLo/Hi (sin fricción, no es gol) hasta
// que algún player la patea: ahí checkKickCollisions ya deja ball.vel con la
// velocidad de la patada y se pasa a juego normal.
void Metegol::updateIntroBall() {
  unsigned long now = millis();
  for (int i = 0; i < MG_MAX_PLAYERS; i++) updatePlayer(players[i]);

  float prevPos = ball.pos;
  ball.pos += ball.vel;
  if (ball.pos <= introBallLo) {
    ball.pos = introBallLo;
    ball.vel = fabsf(ball.vel);
  } else if (ball.pos >= introBallHi) {
    ball.pos = introBallHi;
    ball.vel = -fabsf(ball.vel);
  }

  if (checkKickCollisions(now, prevPos)) phase = MG_PHASE_PLAY;

  renderFrame();
}

// Dibuja un player como 1 LED. Dibuja la pelota con "sub-pixel": en vez de
// redondear su posición a un LED entero (lo que a velocidad baja se ve como
// saltos discretos de un LED al siguiente), reparte el brillo entre los 2
// LEDs vecinos según la parte fraccionaria de ball.pos. El LED hacia el que
// se dirige se va "alfeando" (crece de 0% a 100%) y el que deja atrás se va
// apagando (de 100% a 0%), sea cual sea la dirección de movimiento.
void Metegol::drawBall() {
  float pos  = ball.pos;
  int   low  = constrain((int)pos, 0, numLeds - 1);
  float frac = pos - low;
  int   high = low + 1;
  if (high > numLeds - 1) { high = low; frac = 0.0f; }

  uint8_t lowV = (uint8_t)(255.0f * (1.0f - frac));
  setLed(low, CRGB(lowV, lowV, lowV));
  if (high != low) {
    uint8_t highV = (uint8_t)(255.0f * frac);
    setLed(high, CRGB(highV, highV, highV));
  }
}

void Metegol::update() {
  unsigned long now = millis();
  if (now - lastUpdate < MG_UPDATE_MS) return;
  lastUpdate = now;

  updateKickSound();

  if (phase == MG_PHASE_INTRO_PLAYERS) {
    updateIntroPlayers();
    return;
  }

  if (phase == MG_PHASE_INTRO_BALL) {
    updateAI();
    updateIntroBall();
    return;
  }

  if (phase == MG_PHASE_GOAL) {
    updateGoalCelebration();
    return;
  }

  if (phase == MG_PHASE_SCOREBOARD) {
    updateScoreboard();
    return;
  }

  if (phase == MG_PHASE_GAMEOVER_SWEEP) {
    updateGameOverSweep();
    return;
  }

  if (phase == MG_PHASE_RESTART_WAIT) {
    renderFrame();
    if (now - goalPhaseStart >= MG_GOAL_RESTART_DELAY_MS) startIntroBall();
    return;
  }

  updateAI();
  for (int i = 0; i < MG_MAX_PLAYERS; i++) updatePlayer(players[i]);
  if (updateBall()) {
    triggerGoal(ball.pos <= 0.0f);
    return;
  }
  renderFrame();
}

// IA simple para cuando falta un control al entrar al juego: cada
// MG_AI_THINK_MS "mira" si la pelota está lo bastante cerca del home de
// alguno de sus jugadores en reposo y, si es así, patea con una probabilidad
// MG_AI_ACCURACY (no siempre acierta ni reacciona: no es infalible). También
// se evalúa durante MG_PHASE_INTRO_BALL, para que la IA pueda arrancar el
// partido si le toca a ella patear la pelota que rebota en el centro.
void Metegol::updateAI() {
  if (aiTeam < 0) return;

  unsigned long now = millis();
  if (now - aiLastThink < MG_AI_THINK_MS) return;
  aiLastThink = now;

  for (int i = 0; i < MG_MAX_PLAYERS; i++) {
    MG_Player& p = players[i];
    if (p.team != aiTeam || p.state != MG_STATE_IDLE) continue;
    if (fabsf(ball.pos - (float)p.homeLed) > MG_AI_REACTION_LEDS) continue;
    if ((float)random(0, 100) >= MG_AI_ACCURACY * 100.0f) continue;
    triggerKick(p);
  }
}

void Metegol::renderFrame() {
  fill_solid(leds, numLeds, CRGB(0, 7, 0));
  setLed(0, CRGB::White);
  setLed(numLeds - 1, CRGB::White);

  const CRGB teamColor[2] = { CRGB::Red, CRGB::Blue };

  for (int i = 0; i < MG_MAX_PLAYERS; i++) {
    MG_Player& p = players[i];
    CRGB col = teamColor[p.team];
    if (p.state != MG_STATE_KICK) {
      col.nscale8(baseBrightness(p));
      if (p.state == MG_STATE_RETURN) col.nscale8(MG_RETURN_DIM);
    }
    setLed(constrain((int)roundf(p.pos), 0, numLeds - 1), col);
  }

  drawBall();

  showLeds();
}
