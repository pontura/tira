#include "TiraTenis.h"
#include <NonBlockingRtttl.h>  // rtttl::tone/noTone: mismo canal LEDC que usa SoundManager

extern bool isPlayerConnected(int player);  // definido en main.ino

TiraTenis::TiraTenis(CRGB* leds, int numLeds, U8G2* display)
  : GameBase(leds, numLeds, display) {}

// ── Globo: ease-in marcado, arranca lento y acelera fuerte durante todo el
// segmento (da sensación de "vuelo"). Drive: ver TT_DRIVE_EASE_POW más abajo.
static float easeLob(float t) {
  return 1.0f - cosf(t * PI / 2.0f);
}
static float easeLobDeriv(float t) {
  return (PI / 2.0f) * sinf(t * PI / 2.0f);
}

// Drive: casi lineal, arranca apenas (casi imperceptiblemente) más lento que
// el resto del recorrido — a diferencia del globo, que acelera fuerte todo
// el camino. TT_DRIVE_EASE_POW apenas por encima de 1 es lo que da ese
// arranque sutil sin que dejen de sentirse como un golpe directo y parejo.
static float easeDrive(float t) {
  return powf(t, TT_DRIVE_EASE_POW);
}
static float easeDriveDeriv(float t) {
  return TT_DRIVE_EASE_POW * powf(fmaxf(t, 0.0001f), TT_DRIVE_EASE_POW - 1.0f);
}

void TiraTenis::begin() {
  netPos        = numLeds / 2;
  state         = TT_SERVING;
  servingPlayer = 0;

  pos[0] = TT_SERVE_POS;
  pos[1] = numLeds - 1 - TT_SERVE_POS;
  vel[0] = vel[1] = 0.0f;

  serveStart  = millis();
  ballPos     = pos[0] + 1.0f;
  shadowPos   = ballPos;
  ballDir     = 1;
  lastHitter  = 0;
  bounceMarkPos   = 0.0f;
  bounceMarkTime  = 0;
  deadStart       = 0;
  deadBallVel     = 0.0f;
  deadEraseCount  = -1;
  deadEraseTimer  = 0;

  tilt[0] = tilt[1] = 0.0f;
  for (int p = 0; p < 2; p++) {
    swingState[p]      = TT_SWING_IDLE;
    swingPos[p]        = pos[p];
    swingPrevPos[p]    = pos[p];
    swingPhaseStart[p] = 0;
    swingPhaseFrom[p]  = 0.0f;
    swingPhaseTo[p]    = 0.0f;
    swingPhaseDurMs[p] = 0;
    swingHasHitBall[p] = false;
    swingFromServe[p]  = false;
  }
  for (int i = 0; i < TT_HIT_SPARK_COUNT; i++) hitSparks[i].dead = true;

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
  frameDt    = TT_UPDATE_MS;
  clearLeds();
}

// ── Easing saque ─────────────────────────────────────────────────────
float TiraTenis::serveBallFraction(unsigned long elapsed) {
  float halfPeriod = TT_SERVE_PERIOD_MS / 2.0f;
  float t = fmodf((float)elapsed / halfPeriod, 2.0f);
  if (t < 1.0f) return 2.0f * t - t * t;
  float s = t - 1.0f;
  return 1.0f - s * s;
}

// ── Movimiento genérico de jugador ────────────────────────────────────
// Mismo modelo (y mismos TT_*, calcados de TZ_*) que TiraZombies::update().
static void movePlayer(float& p, float& v, float tilt, float minPos, float maxPos, unsigned long dt) {
  if (tilt == 0.0f) {
    v *= TT_BRAKE;  // frena rápido cuando el control está quieto
    if (fabsf(v) < 0.001f) v = 0.0f;
  } else {
    v += tilt * TT_ACCEL * dt;
    v *= TT_FRICTION;
    v  = constrain(v, -TT_MAX_SPEED, TT_MAX_SPEED);
  }
  p += v * dt;
  if (p < minPos) { p = minPos; v = 0.0f; }
  if (p > maxPos) { p = maxPos; v = 0.0f; }
}

// ── Inicia un segmento de trayectoria ─────────────────────────────────
void TiraTenis::startSegment(int seg) {
  ballSeg = seg;
  if (seg == 0) {
    segStartPos = pendingBallStart;
    segLen      = pendingTotalLeds * 2.0f / 3.0f;
    segMs       = pendingTotalMs   * 2.0f / 3.0f;
  } else {
    segStartPos = pendingBallStart + ballDir * pendingTotalLeds * 2.0f / 3.0f;
    segLen      = pendingTotalLeds / 3.0f;
    segMs       = (pendingTotalMs  / 3.0f) / 0.5f;  // 50% de velocidad post-pique
  }
  segStartTime    = millis();
  // Sombra: arranca 1 LED adelantado hacia el centro; llega al mismo punto que la pelota
  shadowSegStart  = segStartPos + ballDir;
}

