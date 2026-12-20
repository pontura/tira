#include "TiraHero.h"
#include <NonBlockingRtttl.h>  // rtttl::tone/noTone: mismo canal LEDC que usa SoundManager

// Ordenadas de más lenta a más rápida (según ms por nota por defecto: (240000/bpm)/d).
// Se sacaron las canciones con b < 100 (iban demasiado lento como gameplay).
static const int SONG_COUNT = 21;
static const char* SONGS[SONG_COUNT] = {
  "BTTF:o=5,d=4,b=100:c#4,g#.4,8c#,b.4,16a#4,16g#4,8a#.4,8g#.4,8f#4,g#.4,16g#4,16g#4,2g#.4,c#,g#.,8c#6,b.,16a#,16g#,8a#.,8g#.,8f#,1g#,g#.,c#.,2g.,32g#.,32a#.,8g#,8f,8c#,g,32g#.,32a#.,8g#.,8d#.,8g#.,8d#.6,d#.6,d6,32c.6,32d.6,2d#.6,16d#,16g#,16d#,16g#,16c#6,16a#,16d#6,16g#6,c#.6,f#.,2c.6,32c#.6,32d#.6,8c#6,8a#,8f#,c6,32c#.6,32d#.6,8c#.6,8g#.,8c#.6,8g#.6,g#.6,g6,32f.6,32g.6,2g#.6",
  "Larry:o=5,d=4,b=120:8e,16p,8f,16p,8f#,16p,8g,16a,8e,8g,16p,8a,16p,16e,8g,16a,8g,8c.6,p,8a,16c6,8g#,8a,16p,8c6,16p,16g#,8a,16c6,8d6,8d#.6,16p,8c6,16p,8e6,16p,8e6,16p,8e6,16p,8e6,16p,8e6,16d#6,8d6,8c#.6,16p,8a,16p,8d#6,16e6,8d#6,16e6,8c6,8d6,16p,8c6,16p",
  "AxelF:o=5,d=4,b=125:32p,8g,8p,16a#.,8p,16g,16p,16g,8c6,8g,8f,8g,8p,16d.6,8p,16g,16p,16g,8d#6,8d6,8a#,8g,8d6,8g6,16g,16f,16p,16f,8d,8a#,2g,4p,16f6,8d6,8c6,8a#,4g,8a#.,16g,16p,16g,8c6,8g,8f,4g,8d.6,16g,16p,16g,8d#6,8d6,8a#,8g,8d6,8g6,16g,16f,16p,16f,8d,8a#,2g",
  "Xfiles:d=4,o=5,b=125:e,b,a,b,d6,2b.,1p,e,b,a,b,e6,2b.,1p,g6,f#6,e6,d6,e6,2b.,1p,g6,f#6,e6,d6,f#6,2b.,1p,e,b,a,b,d6,2b.,1p,e,b,a,b,e6,2b.,1p,e6,2b.",
  "kylie:d=4,o=6,b=125:8d5,8e5,8f5,8e5,8f5,8a5,d5,8d5,8f5,8e.5,16c5,8p,d.5,8d5,8e5,8f5,8e5,8f5,8a5,d5,8d5,8e5,8f.5,16c,8p,a.5,8d5,8e5,8f5,8e5,8f5,8a5,d5,8d5,8f5,8e.5,16c5,8p,d.5,8d5,8e5,8f5,8d5,p,8f5,8d5,8d5,8d5,8c5,8c5,8c5,8c5,d5",
  "Looney:d=4,o=5,b=140:32p,c6,8f6,8e6,8d6,8c6,a.,8c6,8f6,8e6,8d6,8d#6,e.6,8e6,8e6,8c6,8d6,8c6,8e6,8c6,8d6,8a,8c6,8g,8a#,8a,8f",
  "The Simpsons:d=4,o=5,b=160:c.6,e6,f#6,8a6,g.6,e6,c6,8a,8f#,8f#,8f#,2g,8p,8p,8f#,8f#,8f#,8g,a#.,8c6,8c6,8c6,c6",
  "Friends:d=8,o=5,b=100:16d,g,a,c6,b,a,g.,16g,d,g,a,2a,p,16p,16d,g,a,c.6,16b,16a,g.,16c6,b,a,g,2d6,p,16p,16c6,c6,c6,c6,c6,c6,c.6,16c6,b,2b,p,16a,16a,16b,16c6,c6,c6,c6,c.6,16b,a.,16g,g.,16d,16g,16a,b,4a,4g,p",
  "Smurfs:o=5,d=4,b=200,b=200:2c6,f6.,8c6,d6,a#,2g,c6.,8a,f,a,2g,p,16g,16a,16a#,16b,2c6,f6.,8c6,d6,a#,2g,c6.,8a,a#,e,2f,p,16g,16a,16a#,16b,2c6,f6.,8c6,d6,a#,2g,c6.,8a,f,a,2g,p,16g,16a,16a#,16b,2c6,f6.,8c6,d6,a#,2g,c6.,8a,a#,e,2f.,1p",
  "A-Team:d=8,o=5,b=125:4d#6,a#,2d#6,16p,g#,4a#,4d#.,p,16g,16a#,d#6,a#,f6,2d#6,16p,c#.6,16c6,16a#,g#.,2a#",
  "Indiana:d=4,o=5,b=250:e,8p,8f,8g,8p,1c6,8p.,d,8p,8e,1f,p.,g,8p,8a,8b,8p,1f6,p,a,8p,8b,2c6,2d6,2e6,e,8p,8f,8g,8p,1c6,p,d6,8p,8e6,1f.6,g,8p,8g,e.6,8p,d6,8p,8g,e.6,8p,d6,8p,8g,f.6,8p,e6,8p,8d6,2c6",
  "Barbie Girl:o=5,d=8,b=125,b=125:g#,e,g#,c#6,4a,4p,f#,d#,f#,b,4g#,f#,e,4p,e,c#,4f#,4c#,4p,f#,e,4g#,4f#",
  "MASH:d=8,o=5,b=140:4a,4g,f#,g,p,f#,p,g,p,f#,p,2e.,p,f#,e,4f#,e,f#,p,e,p,4d.,p,f#,4e,d,e,p,d,p,e,p,d,p,2c#.,p,d,c#,4d,c#,d,p,e,p,4f#,p,a,p,4b,a,b,p,a,p,b,p,2a.,4p,a,b,a,4b,a,b,p,2a.,a,4f#,a,b,p,d6,p,4e.6,d6,b,p,a,p,2b",
  "Adams Family:o=5,d=8,b=160,b=160:c,4f,a,4f,c,4b4,2g,f,4e,g,4e,g4,4c,2f,c,4f,a,4f,c,4b4,2g,f,4e,c,4d,e,1f,c,d,e,f,1p,d,e,f#,g,1p,d,e,f#,g,4p,d,e,f#,g,4p,c,d,e,f",
  "Simpsons:o=5,d=8,b=160,b=160:c6.,4e6,4f#6,a6,4g6.,4e6,4c6,a,f#,f#,f#,2g,p,p,f#,f#,f#,g,4a#.,c6,c6,c6,4c6",
  "Star Wars:o=6,d=8,b=180,b=180:f5,f5,f5,2a#5.,2f.,d#,d,c,2a#.,4f.,d#,d,c,2a#.,4f.,d#,d,d#,2c,4p,f5,f5,f5,2a#5.,2f.,d#,d,c,2a#.,4f.,d#,d,c,2a#.,4f.,d#,d,d#,2c",
  "Super Man:o=6,d=8,b=180,b=180:g5,g5,g5,4c,c,2g,p,g,a.,16g,f,1g,p,g5,g5,g5,4c,c,2g,p,g,a.,16g,f,a,2g.,4p,c,c,c,2b.,4g.,c,c,c,2b.,4g.,c,c,c,b,a,b,2c7,c,c,c,c,c,2c.",
  "Halloween:o=5,d=8,b=180,b=180:d6,g,g,d6,g,g,d6,g,d#6,g,d6,g,g,d6,g,g,d6,g,d#6,g,c#6,f#,f#,c#6,f#,f#,c#6,f#,d6,f#,c#6,f#,f#,c#6,f#,f#,c#6,f#,d6,f#",
  "Final Countdown:o=5,d=16,b=125,b=125:b,a,4b,4e,4p,8p,c6,b,8c6,8b,4a,4p,8p,c6,b,4c6,4e,4p,8p,a,g,8a,8g,8f#,8a,4g.,f#,g,4a.,g,a,8b,8a,8g,8f#,4e,4c6,2b.,b,c6,b,a,1b",
  "20thCenFox:d=16,o=5,b=140:b,8p,b,b,2b,p,c6,32p,b,32p,c6,32p,b,32p,c6,32p,b,8p,b,b,b,32p,b,32p,b,32p,b,32p,b,32p,b,32p,b,32p,g#,32p,a,32p,b,8p,b,b,2b,4p,8e,8g#,8b,1c#6,8f#,8a,8c#6,1e6,8a,8c#6,8e6,1e6,8b,8g#,8a,2b",
  "Back to the Future:o=5,d=16,b=200,b=200:4g.,p,4c.,p,2f#.,p,g.,p,a.,p,8g,p,8e,p,8c,p,4f#,p,g.,p,a.,p,8g.,p,8d.,p,8g.,p,8d6.,p,4d6.,p,4c#6,p,b.,p,c#6.,p,2d6."
};

