#include "BeachVolley.h"
#include <NonBlockingRtttl.h>  // rtttl::tone/noTone: mismo canal LEDC que usa SoundManager

extern bool isPlayerConnected(int player);  // definido en main.ino

// Equipo 0 = azul (mitad izquierda), equipo 1 = rojo (mitad derecha).
static const CRGB TEAM_COLOR[2] = { CRGB::Blue, CRGB::Red };

BeachVolley::BeachVolley(CRGB* leds, int numLeds, U8G2* display)
  : GameBase(leds, numLeds, display) {}

// Vuelo de la pelota (saque, pase automático o remate): arranca lenta y se
// va acelerando todo el recorrido (nunca frena), con la sombra viajando a
// velocidad lineal en paralelo — por eso la pelota siempre va atrás de la
// sombra durante el vuelo, y solo la alcanza justo al llegar (t=1), que es
// el instante del "pique".
static float easeAccel(float t) {
  return 1.0f - cosf(t * PI / 2.0f);
}

void BeachVolley::begin() {
  netPos        = numLeds / 2;
  state         = BV_SERVING;
  servingPlayer = 0;

  pos[0] = BV_SERVE_POS;
  pos[1] = numLeds - 1 - BV_SERVE_POS;
  vel[0] = vel[1] = 0.0f;

  serveStart  = millis();
  ballPos     = pos[0] + 1.0f;
  shadowPos   = ballPos;
  ballSize    = 1;
  lastHitter  = 0;
  bounceMarkPos   = 0.0f;
  bounceMarkTime  = 0;
  deadStart       = 0;

  flightFrom = flightTo = 0.0f;
  flightStartMs = 0;
  flightDurMs   = 1.0f;
  flightHitter = flightCheckTeam = 0;
  flightStage  = 0;
  flightArc    = 0.0f;
  meterPlayer      = -1;

  tilt[0] = tilt[1] = 0.0f;
  for (int p = 0; p < 2; p++) {
    swingState[p]      = BV_SWING_IDLE;
    swingPos[p]        = pos[p];
    swingPrevPos[p]    = pos[p];
    swingPhaseStart[p] = 0;
    swingPhaseFrom[p]  = 0.0f;
    swingPhaseTo[p]    = 0.0f;
    swingPhaseDurMs[p] = 0;
    swingHasHitBall[p] = false;
    swingBackLeds[p]   = BV_BACK_LEDS;
    receiving[p]       = false;
    receiveStart[p]    = 0;
  }
  for (int i = 0; i < BV_HIT_SPARK_COUNT; i++) hitSparks[i].dead = true;

  score[0] = score[1] = 0;
  winner       = 0;
  goPhase      = 0;
  goTimer      = 0;
  goFillStep   = 0;
  goEraseCount = 0;

  lastScorer       = 0;
  matchWon         = false;
  scoreboardStart  = 0;
  blinkWasOn       = -1;
  blinkSweepStart  = 0;
  blinkSweepActive = false;

  // Si al entrar solo hay un control conectado, el otro player pasa a jugarlo
  // la IA. Con los 2 conectados (o ninguno) se juega normal. Este chequeo se
  // repite en updateAI() (no es solo acá) porque justo al entrar al juego el
  // control humano puede todavía no haber mandado su primer paquete: si acá
  // diera "ningún control conectado" y no se re-chequeara nunca más, la IA
  // quedaría desactivada para siempre y el rival no se movería ni sacaría.
  aiPlayer      = -1;
  aiLastThink   = 0;
  aiCheckLastMs = 0;

  introActive     = true;
  introPhase      = 0;
  introStart      = millis();
  introPhaseStart = millis();

  lastUpdate = millis();
  frameDt    = BV_UPDATE_MS;
  clearLeds();
}

// ── Easing saque ─────────────────────────────────────────────────────
float BeachVolley::serveBallFraction(unsigned long elapsed) {
  float halfPeriod = BV_SERVE_PERIOD_MS / 2.0f;
  float t = fmodf((float)elapsed / halfPeriod, 2.0f);
  if (t < 1.0f) return 2.0f * t - t * t;
  float s = t - 1.0f;
  return 1.0f - s * s;
}

// ── Movimiento genérico de jugador ────────────────────────────────────
// Mismo modelo (y mismos BV_*, calcados de TZ_*) que TiraZombies::update().
static void movePlayer(float& p, float& v, float tilt, float minPos, float maxPos, unsigned long dt) {
  if (tilt == 0.0f) {
    v *= BV_BRAKE;  // frena rápido cuando el control está quieto
    if (fabsf(v) < 0.001f) v = 0.0f;
  } else {
    v += tilt * BV_ACCEL * dt;
    v *= BV_FRICTION;
    v  = constrain(v, -BV_MAX_SPEED, BV_MAX_SPEED);
  }
  p += v * dt;
  if (p < minPos) { p = minPos; v = 0.0f; }
  if (p > maxPos) { p = maxPos; v = 0.0f; }
}

// ── Arranca un vuelo de la pelota (saque, pases automáticos o remate) ────
// De "from" a "to" en "durMs", con el ease que arranca lento y se va
// acelerando (easeAccel) y la sombra viajando en paralelo a velocidad
// lineal — coinciden justo al llegar (el pique, ver updateFlight). hitterTeam
// es quién la mandó (para culparlo si se va de la cancha); checkTeam es el
// equipo relevante al llegar (el mismo equipo si es un pase interno, el
// rival si cruza la red); stage define qué pasa al llegar (ver el campo
// flightStage en BeachVolley.h). flightArc (cuánto "globo" se ve, ver
// BV_BALL_MAX_GROW) no se recibe como parámetro: se calcula solo acá según
// la velocidad promedio de este vuelo (distancia/durMs) — más lento, más
// globo; a partir de BV_BALL_SPEED_FAST ya es vuelo raso.
void BeachVolley::startFlight(float from, float to, float durMs, int hitterTeam, int checkTeam, int stage) {
  flightFrom      = from;
  flightTo        = to;
  flightStartMs   = millis();
  flightDurMs     = durMs;
  flightHitter    = hitterTeam;
  flightCheckTeam = checkTeam;
  flightStage     = stage;

  float speed = fabsf(to - from) / durMs;  // LEDs/ms
  flightArc = constrain((BV_BALL_SPEED_FAST - speed) /
                         (BV_BALL_SPEED_FAST - BV_BALL_SPEED_SLOW), 0.0f, 1.0f);

  ballPos   = from;
  shadowPos = from;
  ballSize  = 1;
}

