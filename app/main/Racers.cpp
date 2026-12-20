#include "Racers.h"
#include <math.h>

Racers::Racers(CRGB* leds, int numLeds, U8G2* display)
  : GameBase(leds, numLeds, display) {
  // El hiscore vive mientras exista esta instancia (toda la sesión de juego,
  // desde que se entra a Racers desde el menú hasta que se vuelve a salir) —
  // no hay almacenamiento persistente en el proyecto, así que arranca en 0
  // cada vez que se entra al juego, nunca en medio de una partida (ver
  // resetRace(), que no lo toca).
  highscore    = 0.0f;
  activePlayer = 1;
}

// La plataforma de despegue (con su espera de un botón, ver onInput) se
// muestra solo esta primera vez, al entrar al juego. De ahí en más, cada
// nueva carrera arranca directo (ver onInput, rama RC_STATE_RANKING).
void Racers::begin() {
  lastAngleDeg = 0.0f;
  angleInit    = false;
  lastUpdate   = millis();
  resetRace();
  state = RC_STATE_INTRO;
  renderFrame();
}

// Deja todo en el estado de arranque de una carrera (sin tocar el estado:
// decide cada quien la llama, ver begin()/onInput). No toca lastAngleDeg/
// angleInit: el control sigue respondiendo con continuidad, sin una chispa
// falsa por "reaparecer" con otro ángulo.
void Racers::resetRace() {
  carHue       = RC_HUE_RANGE_MAX / 2;  // arranca en un punto neutro, hasta el primer paquete de tiltX
  for (int i = 0; i < RC_TRAIL_LEN; i++) hueTrail[i] = carHue;
  shiftAccum   = 0.0f;
  trackPos     = 0.0f;
  speed        = RC_START_SPEED;
  for (int i = 0; i < RC_MAX_SPARKS; i++) sparks[i].active = false;
  for (int i = 0; i < RC_MAX_DEBRIS; i++) debris[i].active = false;
  lastToneLed  = -1;
  toneActive   = false;
  toneOffAt    = 0;
  stopTone();
}

// Despega: a partir de ahora la nave arranca a moverse (y a acelerar) como
// el resto de la carrera. La ráfaga de chispas hacia abajo marca el
// instante exacto del despegue.
void Racers::launchRace() {
  state    = RC_STATE_RACING;
  trackPos = 0.0f;
  speed    = RC_START_SPEED;
  for (int i = 0; i < RC_LAUNCH_SPARK_COUNT; i++) spawnSpark(CHSV(carHue, 255, 255));
  renderFrame();
}

// Largo de la curva curveIdx: al azar (hash determinístico) entre
// RC_CURVE_LEN_MIN y RC_CURVE_LEN_MAX.
static int curveLenFor(int curveIdx) {
  uint32_t seed = (uint32_t)curveIdx * 2246822519u + 987654321u;
  seed ^= seed >> 13; seed *= 0x5bd1e995u; seed ^= seed >> 15;
  return RC_CURVE_LEN_MIN + (int)(seed % (uint32_t)(RC_CURVE_LEN_MAX - RC_CURVE_LEN_MIN + 1));
}

// Hue de inicio de la curva curveIdx — hash determinístico: el mismo índice
// siempre da el mismo color, sin necesidad de guardar historial en una
// pista infinita. Acotado a [0, RC_HUE_RANGE_MAX] (rojo a azul, la misma
// gama jugable del tiltX), no la rueda completa.
static uint8_t curveHue(int curveIdx) {
  uint32_t seed = (uint32_t)curveIdx * 2654435761u + 12345u;
  seed ^= seed >> 13; seed *= 0x5bd1e995u; seed ^= seed >> 15;
  return (uint8_t)(seed % (uint32_t)(RC_HUE_RANGE_MAX + 1));
}

// Hue de fin de la curva curveIdx, a partir de su hue de inicio: si mide
// RC_CURVE_FLAT_MAX_LEN LEDs o menos queda plana (mismo color de punta a
// punta); si no, se mueve hasta ±spreadCap de hue al azar, donde spreadCap
// crece con el índice de curva (RC_HUE_SPREAD_MIN al principio de la pista,
// hasta RC_HUE_SPREAD_MAX a partir de RC_HUE_SPREAD_RAMP_CURVES curvas) —
// así las primeras curvas son suaves y las de más adelante, bruscas. Se
// recorta (no se da la vuelta) a [0, RC_HUE_RANGE_MAX]: la gama no es un
// círculo, es un arco de rojo a azul.
static uint8_t curveEndHue(int curveIdx, uint8_t hueStart, int curveLen) {
  if (curveLen <= RC_CURVE_FLAT_MAX_LEN) return hueStart;

  float progress  = constrain((float)curveIdx / (float)RC_HUE_SPREAD_RAMP_CURVES, 0.0f, 1.0f);
  float spreadCap  = (float)RC_HUE_SPREAD_MIN +
                      progress * (float)(RC_HUE_SPREAD_MAX - RC_HUE_SPREAD_MIN);

  uint32_t seed = (uint32_t)curveIdx * 40503u + 999331u;
  seed ^= seed >> 13; seed *= 0x5bd1e995u; seed ^= seed >> 15;
  float frac = (float)(seed & 0xFFFFu) / 65535.0f;        // 0..1
  int   sign = (seed & 0x10000u) ? 1 : -1;

  int delta = (int)roundf((float)sign * frac * spreadCap);
  int h     = constrain((int)hueStart + delta, 0, RC_HUE_RANGE_MAX);
  return (uint8_t)h;
}