// Frecuencias base octava 4: C C# D D# E F F# G G# A A# B
static const uint16_t BASE_FREQ[12] = {
  262, 277, 294, 311, 330, 349, 370, 392, 415, 440, 466, 494
};

// Mínimo permitido entre 2 notas jugables seguidas de un mismo player, según
// el nivel: arranca en TH_MIN_GAP_START_MS y baja linealmente hasta
// TH_MIN_GAP_END_MS en TH_MIN_GAP_LEVELS niveles; de ahí en más queda fijo.
static unsigned long minGapMsForLevel(int level) {
  float t = constrain((float)level / (float)(TH_MIN_GAP_LEVELS - 1), 0.0f, 1.0f);
  return (unsigned long)(TH_MIN_GAP_START_MS + t * (float)(TH_MIN_GAP_END_MS - TH_MIN_GAP_START_MS));
}

// Interpola linealmente entre 2 colores (t=0 → a, t=1 → b)
static CRGB lerpColor(CRGB a, CRGB b, float t) {
  t = constrain(t, 0.0f, 1.0f);
  return CRGB(
    (uint8_t)(a.r + (b.r - a.r) * t),
    (uint8_t)(a.g + (b.g - a.g) * t),
    (uint8_t)(a.b + (b.b - a.b) * t)
  );
}

// Color del indicador de vidas de un player según sus errores acumulados.
static CRGB lifeColor(int penaltyCount) {
  switch (penaltyCount) {
    case 0:  return CRGB::Green;
    case 1:  return CRGB::Yellow;
    case 2:  return CRGB::Magenta;
    default: return CRGB::Red;  // 3: última vida antes de quedar eliminado
  }
}

static uint16_t calcFreq(char n, bool sharp, int oct) {
  int idx;
  switch (n) {
    case 'c': idx=0;  break; case 'd': idx=2;  break; case 'e': idx=4; break;
    case 'f': idx=5;  break; case 'g': idx=7;  break; case 'a': idx=9; break;
    case 'b': idx=11; break; default: return 0;
  }
  if (sharp) idx++;
  uint32_t f = BASE_FREQ[idx % 12];
  for (int i = 4; i < oct; i++) f *= 2;
  for (int i = oct; i < 4; i++) f /= 2;
  return (uint16_t)f;
}