// ── Golpe animado: arranca la animación (igual que triggerKick en Metegol) ─
// Retroceso → pegada → vuelta, ver updateSwing()/checkServeCollision()/
// checkSpikeCollision(). Si el player ya está en medio de un golpe, lo
// ignora (1 golpe por apretón). backLeds es la distancia de retroceso de
// este golpe en particular (BV_BACK_LEDS para el saque, BV_SPIKE_BACK_LEDS
// para el remate) — se guarda en swingBackLeds[p] porque updateSwing() la
// necesita después, al armar la fase de pegada.
void BeachVolley::triggerSwing(int p, float backLeds) {
  if (swingState[p] != BV_SWING_IDLE) return;
  int netDir = (p == 0) ? 1 : -1;

  swingBackLeds[p]   = backLeds;
  swingState[p]      = BV_SWING_BACK;
  swingPhaseStart[p] = millis();
  swingPhaseFrom[p]  = pos[p];
  swingPhaseTo[p]    = pos[p] - netDir * backLeds;
  swingPhaseDurMs[p] = BV_BACKSWING_MS;
  swingHasHitBall[p] = false;
}

// ── Golpe: avanza la animación de un player ────────────────────────────
// Retroceso (rápido→lento) → pegada (lento→rápido→lento) → vuelta a la
// posición de origen (lento→rápido); mismas curvas y mismos tiempos que la
// patada de Metegol (updatePlayer). pos[p] queda congelada durante todo el
// golpe (no se llama a movePlayer para ese player mientras dura), así que
// sirve de "home" fijo para las 3 fases.
void BeachVolley::updateSwing(int p) {
  swingPrevPos[p] = swingPos[p];
  if (swingState[p] == BV_SWING_IDLE) { swingPos[p] = pos[p]; return; }

  if (swingState[p] == BV_SWING_HIT_PAUSE) {
    // Led de swing congelado justo en el punto de contacto (ver
    // checkServeCollision). Pasado el freeze, la animación se resetea
    // directo a reposo, sin pasar por la vuelta suave.
    if (millis() - swingPhaseStart[p] >= swingPhaseDurMs[p]) {
      swingState[p] = BV_SWING_IDLE;
      swingPos[p]   = pos[p];
    }
    return;
  }

  unsigned long now = millis();
  float t = (float)(now - swingPhaseStart[p]) / (float)swingPhaseDurMs[p];
  t = constrain(t, 0.0f, 1.0f);

  float eased;
  if      (swingState[p] == BV_SWING_BACK)   eased = 1.0f - (1.0f - t) * (1.0f - t);  // ease-out
  else if (swingState[p] == BV_SWING_STROKE) eased = t * t * (3.0f - 2.0f * t);        // ease-in-out
  else                                        eased = t * t;                            // ease-in (RETURN)

  swingPos[p] = swingPhaseFrom[p] + (swingPhaseTo[p] - swingPhaseFrom[p]) * eased;
  if (t < 1.0f) return;

  int netDir = (p == 0) ? 1 : -1;
  if (swingState[p] == BV_SWING_BACK) {
    swingState[p]      = BV_SWING_STROKE;
    swingPhaseStart[p] = now;
    swingPhaseFrom[p]  = swingPhaseTo[p];
    swingPhaseTo[p]    = pos[p] + netDir * swingBackLeds[p];
    swingPhaseDurMs[p] = BV_STROKE_MS;
  } else if (swingState[p] == BV_SWING_STROKE) {
    swingState[p]      = BV_SWING_RETURN;
    swingPhaseStart[p] = now;
    swingPhaseFrom[p]  = swingPhaseTo[p];
    swingPhaseTo[p]    = pos[p];
    swingPhaseDurMs[p] = BV_RETURN_MS;
  } else {  // vuelta completa
    swingState[p] = BV_SWING_IDLE;
    swingPos[p]   = pos[p];
  }
}

// ── Golpe animado: chequea si el swing de p conectó con la pelota en este
// frame ─ Solo puede pegarle durante BV_SWING_STROKE (en el retroceso y en la
// vuelta la pelota nunca impacta), y como mucho 1 vez por animación
// (swingHasHitBall). Se compara el tramo recorrido por el led de swing en
// este frame contra el tramo recorrido por la pelota (no solo dónde
// terminan), igual que en Metegol, para no saltearse el contacto. Si hay
// contacto, deja en outLed dónde está el swing en ese instante (eso decide
// la fuerza, ver checkServeCollision/checkSpikeCollision).
bool BeachVolley::swingHitBallThisFrame(int p, float prevBallPos, float curBallPos, int& outLed) {
  if (swingState[p] != BV_SWING_STROKE || swingHasHitBall[p]) return false;

  int loLed = (int)roundf(fminf(prevBallPos, curBallPos));
  int hiLed = (int)roundf(fmaxf(prevBallPos, curBallPos));
  int loP   = (int)roundf(fminf(swingPrevPos[p], swingPos[p]));
  int hiP   = (int)roundf(fmaxf(swingPrevPos[p], swingPos[p]));
  if (hiLed < loP || loLed > hiP) return false;  // sin solape entre los 2 tramos

  outLed = (int)roundf(swingPos[p]);
  return true;
}