// ── Golpe: arranca la animación (igual que triggerKick en Metegol) ────
// Retroceso → pegada → vuelta, ver updateSwing()/checkSwingCollisions(). Si
// el player ya está en medio de un golpe, lo ignora (1 golpe por apretón).
void TiraTenis::triggerSwing(int p, bool fromServe) {
  if (swingState[p] != TT_SWING_IDLE) return;
  int netDir = (p == 0) ? 1 : -1;

  swingState[p]      = TT_SWING_BACK;
  swingPhaseStart[p] = millis();
  swingPhaseFrom[p]  = pos[p];
  swingPhaseTo[p]    = pos[p] - netDir * TT_BACK_LEDS;
  swingPhaseDurMs[p] = TT_BACKSWING_MS;
  swingHasHitBall[p] = false;
  swingFromServe[p]  = fromServe;
}

// ── Golpe: avanza la animación de un player ────────────────────────────
// Retroceso (rápido→lento) → pegada (lento→rápido→lento) → vuelta a la
// posición de origen (lento→rápido); mismas curvas y mismos tiempos que la
// patada de Metegol (updatePlayer). pos[p] queda congelada durante todo el
// golpe (no se llama a movePlayer para ese player mientras dura), así que
// sirve de "home" fijo para las 3 fases.
void TiraTenis::updateSwing(int p) {
  swingPrevPos[p] = swingPos[p];
  if (swingState[p] == TT_SWING_IDLE) { swingPos[p] = pos[p]; return; }

  if (swingState[p] == TT_SWING_HIT_PAUSE) {
    // Led de swing congelado justo en el punto de contacto (ver
    // checkSwingCollisions). Pasado el freeze, la animación se resetea
    // directo a reposo, sin pasar por la vuelta suave.
    if (millis() - swingPhaseStart[p] >= swingPhaseDurMs[p]) {
      swingState[p] = TT_SWING_IDLE;
      swingPos[p]   = pos[p];
    }
    return;
  }

  unsigned long now = millis();
  float t = (float)(now - swingPhaseStart[p]) / (float)swingPhaseDurMs[p];
  t = constrain(t, 0.0f, 1.0f);

  float eased;
  if      (swingState[p] == TT_SWING_BACK)   eased = 1.0f - (1.0f - t) * (1.0f - t);  // ease-out
  else if (swingState[p] == TT_SWING_STROKE) eased = t * t * (3.0f - 2.0f * t);        // ease-in-out
  else                                        eased = t * t;                            // ease-in (RETURN)

  swingPos[p] = swingPhaseFrom[p] + (swingPhaseTo[p] - swingPhaseFrom[p]) * eased;
  if (t < 1.0f) return;

  int netDir = (p == 0) ? 1 : -1;
  if (swingState[p] == TT_SWING_BACK) {
    swingState[p]      = TT_SWING_STROKE;
    swingPhaseStart[p] = now;
    swingPhaseFrom[p]  = swingPhaseTo[p];
    swingPhaseTo[p]    = pos[p] + netDir * TT_BACK_LEDS;
    swingPhaseDurMs[p] = TT_STROKE_MS;
  } else if (swingState[p] == TT_SWING_STROKE) {
    swingState[p]      = TT_SWING_RETURN;
    swingPhaseStart[p] = now;
    swingPhaseFrom[p]  = swingPhaseTo[p];
    swingPhaseTo[p]    = pos[p];
    swingPhaseDurMs[p] = TT_RETURN_MS;
  } else {  // vuelta completa
    swingState[p] = TT_SWING_IDLE;
    swingPos[p]   = pos[p];
  }
}