TiraHero::TiraHero(CRGB* leds, int numLeds, U8G2* display)
  : GameBase(leds, numLeds, display), noteCount(0), speed(0.01f), nextNote(0), lastUpdate(0) {}

// ── Parser RTTTL ─────────────────────────────────────────────────────
void TiraHero::parseRTTTL(const char* s) {
  noteCount = 0;

  // Saltar nombre
  while (*s && *s != ':') s++;
  if (*s) s++;

  // Defaults
  int defDur = 4, defOct = 6, bpm = 63;
  while (*s && *s != ':') {
    while (*s == ' ') s++;
    char key = *s++;
    if (*s == '=') s++;
    int v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    if      (key == 'd') defDur = v;
    else if (key == 'o') defOct = v;
    else if (key == 'b') bpm    = v;
    if (*s == ',') s++;
  }
  if (*s) s++;

  // ms por redonda = 4 × 60000 / bpm
  float msWhole   = 240000.0f / bpm;
  float msEighth  = msWhole / 8.0f;
  speed     = TH_LEDS_PER_EIGHTH / msEighth;
  quarterMs = msWhole / 4.0f;
  // LEDs que recorre el leading edge de un bloque derecho: centro(72)→base(143) = 71
  travelMs  = (uint32_t)((float)(numLeds / 2 - TH_BASE_OFFSET) / speed);

  uint32_t songMs = 0;

  // Filtro de dificultad: si una nota jugable cae demasiado seguida de la
  // anterior jugable del mismo player, se saca del gameplay (playable=false:
  // no se puede presionar ni penaliza) — ver minGapMsForLevel(). La canción
  // suena siempre entera igual: freq/durMs no se tocan, así que esa nota
  // sigue sonando en su momento aunque no haya bloque para jugarla.
  // lastPlayableMs/everPlayed se llevan por separado para cada player.
  unsigned long minGapMs = minGapMsForLevel(level);
  uint32_t      lastPlayableMs[2] = { 0, 0 };
  bool          everPlayed[2]     = { false, false };
  // A qué player le toca cada nota: alterna solo entre notas reales (freq>0),
  // los silencios no consumen turno ni cambian a quién le toca la siguiente.
  int realNoteIdx = 0;

  while (*s && noteCount < TH_MAX_NOTES) {
    while (*s == ' ' || *s == ',') s++;
    if (!*s) break;

    // Duración
    int dur = 0;
    while (*s >= '0' && *s <= '9') dur = dur * 10 + (*s++ - '0');
    if (!dur) dur = defDur;

    // Nota
    char ch = 0; bool sharp = false, pause = false;
    if (*s == 'p' || *s == 'P') { pause = true; s++; }
    else { ch = *s++; if (*s == '#') { sharp = true; s++; } }

    // Puntillo: algunos generadores de RTTTL lo ponen antes de la octava
    // (ej. "g#.4") en vez de después (ej. "g#4.", la forma más común). Si no
    // se chequea acá también, la octava queda sin consumir y su dígito se
    // "filtra" como duración de la nota siguiente, descuadrando el resto del
    // parseo — por eso se chequea en las 2 posiciones posibles.
    bool dot = false;
    if (*s == '.') { dot = true; s++; }

    // Octava
    int oct = defOct;
    if (*s >= '0' && *s <= '9') oct = *s++ - '0';

    // Puntillo (forma más común: después de la octava)
    if (*s == '.') { dot = true; s++; }

    float noteMsF = msWhole / dur;
    if (dot) noteMsF *= 1.5f;

    // Tamaño en LEDs: corchea = 4, negra = 8, blanca = 16 ...
    int ledSize = (TH_LEDS_PER_EIGHTH * 8) / dur;
    if (dot) ledSize = ledSize * 3 / 2;
    if (ledSize < 1) ledSize = 1;

    uint16_t freq     = pause ? 0 : calcFreq(ch, sharp, oct);
    bool     playable = (freq > 0);
    // Todo bloque (jugable, filtrado o silencio) necesita una dirección real
    // para viajar; los silencios piden prestado el turno vigente sin
    // consumirlo, así que no corren la alternancia para la siguiente nota real.
    int8_t dir = (realNoteIdx % 2 == 0) ? -1 : +1;
    if (playable) {
      realNoteIdx++;
      int p = (dir == +1) ? 0 : 1;
      if (everPlayed[p] && (songMs - lastPlayableMs[p]) < minGapMs) {
        playable = false;  // muy seguida de la anterior jugable de este player: se filtra del gameplay (pero suena igual)
      } else {
        lastPlayableMs[p] = songMs;
        everPlayed[p]     = true;
      }
    }

    notes[noteCount].freq     = freq;
    notes[noteCount].size     = ledSize;
    notes[noteCount].spawnMs  = songMs;
    notes[noteCount].durMs    = (uint32_t)noteMsF;
    notes[noteCount].playable = playable;
    notes[noteCount].dir      = dir;
    noteCount++;
    songMs += (uint32_t)noteMsF;
  }
}

// ── Inicialización ────────────────────────────────────────────────────
void TiraHero::begin() {
  for (int i = 0; i < TH_MAX_BLOCKS; i++) blocks[i].active = false;
  for (int i = 0; i < TH_MAX_SPARKS;  i++) sparks[i].flags = 0;
  songIdx = 0;
  level   = 0;
  parseRTTTL(SONGS[songIdx]);
  nextNote    = 0;
  songStartMs = millis();
  lastUpdate  = millis();
  inGap       = false;
  gapUntil    = 0;
  buzzerOffAt    = 0;
  for (int p = 0; p < 2; p++) {
    goodHold[p]       = false;
    activeHitBlock[p] = -1;
    penaltyCount[p]   = 0;
    playerOut[p]      = false;
    heartSide[p]       = 0;   // arranca en blanco (centro, soltado)
    heartLoopNextMs[p] = 0;
    heartSoundState[p] = 0;
    noteInWindow[p]    = -1;
    lifeBubbleStart[p] = 0;
  }
  gameOver = false;
  endMs    = 0;
  clearLeds();
  showLeds();
}