// ── Saque: resuelve el contacto (ver swingHitBallThisFrame) ──────────────
// La pelota nunca se pausa mientras el golpe sucede. El punto de contacto
// dentro del recorrido de la pegada decide la fuerza (más cerca de home =
// más fuerte), igual que en Metegol — pero acá ya no hay distinción de
// lob/drive: el saque siempre viaja con el mismo ease (ver easeAccel) hacia
// el otro lado, y ahí arranca la Secuencia de un punto (ver BeachVolley.h).
void BeachVolley::checkServeCollision(float prevBallPos) {
  for (int p = 0; p < 2; p++) {
    int pLed;
    if (!swingHitBallThisFrame(p, prevBallPos, ballPos, pLed)) continue;

    int   netDir = (p == 0) ? 1 : -1;
    float dist   = fabsf((float)pLed - pos[p]);
    float t      = constrain(dist / swingBackLeds[p], 0.0f, 1.0f);
    float lerp   = 1.0f - t;  // más cerca de home (el centro de la pegada), más fuerte

    float ledsTravel = BV_SERVE_LEDS_MIN + lerp * (BV_SERVE_LEDS_MAX - BV_SERVE_LEDS_MIN);
    float ms         = BV_BALL_TIME_MIN_MS + lerp * (BV_BALL_TIME_MAX_MS - BV_BALL_TIME_MIN_MS);

    swingHasHitBall[p] = true;
    // El led de swing se congela ahí mismo BV_HIT_PAUSE_MS y después se
    // resetea directo a reposo (ver updateSwing), en vez de seguir el
    // recorrido normal de pegada + vuelta.
    swingState[p]      = BV_SWING_HIT_PAUSE;
    swingPhaseStart[p] = millis();
    swingPhaseDurMs[p] = BV_HIT_PAUSE_MS;

    spawnHitSparks((float)pLed, -netDir, CRGB::Green);
    sendJoystickSoundToPlayer(p + 1, SND_BV_HIT);

    lastHitter   = p;
    float target = constrain((float)pLed + (float)netDir * ledsTravel, 0.0f, (float)(numLeds - 1));
    startFlight((float)pLed, target, ms, p, 1 - p, /*stage=*/0);
    state = BV_FLIGHT;
    return;
  }
}

// ── Remate (toque 3): resuelve el contacto del swing de meterPlayer contra
// la pelota, que está quieta esperando en ballPos (prevBallPos == ballPos,
// no se mueve) — ver swingHitBallThisFrame. Igual que el saque, más cerca
// de home el contacto, más fuerte sale; a diferencia del saque, el destino
// siempre es un punto al azar en la mitad de atrás de la cancha rival (la
// fuerza no cambia adónde llega, cambia cuánto tarda — ver BV_BALL_TIME_*).
void BeachVolley::checkSpikeCollision() {
  int p = meterPlayer;
  if (p < 0) return;

  int pLed;
  if (!swingHitBallThisFrame(p, ballPos, ballPos, pLed)) return;

  int   netDir = (p == 0) ? 1 : -1;
  float dist   = fabsf((float)pLed - pos[p]);
  float t      = constrain(dist / swingBackLeds[p], 0.0f, 1.0f);
  float lerp   = 1.0f - t;  // más cerca de home, más fuerte

  swingHasHitBall[p] = true;
  swingState[p]      = BV_SWING_HIT_PAUSE;
  swingPhaseStart[p] = millis();
  swingPhaseDurMs[p] = BV_HIT_PAUSE_MS;

  spawnHitSparks((float)pLed, -netDir, CRGB::Green);
  sendJoystickSoundToPlayer(p + 1, SND_BV_HIT);
  lastHitter  = p;
  meterPlayer = -1;

  int otherTeam = 1 - p;
  int rivalLo   = (otherTeam == 0) ? 0            : (netPos + 1);
  int rivalHi   = (otherTeam == 0) ? (netPos - 1) : (numLeds - 1);
  int rivalMid  = (rivalLo + rivalHi) / 2;
  int targetLo  = (otherTeam == 0) ? rivalLo  : rivalMid;
  int targetHi  = (otherTeam == 0) ? rivalMid : rivalHi;
  float target  = (float)random(targetLo, targetHi + 1);

  float ms = BV_BALL_TIME_MAX_MS - lerp * (BV_BALL_TIME_MAX_MS - BV_BALL_TIME_MIN_MS);
  startFlight((float)pLed, target, ms, p, otherTeam, /*stage=*/0);
  state = BV_FLIGHT;
}

// ── Remate: arranca el toque 3 para "team" — la pelota queda quieta en
// ballPos esperando su swing (ver onInput/updateAI para el trigger humano o
// de IA, y checkSpikeCollision para la resolución).
void BeachVolley::startMeter(int team) {
  meterPlayer = team;
  state       = BV_METER;
}

// ── Termina el punto: lo perdió loserTeam. Congela el juego BV_FAULT_FREEZE_MS
// (ver updateDead/renderFrame): la pelota queda marcada, titilando en rojo,
// justo en el LED donde picó (o donde se la clampeó, si se fue de la cancha
// en pleno vuelo), y los 2 jugadores de loserTeam se pintan de rojo sólido.
void BeachVolley::enterDead(int loserTeam) {
  loserPlayer = loserTeam;
  ballPos     = constrain(ballPos, 0.0f, (float)(numLeds - 1));
  ballSize    = 1;  // al tocar el piso la pelota siempre vuelve a ocupar 1 solo LED
  deadStart   = millis();
  state       = BV_BALL_DEAD;
  playSound(SND_BV_GAMEOVER);
}

// ── Chispas al conectar un golpe: mismo patrón que las de gol de Metegol ──
void BeachVolley::spawnHitSparks(float origin, int dir, CRGB color) {
  for (int i = 0; i < BV_HIT_SPARK_COUNT; i++) {
    float speed = BV_HIT_SPARK_SPEED_MIN +
                  (float)random(0, 1000) / 1000.0f * (BV_HIT_SPARK_SPEED_MAX - BV_HIT_SPARK_SPEED_MIN);
    hitSparks[i].pos       = origin;
    hitSparks[i].vel       = (float)dir * speed;
    hitSparks[i].col       = color;
    hitSparks[i].fading    = false;
    hitSparks[i].fadeStart = 0;
    hitSparks[i].dead      = false;
  }
}

