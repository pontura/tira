import time
import machine
import neopixel

# Tira secundaria del mueble (ver raspberry/tira/lightSignals.py): 23 LEDs en
# GPIO14, repartidos en 3 zonas — 9 LEDs para cada player (izquierda =
# player 1 / equipo 0, derecha = player 2 / equipo 1, mismo mapeo de GPIO que
# ya usa Metegol) y 5 LEDs de centro compartidos entre los 2.
PIN_NUM = 14
NUM_PIXELS = 23
LEFT_RANGE = range(0, 9)
CENTER_RANGE = range(9, 14)
RIGHT_RANGE = range(14, 23)

WHITE = (255, 255, 255)
OFF = (0, 0, 0)


class LightSignals:
    def __init__(self):
        self.strip = neopixel.NeoPixel(machine.Pin(PIN_NUM), NUM_PIXELS)
        self.team_colors = [WHITE, WHITE]
        self.flash_until = [None, None]  # ticks_ms() en que termina el destello de cada equipo (None = sin destello)

    # Marca fija el color de cada player (izquierda = equipo 0, derecha =
    # equipo 1) y deja el centro siempre blanco. No depende del estado del
    # juego ni de qué arco defiende cada equipo en la cancha — es solo una
    # referencia de "qué color sos" — asi que alcanza con llamarlo 1 vez al
    # arrancar.
    def show_team_colors(self, team0_color, team1_color):
        self.team_colors = [team0_color, team1_color]
        for i in CENTER_RANGE:
            self.strip[i] = WHITE
        self._paint(0, team0_color)
        self._paint(1, team1_color)
        self.strip.write()

    # Intro de arranque de partido: la zona de cada equipo se va pintando de
    # su color, desde el extremo de la tira hacia el centro, en proporcion a
    # cuantos de sus team_size jugadores ya llegaron a su lugar (arrived[team]):
    # con 4 por equipo, de a cuartos. Lo que falta queda apagado; el centro
    # recien se prende (blanco) cuando llegaron todos.
    def show_intro(self, arrived, team_size, colors):
        self.flash_until = [None, None]
        self.team_colors = [colors[0], colors[1]]
        for team in range(2):
            zone = LEFT_RANGE if team == 0 else RIGHT_RANGE
            # desde el extremo (exterior) hacia el centro
            leds = list(zone) if team == 0 else list(reversed(zone))
            lit = (len(leds) * arrived[team] + team_size // 2) // team_size
            for k, i in enumerate(leds):
                self.strip[i] = colors[team] if k < lit else OFF
        all_in = arrived[0] >= team_size and arrived[1] >= team_size
        for i in CENTER_RANGE:
            self.strip[i] = WHITE if all_in else OFF
        self.strip.write()

    # Prende en blanco la zona de un equipo durante dur_ms (cada patada que
    # conecta con la pelota, ver Metegol.check_kick_collisions); update()
    # la devuelve a su color. Si ya estaba en blanco, se extiende el tiempo.
    def flash(self, team, now, dur_ms):
        if self.flash_until[team] is None:
            self._paint(team, WHITE)
            self.strip.write()
        self.flash_until[team] = time.ticks_add(now, dur_ms)

    # Gol / marcador: la zona del equipo que anoto en color (on=True; blanco
    # por defecto, el del equipo en el titileo del marcador) o apagada
    # (on=False), y la del rival siempre apagada. Corta cualquier destello de
    # patada en curso, para que update() no le vuelva a pintar su color en el
    # medio. show_team_colors() la devuelve a la normalidad.
    def show_goal_blink(self, team, on, color=WHITE):
        self.flash_until = [None, None]
        self._paint(team, color if on else OFF)
        self._paint(1 - team, OFF)
        self.strip.write()

    # Pantalla de la wave del ganador: toda la tira (las 2 zonas de players y
    # el centro) del color del ganador. Corta cualquier destello de patada en
    # curso, para que update() no repinte el color de un equipo.
    # show_team_colors() la devuelve a la normalidad (centro blanco incluido).
    def show_winner(self, color):
        self.flash_until = [None, None]
        self._paint(0, color)
        self._paint(1, color)
        for i in CENTER_RANGE:
            self.strip[i] = color
        self.strip.write()

    def update(self, now):
        changed = False
        for team in range(2):
            until = self.flash_until[team]
            if until is not None and time.ticks_diff(now, until) >= 0:
                self.flash_until[team] = None
                self._paint(team, self.team_colors[team])
                changed = True
        if changed:
            self.strip.write()

    def _paint(self, team, color):
        for i in (LEFT_RANGE if team == 0 else RIGHT_RANGE):
            self.strip[i] = color