int TiraHero::findFreeBlock() {
  for (int i = 0; i < TH_MAX_BLOCKS; i++)
    if (!blocks[i].active) return i;
  return -1;
}

// ── Spawn: alterna entre players solo con las notas reales de la canción —
// los silencios no consumen turno (ver dir en parseRTTTL) ────────────────
void TiraHero::spawnNote(int ni) {
  TH_Note& n   = notes[ni];
  int center = numLeds / 2;
  int dir    = n.dir;                     // -1 → P2 (desde extremo derecho), +1 → P1 (desde extremo izquierdo)

  // Dispara la ola del indicador de vidas en el extremo de ese player (los
  // silencios no cuentan, no representan un bloque real saliendo)
  if (n.freq > 0) {
    int p = (dir == +1) ? 0 : 1;
    lifeBubbleStart[p] = millis();
  }

  // Color al azar, cian o magenta (50/50) — ya no representa las vidas del
  // player. Si coincide con el color vigente del player (heartSide, según su
  // tiltX) en el momento de presionar, es otra condición para que la nota
  // cuente como correcta (ver onInput).
  int8_t colorSide = (random(0, 2) == 0) ? -1 : +1;
  CRGB   col       = (n.freq == 0) ? CRGB::Black : (colorSide < 0 ? CRGB::Magenta : CRGB::Cyan);

  int sl = findFreeBlock();
  if (sl < 0) return;
  TH_Block& b = blocks[sl];
  b.dir        = dir;
  b.size       = n.size;
  b.color      = col;
  b.freq       = n.freq;
  b.durMs      = n.durMs;
  b.active     = true;
  b.fired      = false;
  b.playable   = n.playable;
  b.colorSide  = colorSide;
  // Semicorcheas y más largas, y solo si el filtro de dificultad no la sacó
  // del gameplay — pero suena igual (ver fired más abajo, no depende de esto).
  b.visible  = (n.size >= 2) && n.playable;
  b.missed   = false;
  b.hit      = false;

  if (dir == +1)
    b.leftEdge = -(float)(n.size - 1);  // P1: leading edge entra desde LED 0 (extremo izquierdo)
  else
    b.leftEdge = (float)numLeds;        // P2: leading edge entra desde LED 143 (extremo derecho)
}

static void killPlayerSparks(TH_Spark* sparks, int p) {
  for (int i = 0; i < TH_MAX_SPARKS; i++)
    if ((sparks[i].flags & 1) && sparks[i].player == (uint8_t)p) sparks[i].flags &= ~1u;
}

void TiraHero::addPenalty(int p) {
  if (playerOut[p]) return;
  penaltyCount[p]++;
  sendJoystickSoundToPlayer(p + 1, SND_ERROR);
  if (penaltyCount[p] >= 4) {
    playerOut[p] = true;
    killPlayerSparks(sparks, p);
    if (playerOut[0] && playerOut[1]) {
      gameOver = true;
      endMs    = millis() + 2000;
    }
  }
}

