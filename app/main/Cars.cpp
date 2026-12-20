#include "Cars.h"
#include <math.h>

Cars::Cars(CRGB* leds, int numLeds, U8G2* display)
  : GameBase(leds, numLeds, display) {
  playLen = numLeds / 2;  // cada jugador tiene su mitad de la tira
}

// Posición del LED izquierdo del auto para una velocidad dada: 0 (el primer
// LED de la mitad del jugador) a velocidad 0, CS_CAR_LEFT (la posición "de
// siempre") a CS_MAX_SPEED — interpolando linealmente para cualquier
// velocidad intermedia. El auto funciona como su propio velocímetro.
static int carLeftFor(float speed) {
  float frac = constrain(speed / CS_MAX_SPEED, 0.0f, 1.0f);
  return (int)roundf(frac * (float)CS_CAR_LEFT);
}

// Pinta la posición pos (0..playLen-1, contada desde el extremo de la tira
// hacia el centro) de la mitad del jugador pi: player 1 (pi=0) tal cual,
// player 2 (pi=1) espejado desde el último LED (ver "Cancha" en Cars.h).
void Cars::setPlayerLed(int pi, int pos, CRGB col) {
  if (pos < 0 || pos >= playLen) return;
  setLed(pi == 0 ? pos : numLeds - 1 - pos, col);
}

void Cars::begin() {
  for (int pi = 0; pi < CS_NUM_PLAYERS; pi++) resetCar(players[pi]);
  lastUpdate = millis();
  renderFrame();
}

// Deja a un jugador en el estado de arranque: se usa tanto al entrar al
// juego (begin()) como para volver a empezar después de un choque.
void Cars::resetCar(CS_Player& p) {
  p.state            = CS_STATE_DRIVING;
  p.trackPos         = 0.0f;
  p.speed            = 0.0f;
  p.holding          = false;
  p.carInCurve       = false;
  p.speedFloorActive = false;
  p.segCount         = 0;
  p.genCycleIdx      = -1;  // el primer tramo (la recta inicial) no es parte de ninguna vuelta; la vuelta 0 arranca con la primera curva
  p.lastPaintedIv    = -1;
  for (int i = 0; i < CS_TRAIL_BUF; i++) p.trailIv[i] = INT32_MIN;  // ninguna posición pintada todavía
  for (int i = 0; i < CS_MAX_SPARKS; i++) p.sparks[i].active = false;
  for (int i = 0; i < CS_MAX_DEBRIS; i++) p.debris[i].active = false;
}

// ── Curvas ────────────────────────────────────────────────────────────
// Largo de la curva de la vuelta cycleIdx: al azar (hash determinístico,
// mismo criterio que Racers) entre CS_CURVE_LEN_MIN y CS_CURVE_LEN_MAX.
// Al ser determinístico, los 2 jugadores se encuentran las mismas curvas.
static int curveLenForCycle(int cycleIdx) {
  uint32_t seed = (uint32_t)cycleIdx * 2246822519u + 987654321u;
  seed ^= seed >> 13; seed *= 0x5bd1e995u; seed ^= seed >> 15;
  return CS_CURVE_LEN_MIN + (int)(seed % (uint32_t)(CS_CURVE_LEN_MAX - CS_CURVE_LEN_MIN + 1));
}

// Largo de la recta de la vuelta cycleIdx (entre su curva y la próxima):
// al azar entre CS_STRAIGHT_LEN_MIN y CS_STRAIGHT_LEN_MAX.
static int straightLenForCycle(int cycleIdx) {
  uint32_t seed = (uint32_t)cycleIdx * 2654435761u + 12345u;
  seed ^= seed >> 13; seed *= 0x5bd1e995u; seed ^= seed >> 15;
  return CS_STRAIGHT_LEN_MIN + (int)(seed % (uint32_t)(CS_STRAIGHT_LEN_MAX - CS_STRAIGHT_LEN_MIN + 1));
}