// Interpola linealmente el hue de una curva en el punto t (0..1) de su
// recorrido. No es un camino "por el más corto alrededor del círculo": la
// gama jugable es un arco lineal de rojo a azul, no una rueda completa.
static uint8_t lerpHue(uint8_t a, uint8_t b, float t) {
  return (uint8_t)roundf((float)a + ((float)b - (float)a) * t);
}

// Distancia lineal entre 2 hues dentro de la gama jugable: 0 = iguales,
// RC_HUE_RANGE_MAX = lo más lejos posible (rojo contra azul).
static uint8_t hueDistance(uint8_t a, uint8_t b) {
  return (a > b) ? (a - b) : (b - a);
}

// true si la posición virtual v cae dentro de una curva; en ese caso deja el
// hue de la pista ahí en hueOut. Toda la gama de curvas arranca recién en
// RC_TRACK_SAFE_START: antes de eso (incluido v negativo, todavía antes del
// arranque) siempre es recta, sin ningún bloque jugable.
static bool trackHueAt(float v, uint8_t& hueOut) {
  float cv = v - (float)RC_TRACK_SAFE_START;
  if (cv < 0.0f) return false;
  int   curveIdx  = (int)floorf(cv / (float)RC_CURVE_PERIOD);
  float periodPos = cv - (float)curveIdx * (float)RC_CURVE_PERIOD;
  int   curveLen  = curveLenFor(curveIdx);
  if (periodPos >= (float)curveLen) return false;  // recta

  uint8_t hueA = curveHue(curveIdx);
  uint8_t hueB = curveEndHue(curveIdx, hueA, curveLen);
  float   t    = periodPos / (float)curveLen;
  hueOut = lerpHue(hueA, hueB, t);
  return true;
}

// ── Chispas (mismo patrón que TiraHero) ────────────────────────────────
// Salen de atrás de la nave, viajan alejándose y se apagan gradualmente
// hasta su maxDist. Su velocidad es propia (RC_SPARK_SPEED_MIN/MAX),
// disociada de la velocidad de la nave: si escalara con speed, a velocidad
// alta de la nave saldrían demasiado rápido para verse.
void Racers::spawnSpark(CRGB col) {
  int left = RC_CAR_CENTER - RC_CAR_LEN / 2;
  for (int i = 0; i < RC_MAX_SPARKS; i++) {
    if (sparks[i].active) continue;
    float   vel  = RC_SPARK_SPEED_MIN +
                   (float)random(0, 1000) / 1000.0f * (RC_SPARK_SPEED_MAX - RC_SPARK_SPEED_MIN);
    uint8_t dist = (uint8_t)(RC_SPARK_DIST_MIN + random(0, RC_SPARK_DIST_RANGE));
    sparks[i] = { (float)left, -vel, (float)left, col, dist, true };
    return;
  }
}

// Mismo patrón genérico para cualquier array de partículas (chispas de
// rotación/curva o restos de un choque): avanzan a su velocidad propia
// (con signo: puede ir hacia adelante o hacia atrás) y se apagan cuando se
// alejaron más de maxDist de su punto de origen (start), sin importar hacia
// qué lado hayan ido.
void Racers::updateParticles(RC_Spark* arr, int count, float dt) {
  for (int i = 0; i < count; i++) {
    RC_Spark& s = arr[i];
    if (!s.active) continue;
    s.pos += s.vel * dt;
    float traveled = fabsf(s.pos - s.start);
    if (traveled >= (float)s.maxDist || s.pos < 0.0f || s.pos >= (float)numLeds) s.active = false;
  }
}

void Racers::renderParticles(RC_Spark* arr, int count) {
  for (int i = 0; i < count; i++) {
    RC_Spark& s = arr[i];
    if (!s.active) continue;
    int pos = (int)roundf(s.pos);
    if (pos < 0 || pos >= numLeds) continue;
    float   traveled = fabsf(s.pos - s.start);
    float   ratio     = 1.0f - traveled / (float)s.maxDist;
    uint8_t bright    = (uint8_t)(255.0f * (ratio < 0.0f ? 0.0f : ratio));
    CRGB    col       = s.col;
    col.nscale8(bright);
    setLed(pos, col);
  }
}

// ── Choque ──────────────────────────────────────────────────────────────
// Ver comentario de la sección "Choque" en Racers.h para la secuencia
// completa. startCrash() dispara el choque (arranca el shock congelado);
// updateCrash() avanza su línea de tiempo en cada tick mientras dura.
void Racers::startCrash(unsigned long now) {
  state             = RC_STATE_CRASHED;
  crashStart        = now;
  crashScore        = trackPos;  // distancia recorrida en esta partida, para el ranking al terminar la secuencia
  crashSoundPlayed  = false;
  explosionStarted  = false;
  for (int i = 0; i < RC_MAX_SPARKS; i++) sparks[i].active = false;
  for (int i = 0; i < RC_MAX_DEBRIS; i++) debris[i].active = false;
  if (toneActive) { stopTone(); toneActive = false; }
}