// ── Update ────────────────────────────────────────────────────────────
void TiraHero::update() {
  // Corta el tono actual manualmente en vez de usar tone(pin,freq,dur), y con
  // rtttl::noTone (no el global) para no pelearse con el canal LEDC que ya
  // reclamó la librería RTTTL — ver NonBlockingRtttl.h.
  unsigned long buzzerNow = millis();
  if (buzzerOffAt && buzzerNow >= buzzerOffAt) { rtttl::noTone(BUZZER_PIN); buzzerOffAt = 0; }

  if (gameOver) {
    if (millis() >= endMs) begin();
    else renderFrame();
    return;
  }

  unsigned long now = millis();
  if (now - lastUpdate < TH_UPDATE_MS) return;

  float dt   = (float)(now - lastUpdate);
  if (dt > 50.0f) dt = 50.0f;  // cap: evita saltos enormes si el loop se bloqueó
  lastUpdate = now;
  float move = speed * dt;

  // Spawear notas según timeline
  unsigned long elapsed = now - songStartMs;
  while (nextNote < noteCount && notes[nextNote].spawnMs <= elapsed)
    spawnNote(nextNote++);

  // Mover bloques y disparar sonido
  for (int i = 0; i < TH_MAX_BLOCKS; i++) {
    TH_Block& b = blocks[i];
    if (!b.active) continue;

    b.leftEdge += (float)b.dir * move;

    if (!b.fired) {
      bool hit = (b.dir == +1)
        ? (b.leftEdge + b.size - 1 >= (float)(numLeds / 2 - TH_BASE_OFFSET))  // P1 base en LED 71
        : (b.leftEdge <= (float)(numLeds / 2 + TH_BASE_OFFSET));               // P2 base en LED 73
      if (hit) {
        b.fired = true;
        // La nota siempre suena al llegar: el jugador tiene hasta offset LEDs para presionar
        if (b.freq > 0) {
          rtttl::tone(BUZZER_PIN, b.freq);
          buzzerOffAt = now + b.durMs;
        }
      }
    }

    // Detectar miss: leading edge pasó base+offset sin que el player presionara
    // (fuera del if (!b.fired) para evaluarse en todos los frames post-fire)
    if (b.fired && b.visible && !b.missed && b.freq > 0) {
      int p = (b.dir == +1) ? 0 : 1;   // dir+1=P1=p0, dir-1=P2=p1
      if (!b.hit) {
        float leadEdge = (b.dir == +1) ? (b.leftEdge + b.size - 1) : b.leftEdge;
        float baseF    = (b.dir == +1) ? (float)(numLeds / 2 - TH_BASE_OFFSET) : (float)(numLeds / 2 + TH_BASE_OFFSET);
        float pastBase = (b.dir == +1) ? (leadEdge - baseF) : (baseF - leadEdge);
        if (pastBase > (float)TH_HIT_OFFSET) {
          b.missed = true;
          addPenalty(p);
        }
      }
    }

    // Desactivar al pasar la base o al salir de la tira. El margen tiene que
    // ser mayor que TH_EXIT_WINDOW: si no, un bloque sostenido correctamente
    // se desactivaría (limpiando goodHold sin penalizar, pero también sin
    // confirmarlo del todo) antes de que el chequeo de salida en update()
    // ("Sostenido largo") llegue a evaluarlo.
    bool pastBase = (b.dir == +1)
      ? (b.leftEdge > (float)(numLeds / 2 - TH_BASE_OFFSET) + (float)TH_EXIT_WINDOW + (float)TH_HIT_OFFSET)
      : (b.leftEdge + b.size - 1 < (float)(numLeds / 2 + TH_BASE_OFFSET) - (float)TH_EXIT_WINDOW - (float)TH_HIT_OFFSET);
    if (pastBase || b.leftEdge + b.size <= 0.0f || b.leftEdge >= (float)numLeds)
      b.active = false;
  }

  // Nota en ventana ancha: la misma noción que usan las chispas, el fondo de
  // pista, el sonido del control y el pintado a 100% del bloque para saber
  // "¿hay un bloque pasando ahora por acá, y de qué color?". Tiene que cubrir
  // TODO el tiempo que el bloque está pasando, no un ancho fijo: arranca un
  // poco antes de que el leading edge llegue (mismo anticipo que la entrada
  // real) y dura hasta un poco después de que el trailing edge termine de
  // cruzar la base (mismo margen que la ventana de salida real) — así una
  // nota larga se seguía viendo/sonando como "correcta" durante todo su
  // sostenido, en vez de volver a transparente/neutro a mitad de camino antes
  // de terminar de pasar. Se guarda en noteInWindow[] para no recalcularla 3 veces.
  for (int p = 0; p < 2; p++) {
    int   dir   = (p == 0) ? +1 : -1;
    float baseF = (p == 0) ? (float)(numLeds / 2 - TH_BASE_OFFSET)
                           : (float)(numLeds / 2 + TH_BASE_OFFSET);
    noteInWindow[p] = -1;
    for (int i = 0; i < TH_MAX_BLOCKS; i++) {
      TH_Block& b = blocks[i];
      if (!b.active || b.dir != dir || !b.fired || b.freq == 0 || !b.visible) continue;
      float leadEdge  = (dir == +1) ? (b.leftEdge + b.size - 1) : b.leftEdge;
      float trailEdge = (dir == +1) ? b.leftEdge : (b.leftEdge + b.size - 1);
      float pastLead  = (dir == +1) ? (leadEdge - baseF)  : (baseF - leadEdge);
      float pastTrail = (dir == +1) ? (trailEdge - baseF) : (baseF - trailEdge);
      if (pastLead > -(float)TH_HIT_OFFSET && pastTrail < (float)TH_EXIT_WINDOW) {
        noteInWindow[p] = i;
        break;
      }
    }
  }

  // Sonido del control: en reposo (sin bloque cerca) loopea el sonido "sucio"
  // de base; mientras pasa un bloque, se reemplaza por el agudo titilando (si
  // el color coincide, feedback de bien) o el grave plano (si no coincide,
  // feedback de mal) — y vuelve solo al loop de base en cuanto el bloque sale
  // de la ventana. Cambia al toque apenas cambia el estado, sin esperar el
  // reenvío, para que se sienta inmediato.
  for (int p = 0; p < 2; p++) {
    if (heartSide[p] == 0) { heartSoundState[p] = 0; continue; }
    uint8_t     desired;
    const char* snd;
    if (noteInWindow[p] >= 0 && blocks[noteInWindow[p]].colorSide == heartSide[p]) {
      desired = 2; snd = SND_HEART_GOOD;
    } else if (noteInWindow[p] >= 0) {
      desired = 3; snd = SND_HEART_BAD;
    } else {
      desired = 1; snd = SND_HEART_LOOP;
    }
    if (desired != heartSoundState[p] || now >= heartLoopNextMs[p]) {
      sendJoystickSoundToPlayer(p + 1, snd);
      heartSoundState[p] = desired;
      heartLoopNextMs[p] = now + TH_HEART_LOOP_MS;
    }
  }

  // Sostenido largo: un bloque de TH_SUSTAIN_MIN_SIZE LEDs o menos ya quedó
  // confirmado con la entrada (tryHit) — acá no hay nada que vigilar, solo
  // limpiar goodHold si el bloque desaparece. Uno de más LEDs exige el
  // chequeo de salida (ver también releaseHold): si el control nunca vuelve
  // a idle antes de que el trailing edge se pase TH_EXIT_WINDOW LEDs de la
  // base, se invalida y penaliza ahí mismo, sin esperar a que suelte — si
  // llega a soltar a tiempo, releaseHold() ya limpió goodHold antes de que
  // esto corra, así que acá nunca lo alcanza y el acierto queda en pie.
  for (int p = 0; p < 2; p++) {
    if (!goodHold[p] || activeHitBlock[p] < 0 || activeHitBlock[p] >= TH_MAX_BLOCKS) continue;
    TH_Block& b = blocks[activeHitBlock[p]];
    if (!b.active) { goodHold[p] = false; activeHitBlock[p] = -1; continue; }
    if (b.size <= TH_SUSTAIN_MIN_SIZE) continue;

    float baseF     = (b.dir == +1) ? (float)(numLeds / 2 - TH_BASE_OFFSET)
                                    : (float)(numLeds / 2 + TH_BASE_OFFSET);
    float trailEdge = (b.dir == +1) ? b.leftEdge : (b.leftEdge + b.size - 1);
    float pastTrail = (b.dir == +1) ? (trailEdge - baseF) : (baseF - trailEdge);
    if (pastTrail > (float)TH_EXIT_WINDOW) {
      goodHold[p]       = false;
      activeHitBlock[p] = -1;
      b.hit             = false;  // la entrada fue válida pero nunca soltó a tiempo: no cuenta
      b.missed          = true;   // evita que la detección genérica de "nunca presionada" la penalice una segunda vez
      killPlayerSparks(sparks, p);
      addPenalty(p);
    }
  }

  // Fin de canción: cura vidas una vez y arranca 2s de silencio antes de la siguiente.
  if (!inGap && nextNote >= noteCount) {
    bool any = false;
    for (int i = 0; i < TH_MAX_BLOCKS; i++)
      if (blocks[i].active) { any = true; break; }
    if (!any) {
      // Curar una vida a quien perdió alguna; revivir al eliminado con 1 vida
      // (queda a un error de perder de nuevo: sus notas vuelven a aparecer rojas)
      for (int p = 0; p < 2; p++) {
        if (playerOut[p]) {
          playerOut[p]    = false;
          penaltyCount[p] = 3;
        } else if (penaltyCount[p] > 0) {
          penaltyCount[p]--;
        }
      }
      inGap    = true;
      gapUntil = now + TH_SONG_GAP_MS;
    }
  }

  // Terminado el silencio: levanta el siguiente nivel de la lista de canciones.
  if (inGap && now >= gapUntil) {
    inGap       = false;
    songIdx     = (songIdx + 1) % SONG_COUNT;
    level++;  // sube el nivel de dificultad aunque songIdx vuelva a 0 (no cicla)
    parseRTTTL(SONGS[songIdx]);
    nextNote    = 0;
    songStartMs = millis();
  }

  // Chispas: mientras el control sostiene un color (no está centrado/blanco)
  // tira chispas de ese color en su base todo el tiempo — si noteInWindow[]
  // (ya calculado arriba) dice que hay una nota ahí y coincide siguen
  // saliendo de ese mismo color, pero si no coincide salen rojas (avisando
  // que así no cuenta). En blanco (heartSide==0) no sale ninguna chispa.
  for (int p = 0; p < 2; p++) {
    if (heartSide[p] == 0) continue;
    int   dir   = (p == 0) ? +1 : -1;
    float baseF = (p == 0) ? (float)(numLeds / 2 - TH_BASE_OFFSET)
                           : (float)(numLeds / 2 + TH_BASE_OFFSET);

    CRGB col = (heartSide[p] < 0) ? CRGB::Magenta : CRGB::Cyan;
    if (noteInWindow[p] >= 0 && blocks[noteInWindow[p]].colorSide != heartSide[p]) col = CRGB::Red;

    for (int i = 0; i < TH_MAX_SPARKS; i++) {
      if (!(sparks[i].flags & 1)) {
        float   vel  = speed * (1.5f + (float)random(0, 36) / 10.0f);
        uint8_t dist = (uint8_t)(4 + random(0, TH_BASE_OFFSET - 3));
        sparks[i] = { baseF, vel, col, dist, (int8_t)dir, (uint8_t)p, 1u };
        break;
      }
    }
  }

  float center = (float)(numLeds / 2);
  for (int i = 0; i < TH_MAX_SPARKS; i++) {
    TH_Spark& s = sparks[i];
    if (!(s.flags & 1)) continue;
    s.pos += (float)s.dir * s.vel * dt;
    float startPos = (s.player == 0) ? (float)(numLeds / 2 - TH_BASE_OFFSET)
                                     : (float)(numLeds / 2 + TH_BASE_OFFSET);
    float traveled = (s.dir == +1) ? (s.pos - startPos) : (startPos - s.pos);
    if (traveled >= (float)s.maxDist ||
        (s.dir == +1 && s.pos >= center) ||
        (s.dir == -1 && s.pos <= center))
      s.flags &= ~1u;
  }

  renderFrame();
}

