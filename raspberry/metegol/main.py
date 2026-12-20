import time
import random
from machine import Pin

from leds import Leds
from buzzer import Buzzer
from light_signals import LightSignals

# ── Hardware del mueble ───────────────────────────────────────────────
# Tira propia de Metegol: 2 metros / 288 LEDs (el doble de densidad que la
# tira de 144 de raspberry/tira). Todas las distancias de la cancha
# (arquero, recorrido de patada, slots del marcador) y la velocidad de la
# pelota están escaladas x2 respecto del puerto ESP32/144 LEDs para que la
# proporción de la cancha y las velocidades reales (en el mismo largo físico
# de 2m) se mantengan iguales.
NUM_LEDS = 288

PLAYER_WIDTH_LEDS = 2  # cada jugador ocupa 2 LEDs consecutivos (la pelota sigue en 1)


BTN_PINS = [
    [12, 9],   # equipo 0 (jugador 1 del mueble): boton0=GPIO12, boton1=GPIO9
    [19, 22],  # equipo 1 (jugador 2 del mueble): boton0=GPIO19, boton1=GPIO22
]

# Buzzers: mismo pin por jugador que raspberry/tira/audioSource.py. GPIO0 y
# GPIO1 comparten el mismo slice de PWM del RP2040 (slice = gpio // 2), asi
# que la frecuencia es una propiedad de todo el slice, no de cada pin: no
# pueden sonar 2 tonos con frecuencias distintas al mismo tiempo en estos 2
# pines. Por eso la intro usa 1 sola melodia (en los 2 buzzers a la vez) en
# vez de 2 melodias independientes.
BUZZER_PINS = [0, 1]

# ── Constantes de juego (portadas de app/main/Metegol.h) ─────────────────
MG_TEAM_SIZE = 6
MG_MAX_PLAYERS = MG_TEAM_SIZE * 2

MG_GK_OFFSET = 10   # x2 (era 5 para 144 LEDs)
MG_BACK_LEDS = 10   # x2 (era 5)

MG_BACKSWING_MS = 150
MG_KICK_MS = 200
MG_RETURN_MS = 300  # x2 (era 150): la vuelta a home dura el doble

MG_UPDATE_MS = 16
MG_IDLE_BRIGHTNESS = 13    # ~5% de 255: reposo y amague
MG_RETURN_BRIGHTNESS = 6   # ~2% de 255: aun mas tenue durante la vuelta

# Velocidades en LEDs/tick: x2 (igual que las distancias) para recorrer la
# misma distancia física en el mismo tiempo con el doble de LEDs.
MG_BALL_KICK_SPEED = 4.0
MG_BALL_KICK_SPEED_MIN = 1.2
MG_BALL_DECEL = 0.9767   # fricción por tick: no depende de la resolución, no se escala
MG_BALL_MIN_VEL = 0.04

MG_GOAL_GROW_MS = 1200
MG_GOAL_RESTART_DELAY_MS = 1000

# Chispas blancas del festejo de gol: salen del arco donde entro la pelota
# hacia el centro, encima de todo lo demas (el crecimiento del color y el
# fade de los jugadores del equipo que lo recibio).
MG_GOAL_SPARK_COLOR = (255, 255, 255)
MG_GOAL_SPARK_COUNT = 6
MG_GOAL_SPARK_SPEED_MIN = 2.0
MG_GOAL_SPARK_SPEED_MAX = 5.0
MG_GOAL_SPARK_DECEL = 0.92
MG_GOAL_SPARK_MIN_VEL = 0.1
MG_GOAL_SPARK_FADE_MS = 250

MG_SCORE_TO_WIN = 5
MG_SCORE_SLOT_WIDTH = 20  # x2 de nuevo (era 10) - la separacion queda igual
MG_SCORE_SLOT_GAP = 6
MG_SCOREBOARD_MS = 3000      # x2 (era 1500)
MG_GAMEOVER_SCORE_MS = 4000  # x2 (era 2000)
MG_SCORE_BLINK_MS = 200  # medio periodo del titileo del ultimo gol anotado

# Sonido cortito que acompaña cada titileo del ultimo gol anotado: barrido
# descendente, empieza grave y baja de tono todavia mas mientras suena.
MG_SCORE_BLINK_TONE_FREQ_START = 150
MG_SCORE_BLINK_TONE_FREQ_END = 50
MG_SCORE_BLINK_TONE_VOL = 0.6
MG_SCORE_BLINK_TONE_MS = 40

# Wave final de game over: recorre toda la tira en MG_GAMEOVER_WAVE_MS y
# vuelve a arrancar del principio (loop infinito) hasta que se aprieta un
# boton (recien habilitado despues del primer ciclo).
MG_GAMEOVER_WAVE_WIDTH = 50   # ancho de la wave, en LEDs
MG_GAMEOVER_WAVE_MS = 3000    # tiempo en recorrer toda la tira una vez
MG_GAMEOVER_WAVE_BASE = 8     # nivel "casi apagado" fuera de la wave (~3% de 255)