// Agrega al buffer del jugador el tramo que sigue después del último ya
// generado (o la recta inicial, si el buffer está vacío) — ver CS_SegType
// en Cars.h para el orden en que se encadenan. Cada vez que arranca una
// curva nueva, avanza genCycleIdx: la curva y la recta que le sigue en esa
// vuelta se derivan de ese mismo índice (curveLenForCycle/
// straightLenForCycle), siempre determinístico.
void Cars::appendNextSegment(CS_Player& p) {
  CS_Segment next;
  if (p.segCount == 0) {
    next.type  = CS_SEG_STRAIGHT;
    next.start = 0;
    next.len   = CS_INITIAL_STRAIGHT_LEN;
  } else {
    const CS_Segment& prev = p.segs[p.segCount - 1];
    next.start = prev.start + prev.len;
    if (prev.type == CS_SEG_STRAIGHT) {
      p.genCycleIdx++;
      next.type = CS_SEG_CURVE;
      next.len  = curveLenForCycle(p.genCycleIdx);
    } else {
      next.type = CS_SEG_STRAIGHT;
      next.len  = straightLenForCycle(p.genCycleIdx);
    }
  }

  if (p.segCount >= CS_SEG_BUF) {
    // No debería pasar si evictOldSegments() se llama seguido, pero por si
    // el buffer se llenó igual, se descarta el más viejo antes de agregar.
    for (int i = 1; i < p.segCount; i++) p.segs[i - 1] = p.segs[i];
    p.segCount--;
  }
  p.segs[p.segCount++] = next;
}

// Genera tramos nuevos hasta que el buffer cubra la posición untilIv.
void Cars::ensureSegments(CS_Player& p, int untilIv) {
  while (p.segCount == 0 || p.segs[p.segCount - 1].start + p.segs[p.segCount - 1].len <= untilIv)
    appendNextSegment(p);
}

// Descarta del buffer los tramos que ya quedaron enteramente antes de
// beforeIv — se llama una vez por tick (ver updatePlayer()), nunca desde
// inCurveAt(), para no tirar algo que la misma pasada de render todavía
// necesite mirar un poco "para atrás" de trackPos.
void Cars::evictOldSegments(CS_Player& p, int beforeIv) {
  while (p.segCount > 1 && p.segs[0].start + p.segs[0].len < beforeIv) {
    for (int i = 1; i < p.segCount; i++) p.segs[i - 1] = p.segs[i];
    p.segCount--;
  }
}

// true si la posición virtual entera iv cae dentro de una curva (el único
// tramo donde hay que hacer hold — ver "Botón" en Cars.h).
bool Cars::inCurveAt(CS_Player& p, int iv) {
  if (iv < 0 || iv >= CS_TRACK_LEN) return false;

  ensureSegments(p, iv + 1);

  for (int i = 0; i < p.segCount; i++) {
    const CS_Segment& s = p.segs[i];
    if (iv >= s.start && iv < s.start + s.len) return s.type == CS_SEG_CURVE;
  }
  return false;  // no debería pasar tras ensureSegments(); de última, recta
}

// ── Marcas de distancia ───────────────────────────────────────────────
// Ver "Marcas de distancia" en Cars.h: una cada CS_MARKER_SPACING
// posiciones virtuales, dentro de la pista y fuera de las curvas. true si
// cae alguna en el rango virtual [a, b) (el que cubre un LED, ver
// renderPlayer) — como los rangos de LEDs consecutivos no se pisan, cada
// marca se dibuja en un solo LED. Deja su color en colOut: el hue recorre
// todo el espectro de punta a punta de la pista, siempre al
// CS_MARKER_BRIGHT_PCT%.
bool Cars::markerIn(CS_Player& p, float a, float b, CRGB& colOut) {
  int m = (int)ceilf(a / (float)CS_MARKER_SPACING) * CS_MARKER_SPACING;
  if ((float)m >= b || m < 0 || m >= CS_TRACK_LEN || inCurveAt(p, m)) return false;
  uint8_t hue = (uint8_t)((long)m * 256L / CS_TRACK_LEN);
  colOut = CRGB(CHSV(hue, 255, 255));
  colOut.nscale8((uint8_t)roundf(CS_MARKER_BRIGHT_PCT / 100.0f * 255.0f));
  return true;
}

