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
MG_TEAM_SIZE = 4  # v2: probando con 4 (v1: 6) — 4 o 6, ver FIELD_LAYOUTS
MG_MAX_PLAYERS = MG_TEAM_SIZE * 2

MG_GK_OFFSET = 12  # v2: arqueros a 12 LEDs de cada punta (v1: 10)
MG_BACK_LEDS = 12  # v2: recorrido de la patada, 12 LEDs para atras y 12 para adelante (v1: 10)
MG_GK_BACK_LEDS = 6  # v2: los arqueros patean mas corto, 6 LEDs para cada lado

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
# v2: el delantero de mas adelante de cada equipo (el mas cerca del arco
# rival) le pega con esta fuerza extra (multiplicador de la velocidad que le
# da a la pelota). Ver Metegol.begin.
MG_TOP_FWD_POWER = 1.3
MG_BALL_DECEL = 0.9767   # fricción por tick: no depende de la resolución, no se escala
MG_BALL_MIN_VEL = 0.08  # v2: el doble que v1 (0.04)

MG_GOAL_GROW_MS = 1200
MG_GOAL_RESTART_DELAY_MS = 1000

# Tira secundaria (LightSignals): cada patada que conecta con la pelota
# prende en blanco la zona del equipo que pateo durante este tiempo, y
# despues vuelve a su color.
MG_LIGHT_KICK_FLASH_MS = 200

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
MG_SCORE_BLINK_MS = 200  # medio periodo del titileo del ultimo gol anotado
# v2: el marcador tras un gol dura justo MG_SCORE_BLINKS titileos completos
# (prendido + apagado) del gol recien hecho (v1: 3000 ms, ~8 titileos).
MG_SCORE_BLINKS = 5
MG_SCOREBOARD_MS = MG_SCORE_BLINKS * 2 * MG_SCORE_BLINK_MS
MG_GAMEOVER_SCORE_MS = 4000  # x2 (era 2000)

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

# Transicion a la wave del ganador (despues del gol que cierra el partido,
# del partido abandonado o del gol del preview): durante MG_WIN_TRANSITION_MS
# cada LED, en un momento al azar, pasa de lo que estaba mostrando al color
# que le toca en el primer frame de la wave, con un fundido corto de
# MG_WIN_TRANSITION_LED_FADE_MS. Ver start_win_transition.
MG_WIN_TRANSITION_MS = 2000
MG_WIN_TRANSITION_LED_FADE_MS = 150

# Sonido de la transicion, solo cuando viene del gol que cierra un partido
# jugado (no del partido abandonado ni del preview): cada vez que un LED
# arranca a pasarse al color del ganador suena, en el buzzer del ganador, un
# barrido corto de agudo a grave con ruido al azar. Son ~290 LEDs en 2 s
# (uno cada ~7 ms), mas rapido de lo que se puede distinguir de a un sonido
# por LED: entre un sonido y el siguiente pasan al menos
# MG_WIN_TRANS_SND_GAP_MS (los LEDs que arrancan en el medio no disparan
# uno propio). Frecuencias inicial/final al azar dentro de cada rango.
MG_WIN_TRANS_SND_GAP_MS = 40
MG_WIN_TRANS_SND_MS = 35
MG_WIN_TRANS_SND_FROM = (1800, 3200)   # Hz, rango de la frecuencia inicial (agudo)
MG_WIN_TRANS_SND_TO = (150, 400)       # Hz, rango de la frecuencia final (grave)
MG_WIN_TRANS_SND_NOISE = 0.35          # ruido: +-35% de la frecuencia del barrido
MG_WIN_TRANS_SND_VOL = 0.5

# Intro de arranque de partido (solo corre en begin(), marcador 0-0): cada
# jugador sale caminando desde el centro hasta su lugar; salen de a uno cada
# MG_INTRO_STAGGER_MS (sin esperar a que el anterior haya llegado, asi que
# varios caminan superpuestos) y al final la pelota aparece en el centro
# rebotando entre los 2 jugadores mas cercanos hasta que alguno la patea.
MG_INTRO_STAGGER_MS = 200  # cada cuanto sale el siguiente jugador
MG_INTRO_PLAYER_MS = 1400  # duracion de la caminata de cada jugador (> stagger: se superponen)
MG_INTRO_BALL_SPEED = 2.0  # LEDs/tick del rebote de la pelota en el centro

