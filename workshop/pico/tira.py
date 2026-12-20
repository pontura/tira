# La tira de LEDs, con nombres simples para usar en los pasos del taller.
#
#   tira.prender(posicion, color)   prende un LED
#   tira.apagar_todo()              apaga toda la tira
#   tira.mostrar()                  manda los cambios a la tira de verdad
#   tira.largo                      cuántos LEDs tiene (288)
#   tira.medio                      el LED del medio

from machine import Pin
import rp2
import array
import config

# Colores: (rojo, verde, azul), cada uno de 0 a 255.
APAGADO = (0, 0, 0)
BLANCO = (255, 255, 255)
ROJO = (255, 0, 0)
VERDE = (0, 255, 0)
AZUL = (0, 0, 255)
AMARILLO = (255, 200, 0)
VIOLETA = (180, 0, 255)
CELESTE = (0, 200, 255)
NARANJA = (255, 90, 0)


# Programa PIO que habla con los LEDs WS2812 (el mismo de metegolv2).
# Los chicos no necesitan leer esto.
@rp2.asm_pio(sideset_init=rp2.PIO.OUT_LOW, out_shiftdir=rp2.PIO.SHIFT_LEFT,
             autopull=True, pull_thresh=24)
def _ws2812():
    T1 = 2
    T2 = 5
    T3 = 3
    wrap_target()
    label("bitloop")
    out(x, 1)               .side(0)    [T3 - 1]
    jmp(not_x, "do_zero")   .side(1)    [T1 - 1]
    jmp("bitloop")          .side(1)    [T2 - 1]
    label("do_zero")
    nop()                   .side(0)    [T2 - 1]
    wrap()


class Tira:
    def __init__(self, largo, pin):
        self.largo = largo
        self.medio = largo // 2
        self._sm = rp2.StateMachine(0, _ws2812, freq=8_000_000, sideset_base=Pin(pin))
        self._sm.active(1)
        self._buf = array.array("I", [0] * largo)

    def prender(self, posicion, color):
        posicion = int(posicion)
        if 0 <= posicion < self.largo:  # fuera de la tira no se dibuja nada
            r, g, b = color
            r = int(r * config.BRILLO)
            g = int(g * config.BRILLO)
            b = int(b * config.BRILLO)
            self._buf[posicion] = (g << 16) + (r << 8) + b

    def apagar_todo(self):
        for i in range(self.largo):
            self._buf[i] = 0

    def mostrar(self):
        self._sm.put(self._buf, 8)


tira = Tira(config.LARGO_TIRA, config.PIN_TIRA)
