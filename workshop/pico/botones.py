# Los botones de la consola, con nombres simples para usar en los pasos.
#
#   jugador1.izquierda.se_apreto()       True solo en el instante en que se aprieta
#   jugador1.izquierda.esta_apretado()   True todo el tiempo que se mantiene apretado
#
# Cada jugador tiene 3 botones: izquierda, derecha y accion.

from machine import Pin
import config


class Boton:
    def __init__(self, pin):
        self._pin = Pin(pin, Pin.IN, Pin.PULL_UP)
        self._antes = False   # cómo estaba en el cuadro anterior
        self._ahora = False

    def leer(self):
        # Lo llama main.py una vez por cuadro, antes de actualizar el juego.
        self._antes = self._ahora
        self._ahora = self._pin.value() == config.VALOR_APRETADO

    def esta_apretado(self):
        return self._ahora

    def se_apreto(self):
        return self._ahora and not self._antes

    def se_solto(self):
        return self._antes and not self._ahora


class Jugador:
    def __init__(self, pines):
        self.izquierda = Boton(pines[0])
        self.derecha = Boton(pines[1])
        self.accion = Boton(pines[2])
        self.botones = [self.izquierda, self.derecha, self.accion]


jugador1 = Jugador(config.PINES_JUGADOR_1)
jugador2 = Jugador(config.PINES_JUGADOR_2)

# Botones del tallerista (solo los usa main.py para cambiar de paso).
paso_anterior = Boton(config.PIN_PASO_ANTERIOR)
paso_siguiente = Boton(config.PIN_PASO_SIGUIENTE)

todos = jugador1.botones + jugador2.botones + [paso_anterior, paso_siguiente]


def leer_todos():
    for b in todos:
        b.leer()