// Una tanda chica de restos (RC_CRASH_DEBRIS_BURST_SIZE, no todos de una):
// nacen en cualquier LED que ocupaba la nave, hacia uno de los 2 lados al
// azar (izquierda o derecha), cada uno a su propia velocidad inicial — ver
// updateDebris() para cómo frenan solos de ahí en más. Una fracción
// (RC_CRASH_DEBRIS_FAR_CHANCE_PCT%) nace mucho más rápido y siempre hacia
// adelante (derecha) — con la misma física de frenado, eso les toma mucho
// más recorrido para pararse del todo, así que se sienten disparados con
// mucha más fuerza que el resto.
void Racers::spawnDebrisBurst() {
  int left = RC_CAR_CENTER - RC_CAR_LEN / 2;
  int spawnedCount = 0;
  for (int i = 0; i < RC_MAX_DEBRIS && spawnedCount < RC_CRASH_DEBRIS_BURST_SIZE; i++) {
    if (debris[i].active) continue;

    float pos = (float)left + (float)random(0, RC_CAR_LEN);
    bool  far = random(0, 100) < RC_CRASH_DEBRIS_FAR_CHANCE_PCT;
    float mag = far
      ? RC_CRASH_DEBRIS_FAR_SPEED_MIN + (float)random(0, 1000) / 1000.0f * (RC_CRASH_DEBRIS_FAR_SPEED_MAX - RC_CRASH_DEBRIS_FAR_SPEED_MIN)
      : RC_CRASH_DEBRIS_SPEED_MIN     + (float)random(0, 1000) / 1000.0f * (RC_CRASH_DEBRIS_SPEED_MAX     - RC_CRASH_DEBRIS_SPEED_MIN);
    float vel = far ? mag : (random(0, 2) == 0 ? -1.0f : 1.0f) * mag;

    debris[i] = { pos, vel, mag, CRGB::Red, true };
    spawnedCount++;
  }
}

// Mismo patrón que spawnSpark/updateParticles, pero cada resto frena solo
// con el tiempo (geométrico, RC_CRASH_DEBRIS_DECAY_PER_MS por ms — rápido al
// principio, lento después) hasta casi detenerse, en vez de viajar a
// velocidad constante hasta una distancia fija; ahí se desactiva.
void Racers::updateDebris(float dt) {
  for (int i = 0; i < RC_MAX_DEBRIS; i++) {
    RC_Debris& d = debris[i];
    if (!d.active) continue;

    d.vel *= powf(RC_CRASH_DEBRIS_DECAY_PER_MS, dt);
    d.pos += d.vel * dt;

    float ratio = fabsf(d.vel) / d.speedAtBirth;
    if (ratio < RC_CRASH_DEBRIS_STOP_RATIO || d.pos < 0.0f || d.pos >= (float)numLeds)
      d.active = false;
  }
}

// La opacidad sigue la misma desaceleración que el movimiento: 100% recién
// nacido (a toda velocidad), yendo a 0% a medida que frena, para que se
// sientan "apagándose" al quedar quietos en vez de desaparecer de golpe a
// una distancia fija.
void Racers::renderDebris() {
  for (int i = 0; i < RC_MAX_DEBRIS; i++) {
    RC_Debris& d = debris[i];
    if (!d.active) continue;
    int pos = (int)roundf(d.pos);
    if (pos < 0 || pos >= numLeds) continue;

    float   ratio  = constrain(fabsf(d.vel) / d.speedAtBirth, 0.0f, 1.0f);
    uint8_t bright = (uint8_t)roundf(255.0f * ratio);
    CRGB    col    = d.col;
    col.nscale8(bright);
    setLed(pos, col);
  }
}