void BeachVolley::drawHitSparks() {
  unsigned long now = millis();
  for (int i = 0; i < BV_HIT_SPARK_COUNT; i++) {
    BV_HitSpark& s = hitSparks[i];
    if (s.dead) continue;

    if (!s.fading) {
      s.pos += s.vel;
      s.vel *= BV_HIT_SPARK_DECEL;
      if (fabsf(s.vel) < BV_HIT_SPARK_MIN_VEL) {
        s.fading    = true;
        s.fadeStart = now;
      }
    }

    float scale = 1.0f;
    if (s.fading) {
      float t = constrain((float)(now - s.fadeStart) / (float)BV_HIT_SPARK_FADE_MS, 0.0f, 1.0f);
      if (t >= 1.0f) { s.dead = true; continue; }
      scale = 1.0f - t;
    }

    int  led = (int)roundf(s.pos);
    if (led < 0 || led >= numLeds) { s.dead = true; continue; }
    CRGB col = s.col;
    col.nscale8((uint8_t)(255.0f * scale));
    leds[led] = col;
  }
}

// ── Intro ─────────────────────────────────────────────────────────────
void BeachVolley::updateIntro() {
  unsigned long now = millis();

  if (introPhase == 0) {
    unsigned long elapsed = now - introStart;
    float progress = constrain((float)elapsed / 2000.0f, 0.0f, 1.0f);

    int leftLed  = (int)(progress * netPos);
    int rightLed = numLeds - 1 - leftLed;

    rtttl::tone(BUZZER_PIN, (int)(4000.0f - progress * 3400.0f));

    fill_solid(leds, numLeds, CRGB::Black);
    if (leftLed < rightLed) {
      leds[leftLed]  = TEAM_COLOR[0];
      leds[rightLed] = TEAM_COLOR[1];
    } else {
      leds[netPos] = CRGB::White;
    }
    FastLED.show();

    if (leftLed >= rightLed || elapsed >= 2200) {
      rtttl::noTone(BUZZER_PIN);
      introPhase      = 1;
      introPhaseStart = now;
      pos[0] = 0.0f;
      pos[1] = (float)(numLeds - 1);
    }

  } else {
    unsigned long elapsed = now - introPhaseStart;
    float progress = constrain((float)elapsed / 1000.0f, 0.0f, 1.0f);
    float t = progress * progress * (3.0f - 2.0f * progress);  // smoothstep

    pos[0] = t * BV_SERVE_POS;
    pos[1] = (numLeds - 1) - t * BV_SERVE_POS;

    int lp0 = (int)round(pos[0]);
    int lp1 = (int)round(pos[1]);

    fill_solid(leds, numLeds, CRGB::Black);
    leds[constrain(lp0, 0, numLeds - 1)] = TEAM_COLOR[0];
    leds[constrain(lp1, 0, numLeds - 1)] = TEAM_COLOR[1];
    leds[netPos] = CRGB::White;
    FastLED.show();

    if (progress >= 1.0f) {
      introActive = false;
      pos[0] = BV_SERVE_POS;
      pos[1] = numLeds - 1 - BV_SERVE_POS;
      vel[0] = vel[1] = 0.0f;
      lastUpdate = millis();
    }
  }
}

// ── Estado: SAQUE ─────────────────────────────────────────────────────
void BeachVolley::updateServe() {
  int sp = servingPlayer, op = 1 - sp;
  if (swingState[op] == BV_SWING_IDLE) {
    float minOp = (op == 0) ? 0.0f               : (float)(netPos + 1);
    float maxOp = (op == 0) ? (float)(netPos - 1) : (float)(numLeds - 1);
    movePlayer(pos[op], vel[op], tilt[op], minOp, maxOp, frameDt);
  } else {
    vel[op] = 0.0f;
  }
  vel[sp] = 0.0f;

  float prevBallPos = ballPos;
  float fraction = serveBallFraction(millis() - serveStart);
  if (sp == 0) {
    ballPos = pos[0] + 1.0f + (BV_SERVE_TRAVEL - 1.0f) * fraction;
  } else {
    ballPos = pos[1] - 1.0f - (BV_SERVE_TRAVEL - 1.0f) * fraction;
  }

  checkServeCollision(prevBallPos);
}