// ── Perspectiva ───────────────────────────────────────────────────────
// Distancia virtual (en posiciones de pista) entre el extremo de la mitad
// del jugador (x = 0) y el punto x de pantalla (en LEDs, puede ser
// fraccionario). La escala (LEDs por posición virtual) es fija en
// s0 = CS_PERSP_NEAR_GAP/CS_MARKER_SPACING en los primeros
// CS_PERSP_FLAT_LEDS LEDs desde el extremo; de ahí hasta el centro cae
// exponencialmente hasta s1 = CS_PERSP_FAR_GAP/CS_MARKER_SPACING:
// s(x) = s0·e^(-k(x-x0)), y la distancia es su integral inversa,
// x0/s0 + (e^(k(x-x0)) - 1) / (s0·k).
float Cars::perspDist(float x) {
  float s0 = (float)CS_PERSP_NEAR_GAP / (float)CS_MARKER_SPACING;
  float s1 = (float)CS_PERSP_FAR_GAP  / (float)CS_MARKER_SPACING;
  float x0 = (float)CS_PERSP_FLAT_LEDS;
  if (x <= x0) return x / s0;
  float k  = logf(s0 / s1) / (float)max(1, playLen - 1 - CS_PERSP_FLAT_LEDS);
  if (k < 1e-6f) return x / s0;
  return x0 / s0 + (expf(k * (x - x0)) - 1.0f) / (s0 * k);
}

// ── Color del auto ────────────────────────────────────────────────────
// Ver "Botón" en Cars.h: castigado (hold fuera de la curva, o sin hold
// dentro de ella) → rojo; hold dentro de la curva → verde; si no, blanco.
// Solo importa dónde está el auto ahora, no dónde empezó el hold. El mismo
// color se usa para las chispas y el trazo en la pista.
bool Cars::isPenalized(const CS_Player& p) {
  return p.holding != p.carInCurve;
}

CRGB Cars::carColor(const CS_Player& p) {
  if (isPenalized(p)) return CRGB::Red;
  if (p.holding)      return CRGB::Green;
  return CRGB::White;
}

// Pinta en el trazo todas las posiciones virtuales que el frente del auto
// pasó desde la última vez hasta untilIv (inclusive) — de a varias por
// tick si va rápido, para que el trazo no quede con huecos.
void Cars::paintTrail(CS_Player& p, int untilIv, CRGB col) {
  if (untilIv - p.lastPaintedIv > CS_TRAIL_BUF) p.lastPaintedIv = untilIv - CS_TRAIL_BUF;
  for (int iv = p.lastPaintedIv + 1; iv <= untilIv; iv++) {
    int idx = ((iv % CS_TRAIL_BUF) + CS_TRAIL_BUF) % CS_TRAIL_BUF;
    p.trailIv[idx]  = iv;
    p.trailCol[idx] = col;
  }
  if (untilIv > p.lastPaintedIv) p.lastPaintedIv = untilIv;
}

// ── Chispas: mismo patrón que Racers/TiraHero, pero con la velocidad del
// resto ligada directamente a la velocidad actual del auto (CS_SPARK_SPEED_
// FACTOR veces) en vez de un rango propio independiente — para que "salgan
// proporcionales a la velocidad" de verdad. No guardan color propio: lo
// reflejan en tiempo real (ver renderSparks), siempre el actual del auto.
void Cars::spawnSpark(CS_Player& p) {
  int left = carLeftFor(p.speed);
  for (int i = 0; i < CS_MAX_SPARKS; i++) {
    if (p.sparks[i].active) continue;
    uint8_t dist = (uint8_t)(CS_SPARK_DIST_MIN + random(0, CS_SPARK_DIST_RANGE));
    p.sparks[i] = { (float)left, -p.speed * CS_SPARK_SPEED_FACTOR, (float)left, dist, true };
    return;
  }
}