// Mientras dura el choque: primero el shock (congelado del todo, con la
// interferencia sonando — ver sección "Choque" en Racers.h); al pasarlo,
// descongela (el scroll empieza a desacelerar, geométricamente, nunca de un
// frenazo) y suena la explosión una sola vez; pasado el flash, van saliendo
// tandas de restos a destiempo hasta agotar los RC_CRASH_TOTAL_MS totales,
// momento en el que se guarda el puntaje y se pasa al ranking.
void Racers::updateCrash(unsigned long now, float dt) {
  unsigned long elapsed = now - crashStart;

  if (elapsed < RC_CRASH_STUN_MS) {
    // Interferencia: agudo, con ruido, y cortes al azar a silencio — como
    // estática de radio entrando y saliendo.
    if (random(0, 100) < RC_CRASH_STUN_SOUND_SILENCE_PCT) {
      stopTone();
    } else {
      float freq = (float)RC_CRASH_STUN_SOUND_FREQ_MIN +
                   (float)random(0, 1000) / 1000.0f *
                   (float)(RC_CRASH_STUN_SOUND_FREQ_MAX - RC_CRASH_STUN_SOUND_FREQ_MIN);
      playTone((unsigned int)freq);
    }
    return;  // todo lo demás (scroll, restos) sigue congelado hasta que termine el shock
  }

  if (!crashSoundPlayed) {
    stopTone();  // corta la interferencia antes de que arranque la explosión
    playSound(RC_SND_CRASH);
    crashSoundPlayed = true;
  }

  speed *= RC_CRASH_DECEL_FACTOR;
  if (speed < 0.0005f) speed = 0.0f;
  trackPos += speed * dt;

  // La explosión (y el spawn de restos) arranca recién después del flash
  // (ver renderFrame) — antes de eso no hay nada que simular todavía. Solo
  // nacen restos nuevos dentro de RC_CRASH_DEBRIS_SPAWN_WINDOW_MS desde que
  // arrancó la explosión; pasada esa ventana, los que ya existen
  // simplemente siguen frenando hasta quedar quietos (ver updateDebris),
  // sin que aparezcan más.
  long sinceExplosion = (long)elapsed - (long)RC_CRASH_STUN_MS - (long)RC_CRASH_FLASH_MS;
  if (sinceExplosion >= 0) {
    if (!explosionStarted) { nextDebrisSpawnAt = now; explosionStarted = true; }
    if (sinceExplosion < RC_CRASH_DEBRIS_SPAWN_WINDOW_MS && now >= nextDebrisSpawnAt) {
      spawnDebrisBurst();
      nextDebrisSpawnAt = now + RC_CRASH_DEBRIS_SPAWN_GAP_MIN +
                          (unsigned long)random(0, RC_CRASH_DEBRIS_SPAWN_GAP_RANGE);
    }
  }

  updateDebris(dt);

  if (elapsed >= RC_CRASH_TOTAL_MS) {
    // Si esta partida igualó o superó el hiscore, el hiscore pasa a ser ella
    // misma — y lo que se muestra en blanco (quieto) es dónde quedaba el
    // anterior, relativo al nuevo. Si no, el hiscore no cambia: el blanco
    // sigue siendo él mismo (relativo a sí mismo, siempre en el último LED).
    float oldHighscore = highscore;
    bool  newRecord    = crashScore >= highscore;
    if (newRecord) highscore = crashScore;

    // Cuanto más lejos tiene que viajar el verde (más cerca el puntaje de
    // esta partida del hiscore), más tarda la animación — así no se ve
    // "acelerada" cuando tiene que recorrer casi toda la tira.
    float travelRatio = (highscore > 0.0f) ? constrain(crashScore / highscore, 0.0f, 1.0f) : 0.0f;

    rankWhiteValue         = newRecord ? oldHighscore : highscore;
    rankGreenValue         = crashScore;
    rankAnimStart          = now;
    rankAnimDurationMs     = (unsigned long)roundf((float)RC_RANK_ANIM_MS_MIN +
                              travelRatio * (float)(RC_RANK_ANIM_MS_MAX - RC_RANK_ANIM_MS_MIN));
    rankArrivedSoundPlayed = false;
    state                  = RC_STATE_RANKING;
  }
}

// Mientras el LED verde de la pantalla de ranking viaja hacia su posición:
// un barrido de grave a agudo (con el mismo easing que su movimiento, ver
// renderRanking), con un jitter al azar sobre la frecuencia en cada tick
// para que no sea un tono limpio. Al llegar, corta el barrido y suena la
// melodía de victoria — una sola vez (rankArrivedSoundPlayed).
void Racers::updateRankingSound() {
  unsigned long elapsed = millis() - rankAnimStart;
  if (elapsed >= rankAnimDurationMs) {
    if (!rankArrivedSoundPlayed) {
      stopTone();
      playSound(RC_SND_VICTORY);
      rankArrivedSoundPlayed = true;
    }
    return;
  }

  float t     = (float)elapsed / (float)rankAnimDurationMs;
  float eased = 1.0f - powf(1.0f - t, 3.0f);  // mismo easing que la posición del verde
  float freq  = (float)RC_RANK_SOUND_FREQ_MIN +
                eased * (float)(RC_RANK_SOUND_FREQ_MAX - RC_RANK_SOUND_FREQ_MIN);
  float noise = (float)random(-RC_RANK_SOUND_NOISE_HZ, RC_RANK_SOUND_NOISE_HZ + 1);
  playTone((unsigned int)constrain(freq + noise, 20.0f, 4000.0f));
}

// Posición (0 a numLeds-1) que le corresponde a una distancia en la
// pantalla de ranking: 0 = el LED 0 (distancia 0), numLeds-1 = el hiscore
// vigente (highscore). Si todavía no hay hiscore (0, ninguna partida
// jugada aún), no hay escala posible: todo a 0.
int Racers::rankPositionFor(float value) {
  if (highscore <= 0.0f) return 0;
  float ratio = constrain(value / highscore, 0.0f, 1.0f);
  return (int)roundf(ratio * (float)(numLeds - 1));
}