// ── Estado: VUELO ─────────────────────────────────────────────────────
// La pelota viaja de flightFrom a flightTo con easeAccel (arranca lenta y se
// va acelerando todo el recorrido); la sombra viaja en paralelo a velocidad
// lineal y llega al mismo punto justo cuando la pelota llega (t=1): ese es
// el "pique". Si se va de la
// cancha antes de llegar, pierde el punto quien la mandó (flightHitter). Al
// llegar, el comportamiento depende de flightStage (ver BeachVolley.h):
// 0 (recepción o remate cruzando la red) y 2 (el armado del compañero)
// chequean la zona del manejado de flightCheckTeam (en stage 0, su ancho
// depende de si se tiró a recibir, ver receiving[]) — si no está, pierde el
// punto; si está, deja la pelota esperando su swing de remate (stage 2) o,
// si es la recepción (stage 0 sin golpe previo), dispara directo el toque 2
// hacia el compañero.
// 1 (el pase del receptor al compañero) nunca falla ni chequea nada: al
// llegar dispara automáticamente el toque 2.5 (stage 2) del compañero.
void BeachVolley::updateFlight() {
  // "Recibiendo" (ver onInput): vence solo a los BV_RECEIVE_MS si para
  // entonces la pelota todavía no llegó — vuelve a su ancho/titileo normal y
  // puede volver a intentarlo.
  for (int p = 0; p < 2; p++)
    if (receiving[p] && millis() - receiveStart[p] >= BV_RECEIVE_MS) receiving[p] = false;

  for (int p = 0; p < 2; p++) {
    if (swingState[p] != BV_SWING_IDLE || receiving[p]) { vel[p] = 0.0f; continue; }
    float minPos = (p == 0) ? 0.0f               : (float)(netPos + 1);
    float maxPos = (p == 0) ? (float)(netPos - 1) : (float)(numLeds - 1);
    movePlayer(pos[p], vel[p], tilt[p], minPos, maxPos, frameDt);
  }

  unsigned long now     = millis();
  float         elapsed = (float)(now - flightStartMs);
  float         t       = constrain(elapsed / flightDurMs, 0.0f, 1.0f);

  ballPos   = flightFrom + (flightTo - flightFrom) * easeAccel(t);
  shadowPos = flightFrom + (flightTo - flightFrom) * t;

  // Altura visual: parábola en t (0 al salir y al picar, máxima a mitad de
  // camino), escalada por flightArc — ver BV_BALL_MAX_GROW en BeachVolley.h.
  float heightFrac = 4.0f * t * (1.0f - t);
  ballSize = 1 + (int)roundf(flightArc * (float)BV_BALL_MAX_GROW * heightFrac);

  if (ballPos < 0.0f || ballPos >= (float)numLeds) {
    enterDead(flightHitter);
    return;
  }

  if (t < 1.0f) return;

  bounceMarkPos  = ballPos;
  bounceMarkTime = now;

  int team = flightCheckTeam;

  if (flightStage == 1) {
    // Llegó al compañero (toque 2): siempre exitoso, no se chequea nada.
    // Arma automáticamente el toque 2.5, también de globo, hacia un punto al
    // azar en la propia mitad, entre BV_TEAMMATE_SET_BACK LEDs detrás de su
    // posición y la mitad del propio campo.
    int   awayDir = (team == 0) ? -1 : 1;  // hacia el propio extremo, alejándose de la red
    float pointA  = ballPos + (float)(awayDir * BV_TEAMMATE_SET_BACK);
    int   ownLo   = (team == 0) ? 0          : (netPos + 1);
    int   ownHi   = (team == 0) ? (netPos - 1) : (numLeds - 1);
    float pointB  = (float)((ownLo + ownHi) / 2);
    float lo      = fminf(pointA, pointB);
    float hi      = fmaxf(pointA, pointB);
    float target  = constrain((float)random((int)lo, (int)hi + 1), 0.0f, (float)(numLeds - 1));
    startFlight(ballPos, target, BV_SET_FLIGHT_MS, team, team, /*stage=*/2);
    return;
  }

  // En la recepción (stage 0), si el manejado se tiró a recibir (ver
  // onInput) su zona crece de BV_PLAYER_HIT_LEDS a BV_RECEIVE_LEDS; en
  // cualquier otro caso (stage 2, o stage 0 sin tirarse) es la base.
  float half  = (flightStage == 0 && receiving[team]) ? (float)BV_RECEIVE_LEDS / 2.0f
                                                       : (float)BV_PLAYER_HIT_LEDS / 2.0f;
  bool inZone = fabsf(ballPos - pos[team]) <= half;
  receiving[team] = false;  // se resuelve acá, con éxito o sin él — ya no hace falta mantenerla
  if (!inZone) { enterDead(team); return; }

  if (flightStage == 2) {
    // Llegó el armado del compañero: recién acá se chequea si el manejado
    // está a tiempo (ya lo confirmó el chequeo de arriba) para el remate.
    startMeter(team);
    return;
  }

  // Recepción (stage 0): el pique sobre el player ya alcanza. Dispara
  // directo el toque 2 hacia el compañero fijo.
  spawnHitSparks(ballPos, (team == 0) ? -1 : 1, CRGB::Green);
  sendJoystickSoundToPlayer(team + 1, SND_BV_HIT);
  lastHitter = team;
  float mateLed = (float)((team == 0) ? (netPos - BV_TEAMMATE_OFFSET) : (netPos + BV_TEAMMATE_OFFSET));
  startFlight(ballPos, mateLed, BV_SET_FLIGHT_MS, team, team, /*stage=*/1);
}

// ── Estado: REMATE (toque 3) ─────────────────────────────────────────────
// La pelota queda quieta en el punto donde llegó el armado (ballPos),
// esperando el swing de meterPlayer (ver onInput/updateAI para el trigger,
// checkSpikeCollision para la resolución). Los 2 players se pueden seguir
// moviendo mientras tanto (salvo, claro, el que está en medio del swing) —
// no hay timeout: si no conecta, la pelota se queda ahí esperando.
void BeachVolley::updateMeter() {
  for (int p = 0; p < 2; p++) {
    if (swingState[p] != BV_SWING_IDLE) { vel[p] = 0.0f; continue; }
    float minPos = (p == 0) ? 0.0f               : (float)(netPos + 1);
    float maxPos = (p == 0) ? (float)(netPos - 1) : (float)(numLeds - 1);
    movePlayer(pos[p], vel[p], tilt[p], minPos, maxPos, frameDt);
  }

  checkSpikeCollision();
}

// ── Estado: FALLA (congelado) ─────────────────────────────────────────
// Durante BV_FAULT_FREEZE_MS no pasa nada más que el titileo de la pelota
// (ver renderFrame); pasado ese segundo, se otorga el punto y sigue la
// pantalla de resultados de siempre.
void BeachVolley::updateDead() {
  if (millis() - deadStart < BV_FAULT_FREEZE_MS) return;

  int w = 1 - loserPlayer;
  score[w]++;
  lastScorer    = w;
  matchWon      = (score[w] >= BV_WIN_SCORE);
  if (matchWon) winner = w;
  servingPlayer = 1 - loserPlayer;  // a quién le toca sacar si el partido sigue

  scoreboardStart  = millis();
  blinkWasOn       = -1;
  blinkSweepActive = false;
  state            = BV_SCOREBOARD;
}