void Cars::updateSparks(CS_Player& p, float dt) {
  for (int i = 0; i < CS_MAX_SPARKS; i++) {
    CS_Spark& s = p.sparks[i];
    if (!s.active) continue;
    s.pos += s.vel * dt;
    float traveled = fabsf(s.pos - s.start);
    if (traveled >= (float)s.maxDist || s.pos < 0.0f) s.active = false;
  }
}

// col es el color actual del auto (ver carColor): todas las chispas vivas
// en este momento lo reflejan, no el color que tenían al nacer.
void Cars::renderSparks(int pi, CRGB col) {
  CS_Player& p = players[pi];
  for (int i = 0; i < CS_MAX_SPARKS; i++) {
    CS_Spark& s = p.sparks[i];
    if (!s.active) continue;
    int pos = (int)roundf(s.pos);
    float   traveled = fabsf(s.pos - s.start);
    float   ratio    = 1.0f - traveled / (float)s.maxDist;
    uint8_t bright   = (uint8_t)(255.0f * (ratio < 0.0f ? 0.0f : ratio));
    CRGB    c        = col;
    c.nscale8(bright);
    setPlayerLed(pi, pos, c);
  }
}

// ── Choque ──────────────────────────────────────────────────────────────
// Ver comentario de la sección "Choque" en Cars.h para la secuencia
// completa — copiada de Racers. startCrash() dispara el choque (arranca el
// shock congelado); updateCrash() avanza su línea de tiempo en cada tick.
// Cada jugador choca por su cuenta.
void Cars::startCrash(CS_Player& p, unsigned long now) {
  p.state            = CS_STATE_CRASHED;
  p.crashStart       = now;
  p.crashSoundPlayed = false;
  p.explosionStarted = false;
  p.crashCarLeft     = carLeftFor(p.speed);  // congelado: no sigue a speed mientras decae durante el choque
  for (int i = 0; i < CS_MAX_SPARKS; i++) p.sparks[i].active = false;
  for (int i = 0; i < CS_MAX_DEBRIS; i++) p.debris[i].active = false;
}

// Una tanda chica de restos (CS_CRASH_DEBRIS_BURST_SIZE, no todos de una):
// nacen en cualquier LED que ocupaba el auto (su posición congelada al
// momento del choque, ver crashCarLeft), hacia uno de los 2 lados al azar,
// cada uno a su propia velocidad inicial — ver updateDebris() para cómo
// frenan solos de ahí en más. Una fracción (CS_CRASH_DEBRIS_FAR_CHANCE_PCT%)
// nace mucho más rápido y siempre hacia adelante — con la misma física de
// frenado, eso les toma mucho más recorrido para pararse del todo.
void Cars::spawnDebrisBurst(CS_Player& p) {
  int spawnedCount = 0;
  for (int i = 0; i < CS_MAX_DEBRIS && spawnedCount < CS_CRASH_DEBRIS_BURST_SIZE; i++) {
    if (p.debris[i].active) continue;

    float pos = (float)p.crashCarLeft + (float)random(0, CS_CAR_LEN);
    bool  far = random(0, 100) < CS_CRASH_DEBRIS_FAR_CHANCE_PCT;
    float mag = far
      ? CS_CRASH_DEBRIS_FAR_SPEED_MIN + (float)random(0, 1000) / 1000.0f * (CS_CRASH_DEBRIS_FAR_SPEED_MAX - CS_CRASH_DEBRIS_FAR_SPEED_MIN)
      : CS_CRASH_DEBRIS_SPEED_MIN     + (float)random(0, 1000) / 1000.0f * (CS_CRASH_DEBRIS_SPEED_MAX     - CS_CRASH_DEBRIS_SPEED_MIN);
    float vel = far ? mag : (random(0, 2) == 0 ? -1.0f : 1.0f) * mag;

    p.debris[i] = { pos, vel, mag, CRGB::Red, true };
    spawnedCount++;
  }
}