# Intro de arranque de partido (solo corre en begin(), marcador 0-0): cada
# jugador sale caminando desde el centro hasta su lugar; salen de a uno cada
# MG_INTRO_STAGGER_MS (sin esperar a que el anterior haya llegado, asi que
# varios caminan superpuestos) y al final la pelota aparece en el centro
# rebotando entre los 2 jugadores mas cercanos hasta que alguno la patea.
MG_INTRO_STAGGER_MS = 200  # cada cuanto sale el siguiente jugador
MG_INTRO_PLAYER_MS = 1400  # duracion de la caminata de cada jugador (> stagger: se superponen)
MG_INTRO_BALL_SPEED = 2.0  # LEDs/tick del rebote de la pelota en el centro

MG_ROLE_GK, MG_ROLE_DEF, MG_ROLE_FWD = 0, 1, 2
MG_STATE_IDLE, MG_STATE_BACKSWING, MG_STATE_KICK, MG_STATE_RETURN = 0, 1, 2, 3
(MG_PHASE_INTRO_PLAYERS, MG_PHASE_INTRO_BALL, MG_PHASE_PLAY, MG_PHASE_GOAL,
 MG_PHASE_SCOREBOARD, MG_PHASE_GAMEOVER_SWEEP, MG_PHASE_RESTART_WAIT) = range(7)

TEAM_COLOR = [(255, 0, 0), (0, 0, 255)]  # equipo 0 = rojo, equipo 1 = azul
EMPTY_SLOT_COLOR = (0, 0, 0)  # apagado (antes gris/blancuzco), tambien usado como "off" del titileo
BG_COLOR = (0, 1, 0)  # verde lo mas apagado posible (no negro puro)
GOALPOST_COLOR = (255, 255, 255)  # blanco 100% opaco: marca los arcos en las 2 puntas

# 5 niveles de golpe (freq_hz, dur_ms), de más fuerte/grave a más débil/agudo
KICK_TONES = [(130, 90), (175, 85), (294, 75), (392, 65), (1047, 55)]
# Melodía de festejo simple (freq_hz, dur_ms) para el gol
GOAL_NOTES = [(523, 120), (659, 120), (784, 120), (1047, 300)]

# Frecuencias (Hz) de la escala en la octava 4, para armar rtttl_to_notes()
_NOTE_FREQS = {
    'c': 261.63, 'c#': 277.18, 'd': 293.66, 'd#': 311.13, 'e': 329.63,
    'f': 349.23, 'f#': 369.99, 'g': 392.00, 'g#': 415.30, 'a': 440.00,
    'a#': 466.16, 'b': 493.88,
}


# Traduce un string RTTTL a una lista de (freq_hz, dur_ms) reproducible con
# Jingle (no hay motor RTTTL en este puerto, asi que se resuelve 1 sola vez
# al arrancar en vez de interpretarlo nota a nota en vivo).
def rtttl_to_notes(rtttl):
    _, defaults, notes_str = rtttl.split(':')
    default_dur, default_oct, bpm = 4, 5, 63
    for part in defaults.split(','):
        k, v = part.split('=')
        if k == 'd':
            default_dur = int(v)
        elif k == 'o':
            default_oct = int(v)
        elif k == 'b':
            bpm = int(v)
    whole_note_ms = 240000.0 / bpm

    notes = []
    for token in notes_str.split(','):
        token = token.strip()
        if not token:
            continue
        i = 0
        dur_digits = ''
        while i < len(token) and token[i].isdigit():
            dur_digits += token[i]
            i += 1
        dur = int(dur_digits) if dur_digits else default_dur

        note = token[i]
        i += 1
        if i < len(token) and token[i] == '#':
            note += '#'
            i += 1

        oct_digits = ''
        while i < len(token) and token[i].isdigit():
            oct_digits += token[i]
            i += 1
        octave = int(oct_digits) if oct_digits else default_oct

        dotted = i < len(token) and token[i] == '.'

        ms = whole_note_ms / dur
        if dotted:
            ms *= 1.5

        if note == 'p':
            freq = 0
        else:
            freq = _NOTE_FREQS[note] * (2 ** (octave - 4))

        notes.append((int(round(freq)), int(round(ms))))
    return notes


# Melodia que suena mientras salen los jugadores en la intro de arranque
# (en los 2 buzzers a la vez: no pueden sonar 2 melodias distintas en
# simultaneo en estos pines, ver comentario de BUZZER_PINS).
INTRO_NOTES = rtttl_to_notes(
    "Dallas:o=5,d=8,b=125,b=125:e,4a.,e,4e6.,a,4c#6,b,c#6,4a,4e,4a,4f#6,4e6,c#6,d6,2e6.")


def clamp(v, lo, hi):
    if v < lo:
        return lo
    if v > hi:
        return hi
    return v


class DebouncedButton:
    """Mismo filtro anti-rebote que raspberry/tira/main.py (bfilter=1):
    exige al menos 2 lecturas en reposo antes de aceptar la próxima
    pulsación. value()==1 es "presionado" (igual que en TiraColors)."""

    def __init__(self, pin_num, min_low_ticks=1):
        self.pin = Pin(pin_num, Pin.IN, Pin.PULL_UP)
        self.was_pressed = False
        self.low_ticks = 0
        self.min_low_ticks = min_low_ticks

    def poll(self):
        v = self.pin.value()
        pressed_edge = False
        if v == 1 and not self.was_pressed:
            if self.low_ticks > self.min_low_ticks:
                pressed_edge = True
                self.was_pressed = True
            self.low_ticks = 0
        elif v == 0 and self.was_pressed:
            self.was_pressed = False
        elif v == 0 and not self.was_pressed:
            self.low_ticks += 1
        return pressed_edge