// ── Update principal ──────────────────────────────────────────────────
void BeachVolley::update() {
  if (introActive) { updateIntro(); return; }
  unsigned long now = millis();
  if (now - lastUpdate < BV_UPDATE_MS) return;
  frameDt    = now - lastUpdate;
  lastUpdate = now;

  if (state == BV_GAME_OVER)  { updateGameOver();  return; }
  if (state == BV_SCOREBOARD) { updateScoreboard(); return; }

  updateSwing(0);
  updateSwing(1);
  updateAI();

  if      (state == BV_SERVING)   updateServe();
  else if (state == BV_FLIGHT)    updateFlight();
  else if (state == BV_METER)     updateMeter();
  else if (state == BV_BALL_DEAD) updateDead();

  renderFrame();
}

// ── Input ─────────────────────────────────────────────────────────────
// Durante el saque, cualquiera de los 2 botones dispara el golpe animado
// (retroceso → pegada → vuelta, ver triggerSwing/updateSwing) — la fuerza la
// decide dónde, dentro de esa animación, conecta con la pelota (ver
// checkServeCollision). Mientras la pelota viaja hacia el equipo propio en
// la recepción (BV_FLIGHT, stage 0), el botón del manejado lo manda a
// "recibir" (ver BV_RECEIVE_LEDS/MS en BeachVolley.h): crece su zona de
// pique y se congela por 1 segundo. Durante el remate (toque 3), el botón
// del equipo que lo tiene activo dispara el mismo golpe animado que el
// saque, con su propia distancia de retroceso (ver checkSpikeCollision).
void BeachVolley::onInput(int player, int button) {
  if (introActive) return;
  if (player < 1 || player > 2) return;
  int p = player - 1;

  if (state == BV_SERVING && p == servingPlayer) {
    triggerSwing(p, BV_BACK_LEDS);
    return;
  }
  if (state == BV_FLIGHT && flightStage == 0 && p == flightCheckTeam && !receiving[p]) {
    receiving[p]    = true;
    receiveStart[p] = millis();
    vel[p]          = 0.0f;
    return;
  }
  if (state == BV_METER && p == meterPlayer) {
    triggerSwing(p, BV_SPIKE_BACK_LEDS);
  }
}

// La inclinación en Y mueve al player (el golpe ya no depende del tilt).
void BeachVolley::onAnalog(int player, int16_t /*tiltX*/, int16_t tiltY, int16_t /*tiltZ*/) {
  if (introActive) return;
  if (player < 1 || player > 2) return;
  int p = player - 1;

  if (abs(tiltY) < BV_TILT_DEAD) tilt[p] = 0.0f;
  else                           tilt[p] = constrain(tiltY / 16384.0f, -1.0f, 1.0f);
}

// ── IA simple para cuando falta un control al entrar al juego ─────────
// Movimiento: cada frame persigue la pelota con un tilt proporcional a la
// distancia (satura a BV_AI_MOVE_RANGE LEDs), igual que si inclinara el
// control de verdad; se detiene mientras está en medio de un golpe (saque o
// remate) o "recibiendo". Cada BV_AI_THINK_MS, con probabilidad
// BV_AI_ACCURACY: si le toca sacar, dispara el golpe animado del saque; si
// la pelota le viene en la recepción, se tira a recibir (ver BV_RECEIVE_*);
// si tiene el remate activo, dispara su swing — el contacto real en los 2
// golpes animados lo decide checkServeCollision/checkSpikeCollision como
// para cualquier player.
void BeachVolley::updateAI() {
  // Re-chequea la conexión cada medio segundo (no solo una vez en begin()):
  // si al entrar al juego el control humano todavía no había mandado su
  // primer paquete, esto la activa apenas se detecta; y si el segundo control
  // se prende o se apaga durante la partida, se adapta sin reiniciar nada.
  unsigned long nowCheck = millis();
  if (nowCheck - aiCheckLastMs >= 500) {
    aiCheckLastMs = nowCheck;
    bool p1On = isPlayerConnected(1);
    bool p2On = isPlayerConnected(2);
    if      (p1On && !p2On) aiPlayer = 1;
    else if (p2On && !p1On) aiPlayer = 0;
    else                     aiPlayer = -1;
  }

  if (aiPlayer < 0) return;
  int p = aiPlayer;

  if (swingState[p] != BV_SWING_IDLE || receiving[p]) { tilt[p] = 0.0f; return; }  // en medio de un golpe o "recibiendo": no se mueve ni piensa

  // movePlayer() acelera mientras el tilt no esté en la zona muerta y solo
  // frena por debajo de esa zona, así que un tilt sostenido (aunque sea
  // chico) siempre termina en BV_MAX_SPEED — pasarle un tilt proporcional a
  // la distancia no alcanza, porque tarde o temprano llega igual a velocidad
  // máxima y se nota como "siempre la misma velocidad". Por eso acá se hace
  // control de velocidad en lazo cerrado: se calcula la velocidad deseada
  // (proporcional a la distancia, con techo BV_MAX_SPEED) y el tilt que se le
  // pasa a movePlayer es el que empuja la velocidad actual hacia esa deseada
  // — positivo si va más lento de lo que corresponde, negativo (frena/revierte)
  // si va más rápido. Así la velocidad real queda sensible a qué tan lejos
  // está la pelota, en vez de ir siempre al máximo hasta chocarla.
  float diff         = ballPos - pos[p];
  float desiredSpeed = constrain(diff / BV_AI_MOVE_RANGE, -1.0f, 1.0f) * BV_MAX_SPEED;
  tilt[p] = (fabsf(diff) < 1.0f) ? 0.0f : constrain((desiredSpeed - vel[p]) * 3.0f, -1.0f, 1.0f);

  unsigned long now = millis();
  if (now - aiLastThink < BV_AI_THINK_MS) return;
  aiLastThink = now;

  if (state == BV_SERVING && p == servingPlayer) {
    if ((float)random(0, 100) < BV_AI_ACCURACY * 100.0f) triggerSwing(p, BV_BACK_LEDS);
    return;
  }
  if (state == BV_FLIGHT && flightStage == 0 && p == flightCheckTeam && !receiving[p]) {
    if ((float)random(0, 100) < BV_AI_ACCURACY * 100.0f) {
      receiving[p]    = true;
      receiveStart[p] = now;
    }
    return;
  }
  if (state == BV_METER && p == meterPlayer) {
    if ((float)random(0, 100) < BV_AI_ACCURACY * 100.0f) triggerSwing(p, BV_SPIKE_BACK_LEDS);
  }
}