// Mismo patrón que terminamos usando para los restos de Racers: frena solo
// con el tiempo (geométrico — rápido al principio, lento después) hasta
// casi detenerse, en vez de viajar a velocidad constante hasta una
// distancia fija; ahí se desactiva.
void Cars::updateDebris(CS_Player& p, float dt) {
  for (int i = 0; i < CS_MAX_DEBRIS; i++) {
    CS_Debris& d = p.debris[i];
    if (!d.active) continue;
    d.vel *= powf(CS_CRASH_DEBRIS_DECAY_PER_MS, dt);
    d.pos += d.vel * dt;
    float ratio = fabsf(d.vel) / d.speedAtBirth;
    if (ratio < CS_CRASH_DEBRIS_STOP_RATIO || d.pos < 0.0f || d.pos >= (float)playLen)
      d.active = false;
  }
}

void Cars::renderDebris(int pi) {
  CS_Player& p = players[pi];
  for (int i = 0; i < CS_MAX_DEBRIS; i++) {
    CS_Debris& d = p.debris[i];
    if (!d.active) continue;
    int pos = (int)roundf(d.pos);
    float   ratio  = constrain(fabsf(d.vel) / d.speedAtBirth, 0.0f, 1.0f);
    uint8_t bright = (uint8_t)roundf(255.0f * ratio);
    CRGB    col    = d.col;
    col.nscale8(bright);
    setPlayerLed(pi, pos, col);
  }
}

// Mientras dura el choque: primero el shock (congelado del todo, con la
// interferencia sonando); al pasarlo, descongela (el scroll empieza a
// desacelerar, geométricamente, nunca de un frenazo) y suena la explosión
// una sola vez; pasado el flash, van saliendo tandas de restos a destiempo
// hasta agotar los CS_CRASH_TOTAL_MS totales, momento en el que la carrera
// de ese jugador arranca de nuevo.
void Cars::updateCrash(CS_Player& p, unsigned long now, float dt) {
  unsigned long elapsed = now - p.crashStart;

  if (elapsed < CS_CRASH_STUN_MS) {
    // Interferencia: agudo, con ruido, y cortes al azar a silencio — como
    // estática de radio entrando y saliendo.
    if (random(0, 100) < CS_CRASH_STUN_SOUND_SILENCE_PCT) {
      stopTone();
    } else {
      float freq = (float)CS_CRASH_STUN_SOUND_FREQ_MIN +
                   (float)random(0, 1000) / 1000.0f *
                   (float)(CS_CRASH_STUN_SOUND_FREQ_MAX - CS_CRASH_STUN_SOUND_FREQ_MIN);
      playTone((unsigned int)freq);
    }
    return;  // todo lo demás (scroll, restos) sigue congelado hasta que termine el shock
  }

  if (!p.crashSoundPlayed) {
    stopTone();  // corta la interferencia antes de que arranque la explosión
    playSound(CS_SND_CRASH);
    p.crashSoundPlayed = true;
  }

  p.speed *= CS_CRASH_DECEL_FACTOR;
  if (p.speed < 0.0005f) p.speed = 0.0f;
  p.trackPos += p.speed * dt;

  // La explosión (y el spawn de restos) arranca recién después del flash.
  // Solo nacen restos nuevos dentro de CS_CRASH_DEBRIS_SPAWN_WINDOW_MS desde
  // que arrancó la explosión; pasada esa ventana, los que ya existen
  // simplemente siguen frenando hasta quedar quietos, sin que aparezcan más.
  long sinceExplosion = (long)elapsed - (long)CS_CRASH_STUN_MS - (long)CS_CRASH_FLASH_MS;
  if (sinceExplosion >= 0) {
    if (!p.explosionStarted) { p.nextDebrisSpawnAt = now; p.explosionStarted = true; }
    if (sinceExplosion < CS_CRASH_DEBRIS_SPAWN_WINDOW_MS && now >= p.nextDebrisSpawnAt) {
      spawnDebrisBurst(p);
      p.nextDebrisSpawnAt = now + CS_CRASH_DEBRIS_SPAWN_GAP_MIN +
                            (unsigned long)random(0, CS_CRASH_DEBRIS_SPAWN_GAP_RANGE);
    }
  }

  updateDebris(p, dt);

  if (elapsed >= CS_CRASH_TOTAL_MS) resetCar(p);
}