# Preview de partido (modo demo) en la pantalla de victoria: si nadie toca un
# boton durante MG_DEMO_IDLE_MS de la wave del ganador, arranca un partido
# entre 2 IAs, sin sonido, hasta el primer gol; ahi vuelve a la wave por
# otros MG_DEMO_IDLE_MS, y asi en loop. Cualquier boton (en la wave o en el
# preview) arranca un partido nuevo de verdad. La IA es la misma idea que la
# del ESP32 (app/main/Metegol.cpp, updateAI) pero anticipandose: cada
# MG_DEMO_AI_THINK_MS mira donde va a estar la pelota cuando la patada pase
# por el home (ver update_demo_ai) y, si cae en el recorrido de alguno de sus
# jugadores en reposo, patea con probabilidad MG_DEMO_AI_ACCURACY.
MG_DEMO_IDLE_MS = 10000  # cuanto dura la wave (sin botones) antes de cada preview

# Partido abandonado: si durante el juego (pelota en el centro o en juego,
# no durante festejos/marcador) nadie toca ningun boton por MG_IDLE_END_MS,
# se da por terminado el partido: gana el que tenga mas goles, o uno al azar
# si estan empatados, y se pasa directo a la wave del ganador (ver
# check_idle_end).
MG_IDLE_END_MS = 10000
MG_DEMO_AI_THINK_MS = 32
# Probabilidad de patear en cada evaluacion en la que tiene la pelota en
# rango. Como evalua seguido (cada MG_DEMO_AI_THINK_MS), con valores altos
# lo ataja todo y casi no hay goles: con 0.3, en simulacion, el preview
# dura unos 5-10 s hasta el primer gol.
MG_DEMO_AI_ACCURACY = 0.3
# Frames desde que se dispara la patada hasta que el jugador pasa por su
# home (amague completo + mitad de la patada).
MG_DEMO_AI_LEAD_TICKS = int(round((MG_BACKSWING_MS + MG_KICK_MS / 2.0) / MG_UPDATE_MS))

MG_ROLE_GK, MG_ROLE_DEF, MG_ROLE_FWD = 0, 1, 2

# Jugadores de campo (sin los arqueros) de izquierda a derecha, por tamaño
# de equipo: (equipo de cada uno, rol de cada uno). Equipo 1 = arco
# izquierdo, equipo 0 = arco derecho (ver Metegol.begin).
FIELD_LAYOUTS = {
    6: ([1, 0, 1, 0, 1, 0, 1, 0, 1, 0],
        [MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_FWD,
         MG_ROLE_FWD, MG_ROLE_FWD, MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_DEF]),
    4: ([1, 0, 1, 0, 1, 0],
        [MG_ROLE_DEF, MG_ROLE_FWD, MG_ROLE_FWD, MG_ROLE_FWD, MG_ROLE_FWD, MG_ROLE_DEF]),
}
MG_STATE_IDLE, MG_STATE_BACKSWING, MG_STATE_KICK, MG_STATE_RETURN = 0, 1, 2, 3
(MG_PHASE_INTRO_PLAYERS, MG_PHASE_INTRO_BALL, MG_PHASE_PLAY, MG_PHASE_GOAL,
 MG_PHASE_SCOREBOARD, MG_PHASE_GAMEOVER_SWEEP, MG_PHASE_RESTART_WAIT,
 MG_PHASE_WIN_TRANSITION) = range(8)

TEAM_COLOR = [(255, 0, 0), (0, 0, 255)]  # equipo 0 = rojo, equipo 1 = azul
EMPTY_SLOT_COLOR = (0, 0, 0)  # apagado (antes gris/blancuzco), tambien usado como "off" del titileo
BG_COLOR = (0, 1, 0)  # verde lo mas apagado posible (no negro puro)
GOALPOST_COLOR = (255, 255, 255)  # blanco 100% opaco: marca los arcos en las 2 puntas