// ── Marcador: BV_WIN_SCORE slots de BV_SCORE_SLOT_WIDTH LEDs por player,
// separados BV_SCORE_SLOT_GAP LEDs entre sí, pegados a cada extremo de la
// tira (P1 a la izquierda, P2 a la derecha). Se van llenando desde el
// extremo hacia el centro, uno por punto; los que faltan quedan apagados. El
// slot del punto recién anotado titila entre blanco y apagado, con un
// tonito corto y descendente cada vez que se enciende — igual que el
// marcador de Metegol.
void BeachVolley::drawScoreboard() {
  fill_solid(leds, numLeds, CRGB::Black);

  const int pitch = BV_SCORE_SLOT_WIDTH + BV_SCORE_SLOT_GAP;

  unsigned long now      = millis();
  bool          blinkOn  = ((now / BV_SCORE_BLINK_MS) % 2) == 0;
  int           lastSlot = score[lastScorer] - 1;

  if (blinkWasOn >= 0 && blinkOn && blinkWasOn == 0 && !SoundManager::isPlaying()) {
    blinkSweepStart  = now;
    blinkSweepActive = true;
  }
  blinkWasOn = blinkOn ? 1 : 0;

  if (blinkSweepActive) {
    unsigned long elapsed = now - blinkSweepStart;
    if (elapsed >= BV_SCORE_BLINK_TONE_MS) {
      rtttl::noTone(BUZZER_PIN);
      blinkSweepActive = false;
    } else {
      float t    = (float)elapsed / (float)BV_SCORE_BLINK_TONE_MS;
      int   freq = (int)(BV_SCORE_BLINK_TONE_FREQ_START +
                          (BV_SCORE_BLINK_TONE_FREQ_END - BV_SCORE_BLINK_TONE_FREQ_START) * t);
      rtttl::tone(BUZZER_PIN, freq);
    }
  }

  for (int p = 0; p < 2; p++) {
    for (int s = 0; s < BV_WIN_SCORE; s++) {
      CRGB col;
      if (s >= score[p])                                    col = CRGB::Black;
      else if (p == lastScorer && s == lastSlot && !blinkOn) col = CRGB::Black;
      else                                                   col = TEAM_COLOR[p];

      int startLed, endLed;
      if (p == 0) {
        startLed = s * pitch;
        endLed   = startLed + BV_SCORE_SLOT_WIDTH - 1;
      } else {
        endLed   = (numLeds - 1) - s * pitch;
        startLed = endLed - BV_SCORE_SLOT_WIDTH + 1;
      }

      for (int led = startLed; led <= endLed; led++)
        if (led >= 0 && led < numLeds) leds[led] = col;
    }
  }

  showLeds();
}

// ── Estado: PANTALLA DE RESULTADOS ─────────────────────────────────────
// Se muestra después de cada punto, la mitad de tiempo que el marcador de
// Metegol (BV_SCOREBOARD_MS). Al terminar, si el punto recién mostrado ganó
// el partido pasa al festejo final (BV_GAME_OVER); si no, arranca el próximo
// saque.
void BeachVolley::updateScoreboard() {
  drawScoreboard();
  if (millis() - scoreboardStart < BV_SCOREBOARD_MS) return;

  if (matchWon) {
    goPhase      = 0;
    goFillStep   = 0;
    goEraseCount = 0;
    goTimer      = millis();
    fill_solid(leds, numLeds, CRGB::Black);
    FastLED.show();
    state = BV_GAME_OVER;
    return;
  }

  serveStart = millis();
  pos[0]     = BV_SERVE_POS;
  pos[1]     = numLeds - 1 - BV_SERVE_POS;
  vel[0] = vel[1] = 0.0f;
  for (int p = 0; p < 2; p++) {
    swingState[p] = BV_SWING_IDLE;
    swingPos[p]   = pos[p];
    receiving[p]  = false;
  }
  ballPos   = (servingPlayer == 0) ? pos[0] + 1.0f : pos[1] - 1.0f;
  shadowPos = ballPos;
  state     = BV_SERVING;
}

// ── Game over: fill blanco → espera → apagado aleatorio → begin() ─────
void BeachVolley::updateGameOver() {
  unsigned long now = millis();
  int halfStart = (winner == 0) ? 0       : netPos + 1;
  int halfEnd   = (winner == 0) ? netPos  : numLeds;
  int halfSize  = halfEnd - halfStart;

  if (goPhase == 0) {
    if (now - goTimer >= BV_GO_STEP_MS) {
      goTimer = now;
      int led = (winner == 0) ? netPos - 1 - goFillStep
                              : netPos + 1 + goFillStep;
      leds[constrain(led, 0, numLeds - 1)] = TEAM_COLOR[winner];
      FastLED.show();
      if (++goFillStep >= halfSize) {
        goPhase = 1;
        goTimer = now;
      }
    }
  } else if (goPhase == 1) {
    if (now - goTimer >= BV_GO_WAIT_MS) {
      goEraseCount = 0;
      for (int i = halfStart; i < halfEnd; i++)
        goEraseArr[goEraseCount++] = i;
      goPhase = 2;
      goTimer = now;
    }
  } else if (goPhase == 2) {
    if (goEraseCount == 0) { goPhase = 3; return; }
    if (now - goTimer >= BV_GO_STEP_MS) {
      goTimer = now;
      int r = random(0, goEraseCount);
      leds[goEraseArr[r]] = CRGB::Black;
      goEraseArr[r] = goEraseArr[--goEraseCount];
      FastLED.show();
    }
  } else {
    begin();
  }
}