// Feedback sonoro de choque: mientras la nave está dentro de un bloque
// (inCurve), cada vez que la posición virtual del frente avanza a un nuevo
// LED entero (floor(trackPos) cambia) se dispara un blip nuevo, cuya
// frecuencia depende de matchFrac (cerca del color = agudo, lejos = grave).
// El blip se corta solo, un poco antes de que llegue el siguiente LED (ver
// RC_TONE_BLIP_MS_*), para que no suene como un tono continuo sino como una
// serie de pitidos "led por led". Al salir de la curva, corta cualquier
// blip que haya quedado sonando.
void Racers::updateCollisionTone(bool inCurve, float matchFrac) {
  unsigned long now    = millis();
  int           curLed = (int)floorf(trackPos);

  if (!inCurve) {
    if (toneActive) { stopTone(); toneActive = false; }
    return;
  }

  if (curLed != lastToneLed) {
    lastToneLed = curLed;

    uint16_t freq = (uint16_t)roundf(RC_TONE_FREQ_MIN +
                     matchFrac * (float)(RC_TONE_FREQ_MAX - RC_TONE_FREQ_MIN));
    float    ledPeriodMs = 1.0f / speed;  // ms que tarda la nave en recorrer 1 LED a la velocidad actual
    uint16_t blipMs       = (uint16_t)constrain(ledPeriodMs * 0.5f,
                             (float)RC_TONE_BLIP_MS_MIN, (float)RC_TONE_BLIP_MS_MAX);

    playTone(freq);
    toneActive = true;
    toneOffAt  = now + blipMs;
  } else if (toneActive && now >= toneOffAt) {
    stopTone();
    toneActive = false;
  }
}

// El tiltX mapea toda la escala cromática entre -90° y +90° de inclinación
// real (ver conversión raw→grados en TiraHero: tiltX es el valor crudo del
// acelerómetro, raw = 16384·sen(ángulo)). Una rotación notoria (más de
// RC_SPARK_ROTATION_DEG grados respecto de la última lectura) larga una
// chispa del color que tiene la nave en ese momento. Solo se traduce en
// color (y en chispas) mientras se está corriendo de verdad: en cualquier
// otro estado (el shock del choque, la explosión, el ranking, la
// plataforma de despegue) carHue queda congelado, sin responder al tiltX.
void Racers::onAnalog(int player, int16_t tiltX, int16_t /*tiltY*/, int16_t /*tiltZ*/) {
  if (player != activePlayer) return;  // una sola nave: la maneja quien arrancó esta carrera (ver onInput)

  float norm     = constrain((float)tiltX / 16384.0f, -1.0f, 1.0f);
  float angleDeg = asinf(norm) * 180.0f / PI;

  if (state == RC_STATE_RACING) {
    float frac = constrain((angleDeg + 90.0f) / 180.0f, 0.0f, 1.0f);
    carHue = (uint8_t)(frac * (float)RC_HUE_RANGE_MAX);

    if (angleInit && fabsf(angleDeg - lastAngleDeg) > RC_SPARK_ROTATION_DEG)
      spawnSpark(CHSV(carHue, 255, 255));
  }

  lastAngleDeg = angleDeg;
  angleInit    = true;
}

// Cualquier botón de cualquier control: en la plataforma de despegue (solo
// pasa la primera vez, ver begin()), despega; en el ranking, lo cierra y
// despega directo para la siguiente carrera, sin pasar de nuevo por la
// plataforma de despegue. En los 2 casos, quien lo apretó queda al mando de
// la nave (activePlayer, ver onAnalog). En cualquier otro estado no hace
// nada.
void Racers::onInput(int player, int button) {
  if (state == RC_STATE_RANKING) {
    activePlayer = player;
    resetRace();
    launchRace();
    return;
  }
  if (state == RC_STATE_INTRO) {
    activePlayer = player;
    launchRace();
    return;
  }
}

void Racers::update() {
  unsigned long now = millis();
  if (now - lastUpdate < RC_UPDATE_MS) return;
  float dt = (float)(now - lastUpdate);
  lastUpdate = now;

  if (state == RC_STATE_INTRO) {
    return;  // escena quieta, ya pintada por resetRace()/onInput; nada que simular hasta que despegue
  }

  if (state == RC_STATE_RANKING) {
    updateRankingSound();
    renderFrame();
    return;
  }

  if (state == RC_STATE_CRASHED) {
    updateCrash(now, dt);
    renderFrame();
    return;
  }

  trackPos += speed * dt;

  // Estela de color: cada vez que se acumula 1 LED de distancia recorrida,
  // el color actual (carHue) entra al primer lugar de la estela y el resto
  // se corre 1 lugar hacia atrás — así la estela "pinta" lo que iba
  // eligiendo el tiltX a medida que la nave avanza, en vez de mostrar todo
  // el cuerpo con un único color plano.
  shiftAccum += speed * dt;
  while (shiftAccum >= 1.0f) {
    for (int i = RC_TRAIL_LEN - 1; i > 0; i--) hueTrail[i] = hueTrail[i - 1];
    hueTrail[0] = carHue;
    shiftAccum -= 1.0f;
  }

  // El "led de choque" es la pista justo en el frente de la nave, en la
  // posición virtual que corresponde al trackPos actual. En curva, cuanto
  // más cerca esté carHue de ese color, más acelera; en recta, acelera
  // siempre al ritmo base.
  uint8_t targetHue;
  float   accel;
  float   matchFrac = 0.0f;  // 1 = igual, 0 = extremo opuesto; solo válido si inCurve
  bool    inCurve = trackHueAt(trackPos, targetHue);
  uint8_t curveDist = 0;
  if (inCurve) {
    curveDist            = hueDistance(carHue, targetHue);
    matchFrac            = 1.0f - (float)curveDist / (float)RC_HUE_RANGE_MAX;
    float   signedMatch = matchFrac * 2.0f - 1.0f;          // -1 extremo opuesto, 0 a mitad de camino, +1 igual
    accel = (signedMatch >= 0.0f) ? signedMatch * RC_CURVE_ACCEL_GOOD
                                   : signedMatch * RC_CURVE_ACCEL_BAD_MAG;
  } else {
    accel = RC_BASE_ACCEL;
  }

  // Si el desvío de color es demasiado grande, no alcanza con frenar: es un
  // choque — ver la secuencia completa en startCrash()/updateCrash().
  if (inCurve && curveDist > RC_CRASH_HUE_THRESHOLD) {
    startCrash(now);
    renderFrame();
    return;
  }

  speed = constrain(speed + accel * dt, RC_MIN_SPEED, RC_MAX_SPEED);

  // Mientras la nave está dentro de un bloque (curva), tira chispas de su
  // propio color sin parar, una por tick — mucha más densidad que las
  // chispas de rotación, que solo salen de a una por evento.
  if (inCurve) spawnSpark(CHSV(carHue, 255, 255));

  updateParticles(sparks, RC_MAX_SPARKS, dt);
  updateCollisionTone(inCurve, matchFrac);
  renderFrame();
}