class Jingle:
    """Secuenciador de notas no bloqueante (festejo de gol, intro de
    arranque), tocado en los 2 buzzers a la vez (no hay motor RTTTL en este
    puerto, a diferencia del ESP32 — las notas ya vienen resueltas a
    (freq_hz, dur_ms), a mano o via rtttl_to_notes())."""

    def __init__(self, buzzers):
        self.buzzers = buzzers
        self.notes = []
        self.idx = 0
        self.next_at = 0

    def play(self, notes, now):
        self.notes = notes
        self.idx = 0
        self._start_note(now)

    def is_playing(self):
        return self.idx < len(self.notes)

    def _start_note(self, now):
        if self.idx >= len(self.notes):
            for b in self.buzzers:
                b.off()
            return
        freq, dur = self.notes[self.idx]
        for b in self.buzzers:
            if freq > 0:
                b.tone(freq, 0.5)
            else:
                b.off()  # freq 0 = pausa/silencio (nota "p" en RTTTL)
        self.next_at = time.ticks_add(now, dur)

    def update(self, now):
        if not self.notes or self.idx >= len(self.notes):
            return
        if time.ticks_diff(now, self.next_at) >= 0:
            self.idx += 1
            self._start_note(now)


class MgPlayer:
    def __init__(self, team, role, direction, home):
        self.team = team
        self.role = role
        self.dir = direction
        self.home = home

        self.state = MG_STATE_IDLE
        self.pos = float(home)
        self.prev_pos = float(home)
        self.phase_start = 0
        self.phase_from = float(home)
        self.phase_to = float(home)
        self.phase_dur = 0
        self.has_hit_ball = False


class GoalSpark:
    def __init__(self, pos, vel):
        self.pos = pos
        self.vel = vel
        self.fading = False
        self.fade_start = 0