// ── Render ────────────────────────────────────────────────────────────
void BeachVolley::renderFrame() {
  fill_solid(leds, numLeds, CRGB::Black);

  // ── Falla: render especial, congelado BV_FAULT_FREEZE_MS ───────────
  // El equipo que ganó el punto se ve normal (su color, sólido); los 2
  // jugadores del equipo que perdió (manejado y compañero) se pintan de rojo
  // sólido; la pelota queda en el LED donde picó (o se clampeó), titilando
  // en rojo — ahí siempre ocupa 1 solo LED.
  if (state == BV_BALL_DEAD) {
    int ballLed = constrain((int)round(ballPos), 0, numLeds - 1);
    int half    = BV_PLAYER_HIT_LEDS / 2;

    for (int t = 0; t < 2; t++) {
      CRGB col   = (t == loserPlayer) ? CRGB::Red : TEAM_COLOR[t];
      int center = (t == 0) ? (netPos - BV_TEAMMATE_OFFSET) : (netPos + BV_TEAMMATE_OFFSET);
      for (int i = 0; i < BV_PLAYER_HIT_LEDS; i++) {
        int led = center - half + i;
        if (led >= 0 && led < numLeds) setLed(led, col);
      }
    }

    for (int p = 0; p < 2; p++) {
      CRGB col   = (p == loserPlayer) ? CRGB::Red : TEAM_COLOR[p];
      int center = (int)round(pos[p]);
      for (int i = 0; i < BV_PLAYER_HIT_LEDS; i++) {
        int led = center - half + i;
        if (led >= 0 && led < numLeds) setLed(led, col);
      }
    }

    setLed(netPos, CRGB::White);

    bool blinkOn = ((millis() - deadStart) / BV_FAULT_BLINK_MS) % 2 == 0;
    setLed(ballLed, blinkOn ? CRGB::Red : CRGB::Black);

    showLeds();
    return;
  }

  // ── Render normal ─────────────────────────────────────────────────
  // Orden de dibujo (de abajo hacia arriba): sombra, marca de pique,
  // compañeros fijos, jugadores manejados + red, chispas y por
  // último la pelota — así la pelota siempre queda visible por encima de
  // todo y la sombra siempre por debajo de todo, aunque coincidan con algo.
  if (state == BV_FLIGHT)
    setLed((int)round(shadowPos), CRGB(0, 0, 60));  // sombra tenue, azul

  // Marca de pique: blanco 10%, dura 1 segundo
  if (bounceMarkTime > 0 && millis() - bounceMarkTime < 1000)
    setLed((int)round(bounceMarkPos), CRGB(26, 26, 26));

  // Compañero fijo de cada equipo, siempre quieto cerca de la red, en el
  // color de su equipo, también un bloque de BV_PLAYER_HIT_LEDS LEDs (igual
  // que el manejado, pero sólido, sin titilar) — se dibuja antes que el
  // jugador manejado para que este quede por encima si llegan a coincidir.
  {
    int half = BV_PLAYER_HIT_LEDS / 2;
    for (int t = 0; t < 2; t++) {
      int center = (t == 0) ? (netPos - BV_TEAMMATE_OFFSET) : (netPos + BV_TEAMMATE_OFFSET);
      for (int i = 0; i < BV_PLAYER_HIT_LEDS; i++) {
        int led = center - half + i;
        if (led >= 0 && led < numLeds) setLed(led, TEAM_COLOR[t]);
      }
    }
  }

  // Jugador manejado de cada equipo: un bloque de LEDs que titila rápido
  // (BV_PLAYER_HIT_LEDS, su zona de pique válida normal) para distinguirlo
  // del compañero fijo — salvo mientras está "recibiendo" (ver onInput): ahí
  // crece a BV_RECEIVE_LEDS y queda sólido (sin titilar), para que se note
  // que está congelado, comprometido a esa posición. Durante un golpe
  // animado (saque o remate), mientras dura, un segundo LED (swingPos) anima
  // el retroceso/pegada/vuelta, sólido, sin titilar.
  bool blinkOn = ((millis() / (BV_BLINK_PERIOD_MS / 2)) % 2) == 0;
  for (int p = 0; p < 2; p++) {
    int  width = receiving[p] ? BV_RECEIVE_LEDS : BV_PLAYER_HIT_LEDS;
    CRGB col   = TEAM_COLOR[p];
    if (!receiving[p] && !blinkOn) col.nscale8(BV_BLINK_DIM);
    int center = (int)round(pos[p]);
    int half   = width / 2;
    for (int i = 0; i < width; i++) {
      int led = center - half + i;
      if (led >= 0 && led < numLeds) setLed(led, col);
    }
    if (swingState[p] != BV_SWING_IDLE)
      setLed(constrain((int)round(swingPos[p]), 0, numLeds - 1), TEAM_COLOR[p]);
  }

  setLed(netPos, CRGB::White);

  drawHitSparks();

  // Pelota: siempre blanca, 100% opaca, y siempre encima de todo lo demás.
  // Filmado desde arriba: un globo que toma altura se ve más ancho, no más
  // alto — crece y decrece con la altura real del vuelo (ballSize, ver
  // updateFlight). Fuera de un vuelo (saque, esperando el remate, pelota
  // muerta) es siempre 1 LED.
  int bSize   = (state == BV_FLIGHT) ? ballSize : 1;
  int bCenter = (int)round(ballPos);
  int bHalf   = bSize / 2;
  for (int i = 0; i < bSize; i++) {
    int led = bCenter - bHalf + i;
    if (led >= 0 && led < numLeds) setLed(led, CRGB::White);
  }

  showLeds();
}