// ── Golpe: chequea si algún player conectó con la pelota en este frame ─
// Solo puede pegarle durante TT_SWING_STROKE (en el retroceso y en la vuelta
// la pelota nunca impacta), y como mucho 1 vez por animación (swingHasHitBall).
// Se compara el tramo recorrido por el led de swing en este frame contra el
// tramo recorrido por la pelota (no solo dónde terminan), igual que en
// Metegol, para no saltearse el contacto si alguno se mueve varios LEDs de
// golpe. La pelota nunca se pausa mientras el golpe sucede: sigue su
// trayectoria normal (saque o rally) en paralelo.
//
// Lo nuevo respecto a Metegol: el punto de contacto dentro del recorrido de
// la pegada decide el tipo de golpe. La pegada va de home-TT_BACK_LEDS (el
// extremo del retroceso) a home+TT_BACK_LEDS (el remate, ya pasando la red);
// si conecta en la primera mitad (todavía no llegó a home) sale de globo, si
// conecta en la segunda mitad (ya pasó home) sale de drive. En los 2 casos,
// cuanto más cerca de home (el centro del recorrido) sea el contacto, más
// fuerte sale — igual que en Metegol.
void TiraTenis::checkSwingCollisions(float prevBallPos) {
  // Un globo es demasiado alto para devolverlo durante la primera mitad de su
  // vuelo (el mismo tramo que en renderFrame dibuja la pelota naranja y más
  // ancha en vez de 1 LED amarillo) — mientras tanto ningún swing puede
  // conectar, aunque se cruce con la posición de la pelota.
  if (state == TT_RALLY && isLob) {
    float elapsed    = (float)(millis() - rallyStartTime);
    float highWindow = pendingTotalMs / 2.0f;
    if (elapsed < highWindow) return;
  }

  int loLed = (int)roundf(fminf(prevBallPos, ballPos));
  int hiLed = (int)roundf(fmaxf(prevBallPos, ballPos));

  for (int p = 0; p < 2; p++) {
    if (swingState[p] != TT_SWING_STROKE || swingHasHitBall[p]) continue;
    // No puede conectar 2 veces seguidas: tiene que pegarle el otro player
    // primero (el saque es la excepción, siempre arranca el punto).
    if (!swingFromServe[p] && lastHitter == p) continue;

    int pLed = (int)roundf(swingPos[p]);
    int loP  = (int)roundf(fminf(swingPrevPos[p], swingPos[p]));
    int hiP  = (int)roundf(fmaxf(swingPrevPos[p], swingPos[p]));
    if (hiLed < loP || loLed > hiP) continue;  // sin solape entre los 2 tramos

    int   netDir = (p == 0) ? 1 : -1;
    float dist   = fabsf((float)pLed - pos[p]);
    float t      = constrain(dist / (float)TT_BACK_LEDS, 0.0f, 1.0f);
    float lerp   = 1.0f - t;  // más cerca de home (el centro de la pegada), más fuerte
    bool  lob    = ((float)pLed - pos[p]) * netDir < 0.0f;  // primera mitad (todavía no pasó home)

    float ledsMin, ledsMax, msMin, msMax;
    if (swingFromServe[p]) {
      ledsMin = TT_SERVE_LEDS_MIN; ledsMax = TT_SERVE_LEDS_MAX;
      msMin   = TT_BALL_TIME_MIN_MS; msMax   = TT_BALL_TIME_MAX_MS;
    } else if (lob) {
      ledsMin = TT_LOB_LEDS_MIN; ledsMax = TT_LOB_LEDS_MAX;
      msMin   = TT_LOB_TIME_MIN_MS; msMax   = TT_LOB_TIME_MAX_MS;
    } else {
      ledsMin = TT_BALL_LEDS_MIN; ledsMax = TT_BALL_LEDS_MAX;
      msMin   = TT_BALL_TIME_MIN_MS; msMax   = TT_BALL_TIME_MAX_MS;
    }
    pendingTotalLeds = ledsMin + lerp * (ledsMax - ledsMin);
    pendingTotalMs   = msMin   + lerp * (msMax   - msMin);
    isLob            = lob;
    pendingBallStart = (float)pLed;
    ballDir          = netDir;
    lastHitter       = p;
    ballPos          = (float)pLed;  // el contacto ocurre justo en el led de swing
    swingHasHitBall[p] = true;

    // El led de swing se congela ahí mismo TT_HIT_PAUSE_MS y después se
    // resetea directo a reposo (ver updateSwing), en vez de seguir el
    // recorrido normal de pegada + vuelta.
    swingState[p]      = TT_SWING_HIT_PAUSE;
    swingPhaseStart[p] = millis();
    swingPhaseDurMs[p] = TT_HIT_PAUSE_MS;

    CRGB sparkColor = lob ? CRGB::Blue : CRGB::Green;  // el color de la chispa indica el tipo de golpe
    spawnHitSparks((float)pLed, -netDir, sparkColor);
    sendJoystickSoundToPlayer(p + 1, lob ? SND_LOB : SND_HIT);
    startSegment(0);
    rallyStartTime = millis();
    state = TT_RALLY;  // si fue el saque, esto arranca el rally
  }
}