// El botón: solo se marca si está presionado o no (onInput/onButtonUp) —
// si eso corresponde o merece castigo depende de dónde esté el auto, y se
// resuelve en updatePlayer() (ver "Botón" en Cars.h).
void Cars::onInput(int player, int /*button*/) {
  if (player < 1 || player > CS_NUM_PLAYERS) return;
  // Los 2 ya llegaron (todo congelado): cualquier botón reinicia la carrera.
  if (allFinished()) { begin(); return; }
  if (players[player - 1].state != CS_STATE_DRIVING) return;  // ya llegó (o está llegando): no responde más
  players[player - 1].holding = true;
}

bool Cars::allFinished() {
  for (int pi = 0; pi < CS_NUM_PLAYERS; pi++)
    if (players[pi].state != CS_STATE_FINISHED) return false;
  return true;
}

void Cars::onButtonUp(int player, int /*button*/) {
  if (player < 1 || player > CS_NUM_PLAYERS) return;
  players[player - 1].holding = false;
}

void Cars::update() {
  unsigned long now = millis();
  if (now - lastUpdate < CS_UPDATE_MS) return;
  float dt = (float)(now - lastUpdate);
  lastUpdate = now;

  // Los 2 ya llegaron: todo congelado (el último frame ya quedó dibujado)
  // hasta que alguien toque un botón (ver onInput).
  if (allFinished()) return;

  // Un jugador que ya llegó al centro (FINISHED) queda esperando al otro.
  for (int pi = 0; pi < CS_NUM_PLAYERS; pi++) {
    CS_Player& p = players[pi];
    if      (p.state == CS_STATE_CRASHED) updateCrash(p, now, dt);
    else if (p.state == CS_STATE_DRIVING) updatePlayer(p, now, dt);
    else if (p.state == CS_STATE_FINISHING && now - p.finishStart >= CS_FINISH_ANIM_MS)
      p.state = CS_STATE_FINISHED;
  }

  renderFrame();
}

void Cars::updatePlayer(CS_Player& p, unsigned long now, float dt) {
  // Castigo (ver "Botón" en Cars.h): hold fuera de la curva, o sin hold
  // dentro de ella — desacelera en vez de acelerar. Si no, acelera solo.
  if (isPenalized(p)) p.speed -= CS_PENALTY_DECEL * dt;
  else                p.speed += CS_AUTO_ACCEL * dt;

  // Piso de velocidad: una vez que se pasó CS_SPEED_FLOOR_TRIGGER (50% de
  // CS_MAX_SPEED) en esta carrera, ya no se puede volver a bajar de
  // CS_SPEED_FLOOR (40%) por más castigo que reciba — hasta el próximo
  // choque/reinicio (ver resetCar()).
  if (!p.speedFloorActive && p.speed > CS_SPEED_FLOOR_TRIGGER) p.speedFloorActive = true;
  float floor = p.speedFloorActive ? CS_SPEED_FLOOR : 0.0f;
  p.speed = constrain(p.speed, floor, CS_MAX_SPEED);

  p.trackPos += p.speed * dt;

  // Llegada (ver "Largo de la pista / llegada" en Cars.h): cuando el final
  // de la pista (de ahí en más, sin marcas) ya pasó el extremo de la mitad
  // del jugador, el auto deja de responder y arranca su recorrido final
  // hacia el centro.
  int left = carLeftFor(p.speed);
  if (p.trackPos - perspDist((float)(left + CS_CAR_LEN - 1) + 0.5f) >= (float)CS_TRACK_LEN) {
    p.state        = CS_STATE_FINISHING;
    p.finishStart  = now;
    p.finishFromPos = left;
    p.holding      = false;
    for (int i = 0; i < CS_MAX_SPARKS; i++) p.sparks[i].active = false;
    return;
  }

  // Tira los tramos del buffer que ya quedaron bien atrás (con margen, para
  // no descartar algo que el render de este mismo tick todavía necesite
  // mirar "para atrás" de trackPos) — una vez por tick alcanza, no hace
  // falta hacerlo en cada consulta a inCurveAt().
  evictOldSegments(p, (int)roundf(p.trackPos) - CS_LOOKBEHIND_MARGIN);

  // Dónde quedó el frente del auto (curva o no) y, con eso, el trazo: las
  // posiciones recién pisadas quedan del color actual del auto — o sin
  // pintar (negro) si va normal, en blanco.
  int frontIv = (int)roundf(p.trackPos);
  p.carInCurve = inCurveAt(p, frontIv);
  CRGB col = carColor(p);
  paintTrail(p, frontIv, (col == CRGB(CRGB::White)) ? CRGB(CRGB::Black) : col);

  if (p.speed > 0.001f) spawnSpark(p);
  updateSparks(p, dt);
}

