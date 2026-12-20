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


class LightSignals:
    def __init__(self):
        self.strip = neopixel.NeoPixel(machine.Pin(PIN_NUM), NUM_PIXELS)

    # Marca fija el color de cada player (izquierda = equipo 0, derecha =
    # equipo 1) y deja el centro siempre blanco. No depende del estado del
    # juego ni de qué arco defiende cada equipo en la cancha — es solo una
    # referencia de "qué color sos" — asi que alcanza con llamarlo 1 vez al
    # arrancar.
    def show_team_colors(self, team0_color, team1_color):
        for i in LEFT_RANGE:
            self.strip[i] = team0_color
        for i in CENTER_RANGE:
            self.strip[i] = WHITE
        for i in RIGHT_RANGE:
            self.strip[i] = team1_color
        self.strip.write()