// ── Chispas al conectar un golpe: mismo patrón que las de gol de Metegol ──
void TiraTenis::spawnHitSparks(float origin, int dir, CRGB color) {
  for (int i = 0; i < TT_HIT_SPARK_COUNT; i++) {
    float speed = TT_HIT_SPARK_SPEED_MIN +
                  (float)random(0, 1000) / 1000.0f * (TT_HIT_SPARK_SPEED_MAX - TT_HIT_SPARK_SPEED_MIN);
    hitSparks[i].pos       = origin;
    hitSparks[i].vel       = (float)dir * speed;
    hitSparks[i].col       = color;
    hitSparks[i].fading    = false;
    hitSparks[i].fadeStart = 0;
    hitSparks[i].dead      = false;
  }
}

void TiraTenis::drawHitSparks() {
  unsigned long now = millis();
  for (int i = 0; i < TT_HIT_SPARK_COUNT; i++) {
    TT_HitSpark& s = hitSparks[i];
    if (s.dead) continue;

    if (!s.fading) {
      s.pos += s.vel;
      s.vel *= TT_HIT_SPARK_DECEL;
      if (fabsf(s.vel) < TT_HIT_SPARK_MIN_VEL) {
        s.fading    = true;
        s.fadeStart = now;
      }
    }

    float scale = 1.0f;
    if (s.fading) {
      float t = constrain((float)(now - s.fadeStart) / (float)TT_HIT_SPARK_FADE_MS, 0.0f, 1.0f);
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
void TiraTenis::updateIntro() {
  unsigned long now = millis();

  if (introPhase == 0) {
    unsigned long elapsed = now - introStart;
    float progress = constrain((float)elapsed / 2000.0f, 0.0f, 1.0f);

    int leftLed  = (int)(progress * netPos);
    int rightLed = numLeds - 1 - leftLed;

    rtttl::tone(BUZZER_PIN, (int)(4000.0f - progress * 3400.0f));

    CRGB bg = CRGB::Red;
    bg.nscale8(TT_BG_DIM);
    fill_solid(leds, numLeds, bg);
    if (leftLed < rightLed) {
      leds[leftLed]  = CRGB::White;
      leds[rightLed] = CRGB::White;
    } else {
      leds[netPos] = CRGB(40, 40, 40);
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

    pos[0] = t * TT_SERVE_POS;
    pos[1] = (numLeds - 1) - t * TT_SERVE_POS;

    int lp0 = (int)round(pos[0]);
    int lp1 = (int)round(pos[1]);

    CRGB bg = CRGB::Red;
    bg.nscale8(TT_BG_DIM);
    fill_solid(leds, numLeds, bg);
    leds[constrain(lp0, 0, numLeds - 1)] = CRGB::White;
    leds[constrain(lp1, 0, numLeds - 1)] = CRGB::White;
    leds[netPos] = CRGB(40, 40, 40);
    FastLED.show();

    if (progress >= 1.0f) {
      introActive = false;
      pos[0] = TT_SERVE_POS;
      pos[1] = numLeds - 1 - TT_SERVE_POS;
      vel[0] = vel[1] = 0.0f;
      lastUpdate = millis();
    }
  }
}

// ── Estado: SAQUE ─────────────────────────────────────────────────────
void TiraTenis::updateServe() {
  int sp = servingPlayer, op = 1 - sp;
  if (swingState[op] == TT_SWING_IDLE) {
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
    ballPos = pos[0] + 1.0f + (TT_SERVE_TRAVEL - 1.0f) * fraction;
  } else {
    ballPos = pos[1] - 1.0f - (TT_SERVE_TRAVEL - 1.0f) * fraction;
  }

  checkSwingCollisions(prevBallPos);
}

// ── Estado: RALLY ─────────────────────────────────────────────────────
void TiraTenis::updateRally() {
  for (int p = 0; p < 2; p++) {
    if (swingState[p] != TT_SWING_IDLE) { vel[p] = 0.0f; continue; }
    float minPos = (p == 0) ? 0.0f               : (float)(netPos + 1);
    float maxPos = (p == 0) ? (float)(netPos - 1) : (float)(numLeds - 1);
    movePlayer(pos[p], vel[p], tilt[p], minPos, maxPos, frameDt);
  }

  float prevBallPos = ballPos;
  float elapsed = (float)(millis() - segStartTime);
  float t       = constrain(elapsed / segMs, 0.0f, 1.0f);

  ballPos   = segStartPos + ballDir * segLen * (isLob ? easeLob(t) : easeDrive(t));
  shadowPos = shadowSegStart + t * (segStartPos + ballDir * segLen - shadowSegStart);

  checkSwingCollisions(prevBallPos);

  auto enterDead = [&](int loser) {
    loserPlayer = loser;
    ballPos     = constrain(ballPos, 0.0f, (float)(numLeds - 1));
    float speed = (isLob ? easeLobDeriv(t) : easeDriveDeriv(t)) * segLen / segMs;
    deadBallVel = (float)ballDir * speed * 0.5f;
    deadEraseCount = -1;
    deadStart      = millis();
    state          = TT_BALL_DEAD;
    playSound(SND_GAMEOVER);
  };

  if (ballPos < 0 || ballPos >= numLeds) {
    enterDead((ballSeg == 0) ? lastHitter : 1 - lastHitter);
    return;
  }

  if (t >= 1.0f) {
    if (ballSeg == 0) {
      bool piqueOwnHalf = (lastHitter == 0) ? (ballPos < netPos) : (ballPos >= netPos);
      if (piqueOwnHalf) {
        enterDead(lastHitter);
      } else {
        bounceMarkPos  = ballPos;
        bounceMarkTime = millis();
        startSegment(1);
      }
    } else {
      enterDead(1 - lastHitter);
    }
  }
}

static const char* const kDeadNotes[] = {
  "n:d=32,o=4,b=900:c", "n:d=32,o=4,b=900:d", "n:d=32,o=4,b=900:e",
  "n:d=32,o=4,b=900:g", "n:d=32,o=5,b=900:c", "n:d=32,o=3,b=900:a"
};

// ── Estado: PELOTA MUERTA ─────────────────────────────────────────────
void TiraTenis::updateDead() {
  // Pelota sigue moviéndose y desacelerando en todas las fases
  ballPos     += deadBallVel * TT_UPDATE_MS;
  deadBallVel *= 0.95f;
  if (fabsf(deadBallVel) < 0.002f) deadBallVel = 0.0f;

  if (deadBallVel > 0.0f && ballPos >= (float)netPos) {
    deadBallVel = -deadBallVel;
    ballPos     = 2.0f * netPos - ballPos;
  } else if (deadBallVel < 0.0f && ballPos <= (float)netPos) {
    deadBallVel = -deadBallVel;
    ballPos     = 2.0f * netPos - ballPos;
  }
  if (ballPos < 0.0f)            { ballPos = 0.0f;                 deadBallVel = 0.0f; }
  if (ballPos >= (float)numLeds) { ballPos = (float)(numLeds - 1); deadBallVel = 0.0f; }

  // ── Fase 3: borrado aleatorio de LEDs ─────────────────────────────
  if (deadEraseCount >= 0) {
    if (deadEraseCount == 0) {
      // Otorgar punto al ganador del rally y pasar a la pantalla de resultados
      int w = 1 - loserPlayer;
      score[w]++;
      lastScorer    = w;
      matchWon      = (score[w] >= TT_WIN_SCORE);
      if (matchWon) winner = w;
      servingPlayer = 1 - loserPlayer;  // a quién le toca sacar si el partido sigue

      scoreboardStart  = millis();
      blinkWasOn       = -1;
      blinkSweepActive = false;
      state            = TT_SCOREBOARD;
      return;
    }
    if (millis() - deadEraseTimer >= TT_DEAD_ERASE_MS) {
      deadEraseTimer = millis();
      int r = random(0, deadEraseCount);
      playSound(kDeadNotes[random(0, 6)]);
      deadEraseArr[r] = deadEraseArr[--deadEraseCount];
    }
    return;
  }

  // ── Transición fase 2 → fase 3 ────────────────────────────────────
  if (millis() - deadStart >= TT_DEAD_BALL_MS + TT_DEAD_COURT_MS) {
    int halfStart = (loserPlayer == 0) ? 0        : netPos + 1;
    int halfEnd   = (loserPlayer == 0) ? netPos   : numLeds;
    deadEraseCount = 0;
    for (int i = halfStart; i < halfEnd; i++)
      deadEraseArr[deadEraseCount++] = i;
    deadEraseTimer = millis();
  }
}

// ── Update principal ──────────────────────────────────────────────────
void TiraTenis::update() {
  if (introActive) { updateIntro(); return; }
  unsigned long now = millis();
  if (now - lastUpdate < TT_UPDATE_MS) return;
  frameDt    = now - lastUpdate;
  lastUpdate = now;

  if (state == TT_GAME_OVER)  { updateGameOver();  return; }
  if (state == TT_SCOREBOARD) { updateScoreboard(); return; }

  updateSwing(0);
  updateSwing(1);
  updateAI();

  if      (state == TT_SERVING)   updateServe();
  else if (state == TT_RALLY)     updateRally();
  else if (state == TT_BALL_DEAD) updateDead();

  renderFrame();
}

// ── Input ─────────────────────────────────────────────────────────────
// Apretar cualquiera de los 2 botones dispara el golpe (retroceso → pegada →
// vuelta, ver triggerSwing/updateSwing). El tipo de golpe (lob o drive) y su
// fuerza no dependen del botón ni del tilt: los decide dónde, dentro de esa
// animación, termina conectando con la pelota (ver checkSwingCollisions).
void TiraTenis::onInput(int player, int button) {
  if (introActive) return;
  if (player < 1 || player > 2) return;
  int p = player - 1;

  if (state == TT_SERVING && p == servingPlayer) {
    triggerSwing(p, true);
    return;
  }
  if (state != TT_RALLY) return;
  triggerSwing(p, false);
}

// La inclinación en Y mueve al player (el golpe ya no depende del tilt).
void TiraTenis::onAnalog(int player, int16_t /*tiltX*/, int16_t tiltY, int16_t /*tiltZ*/) {
  if (introActive) return;
  if (player < 1 || player > 2) return;
  int p = player - 1;

  if (abs(tiltY) < TT_TILT_DEAD) tilt[p] = 0.0f;
  else                           tilt[p] = constrain(tiltY / 16384.0f, -1.0f, 1.0f);
}

// ── IA simple para cuando falta un control al entrar al juego ─────────
// Movimiento: cada frame persigue la pelota con un tilt proporcional a la
// distancia (satura a TT_AI_MOVE_RANGE LEDs), igual que si inclinara el
// control de verdad; se detiene mientras está en medio de un golpe. Golpe:
// cada TT_AI_THINK_MS evalúa si le toca sacar o si la pelota está cerca
// (TT_AI_REACTION_LEDS) durante el rally y, con probabilidad TT_AI_ACCURACY,
// dispara el mismo golpe animado que un humano — el contacto real (y si sale
// de lob o drive) lo decide checkSwingCollisions como para cualquier player.
void TiraTenis::updateAI() {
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

  if (swingState[p] != TT_SWING_IDLE) { tilt[p] = 0.0f; return; }  // en medio de un golpe: no se mueve ni piensa

  // movePlayer() acelera mientras el tilt no esté en la zona muerta y solo
  // frena por debajo de esa zona, así que un tilt sostenido (aunque sea
  // chico) siempre termina en TT_MAX_SPEED — pasarle un tilt proporcional a
  // la distancia no alcanza, porque tarde o temprano llega igual a velocidad
  // máxima y se nota como "siempre la misma velocidad". Por eso acá se hace
  // control de velocidad en lazo cerrado: se calcula la velocidad deseada
  // (proporcional a la distancia, con techo TT_MAX_SPEED) y el tilt que se le
  // pasa a movePlayer es el que empuja la velocidad actual hacia esa deseada
  // — positivo si va más lento de lo que corresponde, negativo (frena/revierte)
  // si va más rápido. Así la velocidad real queda sensible a qué tan lejos
  // está la pelota, en vez de ir siempre al máximo hasta chocarla.
  float diff         = ballPos - pos[p];
  float desiredSpeed = constrain(diff / TT_AI_MOVE_RANGE, -1.0f, 1.0f) * TT_MAX_SPEED;
  tilt[p] = (fabsf(diff) < 1.0f) ? 0.0f : constrain((desiredSpeed - vel[p]) * 3.0f, -1.0f, 1.0f);

  unsigned long now = millis();
  if (now - aiLastThink < TT_AI_THINK_MS) return;
  aiLastThink = now;

  if (state == TT_SERVING && p == servingPlayer) {
    if ((float)random(0, 100) < TT_AI_ACCURACY * 100.0f) triggerSwing(p, true);
    return;
  }

  if (state == TT_RALLY) {
    if (lastHitter == p) return;  // ya le pegó ella: no puede pegarle 2 veces seguidas
    if (fabsf(ballPos - pos[p]) > TT_AI_REACTION_LEDS) return;
    if ((float)random(0, 100) >= TT_AI_ACCURACY * 100.0f) return;
    triggerSwing(p, false);
  }
}

// ── Marcador: TT_WIN_SCORE slots de TT_SCORE_SLOT_WIDTH LEDs por player,
// separados TT_SCORE_SLOT_GAP LEDs entre sí, pegados a cada extremo de la
// tira (P1 a la izquierda, P2 a la derecha). Se van llenando desde el
// extremo hacia el centro, uno por punto; los que faltan quedan apagados. El
// slot del punto recién anotado titila entre blanco y apagado, con un
// tonito corto y descendente cada vez que se enciende — igual que el
// marcador de Metegol.
void TiraTenis::drawScoreboard() {
  fill_solid(leds, numLeds, CRGB::Black);

  const int pitch = TT_SCORE_SLOT_WIDTH + TT_SCORE_SLOT_GAP;

  unsigned long now      = millis();
  bool          blinkOn  = ((now / TT_SCORE_BLINK_MS) % 2) == 0;
  int           lastSlot = score[lastScorer] - 1;

  if (blinkWasOn >= 0 && blinkOn && blinkWasOn == 0 && !SoundManager::isPlaying()) {
    blinkSweepStart  = now;
    blinkSweepActive = true;
  }
  blinkWasOn = blinkOn ? 1 : 0;

  if (blinkSweepActive) {
    unsigned long elapsed = now - blinkSweepStart;
    if (elapsed >= TT_SCORE_BLINK_TONE_MS) {
      rtttl::noTone(BUZZER_PIN);
      blinkSweepActive = false;
    } else {
      float t    = (float)elapsed / (float)TT_SCORE_BLINK_TONE_MS;
      int   freq = (int)(TT_SCORE_BLINK_TONE_FREQ_START +
                          (TT_SCORE_BLINK_TONE_FREQ_END - TT_SCORE_BLINK_TONE_FREQ_START) * t);
      rtttl::tone(BUZZER_PIN, freq);
    }
  }

  for (int p = 0; p < 2; p++) {
    for (int s = 0; s < TT_WIN_SCORE; s++) {
      CRGB col;
      if (s >= score[p])                                    col = CRGB::Black;
      else if (p == lastScorer && s == lastSlot && !blinkOn) col = CRGB::Black;
      else                                                   col = CRGB::White;

      int startLed, endLed;
      if (p == 0) {
        startLed = s * pitch;
        endLed   = startLed + TT_SCORE_SLOT_WIDTH - 1;
      } else {
        endLed   = (numLeds - 1) - s * pitch;
        startLed = endLed - TT_SCORE_SLOT_WIDTH + 1;
      }

      for (int led = startLed; led <= endLed; led++)
        if (led >= 0 && led < numLeds) leds[led] = col;
    }
  }

  showLeds();
}

// ── Estado: PANTALLA DE RESULTADOS ─────────────────────────────────────
// Se muestra después de cada punto, la mitad de tiempo que el marcador de
// Metegol (TT_SCOREBOARD_MS). Al terminar, si el punto recién mostrado ganó
// el partido pasa al festejo final (TT_GAME_OVER); si no, arranca el próximo
// saque.
void TiraTenis::updateScoreboard() {
  drawScoreboard();
  if (millis() - scoreboardStart < TT_SCOREBOARD_MS) return;

  if (matchWon) {
    goPhase      = 0;
    goFillStep   = 0;
    goEraseCount = 0;
    goTimer      = millis();
    fill_solid(leds, numLeds, CRGB::Black);
    FastLED.show();
    state = TT_GAME_OVER;
    return;
  }

  serveStart = millis();
  pos[0]     = TT_SERVE_POS;
  pos[1]     = numLeds - 1 - TT_SERVE_POS;
  vel[0] = vel[1] = 0.0f;
  for (int p = 0; p < 2; p++) {
    swingState[p] = TT_SWING_IDLE;
    swingPos[p]   = pos[p];
  }
  ballPos   = (servingPlayer == 0) ? pos[0] + 1.0f : pos[1] - 1.0f;
  shadowPos = ballPos;
  state     = TT_SERVING;
}

// ── Game over: fill blanco → espera → apagado aleatorio → begin() ─────
void TiraTenis::updateGameOver() {
  unsigned long now = millis();
  int halfStart = (winner == 0) ? 0       : netPos + 1;
  int halfEnd   = (winner == 0) ? netPos  : numLeds;
  int halfSize  = halfEnd - halfStart;

  if (goPhase == 0) {
    if (now - goTimer >= TT_GO_STEP_MS) {
      goTimer = now;
      int led = (winner == 0) ? netPos - 1 - goFillStep
                              : netPos + 1 + goFillStep;
      leds[constrain(led, 0, numLeds - 1)] = CRGB::White;
      FastLED.show();
      if (++goFillStep >= halfSize) {
        goPhase = 1;
        goTimer = now;
      }
    }
  } else if (goPhase == 1) {
    if (now - goTimer >= TT_GO_WAIT_MS) {
      goEraseCount = 0;
      for (int i = halfStart; i < halfEnd; i++)
        goEraseArr[goEraseCount++] = i;
      goPhase = 2;
      goTimer = now;
    }
  } else if (goPhase == 2) {
    if (goEraseCount == 0) { goPhase = 3; return; }
    if (now - goTimer >= TT_GO_STEP_MS) {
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
void TiraTenis::renderFrame() {
  // Fondo rojo casi apagado (~5%) en vez de negro total
  CRGB bg = CRGB::Red;
  bg.nscale8(TT_BG_DIM);
  fill_solid(leds, numLeds, bg);

  // ── Game over: render especial ────────────────────────────────────
  if (state == TT_BALL_DEAD) {
    int lp0    = (int)round(pos[0]);
    int lp1    = (int)round(pos[1]);
    int ballLed = constrain((int)round(ballPos), 0, numLeds - 1);

    if (deadEraseCount >= 0) {
      // Fase 3: LEDs restantes en rojo, resto apagado
      for (int i = 0; i < deadEraseCount; i++)
        setLed(deadEraseArr[i], CRGB::Red);
      if (loserPlayer == 0) {
        setLed(lp1, CRGB::White);
        if (ballLed > netPos) setLed(ballLed, CRGB::Red);
      } else {
        setLed(lp0, CRGB::White);
        if (ballLed < netPos) setLed(ballLed, CRGB::Red);
      }
      setLed(netPos, CRGB(40, 40, 40));
    } else if (millis() - deadStart < TT_DEAD_BALL_MS) {
      // Fase 1: jugadores y red normales, pelota roja moviéndose
      setLed(lp0, CRGB::White);
      setLed(lp1, CRGB::White);
      setLed(netPos, CRGB(40, 40, 40));
      setLed(ballLed, CRGB::Red);
    } else {
      // Fase 2: mitad perdedora roja, player perdedor apagado
      if (loserPlayer == 0) {
        for (int i = 0; i < netPos; i++) setLed(i, CRGB::Red);
        setLed(lp0, CRGB::Black);
        setLed(lp1, CRGB::White);
        if (ballLed >= netPos) setLed(ballLed, CRGB::Red);
      } else {
        for (int i = netPos + 1; i < numLeds; i++) setLed(i, CRGB::Red);
        setLed(lp1, CRGB::Black);
        setLed(lp0, CRGB::White);
        if (ballLed <= netPos) setLed(ballLed, CRGB::Red);
      }
      setLed(netPos, CRGB(40, 40, 40));
    }
    showLeds();
    return;
  }

  // ── Render normal ─────────────────────────────────────────────────
  // Cada player muestra su LED de home (fijo, blanco) y, mientras dura el
  // golpe, un segundo LED blanco que anima el retroceso/pegada/vuelta
  // (swingPos). El tipo de golpe (verde drive / azul globo) no se ve en
  // ningún LED del player: lo revela el color de las chispas al conectar.
  for (int p = 0; p < 2; p++) {
    setLed(constrain((int)round(pos[p]), 0, numLeds - 1), CRGB::White);
    if (swingState[p] != TT_SWING_IDLE)
      setLed(constrain((int)round(swingPos[p]), 0, numLeds - 1), CRGB::White);
  }

  setLed(netPos, CRGB(40, 40, 40));

  // Marca de pique: amarillo 10%, dura 1 segundo
  if (bounceMarkTime > 0 && millis() - bounceMarkTime < 1000)
    setLed((int)round(bounceMarkPos), CRGB(26, 26, 0));

  if (state == TT_RALLY)
    setLed((int)round(shadowPos), CRGB(13, 13, 0));

  // Pelota: durante la primera mitad del vuelo de un globo está demasiado alta
  // para pegarle, y se dibuja naranja (no amarilla) en 3 tercios iguales de
  // esa ventana: subiendo (3 LEDs) → en el pico (5 LEDs, lo más ancho = lo
  // más alto) → bajando (3 LEDs). El resto del tiempo (drive, o el globo ya
  // en altura estándar) es un solo LED amarillo, como siempre.
  bool tooHigh = false;
  if (state == TT_RALLY && isLob) {
    float elapsed    = (float)(millis() - rallyStartTime);
    float highWindow = pendingTotalMs / 2.0f;
    if (elapsed < highWindow) {
      tooHigh = true;
      float third = highWindow / 3.0f;
      int   width = (elapsed < third || elapsed >= 2.0f * third) ? 3 : 5;
      int   half  = width / 2;
      int   b     = (int)round(ballPos);
      for (int i = -half; i <= half; i++) setLed(b + i, CRGB::Orange);
    }
  }
  if (!tooHigh) setLed((int)round(ballPos), CRGB::Yellow);

  drawHitSparks();  // por encima de todo lo anterior

  showLeds();
}