# v2: el golpe es un barrido descendente (Buzzer.play_sweep) que arranca
# grave y cae a super grave. 2 niveles segun la fuerza (ver
# check_kick_collisions): de la mitad al maximo de fuerza arranca un poco mas
# agudo y dura mas; de la mitad para abajo arranca mas grave y es mas corto.
# Los 2 terminan en el mismo timbre super grave. Duran 1/3 mas que los
# tonos de v1 (v1: 90/85/75 ms los fuertes, 65/55 ms los debiles).
MG_KICK_SND_END_FREQ = 40          # Hz, piso de los 2 barridos (el minimo que acepta Buzzer)
MG_KICK_SND_STRONG = (220, 113)    # (freq inicial Hz, dur ms) — mitad de fuerza al maximo
MG_KICK_SND_WEAK = (140, 80)       # (freq inicial Hz, dur ms) — de la mitad para abajo
MG_KICK_SND_VOL = 0.5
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


# Recorrido de la patada de un jugador (para atras y para adelante): los
# arqueros patean mas corto que el resto.
def kick_range(p):
    return MG_GK_BACK_LEDS if p.role == MG_ROLE_GK else MG_BACK_LEDS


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
        self.power = 1.0  # multiplicador de la fuerza de su patada (ver MG_TOP_FWD_POWER)


class GoalSpark:
    def __init__(self, pos, vel):
        self.pos = pos
        self.vel = vel
        self.fading = False
        self.fade_start = 0