void Cars::renderFrame() {
  unsigned long now = millis();
  clearLeds();
  for (int pi = 0; pi < CS_NUM_PLAYERS; pi++) renderPlayer(pi, now);
  showLeds();
}

// Dibuja la mitad del jugador pi (ver setPlayerLed: player 2 espejado).
void Cars::renderPlayer(int pi, unsigned long now) {
  CS_Player& p = players[pi];

  // Durante el choque, la pista de fondo se deja de dibujar a partir del
  // flash: de ahí en más (flash y explosión) solo se ve el auto/el flash/
  // los restos, nada de pista — durante el shock inicial todavía se
  // dibuja normal, como parte de "todo congelado".
  unsigned long crashElapsed = (p.state == CS_STATE_CRASHED) ? (now - p.crashStart) : 0;
  // Llegando o ya llegado, la pista visible está vacía (ya pasó el final):
  // tampoco hace falta dibujarla.
  bool hideTrack = ((p.state == CS_STATE_CRASHED) && (crashElapsed >= CS_CRASH_STUN_MS)) ||
                   p.state == CS_STATE_FINISHING || p.state == CS_STATE_FINISHED;

  // Posición actual del auto (ver carLeftFor): congelada en crashCarLeft
  // mientras dura el choque (shock y flash; en la explosión ya no hay
  // auto), en vivo según la velocidad mientras se maneja.
  int left  = (p.state == CS_STATE_CRASHED) ? p.crashCarLeft : carLeftFor(p.speed);
  int front = left + CS_CAR_LEN - 1;

  // Pista, en perspectiva (ver "Perspectiva" en Cars.h): cada LED pos de la
  // mitad del jugador cubre el rango virtual [a, b) que le corresponde según
  // perspDist, tomando como referencia el centro del LED del frente del
  // auto = la posición virtual actual (trackPos) — así la pista "se mueve"
  // por debajo del auto. Cerca del extremo cada LED cubre menos de una
  // posición virtual; cerca del centro, varias. La curva se ve como un
  // bloque prendido (blanco al CS_CURVE_BRIGHT_PCT%) en todo LED cuyo rango
  // toque una curva; si no, una marca de distancia si cae una adentro (ver
  // markerIn). Más allá del final de la pista (CS_TRACK_LEN) no se dibuja
  // nada. Encima de eso, el trazo (ver "Trazo en la pista" en Cars.h): las
  // posiciones ya pisadas que quedaron pintadas de rojo o verde.
  CRGB curveCol = CRGB::White;
  curveCol.nscale8((uint8_t)roundf(CS_CURVE_BRIGHT_PCT / 100.0f * 255.0f));
  uint8_t trailBright = (uint8_t)roundf(CS_TRAIL_BRIGHT_PCT / 100.0f * 255.0f);
  if (!hideTrack) {
    float origin = p.trackPos - perspDist((float)front + 0.5f);
    float a      = origin + perspDist(0.0f);
    for (int pos = 0; pos < playLen; pos++) {
      float b = origin + perspDist((float)(pos + 1));

      // Posiciones virtuales enteras que toca este LED (al menos una).
      int ia = (int)floorf(a);
      int ib = max(ia, (int)ceilf(b) - 1);

      bool curve = false;
      CRGB trail = CRGB::Black;
      for (int iv = ia; iv <= ib; iv++) {
        if (inCurveAt(p, iv)) curve = true;
        int idx = ((iv % CS_TRAIL_BUF) + CS_TRAIL_BUF) % CS_TRAIL_BUF;
        if (p.trailIv[idx] == iv && p.trailCol[idx] != CRGB(CRGB::Black)) trail = p.trailCol[idx];
      }

      CRGB col = CRGB::Black;
      CRGB markerCol;
      if (curve) {
        col = curveCol;
      } else if (markerIn(p, a, b, markerCol)) {
        col = markerCol;
      }
      if (trail != CRGB(CRGB::Black)) {
        col = trail;
        col.nscale8(trailBright);
      }
      setPlayerLed(pi, pos, col);
      a = b;
    }
  }

  if (p.state == CS_STATE_CRASHED) {
    if (crashElapsed < CS_CRASH_STUN_MS) {
      // Shock: el auto titila en blanco, congelado — CS_CRASH_STUN_BLINKS
      // ciclos completos en total.
      unsigned long cycleMs = CS_CRASH_STUN_MS / CS_CRASH_STUN_BLINKS;
      bool blinkOn = ((crashElapsed / (cycleMs / 2)) % 2) == 0;
      CRGB col = blinkOn ? CRGB::White : CRGB::Black;
      for (int i = left; i < left + CS_CAR_LEN; i++) setPlayerLed(pi, i, col);
    } else if (crashElapsed - CS_CRASH_STUN_MS < CS_CRASH_FLASH_MS) {
      // Flash: toda su mitad blanca, salvo el auto (sólido en rojo) — el
      // contraste es lo que se lee como flash.
      for (int i = 0; i < playLen; i++) setPlayerLed(pi, i, CRGB::White);
      for (int i = left; i < left + CS_CAR_LEN; i++) setPlayerLed(pi, i, CRGB::Red);
    } else {
      // Explosión: nada de fondo (ya quedó en negro, ver hideTrack), solo
      // los restos.
      renderDebris(pi);
    }
    return;
  }

  // Ya en el centro: invisible (terminó al 0%), esperando al otro.
  if (p.state == CS_STATE_FINISHED) return;

  // Recorrido final hacia el centro (ver "Largo de la pista / llegada" en
  // Cars.h): ease-out de CS_FINISH_EASE_POWER — arranca muy rápido y
  // termina muy lento —, con la opacidad bajando de 100% a 0% a la par del
  // recorrido.
  if (p.state == CS_STATE_FINISHING) {
    float t    = constrain((float)(now - p.finishStart) / (float)CS_FINISH_ANIM_MS, 0.0f, 1.0f);
    float ease = 1.0f - powf(1.0f - t, CS_FINISH_EASE_POWER);
    int   pos  = (int)roundf((float)p.finishFromPos + ease * (float)(playLen - 1 - p.finishFromPos));
    CRGB  col  = CRGB::White;
    col.nscale8((uint8_t)roundf(255.0f * (1.0f - ease)));
    setPlayerLed(pi, pos, col);
    return;
  }

  // Las chispas: blancas, verdes o rojas según el hold (ver carColor).
  renderSparks(pi, carColor(p));

  // El auto, encima de todo — siempre blanco.
  for (int i = left; i < left + CS_CAR_LEN; i++) setPlayerLed(pi, i, CRGB::White);
}