class Metegol:
    def __init__(self, leds, buzzers, num_leds):
        self.leds = leds
        self.buzzers = buzzers
        self.jingle = Jingle(buzzers)
        self.num_leds = num_leds

        self.players = []
        self.ball_pos = 0.0
        self.ball_vel = 0.0

        self.phase = MG_PHASE_PLAY
        self.goal_phase_start = 0
        self.scoring_team = 0
        self.goal_was_left = False
        self.goal_max_radius = 0.0
        self.goal_sparks = []

        self.score = [0, 0]
        self.game_over = False
        self.blink_was_on = None  # estado previo del titileo del marcador (None = todavia no arranco)
        self.gameover_first_pass_done = False  # la wave final ya dio una vuelta completa

        self.intro_order = []
        self.intro_start_time = 0
        self.intro_ball_lo = 0.0
        self.intro_ball_hi = 0.0

        self.last_update = 0

        self.begin()

    # Arqueros a MG_GK_OFFSET LEDs de cada punta. Los 10 jugadores de campo se
    # reparten parejos entre los dos arqueros de forma que, desde cada
    # extremo, se vea: arquero, atacante rival, defensor propio, atacante
    # rival, defensor propio, atacante rival — y del otro lado, en espejo,
    # atacante propio, defensor rival, atacante propio, defensor rival,
    # atacante propio.
    #
    # Lados invertidos respecto de la versión ESP32: el equipo 0 (controles
    # GPIO12/9, sin tocar cableado) defiende ahora el arco derecho y ataca
    # hacia la izquierda; el equipo 1 (GPIO19/22) defiende el izquierdo y
    # ataca hacia la derecha.
    def begin(self):
        gk_left = MG_GK_OFFSET
        gk_right = self.num_leds - 1 - MG_GK_OFFSET
        step = (gk_right - gk_left) / float(MG_TEAM_SIZE * 2 - 1)

        field_team = [0, 1, 0, 1, 0, 1, 0, 1, 0, 1]
        field_role = [MG_ROLE_FWD, MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_DEF, MG_ROLE_FWD,
                      MG_ROLE_FWD, MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_DEF, MG_ROLE_FWD]

        self.players = [MgPlayer(1, MG_ROLE_GK, +1, gk_left),
                        MgPlayer(0, MG_ROLE_GK, -1, gk_right)]

        for i in range(1, MG_TEAM_SIZE * 2 - 1):
            led = gk_left + int(round(step * i))
            team = field_team[i - 1]
            direction = -1 if team == 0 else +1
            self.players.append(MgPlayer(team, field_role[i - 1], direction, led))

        self.score = [0, 0]
        self.game_over = False

        # Orden de la intro: primero los 2 arqueros; despues el resto de los
        # jugadores de campo, del mas lejano al mas cercano al centro de la
        # tira (o sea, los delanteros de cada extremo salen antes que los
        # defensores, que son los que terminan mas cerca del centro).
        gk0 = self.players[1]
        gk1 = self.players[0]
        center = self.num_leds / 2.0
        field_players = list(self.players[2:])
        field_players.sort(key=lambda p: abs(p.home - center), reverse=True)

        self.intro_order = [gk0, gk1] + field_players

        now = time.ticks_ms()
        self.intro_start_time = now
        self.phase = MG_PHASE_INTRO_PLAYERS
        self.jingle.play(INTRO_NOTES, now)

        self.ball_pos = self.num_leds / 2.0
        self.ball_vel = 0.0

        self.last_update = now

    # Cualquiera de los 2 botones dispara la patada del grupo que le
    # corresponde: boton 0 = arquero + defensores, boton 1 = los 3
    # delanteros. Los 2 grupos de un mismo equipo se bloquean entre si: si
    # arquero+defensores estan pateando, el boton de delanteros no hace nada
    # hasta que termine toda su animacion completa (amague+patada+vuelta), y
    # viceversa. Fuera de MG_PHASE_PLAY el juego queda congelado, con 2
    # excepciones: en MG_PHASE_INTRO_BALL (pelota rebotando en el centro al
    # arrancar el partido) los botones ya funcionan normal, para que alguien
    # pueda patearla y arrancar a jugar; y en MG_PHASE_GAMEOVER_SWEEP (la
    # wave final), los botones quedan totalmente inactivos durante el primer
    # ciclo de la wave (MG_GAMEOVER_WAVE_MS) y, pasado ese primer ciclo,
    # cualquier boton arranca un partido nuevo.
    def on_input(self, team, button):
        if self.phase == MG_PHASE_GAMEOVER_SWEEP:
            if time.ticks_diff(time.ticks_ms(), self.goal_phase_start) >= MG_GAMEOVER_WAVE_MS:
                self.begin()
            return
        if self.phase != MG_PHASE_PLAY and self.phase != MG_PHASE_INTRO_BALL:
            return
        if self.team_group_busy(team, 1 - button):
            return
        now = time.ticks_ms()
        for p in self.players:
            if p.team != team:
                continue
            matches = (p.role == MG_ROLE_GK or p.role == MG_ROLE_DEF) if button == 0 \
                else (p.role == MG_ROLE_FWD)
            if matches:
                self.trigger_kick(p, now)

    # True si algun jugador del grupo del boton dado (0 = arquero+defensores,
    # 1 = delanteros) de ese equipo todavia no volvio a MG_STATE_IDLE.
    def team_group_busy(self, team, button):
        for p in self.players:
            if p.team != team:
                continue
            matches = (p.role == MG_ROLE_GK or p.role == MG_ROLE_DEF) if button == 0 \
                else (p.role == MG_ROLE_FWD)
            if matches and p.state != MG_STATE_IDLE:
                return True
        return False

    def trigger_kick(self, p, now):
        if p.state != MG_STATE_IDLE:
            return
        p.state = MG_STATE_BACKSWING
        p.phase_start = now
        p.phase_from = float(p.home)
        p.phase_to = float(p.home - p.dir * MG_BACK_LEDS)
        p.phase_dur = MG_BACKSWING_MS
        p.has_hit_ball = False

    # Amague (rapido->lento) -> patada (lento->rapido->lento, 100% opaco) ->
    # vuelta a home (lento->rapido).
    def update_player(self, p, now):
        p.prev_pos = p.pos

        if p.state == MG_STATE_IDLE:
            p.pos = float(p.home)
            return

        t = time.ticks_diff(now, p.phase_start) / float(p.phase_dur)
        t = clamp(t, 0.0, 1.0)

        if p.state == MG_STATE_BACKSWING:
            eased = 1.0 - (1.0 - t) * (1.0 - t)
        elif p.state == MG_STATE_KICK:
            eased = t * t * (3.0 - 2.0 * t)
        else:
            eased = t * t

        p.pos = p.phase_from + (p.phase_to - p.phase_from) * eased
        if t < 1.0:
            return

        if p.state == MG_STATE_BACKSWING:
            p.state = MG_STATE_KICK
            p.phase_start = now
            p.phase_from = p.phase_to
            p.phase_to = float(p.home + p.dir * MG_BACK_LEDS)
            p.phase_dur = MG_KICK_MS
        elif p.state == MG_STATE_KICK:
            p.state = MG_STATE_RETURN
            p.phase_start = now
            p.phase_from = p.phase_to
            p.phase_to = float(p.home)
            p.phase_dur = MG_RETURN_MS
        else:  # vuelta completa
            p.state = MG_STATE_IDLE
            p.pos = float(p.home)

    # Un player solo afecta a la pelota si está en MG_STATE_KICK, todavia no
    # le pego en esta misma animacion y el tramo que recorrio en este frame
    # (ensanchado por PLAYER_WIDTH_LEDS, ya que el player ocupa 2 LEDs) se
    # solapa con el tramo que recorrio la pelota (chequeo por tramos, no por
    # posicion final, para que ninguno de los 2 salte sobre el otro cuando se
    # mueven varios LEDs de golpe en un mismo frame). La fuerza del golpe
    # depende de la distancia al home del player: maxima justo en el home,
    # minima en el limite del recorrido de patada (+-MG_BACK_LEDS). Si la
    # pelota ya iba en la misma direccion, la fuerza se suma (nunca resta).
    # Se usa tanto en el juego normal (update_ball) como en el rebote de la
    # pelota en el centro durante la intro (update_intro_ball). Devuelve True
    # si algun player conecto la patada en este frame.
    def check_kick_collisions(self, now, prev_pos):
        lo_led = int(round(min(prev_pos, self.ball_pos)))
        hi_led = int(round(max(prev_pos, self.ball_pos)))
        hit = False

        for p in self.players:
            if p.state != MG_STATE_KICK or p.has_hit_ball:
                continue

            p_led = int(round(p.pos))
            lo_p = int(round(min(p.prev_pos, p.pos)))
            hi_p = int(round(max(p.prev_pos, p.pos))) + (PLAYER_WIDTH_LEDS - 1)
            if hi_led < lo_p or lo_led > hi_p:
                continue

            dist = abs(p_led - p.home)
            t = clamp(dist / float(MG_BACK_LEDS), 0.0, 1.0)
            speed = MG_BALL_KICK_SPEED - (MG_BALL_KICK_SPEED - MG_BALL_KICK_SPEED_MIN) * t
            same_dir = (p.dir > 0 and self.ball_vel > 0.0) or (p.dir < 0 and self.ball_vel < 0.0)
            if same_dir:
                self.ball_vel += p.dir * speed
            else:
                self.ball_vel = p.dir * speed
            self.ball_pos = float(p_led)
            p.has_hit_ball = True
            hit = True

            tier = int(t * 5.0)
            if tier > 4:
                tier = 4
            freq, dur = KICK_TONES[tier]
            self.buzzers[p.team].play(freq, 0.5, dur, now)

        return hit

    # Devuelve True si la pelota llego a un extremo (gol) en este frame.
    def update_ball(self, now):
        prev_pos = self.ball_pos

        self.ball_pos += self.ball_vel
        self.ball_vel *= MG_BALL_DECEL
        if abs(self.ball_vel) < MG_BALL_MIN_VEL:
            self.ball_vel = -MG_BALL_MIN_VEL if self.ball_vel < 0.0 else MG_BALL_MIN_VEL
        self.ball_pos = clamp(self.ball_pos, 0.0, float(self.num_leds - 1))

        self.check_kick_collisions(now, prev_pos)

        return self.ball_pos <= 0.0 or self.ball_pos >= self.num_leds - 1

    # El equipo que anoto es el dueno del arco opuesto al extremo donde entro
    # la pelota. Suma el gol al marcador y marca gameOver si llega a
    # MG_SCORE_TO_WIN. El radio para cubrir toda la tira (festejo) se calcula
    # una sola vez aca: la mayor distancia, entre todos los LEDs, al jugador
    # de ese equipo mas cercano.
    def trigger_goal(self, left_goal, now):
        # Equipo 0 ataca hacia la izquierda (lados invertidos): si la pelota
        # entra por la izquierda, anotó el equipo 0.
        self.scoring_team = 0 if left_goal else 1
        self.goal_was_left = left_goal

        self.score[self.scoring_team] += 1
        self.game_over = self.score[self.scoring_team] >= MG_SCORE_TO_WIN

        max_needed = 0.0
        for led in range(self.num_leds):
            min_dist = 1e9
            for p in self.players:
                if p.team != self.scoring_team:
                    continue
                d = abs(led - p.home)
                if d < min_dist:
                    min_dist = d
            if min_dist > max_needed:
                max_needed = min_dist
        self.goal_max_radius = max_needed

        edge = 0.0 if left_goal else float(self.num_leds - 1)
        spark_dir = 1 if left_goal else -1
        self.goal_sparks = []
        for _ in range(MG_GOAL_SPARK_COUNT):
            speed = MG_GOAL_SPARK_SPEED_MIN + random.random() * (MG_GOAL_SPARK_SPEED_MAX - MG_GOAL_SPARK_SPEED_MIN)
            self.goal_sparks.append(GoalSpark(edge, spark_dir * speed))

        self.phase = MG_PHASE_GOAL
        self.goal_phase_start = now
        self.jingle.play(GOAL_NOTES, now)

    # Festejo de gol: el equipo que anoto se agranda desde el home de cada
    # uno de sus jugadores hasta cubrir toda la tira (ease-out), mientras los
    # LEDs del equipo que lo recibio (los que no quedaron tapados) se apagan
    # en fade. Al terminar de cubrir toda la tira pasa al marcador.
    def update_goal_celebration(self, now):
        elapsed = time.ticks_diff(now, self.goal_phase_start)
        grow_t = clamp(elapsed / float(MG_GOAL_GROW_MS), 0.0, 1.0)
        eased = 1.0 - (1.0 - grow_t) * (1.0 - grow_t)
        radius = eased * self.goal_max_radius

        score_color = TEAM_COLOR[self.scoring_team]
        self.leds.fill(*BG_COLOR)

        for led in range(self.num_leds):
            min_dist = 1e9
            for p in self.players:
                if p.team != self.scoring_team:
                    continue
                d = abs(led - p.home)
                if d < min_dist:
                    min_dist = d
            if min_dist <= radius:
                self.leds.set(led, *score_color)

        for p in self.players:
            if p.team == self.scoring_team:
                continue
            led_idx = clamp(int(round(p.pos)), 0, self.num_leds - 1)

            covered = False
            for q in self.players:
                if q.team != self.scoring_team:
                    continue
                if abs(led_idx - q.home) <= radius:
                    covered = True
                    break
            if not covered:
                r, g, b = TEAM_COLOR[p.team]
                scale = 1.0 - grow_t
                self.set_player_leds(led_idx, int(r * scale), int(g * scale), int(b * scale))

        self.draw_goal_sparks(now)  # por encima de todo lo anterior

        self.leds.show()

        if elapsed >= MG_GOAL_GROW_MS:
            self.phase = MG_PHASE_SCOREBOARD
            self.goal_phase_start = now
            self.blink_was_on = None

    # Chispas blancas que salen del arco donde entro la pelota hacia el
    # centro (spawneadas 1 vez por gol en trigger_goal). Sin friccion de la
    # pelota: frenan mas rapido (MG_GOAL_SPARK_DECEL) y en cuanto casi se
    # detienen se van fundiendo a negro durante MG_GOAL_SPARK_FADE_MS antes
    # de descartarse. Se dibujan last (encima de todo lo demas del frame).
    def draw_goal_sparks(self, now):
        alive = []
        for s in self.goal_sparks:
            if not s.fading:
                s.pos += s.vel
                s.vel *= MG_GOAL_SPARK_DECEL
                if abs(s.vel) < MG_GOAL_SPARK_MIN_VEL:
                    s.fading = True
                    s.fade_start = now

            if s.fading:
                t = clamp(time.ticks_diff(now, s.fade_start) / float(MG_GOAL_SPARK_FADE_MS), 0.0, 1.0)
                if t >= 1.0:
                    continue  # totalmente fundida: se descarta
                scale = 1.0 - t
            else:
                scale = 1.0

            led = clamp(int(round(s.pos)), 0, self.num_leds - 1)
            r, g, b = MG_GOAL_SPARK_COLOR
            self.leds.set(led, int(r * scale), int(g * scale), int(b * scale))
            alive.append(s)

        self.goal_sparks = alive

    # Marcador: 5 slots de MG_SCORE_SLOT_WIDTH LEDs por equipo, separados
    # MG_SCORE_SLOT_GAP LEDs, pegados a cada extremo (equipo 0 a la derecha
    # -su propio arco, lados invertidos-, equipo 1 a la izquierda),
    # llenandose desde la punta hacia el centro a medida que cada equipo
    # anota. Los slots vacios quedan apagados (EMPTY_SLOT_COLOR) y el slot
    # del gol recien anotado titila entre su color y apagado, acompañado de
    # un tonito corto y grave en el buzzer del equipo que anoto cada vez que
    # se enciende.
    def draw_scoreboard(self, now):
        self.leds.fill(0, 0, 0)
        pitch = MG_SCORE_SLOT_WIDTH + MG_SCORE_SLOT_GAP
        blink_on = (now // MG_SCORE_BLINK_MS) % 2 == 0
        last_slot = self.score[self.scoring_team] - 1

        if (self.blink_was_on is not None and blink_on and not self.blink_was_on
                and not self.jingle.is_playing()):
            self.buzzers[self.scoring_team].play_sweep(
                MG_SCORE_BLINK_TONE_FREQ_START, MG_SCORE_BLINK_TONE_FREQ_END,
                MG_SCORE_BLINK_TONE_VOL, MG_SCORE_BLINK_TONE_MS, now)
        self.blink_was_on = blink_on

        for team in range(2):
            for s in range(MG_SCORE_TO_WIN):
                if s >= self.score[team]:
                    color = EMPTY_SLOT_COLOR
                elif team == self.scoring_team and s == last_slot and not blink_on:
                    color = EMPTY_SLOT_COLOR
                else:
                    color = TEAM_COLOR[team]
                if team == 1:
                    start = s * pitch
                    end = start + MG_SCORE_SLOT_WIDTH - 1
                else:
                    end = (self.num_leds - 1) - s * pitch
                    start = end - MG_SCORE_SLOT_WIDTH + 1
                for led in range(start, end + 1):
                    if 0 <= led < self.num_leds:
                        self.leds.set(led, *color)

        self.leds.show()

    # Si el gol no cerro el partido, tras MG_SCOREBOARD_MS se reinician
    # posiciones y se pasa a la pausa previa al proximo saque. Si llego a
    # MG_SCORE_TO_WIN, tras MG_GAMEOVER_SCORE_MS pasa al festejo final.
    def update_scoreboard(self, now):
        elapsed = time.ticks_diff(now, self.goal_phase_start)
        self.draw_scoreboard(now)

        show_ms = MG_GAMEOVER_SCORE_MS if self.game_over else MG_SCOREBOARD_MS
        if elapsed < show_ms:
            return

        if self.game_over:
            self.phase = MG_PHASE_GAMEOVER_SWEEP
            self.goal_phase_start = now
            self.gameover_first_pass_done = False
        else:
            self.reset_for_kickoff()
            self.phase = MG_PHASE_RESTART_WAIT
            self.goal_phase_start = now

    # Festejo final: una wave de MG_GAMEOVER_WAVE_WIDTH LEDs del color del
    # ganador recorre la tira en MG_GAMEOVER_WAVE_MS y, en cuanto llega al
    # final, vuelve a arrancar desde el principio (loop infinito). Si ganó el
    # equipo azul (1) va del primer al último LED; si ganó el rojo (0), del
    # último al primero. La PRIMERA pasada arranca con todos los LEDs
    # apagados: la wave los va "revelando" a su paso (quedan en el nivel
    # "casi apagado" MG_GAMEOVER_WAVE_BASE una vez que ella ya pasó) y los
    # que todavía no alcanzó quedan negros. De la segunda pasada en adelante
    # ese "revelado" ya no se resetea: toda la tira arranca directamente en
    # ese nivel tenue y la wave solo viaja por encima. Dentro de la wave el
    # brillo va de ese mismo "casi apagado" en sus bordes a 100% opaco en el
    # centro. Los botones quedan totalmente inactivos durante el primer
    # ciclo (ver on_input); despues de esos primeros MG_GAMEOVER_WAVE_MS,
    # cualquier boton arranca un partido nuevo.
    def update_gameover_sweep(self, now):
        elapsed = time.ticks_diff(now, self.goal_phase_start)
        if elapsed >= MG_GAMEOVER_WAVE_MS:
            self.gameover_first_pass_done = True
        cycle_t = (elapsed % MG_GAMEOVER_WAVE_MS) / float(MG_GAMEOVER_WAVE_MS)

        half_width = MG_GAMEOVER_WAVE_WIDTH / 2.0
        base = MG_GAMEOVER_WAVE_BASE / 255.0
        win_color = TEAM_COLOR[self.scoring_team]

        forward = self.scoring_team == 1  # azul: primer->ultimo led; rojo: al reves
        if forward:
            wave_center = cycle_t * self.num_leds
        else:
            wave_center = (self.num_leds - 1) - cycle_t * self.num_leds

        for led in range(self.num_leds):
            # en la primera pasada, mientras la wave todavia no llego a este
            # led, se queda apagado; de la segunda pasada en adelante ya no
            # se apaga nunca mas.
            if not self.gameover_first_pass_done:
                if forward and led > wave_center + half_width:
                    self.leds.set(led, 0, 0, 0)
                    continue
                if not forward and led < wave_center - half_width:
                    self.leds.set(led, 0, 0, 0)
                    continue

            d = abs(led - wave_center)
            if d >= half_width:
                level = base
            else:
                level = base + (1.0 - base) * (1.0 - d / half_width)
            self.leds.set(led, int(win_color[0] * level), int(win_color[1] * level), int(win_color[2] * level))

        self.leds.show()

    # Intro de arranque (solo en begin(), marcador 0-0): los jugadores van
    # saliendo del centro de la tira hacia su lugar, en el orden de
    # self.intro_order (arqueros primero, despues de a pares -uno de cada
    # equipo- de mas cerca a mas lejos de su propio arquero). Salen de a uno
    # cada MG_INTRO_STAGGER_MS sin esperar a que el anterior haya llegado
    # (MG_INTRO_PLAYER_MS, la duracion de cada caminata, es mayor que el
    # stagger, asi que se superponen varios a la vez). Mientras tanto la
    # pelota no se dibuja. Cuando el ultimo termina de llegar, arranca la
    # pelota rebotando (start_intro_ball).
    def update_intro_players(self, now):
        self.leds.fill(*BG_COLOR)
        self.leds.set(0, *GOALPOST_COLOR)
        self.leds.set(self.num_leds - 1, *GOALPOST_COLOR)

        center = self.num_leds / 2.0
        idle_scale = MG_IDLE_BRIGHTNESS / 255.0
        n = len(self.intro_order)

        for i in range(n):
            p = self.intro_order[i]
            start_at = time.ticks_add(self.intro_start_time, i * MG_INTRO_STAGGER_MS)
            elapsed = time.ticks_diff(now, start_at)
            if elapsed < 0:
                continue  # todavia no le toca salir

            r, g, b = TEAM_COLOR[p.team]
            if elapsed >= MG_INTRO_PLAYER_MS:
                self.set_player_leds(p.home, int(r * idle_scale), int(g * idle_scale), int(b * idle_scale))
            else:
                t = elapsed / float(MG_INTRO_PLAYER_MS)
                eased = t * t * (3.0 - 2.0 * t)  # ease-in-out
                pos = center + (p.home - center) * eased
                led_idx = clamp(int(round(pos)), 0, self.num_leds - 1)
                self.set_player_leds(led_idx, r, g, b)

        self.leds.show()

        total_ms = (n - 1) * MG_INTRO_STAGGER_MS + MG_INTRO_PLAYER_MS
        if time.ticks_diff(now, self.intro_start_time) >= total_ms:
            self.start_intro_ball()

    # Ubica a los 2 jugadores mas cercanos al centro (uno de cada equipo) y
    # deja a la pelota rebotando entre sus 2 homes hasta que alguno la patee.
    def start_intro_ball(self):
        center = self.num_leds / 2.0
        closest = {}
        for p in self.players:
            if p.team not in closest or abs(p.home - center) < abs(closest[p.team].home - center):
                closest[p.team] = p

        self.intro_ball_lo = float(min(closest[0].home, closest[1].home))
        self.intro_ball_hi = float(max(closest[0].home, closest[1].home))
        self.ball_pos = center
        self.ball_vel = MG_INTRO_BALL_SPEED
        self.phase = MG_PHASE_INTRO_BALL

    # La pelota rebota sola entre intro_ball_lo/hi (sin friccion, no es un
    # gol) hasta que algun player la patea: ahi check_kick_collisions ya deja
    # ball_vel con la velocidad de la patada y se pasa a juego normal.
    def update_intro_ball(self, now):
        for p in self.players:
            self.update_player(p, now)

        prev_pos = self.ball_pos
        self.ball_pos += self.ball_vel
        if self.ball_pos <= self.intro_ball_lo:
            self.ball_pos = self.intro_ball_lo
            self.ball_vel = abs(self.ball_vel)
        elif self.ball_pos >= self.intro_ball_hi:
            self.ball_pos = self.intro_ball_hi
            self.ball_vel = -abs(self.ball_vel)

        if self.check_kick_collisions(now, prev_pos):
            self.phase = MG_PHASE_PLAY

        self.render_frame()

    # Vuelve a dejar a todos los jugadores en reposo sobre su home y la
    # pelota quieta en el centro, sin lanzarla todavia.
    def reset_for_kickoff(self):
        for p in self.players:
            p.state = MG_STATE_IDLE
            p.pos = float(p.home)
            p.prev_pos = float(p.home)
            p.phase_start = 0
            p.phase_from = float(p.home)
            p.phase_to = float(p.home)
            p.phase_dur = 0
            p.has_hit_ball = False
        self.ball_pos = self.num_leds / 2.0
        self.ball_vel = 0.0

    # Dibuja un player como PLAYER_WIDTH_LEDS LEDs consecutivos a partir de
    # led_idx (la pelota, en cambio, sigue ocupando 1 solo LED).
    def set_player_leds(self, led_idx, r, g, b):
        for i in range(PLAYER_WIDTH_LEDS):
            self.leds.set(led_idx + i, r, g, b)

    # Dibuja la pelota con "sub-pixel": en vez de redondear a un LED entero
    # (lo que a velocidad baja se ve como saltos discretos de un LED al
    # siguiente), reparte el brillo entre los 2 LEDs vecinos segun la parte
    # fraccionaria de ball_pos. El LED hacia el que se dirige se va
    # "alfeando" (crece su brillo de 0 a 100%) y el que deja atras se va
    # apagando (baja de 100% a 0), sea cual sea la direccion de movimiento.
    def draw_ball(self):
        pos = self.ball_pos
        low = clamp(int(pos), 0, self.num_leds - 1)
        frac = pos - low
        high = low + 1
        if high > self.num_leds - 1:
            high = low
            frac = 0.0

        low_v = int(255 * (1.0 - frac))
        self.leds.set(low, low_v, low_v, low_v)
        if high != low:
            high_v = int(255 * frac)
            self.leds.set(high, high_v, high_v, high_v)

    def render_frame(self):
        self.leds.fill(*BG_COLOR)
        self.leds.set(0, *GOALPOST_COLOR)
        self.leds.set(self.num_leds - 1, *GOALPOST_COLOR)

        for p in self.players:
            r, g, b = TEAM_COLOR[p.team]
            led_idx = clamp(int(round(p.pos)), 0, self.num_leds - 1)

            if p.state == MG_STATE_KICK:
                self.set_player_leds(led_idx, r, g, b)
            elif p.state == MG_STATE_IDLE:
                # Quieto (2 LEDs): el mas lejos de la pelota queda 100%
                # opaco, el mas cercano se dibuja tenue como siempre.
                scale = MG_IDLE_BRIGHTNESS / 255.0
                dim = (int(r * scale), int(g * scale), int(b * scale))
                near_led = led_idx if abs(led_idx - self.ball_pos) <= abs(led_idx + 1 - self.ball_pos) else led_idx + 1
                far_led = led_idx + 1 if near_led == led_idx else led_idx
                self.leds.set(near_led, *dim)
                self.leds.set(far_led, r, g, b)
            else:
                scale = (MG_RETURN_BRIGHTNESS if p.state == MG_STATE_RETURN else MG_IDLE_BRIGHTNESS) / 255.0
                r, g, b = int(r * scale), int(g * scale), int(b * scale)
                self.set_player_leds(led_idx, r, g, b)

        self.draw_ball()

        self.leds.show()

    def update(self, now):
        if time.ticks_diff(now, self.last_update) < MG_UPDATE_MS:
            return
        self.last_update = now

        if self.phase == MG_PHASE_INTRO_PLAYERS:
            self.update_intro_players(now)
            return

        if self.phase == MG_PHASE_INTRO_BALL:
            self.update_intro_ball(now)
            return

        if self.phase == MG_PHASE_GOAL:
            self.update_goal_celebration(now)
            return

        if self.phase == MG_PHASE_SCOREBOARD:
            self.update_scoreboard(now)
            return

        if self.phase == MG_PHASE_GAMEOVER_SWEEP:
            self.update_gameover_sweep(now)
            return

        if self.phase == MG_PHASE_RESTART_WAIT:
            self.render_frame()
            if time.ticks_diff(now, self.goal_phase_start) >= MG_GOAL_RESTART_DELAY_MS:
                self.start_intro_ball()
            return

        for p in self.players:
            self.update_player(p, now)
        if self.update_ball(now):
            self.trigger_goal(self.ball_pos <= 0.0, now)
            return
        self.render_frame()


# ── Arranque ──────────────────────────────────────────────────────────
leds = Leds(NUM_LEDS)
buzzers = [Buzzer(pin) for pin in BUZZER_PINS]
buttons = [[DebouncedButton(p) for p in team] for team in BTN_PINS]

# Tira secundaria (GPIO14): marca fija de qué color es cada player, con el
# centro siempre blanco. No cambia con el juego, se deja puesta una sola vez.
light_signals = LightSignals()
light_signals.show_team_colors(TEAM_COLOR[0], TEAM_COLOR[1])

game = Metegol(leds, buzzers, NUM_LEDS)

while True:
    now = time.ticks_ms()

    for team in range(2):
        for btn_idx in range(2):
            if buttons[team][btn_idx].poll():
                game.on_input(team, btn_idx)

    for b in buzzers:
        b.update(now)
    game.jingle.update(now)

    game.update(now)