// ── Render ────────────────────────────────────────────────────────────
void TiraHero::renderFrame() {
  if (gameOver) {
    fill_solid(leds, numLeds, CRGB::Red);
    showLeds();
    return;
  }
  clearLeds();

  // Player eliminado: fondo rojo desde el extremo hasta su base (no hasta el centro),
  // debajo de las notas, que van a seguir pasando "apagadas" por encima
  for (int p = 0; p < 2; p++) {
    if (!playerOut[p]) continue;
    if (p == 0) for (int j = 0; j <= numLeds / 2 - TH_BASE_OFFSET; j++)         setLed(j, CRGB::Red);
    else        for (int j = numLeds / 2 + TH_BASE_OFFSET; j < numLeds; j++)    setLed(j, CRGB::Red);
  }

  // Fondo de pista: pinta toda la mitad de ese player (desde su extremo hasta
  // su base) al 6% de opacidad, de fondo, por debajo de todo. Si ya tiene un
  // tap de entrada confirmado y su bloque sigue activo (goodHold), queda del
  // color de ese bloque sin importar si el control está sosteniendo o volvió
  // a idle — más benévolo, se mantiene "prendido" hasta el chequeo de salida,
  // en vez de apagarse apenas suelta. Si no hay un acierto confirmado pero
  // está sosteniendo un color con un bloque en la ventana (noteInWindow[],
  // calculado en update), es la vista previa en vivo: su color si coincide o
  // rojo si no (feedback de mal).
  for (int p = 0; p < 2; p++) {
    if (playerOut[p]) continue;
    int  bgBlock    = -1;
    bool bgMismatch = false;
    if (goodHold[p] && activeHitBlock[p] >= 0 && blocks[activeHitBlock[p]].active) {
      bgBlock = activeHitBlock[p];
    } else if (heartSide[p] != 0 && noteInWindow[p] >= 0) {
      bgBlock    = noteInWindow[p];
      bgMismatch = (blocks[bgBlock].colorSide != heartSide[p]);
    }
    if (bgBlock < 0) continue;
    CRGB bg = bgMismatch ? CRGB::Red : blocks[bgBlock].color;
    bg.nscale8(15);  // ~6%
    if (p == 0) for (int j = 0; j <= numLeds / 2 - TH_BASE_OFFSET; j++)      setLed(j, bg);
    else        for (int j = numLeds / 2 + TH_BASE_OFFSET; j < numLeds; j++) setLed(j, bg);
  }

  // Bloques (silencios no se pintan)
  for (int i = 0; i < TH_MAX_BLOCKS; i++) {
    TH_Block& b = blocks[i];
    if (!b.active || b.freq == 0 || !b.visible) continue;
    int left     = (int)b.leftEdge;
    int right    = left + b.size - 1;
    int leadEdge = (b.dir == +1) ? right : left;
    int center   = numLeds / 2;
    // Clipear cada bloque a su mitad del strip
    int p1base = numLeds / 2 - TH_BASE_OFFSET;  // LED 57
    int p2base = numLeds / 2 + TH_BASE_OFFSET;  // LED 87
    int clipL = (b.dir == +1) ? max(left, 0)           : max(left, p2base + 1);
    int clipR = (b.dir == +1) ? min(right, p1base - 1) : min(right, numLeds - 1);

    int bp = (b.dir == +1) ? 0 : 1;
    if (playerOut[bp]) {
      // Player eliminado: la nota sigue su recorrido pero apagada (negra) sobre el fondo rojo
      for (int j = clipL; j <= clipR; j++) setLed(j, CRGB::Black);
      continue;
    }

    // Feedback de tap and hold correcto: mientras este bloque es el que está
    // en la ventana ancha de su player (noteInWindow) y el control sostiene
    // el mismo color, se pinta entero a 100% de opacidad con su propio color
    // (nunca verde); si no, sigue el dibujo normal (lead edge a full, resto
    // al 6%), o rojo entero si quedó sin presionar (missed).
    bool isGoodHit = heartSide[bp] != 0 && noteInWindow[bp] == i && b.colorSide == heartSide[bp];
    if (isGoodHit) {
      for (int j = clipL; j <= clipR; j++) setLed(j, b.color);
    } else {
      CRGB baseColor = b.missed ? CRGB::Red : b.color;
      for (int j = clipL; j <= clipR; j++) {
        if (j == leadEdge) {
          setLed(j, baseColor);
        } else {
          CRGB dim = baseColor;
          dim.nscale8(15);   // ~6%
          setLed(j, dim);
        }
      }
    }
  }

  for (int i = 0; i < TH_MAX_SPARKS; i++) {
    TH_Spark& s = sparks[i];
    if (!(s.flags & 1)) continue;
    int pos = (int)s.pos;
    if (pos < 0 || pos >= numLeds) continue;
    float startPos = (s.player == 0) ? (float)(numLeds / 2 - TH_BASE_OFFSET)
                                     : (float)(numLeds / 2 + TH_BASE_OFFSET);
    float traveled = (s.dir == +1) ? (s.pos - startPos) : (startPos - s.pos);
    float ratio    = 1.0f - traveled / (float)s.maxDist;
    uint8_t bright = (uint8_t)(255.0f * (ratio < 0.0f ? 0.0f : ratio));
    CRGB col = s.col;
    col.nscale8(bright);
    setLed(pos, col);
  }

  // Bases siempre encima de los bloques: mientras el control sostiene
  // magenta o cian se pinta sólido de ese color, sin titilar. Centrado
  // (blanco/soltado) sigue de metrónomo visual, titilando con cada negra
  // entre blanco al 100% y blanco al 20% (TH_TEMPO_DIM).
  auto getBaseColor = [&](int p) -> CRGB {
    if (heartSide[p] != 0) return (heartSide[p] < 0) ? CRGB::Magenta : CRGB::Cyan;
    CRGB dimColor = CRGB::White;
    dimColor.nscale8(TH_TEMPO_DIM);
    if (inGap) return dimColor;  // no hay canción sonando ahora
    float timeSinceBeat = fmodf((float)(millis() - songStartMs), quarterMs);
    return lerpColor(CRGB::White, dimColor, timeSinceBeat / (float)TH_TEMPO_FLASH_MS);
  };
  if (!playerOut[0]) setLed(numLeds / 2 - TH_BASE_OFFSET, getBaseColor(0));
  if (!playerOut[1]) setLed(numLeds / 2 + TH_BASE_OFFSET, getBaseColor(1));

  // Indicador de vidas: TH_LIFE_LEDS LEDs sólidos en el extremo de cada
  // player (de donde salen sus bloques), ver lifeColor(). Cada vez que sale
  // un bloque nuevo de ese extremo (lifeBubbleStart, ver spawnNote), una ola
  // los enciende al 100% en secuencia desde el más cercano al extremo y se
  // apagan de nuevo a su brillo de reposo. Se dibuja al final para quedar
  // siempre por encima de bloques, chispas y bases.
  for (int p = 0; p < 2; p++) {
    if (playerOut[p]) continue;
    CRGB col = lifeColor(penaltyCount[p]);
    unsigned long now = millis();
    for (int i = 0; i < TH_LIFE_LEDS; i++) {
      long since = (long)(now - lifeBubbleStart[p]) - (long)i * TH_LIFE_BUBBLE_STEP_MS;
      uint8_t bri = TH_LIFE_REST_BRI;
      if (since >= 0 && since < TH_LIFE_BUBBLE_DUR_MS) {
        float t = (float)since / (float)TH_LIFE_BUBBLE_DUR_MS;
        bri = (uint8_t)(255.0f + ((float)TH_LIFE_REST_BRI - 255.0f) * t);
      }
      CRGB led = col;
      led.nscale8(bri);
      int idx = (p == 0) ? i : (numLeds - 1 - i);
      setLed(idx, led);
    }
  }

  showLeds();
}