// Offset (0..RC_MARKER_OFFSET_RANGE) de la marca que cae en el bin binIdx —
// hash determinístico, igual criterio que las curvas: el mismo bin siempre
// da el mismo offset, sin guardar historial. La distancia entre la marca de
// un bin y la del siguiente queda entre (RC_MARKER_BIN-RANGE) y
// (RC_MARKER_BIN+RANGE), porque el offset de cada una se suma o resta a esa
// misma distancia fija entre bins.
static int markerOffsetForBin(int binIdx) {
  uint32_t seed = (uint32_t)binIdx * 668265263u + 2246822519u;
  seed ^= seed >> 13; seed *= 0x5bd1e995u; seed ^= seed >> 15;
  return (int)(seed % (uint32_t)RC_MARKER_OFFSET_RANGE);
}

// Opacidad (0-255, para nscale8) de la marca del bin binIdx — al azar,
// independiente del offset, entre RC_MARKER_BRIGHT_MIN_PCT y
// RC_MARKER_BRIGHT_MAX_PCT por ciento.
static uint8_t markerBrightForBin(int binIdx) {
  uint32_t seed = (uint32_t)binIdx * 1274126177u + 1013904223u;
  seed ^= seed >> 13; seed *= 0x5bd1e995u; seed ^= seed >> 15;
  float frac = (float)(seed % 1000u) / 1000.0f;  // 0..1
  float pct  = RC_MARKER_BRIGHT_MIN_PCT + frac * (RC_MARKER_BRIGHT_MAX_PCT - RC_MARKER_BRIGHT_MIN_PCT);
  return (uint8_t)roundf(pct / 100.0f * 255.0f);
}

// true si la posición virtual entera iv coincide con la marca de su bin; en
// ese caso deja su opacidad (ver markerBrightForBin) en brightOut.
static bool markerAt(int iv, uint8_t& brightOut) {
  int bin    = (int)floorf((float)iv / (float)RC_MARKER_BIN);
  int marker = bin * RC_MARKER_BIN + markerOffsetForBin(bin);
  if (iv != marker) return false;
  brightOut = markerBrightForBin(bin);
  return true;
}

// true si iv cae en la recta entre 2 bloques (nunca dentro de un bloque): ahí
// es donde pueden aparecer marcas (ver markerAt), nunca dentro de una curva.
// Deja el índice del bloque anterior y el siguiente, y t (0 justo después de
// que terminó el anterior, cerca de 1 justo antes de que arranque el
// siguiente) — con eso se interpola el color de la marca (ver renderFrame),
// para que vaya anunciando el color del bloque que se viene. Antes de
// RC_TRACK_SAFE_START no existe ningún bloque anterior (el primero arranca
// justo ahí): se devuelve prevIdx=-1 (sin color "anterior" real, ver
// renderFrame) y t = qué tan cerca está ya de esa primera curva.
static bool straightGapAt(int iv, int& prevIdx, int& nextIdx, float& t) {
  if (iv < 0) return false;

  int cv = iv - RC_TRACK_SAFE_START;
  if (cv < 0) {
    prevIdx = -1;
    nextIdx = 0;
    t = constrain((float)iv / (float)RC_TRACK_SAFE_START, 0.0f, 1.0f);
    return true;
  }

  int curveIdx     = cv / RC_CURVE_PERIOD;
  int periodStart  = curveIdx * RC_CURVE_PERIOD;
  int curveLen     = curveLenFor(curveIdx);
  int offsetInPer  = cv - periodStart;
  if (offsetInPer < curveLen) return false;  // dentro del bloque, no es la recta

  prevIdx = curveIdx;
  nextIdx = curveIdx + 1;
  int straightLen = RC_CURVE_PERIOD - curveLen;
  t = (float)(offsetInPer - curveLen) / (float)straightLen;
  return true;
}