class Metegol:
    def __init__(self, leds, buzzers, num_leds, light_signals=None):
        self.light_signals = light_signals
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
        self.demo = False     # True mientras corre el preview de partido (ver MG_DEMO_IDLE_MS)
        self.last_input = 0   # ticks_ms() del ultimo boton (o del ultimo saque), para MG_IDLE_END_MS
        self.attract = False  # True una vez que ya arranco algun preview: la wave acepta botones desde el primer instante
        self.ai_last_think = 0

        self.intro_order = []
        self.intro_start_time = 0
        self.intro_ball_lo = 0.0
        self.intro_ball_hi = 0.0

        self.last_update = 0

        self.begin()

    # Arqueros a MG_GK_OFFSET LEDs de cada punta. Los jugadores de campo se
    # reparten parejos entre los dos arqueros. v2: en vez de ir intercalados
    # desde el arquero, cada arquero tiene pegado a un defensor propio, y
    # recien despues arranca la alternancia. La formacion depende de
    # MG_TEAM_SIZE (ver FIELD_LAYOUTS); de izquierda a derecha (L = equipo
    # del arco izquierdo, R = equipo del arco derecho):
    #   6 por equipo: L L R L R L R L R L R R — arquero + 2 defensores (los
    #                 2 mas cerca de su propio arco) + 3 delanteros.
    #   4 por equipo: L L R L R L R R — arquero + 1 defensor (el pegado a
    #                 su arquero) + 2 delanteros.
    #
    # Lados invertidos respecto de la versión ESP32: el equipo 0 (controles
    # GPIO12/9, sin tocar cableado) defiende ahora el arco derecho y ataca
    # hacia la izquierda; el equipo 1 (GPIO19/22) defiende el izquierdo y
    # ataca hacia la derecha.
    def begin(self):
        gk_left = MG_GK_OFFSET
        gk_right = self.num_leds - 1 - MG_GK_OFFSET
        step = (gk_right - gk_left) / float(MG_TEAM_SIZE * 2 - 1)

        field_team, field_role = FIELD_LAYOUTS[MG_TEAM_SIZE]

        self.players = [MgPlayer(1, MG_ROLE_GK, +1, gk_left),
                        MgPlayer(0, MG_ROLE_GK, -1, gk_right)]

        for i in range(1, MG_TEAM_SIZE * 2 - 1):
            led = gk_left + int(round(step * i))
            team = field_team[i - 1]
            direction = -1 if team == 0 else +1
            self.players.append(MgPlayer(team, field_role[i - 1], direction, led))

        # El delantero de mas adelante de cada equipo (el mas avanzado en su
        # direccion de ataque) patea mas fuerte.
        for team in range(2):
            fwds = [p for p in self.players if p.team == team and p.role == MG_ROLE_FWD]
            top = max(fwds, key=lambda p: p.home * p.dir)
            top.power = MG_TOP_FWD_POWER

        self.score = [0, 0]
        self.game_over = False
        self.demo = False
        self.attract = False
        # LightSignals arranca todo apagado y se va pintando a medida que
        # llegan los jugadores de la intro (ver update_intro_players).
        self.intro_arrived = None
        if self.light_signals is not None:
            self.light_signals.show_intro([0, 0], MG_TEAM_SIZE, TEAM_COLOR)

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
    # corresponde: boton 0 = arquero + defensores, boton 1 = los
    # delanteros. v2: los 2 grupos de un mismo equipo ya no se bloquean entre
    # si — pueden patear en simultaneo (cada jugador igual ignora el boton
    # mientras su propia animacion no termino, ver trigger_kick). Fuera de
    # MG_PHASE_PLAY el juego queda congelado, con 2
    # excepciones: en MG_PHASE_INTRO_BALL (pelota rebotando en el centro al
    # arrancar el partido) los botones ya funcionan normal, para que alguien
    # pueda patearla y arrancar a jugar; y en MG_PHASE_GAMEOVER_SWEEP (la
    # wave final), los botones quedan totalmente inactivos durante el primer
    # ciclo de la wave (MG_GAMEOVER_WAVE_MS) y, pasado ese primer ciclo,
    # cualquier boton arranca un partido nuevo. Durante el preview de
    # partido (self.demo) y en la wave entre previews, cualquier boton
    # arranca un partido nuevo al toque.
    def on_input(self, team, button):
        self.last_input = time.ticks_ms()
        if self.phase == MG_PHASE_WIN_TRANSITION:
            if self.attract:
                self.begin()
            return
        if self.phase == MG_PHASE_GAMEOVER_SWEEP:
            if self.attract or time.ticks_diff(time.ticks_ms(), self.goal_phase_start) >= MG_GAMEOVER_WAVE_MS:
                self.begin()
            return
        if self.demo:
            self.begin()
            return
        if self.phase != MG_PHASE_PLAY and self.phase != MG_PHASE_INTRO_BALL:
            return
        now = time.ticks_ms()
        for p in self.players:
            if p.team != team:
                continue
            matches = (p.role == MG_ROLE_GK or p.role == MG_ROLE_DEF) if button == 0 \
                else (p.role == MG_ROLE_FWD)
            if matches:
                self.trigger_kick(p, now)

    def trigger_kick(self, p, now):
        if p.state != MG_STATE_IDLE:
            return
        p.state = MG_STATE_BACKSWING
        p.phase_start = now
        p.phase_from = float(p.home)
        p.phase_to = float(p.home - p.dir * kick_range(p))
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
            p.phase_to = float(p.home + p.dir * kick_range(p))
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
    # minima en el limite del recorrido de patada (+-kick_range). Si la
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
            t = clamp(dist / float(kick_range(p)), 0.0, 1.0)
            speed = MG_BALL_KICK_SPEED - (MG_BALL_KICK_SPEED - MG_BALL_KICK_SPEED_MIN) * t
            speed *= p.power
            same_dir = (p.dir > 0 and self.ball_vel > 0.0) or (p.dir < 0 and self.ball_vel < 0.0)
            if same_dir:
                self.ball_vel += p.dir * speed
            else:
                self.ball_vel = p.dir * speed
            self.ball_pos = float(p_led)
            p.has_hit_ball = True
            if self.light_signals is not None:
                self.light_signals.flash(p.team, now, MG_LIGHT_KICK_FLASH_MS)
            hit = True

            # t = 0 es fuerza maxima (en el home), t = 1 la minima: la mitad
            # mas fuerte usa el barrido largo y un poco mas agudo.
            # El preview de partido (self.demo) va sin sonido.
            if not self.demo:
                freq_start, dur = MG_KICK_SND_STRONG if t <= 0.5 else MG_KICK_SND_WEAK
                self.buzzers[p.team].play_sweep(freq_start, MG_KICK_SND_END_FREQ,
                                                MG_KICK_SND_VOL, dur, now)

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

        self.spawn_goal_sparks(left_goal)

        self.phase = MG_PHASE_GOAL
        self.goal_phase_start = now
        self.jingle.play(GOAL_NOTES, now)

    # Larga las chispas blancas del gol desde el arco donde entro la pelota
    # hacia el centro (ver draw_goal_sparks). Se usa en el gol de verdad
    # (trigger_goal) y en el del preview (ver start_demo_goal). En el mismo
    # instante, LightSignals pone en blanco la zona del que hizo el gol
    # (scoring_team ya tiene que estar actualizado) y apaga la del rival;
    # despues el marcador la hace titilar desde ahi (ver draw_scoreboard).
    def spawn_goal_sparks(self, left_goal):
        edge = 0.0 if left_goal else float(self.num_leds - 1)
        spark_dir = 1 if left_goal else -1
        self.goal_sparks = []
        for _ in range(MG_GOAL_SPARK_COUNT):
            speed = MG_GOAL_SPARK_SPEED_MIN + random.random() * (MG_GOAL_SPARK_SPEED_MAX - MG_GOAL_SPARK_SPEED_MIN)
            self.goal_sparks.append(GoalSpark(edge, spark_dir * speed))
        if self.light_signals is not None:
            self.light_signals.show_goal_blink(self.scoring_team, True)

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
        # Contado desde que arranco el marcador (no desde un reloj absoluto),
        # para que siempre arranque prendido y entren titileos completos.
        blink_on = (time.ticks_diff(now, self.goal_phase_start) // MG_SCORE_BLINK_MS) % 2 == 0
        last_slot = self.score[self.scoring_team] - 1

        # Tonito en cada encendido, incluido el primero (blink_was_on None).
        if blink_on and not self.blink_was_on and not self.jingle.is_playing():
            self.buzzers[self.scoring_team].play_sweep(
                MG_SCORE_BLINK_TONE_FREQ_START, MG_SCORE_BLINK_TONE_FREQ_END,
                MG_SCORE_BLINK_TONE_VOL, MG_SCORE_BLINK_TONE_MS, now)
        # LightSignals: la zona del que hizo el gol titila en el color de su
        # equipo / apagado a la par del slot; la del rival queda apagada (ver
        # update_scoreboard para cuando vuelven a sus colores). Solo se
        # escribe al cambiar.
        if self.light_signals is not None and blink_on != self.blink_was_on:
            self.light_signals.show_goal_blink(self.scoring_team, blink_on,
                                               TEAM_COLOR[self.scoring_team])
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

        # Termina el marcador: LightSignals vuelve a los colores de cada equipo.
        if self.light_signals is not None:
            self.light_signals.show_team_colors(TEAM_COLOR[0], TEAM_COLOR[1])

        if self.game_over:
            self.start_win_transition(now, sound=True)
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

        # Rapido: toda la tira al nivel base de una (leds.fill) y despues solo
        # se recalculan los LEDs dentro de la wave (~MG_GAMEOVER_WAVE_WIDTH),
        # en vez de llamar a wave_color() para los 288 LEDs en cada frame —
        # eso en MicroPython bajaba bastante el framerate de la wave.
        base = MG_GAMEOVER_WAVE_BASE / 255.0
        wr, wg, wb = TEAM_COLOR[self.scoring_team]
        self.leds.fill(int(wr * base), int(wg * base), int(wb * base))

        half_width = MG_GAMEOVER_WAVE_WIDTH / 2.0
        forward = self.scoring_team == 1
        if forward:
            wave_center = cycle_t * self.num_leds
        else:
            wave_center = (self.num_leds - 1) - cycle_t * self.num_leds

        lo = max(0, int(wave_center - half_width))
        hi = min(self.num_leds - 1, int(wave_center + half_width) + 1)
        for led in range(lo, hi + 1):
            d = abs(led - wave_center)
            if d >= half_width:
                continue
            level = base + (1.0 - base) * (1.0 - d / half_width)
            self.leds.set(led, int(wr * level), int(wg * level), int(wb * level))

        # Primera pasada sin revelar (hoy no pasa: la transicion ya deja la
        # wave revelada): lo que la wave todavia no alcanzo, apagado.
        if not self.gameover_first_pass_done:
            if forward:
                rng = range(min(self.num_leds, int(wave_center + half_width) + 1), self.num_leds)
            else:
                rng = range(0, max(0, int(wave_center - half_width)))
            for led in rng:
                self.leds.set(led, 0, 0, 0)

        self.leds.show()

    # Color (r, g, b) del LED led en la wave del ganador, en el punto cycle_t
    # (0..1) de su recorrido. revealed=False es la primera pasada, donde los
    # LEDs a los que la wave todavia no llego quedan apagados.
    def wave_color(self, led, cycle_t, revealed):
        half_width = MG_GAMEOVER_WAVE_WIDTH / 2.0
        base = MG_GAMEOVER_WAVE_BASE / 255.0
        win_color = TEAM_COLOR[self.scoring_team]

        forward = self.scoring_team == 1  # azul: primer->ultimo led; rojo: al reves
        if forward:
            wave_center = cycle_t * self.num_leds
        else:
            wave_center = (self.num_leds - 1) - cycle_t * self.num_leds

        if not revealed:
            if forward and led > wave_center + half_width:
                return (0, 0, 0)
            if not forward and led < wave_center - half_width:
                return (0, 0, 0)

        d = abs(led - wave_center)
        if d >= half_width:
            level = base
        else:
            level = base + (1.0 - base) * (1.0 - d / half_width)
        return (int(win_color[0] * level), int(win_color[1] * level), int(win_color[2] * level))

    # Arranca la transicion a la wave del ganador (scoring_team ya tiene que
    # estar en el ganador): toma una foto de lo que muestra la tira ahora,
    # calcula el destino de cada LED (el primer frame de la wave, ya revelada
    # del todo) y le sortea a cada uno en que momento cambia.
    def start_win_transition(self, now, sound=False):
        self.trans_sound = sound  # ver MG_WIN_TRANS_SND_*
        self.trans_prev_elapsed = -1
        self.trans_last_snd = time.ticks_add(now, -MG_WIN_TRANS_SND_GAP_MS)
        self.trans_from = []
        for v in self.leds.buf:
            self.trans_from.append(((v >> 8) & 0xFF, (v >> 16) & 0xFF, v & 0xFF))
        self.trans_to = [self.wave_color(led, 0.0, True) for led in range(self.num_leds)]
        last_start = MG_WIN_TRANSITION_MS - MG_WIN_TRANSITION_LED_FADE_MS
        self.trans_at = [random.randint(0, last_start) for _ in range(self.num_leds)]
        self.phase = MG_PHASE_WIN_TRANSITION
        self.goal_phase_start = now

    # Cada LED se queda como estaba hasta su momento sorteado (trans_at) y
    # ahi se funde en MG_WIN_TRANSITION_LED_FADE_MS a su color de destino.
    # Al terminar, la wave arranca ya revelada del todo, desde el mismo
    # frame en el que termino la transicion.
    def update_win_transition(self, now):
        elapsed = time.ticks_diff(now, self.goal_phase_start)
        prev = self.trans_prev_elapsed
        self.trans_prev_elapsed = elapsed
        switched = False  # algun LED arranco a pasarse al color del ganador en este frame
        for led in range(self.num_leds):
            if prev < self.trans_at[led] <= elapsed:
                switched = True
            t = (elapsed - self.trans_at[led]) / float(MG_WIN_TRANSITION_LED_FADE_MS)
            fr, fg, fb = self.trans_from[led]
            if t <= 0.0:
                self.leds.set(led, fr, fg, fb)
                continue
            tr, tg, tb = self.trans_to[led]
            if t >= 1.0:
                self.leds.set(led, tr, tg, tb)
                continue
            self.leds.set(led, int(fr + (tr - fr) * t), int(fg + (tg - fg) * t), int(fb + (tb - fb) * t))
        # Chispas del gol que todavia esten vivas (las del gol del preview,
        # que arranca la transicion en el mismo instante), por encima.
        if self.goal_sparks:
            self.draw_goal_sparks(now)
        self.leds.show()

        if (self.trans_sound and switched
                and time.ticks_diff(now, self.trans_last_snd) >= MG_WIN_TRANS_SND_GAP_MS):
            self.trans_last_snd = now
            self.buzzers[self.scoring_team].play_sweep(
                random.randint(*MG_WIN_TRANS_SND_FROM), random.randint(*MG_WIN_TRANS_SND_TO),
                MG_WIN_TRANS_SND_VOL, MG_WIN_TRANS_SND_MS, now, MG_WIN_TRANS_SND_NOISE)

        if elapsed >= MG_WIN_TRANSITION_MS:
            self.phase = MG_PHASE_GAMEOVER_SWEEP
            self.goal_phase_start = now
            self.gameover_first_pass_done = True
            # Mientras dura la wave, las 2 zonas de LightSignals van del color
            # del ganador (vuelven a la normalidad en start_demo o begin).
            if self.light_signals is not None:
                self.light_signals.show_winner(TEAM_COLOR[self.scoring_team])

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
        arrived = [0, 0]  # jugadores de cada equipo que ya llegaron a su lugar

        for i in range(n):
            p = self.intro_order[i]
            start_at = time.ticks_add(self.intro_start_time, i * MG_INTRO_STAGGER_MS)
            elapsed = time.ticks_diff(now, start_at)
            if elapsed < 0:
                continue  # todavia no le toca salir

            r, g, b = TEAM_COLOR[p.team]
            if elapsed >= MG_INTRO_PLAYER_MS:
                arrived[p.team] += 1
                self.set_player_leds(p.home, int(r * idle_scale), int(g * idle_scale), int(b * idle_scale))
            else:
                t = elapsed / float(MG_INTRO_PLAYER_MS)
                eased = t * t * (3.0 - 2.0 * t)  # ease-in-out
                pos = center + (p.home - center) * eased
                led_idx = clamp(int(round(pos)), 0, self.num_leds - 1)
                self.set_player_leds(led_idx, r, g, b)

        self.leds.show()

        # LightSignals: cada jugador que llega pinta una parte mas de la zona
        # de su equipo (con 4 por equipo, de a cuartos). Solo se escribe
        # cuando llega alguien.
        if self.light_signals is not None and arrived != self.intro_arrived:
            self.intro_arrived = arrived
            self.light_signals.show_intro(arrived, MG_TEAM_SIZE, TEAM_COLOR)

        total_ms = (n - 1) * MG_INTRO_STAGGER_MS + MG_INTRO_PLAYER_MS
        if time.ticks_diff(now, self.intro_start_time) >= total_ms:
            self.start_intro_ball()

    # Ubica a los 2 jugadores mas cercanos al centro (uno de cada equipo) y
    # deja a la pelota rebotando entre sus 2 homes hasta que alguno la patee.
    def start_intro_ball(self):
        # El tiempo sin botones (MG_IDLE_END_MS) cuenta desde cada saque: lo
        # que duran la intro, el festejo y el marcador no cuenta.
        self.last_input = time.ticks_ms()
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

    # Preview de partido (ver MG_DEMO_IDLE_MS): jugadores en su lugar y la
    # pelota rebotando en el centro como en cualquier saque, pero los 2
    # equipos los juega la IA y no suena nada. El marcador real no se toca.
    def start_demo(self, now):
        self.demo = True
        self.attract = True
        if self.light_signals is not None:
            self.light_signals.show_team_colors(TEAM_COLOR[0], TEAM_COLOR[1])
        for b in self.buzzers:
            b.off()
        self.reset_for_kickoff()
        self.start_intro_ball()
        self.ai_last_think = now

    # Gol del preview: no hay festejo ni marcador (el partido real no se
    # toca). Salen las chispas del gol y, en simultaneo, arranca la
    # transicion a la wave (las chispas se dibujan encima, ver
    # update_win_transition), con el color del equipo cuya IA anoto; despues
    # la wave queda otros MG_DEMO_IDLE_MS antes del proximo preview.
    def start_demo_goal(self, left_goal, now):
        self.scoring_team = 0 if left_goal else 1
        self.spawn_goal_sparks(left_goal)
        self.demo = False
        self.start_win_transition(now)

    # Donde va a estar la pelota dentro de `ticks` frames, simulando el
    # mismo movimiento que en el juego: rebote entre intro_ball_lo/hi en
    # MG_PHASE_INTRO_BALL, o friccion + piso de velocidad en MG_PHASE_PLAY.
    def predict_ball(self, ticks):
        pos, vel = self.ball_pos, self.ball_vel
        for _ in range(ticks):
            pos += vel
            if self.phase == MG_PHASE_INTRO_BALL:
                if pos <= self.intro_ball_lo:
                    pos, vel = self.intro_ball_lo, abs(vel)
                elif pos >= self.intro_ball_hi:
                    pos, vel = self.intro_ball_hi, -abs(vel)
            else:
                vel *= MG_BALL_DECEL
                if abs(vel) < MG_BALL_MIN_VEL:
                    vel = -MG_BALL_MIN_VEL if vel < 0.0 else MG_BALL_MIN_VEL
        return pos

    # IA del preview: patea anticipandose. Una patada recien pasa por el home
    # del jugador a la mitad de la fase de patada (MG_DEMO_AI_LEAD_TICKS
    # despues de dispararla, por el amague previo), asi que mira donde VA a
    # estar la pelota en ese momento (predict_ball), no donde esta ahora —
    # si no, con la pelota rapida siempre llega tarde. Patea con cualquier
    # jugador en reposo (de los 2 equipos) si para entonces la pelota va a
    # estar dentro de su recorrido de patada.
    def update_demo_ai(self, now):
        if time.ticks_diff(now, self.ai_last_think) < MG_DEMO_AI_THINK_MS:
            return
        self.ai_last_think = now
        future = self.predict_ball(MG_DEMO_AI_LEAD_TICKS)
        for p in self.players:
            if p.state != MG_STATE_IDLE:
                continue
            if abs(future - p.home) > kick_range(p):
                continue
            if random.random() >= MG_DEMO_AI_ACCURACY:
                continue
            self.trigger_kick(p, now)

    # Partido abandonado (ver MG_IDLE_END_MS): si nadie toco un boton desde
    # hace MG_IDLE_END_MS, termina el partido con el que tenga mas goles como
    # ganador (al azar si estan empatados) y pasa directo a la wave final.
    # Devuelve True si lo termino.
    def check_idle_end(self, now):
        if self.demo or time.ticks_diff(now, self.last_input) < MG_IDLE_END_MS:
            return False
        if self.score[0] != self.score[1]:
            self.scoring_team = 0 if self.score[0] > self.score[1] else 1
        else:
            self.scoring_team = random.randrange(2)
        self.game_over = True
        self.jingle.play([], now)
        for b in self.buzzers:
            b.off()
        self.start_win_transition(now)
        return True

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

    def render_frame(self, draw_ball=True, show=True):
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

        if draw_ball:
            self.draw_ball()

        if show:
            self.leds.show()

    def update(self, now):
        if time.ticks_diff(now, self.last_update) < MG_UPDATE_MS:
            return
        self.last_update = now

        if self.phase == MG_PHASE_INTRO_PLAYERS:
            self.update_intro_players(now)
            return

        if self.phase == MG_PHASE_INTRO_BALL:
            if self.check_idle_end(now):
                return
            if self.demo:
                self.update_demo_ai(now)
            self.update_intro_ball(now)
            return

        if self.phase == MG_PHASE_GOAL:
            self.update_goal_celebration(now)
            return

        if self.phase == MG_PHASE_SCOREBOARD:
            self.update_scoreboard(now)
            return

        if self.phase == MG_PHASE_WIN_TRANSITION:
            self.update_win_transition(now)
            return

        if self.phase == MG_PHASE_GAMEOVER_SWEEP:
            self.update_gameover_sweep(now)
            if time.ticks_diff(now, self.goal_phase_start) >= MG_DEMO_IDLE_MS:
                self.start_demo(now)
            return

        if self.phase == MG_PHASE_RESTART_WAIT:
            self.render_frame()
            if time.ticks_diff(now, self.goal_phase_start) >= MG_GOAL_RESTART_DELAY_MS:
                self.start_intro_ball()
            return

        if self.check_idle_end(now):
            return
        if self.demo:
            self.update_demo_ai(now)
        for p in self.players:
            self.update_player(p, now)
        if self.update_ball(now):
            if self.demo:
                self.start_demo_goal(self.ball_pos <= 0.0, now)
            else:
                self.trigger_goal(self.ball_pos <= 0.0, now)
            return
        self.render_frame()


# ── Arranque ──────────────────────────────────────────────────────────
leds = Leds(NUM_LEDS)
buzzers = [Buzzer(pin) for pin in BUZZER_PINS]
Buzzer.link_slice(buzzers)  # GPIO0 y GPIO1: mismo slice de PWM (ver BUZZER_PINS)
buttons = [[DebouncedButton(p) for p in team] for team in BTN_PINS]

# Tira secundaria (GPIO14): marca fija de qué color es cada player, con el
# centro siempre blanco. No cambia con el juego, se deja puesta una sola vez.
light_signals = LightSignals()
light_signals.show_team_colors(TEAM_COLOR[0], TEAM_COLOR[1])

game = Metegol(leds, buzzers, NUM_LEDS, light_signals)

while True:
    now = time.ticks_ms()

    for team in range(2):
        for btn_idx in range(2):
            if buttons[team][btn_idx].poll():
                game.on_input(team, btn_idx)

    for b in buzzers:
        b.update(now)
    game.jingle.update(now)
    light_signals.update(now)

    game.update(now)