// ── Input ─────────────────────────────────────────────────────────────
// El click físico del botón está anulado — ver TH_TAP_THRESHOLD en onAnalog(),
// que es quien dispara tryHit()/releaseHold() según el tiltX. El acierto se
// confirma en la ENTRADA (acá, al tapear): si el bloque mide
// TH_SUSTAIN_MIN_SIZE LEDs o menos, con eso alcanza y queda bien sin importar
// qué pase después. Si mide más, la entrada deja el acierto solo provisorio:
// hace falta además un chequeo de SALIDA (ver releaseHold y el bloque
// "Sostenido largo" en update()) para confirmarlo del todo.
void TiraHero::tryHit(int p) {
  if (playerOut[p] || gameOver) return;
  int   dir  = (p == 0) ? +1 : -1;
  float base = (p == 0) ? (float)(numLeds / 2 - TH_BASE_OFFSET) : (float)(numLeds / 2 + TH_BASE_OFFSET);

  // Buscar nota cuyo leading edge esté dentro de la ventana de entrada
  // (TH_ENTRY_EARLY LEDs antes de la base, TH_ENTRY_LATE después) y cuyo
  // color coincida con el del player en este mismo instante — si no
  // coincide, no cuenta como correcta aunque el timing sea perfecto, y la
  // nota sigue su curso hacia el miss. Las que el filtro de dificultad sacó
  // del gameplay se ignoran: suenan solas, no se pueden presionar.
  for (int i = 0; i < TH_MAX_BLOCKS; i++) {
    TH_Block& b = blocks[i];
    if (!b.active || b.dir != dir || !b.playable || b.colorSide != heartSide[p]) continue;
    float leadEdge = (dir == +1) ? (b.leftEdge + b.size - 1) : b.leftEdge;
    float pastBase = (dir == +1) ? (leadEdge - base) : (base - leadEdge);
    if (pastBase >= -(float)TH_ENTRY_EARLY && pastBase <= (float)TH_ENTRY_LATE) {
      killPlayerSparks(sparks, p);
      goodHold[p]       = true;
      activeHitBlock[p] = i;
      b.hit             = true;  // confirmado si mide <= TH_SUSTAIN_MIN_SIZE; si no, provisorio hasta el chequeo de salida
      return;
    }
  }
  // No había nota correcta dentro de la ventana de entrada
  killPlayerSparks(sparks, p);
  goodHold[p]       = false;
  activeHitBlock[p] = -1;
}