// Color de un punto de la pista en la posición virtual v: el de la curva
// ahí (ver trackHueAt) o negro si es recta, con la marca de distancia (si
// corresponde, ver straightGapAt/markerAt) superpuesta encima. Un solo lugar
// para esta cuenta porque se usa tanto para la pista "de verdad" (en
// movimiento, ver renderFrame) como para el cielo quieto de la pantalla de
// inicio (ver renderIntro, siempre con v relativo a trackPos=0).
static CRGB trackPixelColor(float v) {
  // v<0 es la plataforma de despegue (donde estaba la nave antes de
  // arrancar) — al principio de la carrera todavía ocupa los primeros LEDs
  // detrás de la nave, y se va "achicando" sola a medida que trackPos crece
  // (el mismo scroll de siempre), hasta salir de pantalla por la izquierda;
  // nunca se corta de golpe.
  if (v < 0.0f) return CRGB(CRGB::Blue);

  int     iv  = (int)roundf(v);
  uint8_t hue;
  CRGB    col = trackHueAt(v, hue) ? CRGB(CHSV(hue, 255, 255)) : CRGB(CRGB::Black);

  int   prevIdx, nextIdx;
  float gapT;
  uint8_t markerBright;
  if (straightGapAt(iv, prevIdx, nextIdx, gapT) && markerAt(iv, markerBright)) {
    uint8_t nextStart  = curveHue(nextIdx);
    uint8_t prevEnd    = (prevIdx < 0) ? nextStart
                         : curveEndHue(prevIdx, curveHue(prevIdx), curveLenFor(prevIdx));
    uint8_t markerHue  = lerpHue(prevEnd, nextStart, gapT);
    CRGB    marker     = CRGB(CHSV(markerHue, 255, 255));
    marker.nscale8(markerBright);
    col += marker;
  }
  return col;
}

// Pantalla de inicio: la nave quieta en la plataforma de despegue, antes de
// que arranque la carrera (ver sección "Pantalla de inicio" en Racers.h).
// De LED 0 hasta la nave, la plataforma, en azul; la nave, toda blanca (no
// la estela de siempre: todavía no eligió ningún color con el tiltX de
// forma "oficial" para esta carrera); de la nave para arriba, el cielo que
// la espera, quieto en trackPos=0 — las mismas estrellas que se van a ver
// scrollear apenas despegue.
void Racers::renderIntro() {
  clearLeds();

  int left  = RC_CAR_CENTER - RC_CAR_LEN / 2;
  int right = left + RC_CAR_LEN - 1;

  for (int p = 0; p < left; p++) {
    if (p < 0 || p >= numLeds) continue;
    setLed(p, CRGB::Blue);
  }

  for (int p = left; p <= right; p++) {
    if (p < 0 || p >= numLeds) continue;
    setLed(p, CRGB::White);
  }

  for (int p = right + 1; p < numLeds; p++) {
    float v = (float)(p - RC_CAR_FRONT);  // trackPos = 0: todavía no arrancó
    setLed(p, trackPixelColor(v));
  }

  showLeds();
}

// Pantalla de ranking: ver la sección "Ranking" en Racers.h. El LED blanco
// (rankWhiteValue, siempre el hiscore vigente o, si se acaba de batir, el
// anterior) queda quieto, titilando, desde el primer frame. El LED verde
// (rankGreenValue, la distancia de la partida recién jugada) viaja desde el
// LED 0 hasta su posición final con easing de más velocidad a menos
// (easeOutCubic: rápido al salir, frenando de a poco) durante
// rankAnimDurationMs; de ahí en más queda quieto ahí, también titilando.
void Racers::renderRanking() {
  clearLeds();

  bool blinkOn = ((millis() / RC_RANKING_BLINK_MS) % 2) == 0;

  int whitePos    = rankPositionFor(rankWhiteValue);
  int greenTarget = rankPositionFor(rankGreenValue);

  // Nunca deben caer en el mismo LED, aunque la distancia haya sido tan
  // parecida que les toque la misma posición redondeada: en ese caso se
  // corre 1 LED el que representa el valor más chico (hacia el 0, que es
  // el lado "libre" — el más grande normalmente ya está pegado al límite
  // que le toca, sea el final de la tira o el 0).
  if (whitePos == greenTarget) {
    if (rankGreenValue <= rankWhiteValue) {
      if (greenTarget > 0) greenTarget -= 1; else whitePos += 1;
    } else {
      if (whitePos > 0) whitePos -= 1; else greenTarget += 1;
    }
    whitePos    = constrain(whitePos, 0, numLeds - 1);
    greenTarget = constrain(greenTarget, 0, numLeds - 1);
  }

  unsigned long elapsed = millis() - rankAnimStart;
  int greenPos;
  bool arrived = elapsed >= rankAnimDurationMs;
  if (arrived) {
    greenPos = greenTarget;
  } else {
    float t     = (float)elapsed / (float)rankAnimDurationMs;
    float eased = 1.0f - powf(1.0f - t, 3.0f);  // easeOutCubic
    greenPos    = (int)roundf(eased * (float)greenTarget);
  }

  // Rastro: a medida que el verde avanza, va dejando pintada la tira detrás
  // suyo (desde el LED 0) en verde al 6% — así queda claro, de un vistazo,
  // cuánto recorrido ya cubrió, no solo dónde está en este instante.
  CRGB trailCol = CRGB(CRGB::Green);
  trailCol.nscale8((uint8_t)roundf(0.06f * 255.0f));
  for (int i = 0; i <= greenPos && i < numLeds; i++) setLed(i, trailCol);

  setLed(whitePos, blinkOn ? CRGB(CRGB::White) : CRGB(CRGB::Black));

  // Mientras viaja, siempre prendido (no titila: titilar transmite "quieto",
  // y todavía está en movimiento); al llegar, se suma al mismo titileo del
  // blanco.
  CRGB greenCol = (!arrived || blinkOn) ? CRGB(CRGB::Green) : CRGB(CRGB::Black);
  setLed(greenPos, greenCol);

  showLeds();
}

