from machine import Pin
import rp2
import array

# Mismo pin y mismo programa PIO que raspberry/tira/leds.py (timing WS2812 a
# 8MHz: T1=2, T2=5, T3=3), para que corra en el mismo mueble sin recablear.
PIN_NUM = 15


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


class Leds:
    """Tira WS2812 con API simple en RGB directo (sin paleta de colores por
    id, a diferencia de raspberry/tira/leds.py) porque Metegol necesita
    mezclar/escalar colores libremente (fades, crecimiento del festejo, etc)."""

    def __init__(self, num_leds):
        self.num_leds = num_leds
        self.sm = rp2.StateMachine(0, _ws2812, freq=8_000_000,
                                    sideset_base=Pin(PIN_NUM))
        self.sm.active(1)
        self.buf = array.array("I", [0 for _ in range(num_leds)])

    def set(self, i, r, g, b):
        if 0 <= i < self.num_leds:
            self.buf[i] = (g << 16) + (r << 8) + b

    def fill(self, r, g, b):
        c = (g << 16) + (r << 8) + b
        for i in range(self.num_leds):
            self.buf[i] = c

    def show(self):
        self.sm.put(self.buf, 8)