// Soltar (volver a idle, o cambiar directo al otro lado) mientras se sostenía
// una nota correctamente entrada. Si el bloque mide TH_SUSTAIN_MIN_SIZE LEDs
// o menos, la entrada ya alcanzaba — no hay nada más que chequear acá. Si
// mide más, hace falta además haber soltado dentro de TH_EXIT_WINDOW LEDs
// antes o después de que el bloque termine de pasar la base (su trailing
// edge cruzándola); soltar mucho antes o mucho después invalida el acierto y
// penaliza (el caso de "mucho después sin soltar nunca" ya lo atrapa antes el
// bloque "Sostenido largo" en update(), que limpia goodHold apenas se pasa de
// la ventana — por eso acá nunca llega a verse ese caso).
void TiraHero::releaseHold(int p) {
  if (playerOut[p] || gameOver) return;
  if (!goodHold[p] || activeHitBlock[p] < 0) return;

  TH_Block& b = blocks[activeHitBlock[p]];
  if (b.size > TH_SUSTAIN_MIN_SIZE && b.active) {
    float baseF     = (p == 0) ? (float)(numLeds / 2 - TH_BASE_OFFSET) : (float)(numLeds / 2 + TH_BASE_OFFSET);
    float trailEdge = (b.dir == +1) ? b.leftEdge : (b.leftEdge + b.size - 1);
    float pastTrail = (b.dir == +1) ? (trailEdge - baseF) : (baseF - trailEdge);
    if (fabsf(pastTrail) > (float)TH_EXIT_WINDOW) {
      b.hit    = false;
      b.missed = true;  // evita que la detección genérica de "nunca presionada" la penalice una segunda vez
      addPenalty(p);
    }
  }
  goodHold[p]       = false;
  activeHitBlock[p] = -1;
}

// Reemplaza el click del botón por un "tap and hold" del tiltX: por debajo de
// -TH_TAP_THRESHOLD queda sosteniendo magenta, por encima de TH_TAP_THRESHOLD
// cian, y en el centro (entre esos 2 valores) blanco = soltado — exactamente
// como soltar el botón. El sonido de ambiente (loop de base, agudo titilando
// o grave plano) lo resuelve update() cada frame; acá se arranca el loop de
// base al tocar un lado (para que suene de inmediato) y se chequea la entrada
// del tap contra la ventana de offset (ver tryHit).
void TiraHero::onAnalog(int player, int16_t tiltX, int16_t /*tiltY*/, int16_t /*tiltZ*/) {
  if (player < 1 || player > 2) return;
  int p = player - 1;

  int8_t newSide;
  if      (tiltX < -TH_TAP_THRESHOLD) newSide = -1;
  else if (tiltX >  TH_TAP_THRESHOLD) newSide = +1;
  else                                 newSide = 0;

  if (newSide == heartSide[p]) return;

  if (heartSide[p] != 0) releaseHold(p);  // soltaba el lado anterior
  heartSide[p] = newSide;
  if (newSide != 0) {
    sendJoystickSoundToPlayer(player, SND_HEART_LOOP);
    heartSoundState[p] = 1;
    heartLoopNextMs[p] = millis() + TH_HEART_LOOP_MS;
    tryHit(p);
  }
}