void Racers::renderFrame() {
  if (state == RC_STATE_INTRO) {
    renderIntro();
    return;
  }
  if (state == RC_STATE_RANKING) {
    renderRanking();
    return;
  }

  clearLeds();

  // Durante el choque, la pista de fondo se deja de dibujar a partir del
  // flash (ver abajo): de ahí en más (flash y explosión) solo se ve la
  // nave/el flash/los restos, nada de pista — durante el shock inicial
  // todavía se dibuja normal, como parte de "todo congelado".
  unsigned long crashElapsed = (state == RC_STATE_CRASHED) ? (millis() - crashStart) : 0;
  bool hideTrack = (state == RC_STATE_CRASHED) && (crashElapsed >= RC_CRASH_STUN_MS);

  // Pista: cada LED físico p muestra el color de la pista en la posición
  // virtual que le corresponde, tomando como referencia el frente de la nave
  // (RC_CAR_FRONT) = la posición virtual actual (trackPos) — así la pista
  // "se mueve" por debajo de la nave, que queda fija en la pantalla.
  if (!hideTrack) {
    for (int p = 0; p < numLeds; p++) {
      float v = trackPos + (float)(p - RC_CAR_FRONT);
      setLed(p, trackPixelColor(v));
    }
  }

  // Si está en pleno choque, la nave no se dibuja más: primero el shock
  // (titila sobre la pista de fondo), después el flash (toda la tira
  // blanca salvo la nave, en rojo) y por último, ya sin nada de fondo, la
  // explosión (solo los restos saltando) — ver la secuencia completa en
  // Racers.h, sección "Choque".
  if (state == RC_STATE_CRASHED) {
    int left  = RC_CAR_CENTER - RC_CAR_LEN / 2;
    int right = left + RC_CAR_LEN - 1;

    if (crashElapsed < RC_CRASH_STUN_MS) {
      // Shock: la nave titila en su propio color, congelada (no responde al
      // tiltX mientras no esté en RC_STATE_RACING, ver onAnalog) —
      // RC_CRASH_STUN_BLINKS ciclos completos en total.
      unsigned long cycleMs = RC_CRASH_STUN_MS / RC_CRASH_STUN_BLINKS;
      bool blinkOn = ((crashElapsed / (cycleMs / 2)) % 2) == 0;
      CRGB col = blinkOn ? CRGB(CHSV(carHue, 255, 255)) : CRGB(CRGB::Black);
      for (int i = left; i <= right; i++) {
        if (i < 0 || i >= numLeds) continue;
        setLed(i, col);
      }
    } else if (crashElapsed - RC_CRASH_STUN_MS < RC_CRASH_FLASH_MS) {
      // Flash: toda la tira blanca, salvo la nave (sólida en rojo) — el
      // contraste es lo que se lee como flash.
      for (int i = 0; i < numLeds; i++) setLed(i, CRGB::White);
      for (int i = left; i <= right; i++) {
        if (i < 0 || i >= numLeds) continue;
        setLed(i, CRGB::Red);
      }
    } else {
      // Explosión: nada de fondo (ya quedó en negro, ver hideTrack), solo
      // los restos.
      renderDebris();
    }
    showLeds();
    return;
  }

  // Chispas de rotación/curva, por debajo de la nave.
  renderParticles(sparks, RC_MAX_SPARKS);

  // Nave encima de todo: la estela de color (hueTrail, el más nuevo junto al
  // blanco y el más viejo atrás del todo); el frente, blanco, titilando
  // según la velocidad actual (más rápido va, más rápido titila).
  int left  = RC_CAR_CENTER - RC_CAR_LEN / 2;
  int right = left + RC_CAR_LEN - 1;
  for (int i = left; i < right; i++) {
    if (i < 0 || i >= numLeds) continue;
    int trailIdx = right - 1 - i;  // junto al blanco (i=right-1) -> 0, el de más atrás (i=left) -> RC_TRAIL_LEN-1
    setLed(i, CHSV(hueTrail[trailIdx], 255, 255));
  }
  if (right >= 0 && right < numLeds) {
    float speedFrac  = constrain((speed - RC_MIN_SPEED) / (RC_MAX_SPEED - RC_MIN_SPEED), 0.0f, 1.0f);
    unsigned long period = (unsigned long)(RC_FRONT_BLINK_MS_SLOW -
                            speedFrac * (float)(RC_FRONT_BLINK_MS_SLOW - RC_FRONT_BLINK_MS_FAST));
    bool blinkOn = ((millis() / (period / 2)) % 2) == 0;
    setLed(right, blinkOn ? CRGB::White : CRGB::Black);
  }

  showLeds();
}
