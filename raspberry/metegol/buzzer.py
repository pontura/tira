from machine import Pin, PWM
import time

# Mismo esquema que raspberry/tira/audioSource.py: un PWM por jugador
# (GPIO0 = equipo 0, GPIO1 = equipo 1), tonos generados con freq()/duty_u16()
# en vez de clips grabados. A diferencia de esa versión (que hace Play/OnUpdate
# con curvas de frecuencia por efecto), acá cada sonido es un tono corto con
# un "apagado" programado, suficiente para las patadas y el gol de Metegol.


class Buzzer:
    def __init__(self, pin):
        self.pwm = PWM(Pin(pin))
        self.pwm.duty_u16(0)
        self.off_at = 0
        self.active = False
        self.sweep_from = None  # None = no hay barrido de frecuencia en curso
        self.sweep_to = 0
        self.sweep_start = 0
        self.sweep_dur = 0

    def tone(self, freq, volume=1.0):
        if freq < 40:
            freq = 40
        elif freq > 20000:
            freq = 20000
        if volume < 0.0:
            volume = 0.0
        elif volume > 1.0:
            volume = 1.0
        self.pwm.freq(int(freq))
        self.pwm.duty_u16(int(volume * 65535))
        self.active = True

    def off(self):
        self.pwm.duty_u16(0)
        self.active = False
        self.off_at = 0
        self.sweep_from = None

    def play(self, freq, volume, dur_ms, now):
        self.sweep_from = None  # cancela cualquier barrido en curso
        self.tone(freq, volume)
        self.off_at = time.ticks_add(now, dur_ms)

    # Tono con la frecuencia bajando de freq_from a freq_to a lo largo de
    # dur_ms (para efectos tipo "sonido descendente").
    def play_sweep(self, freq_from, freq_to, volume, dur_ms, now):
        self.sweep_from = freq_from
        self.sweep_to = freq_to
        self.sweep_start = now
        self.sweep_dur = dur_ms
        self.tone(freq_from, volume)
        self.off_at = time.ticks_add(now, dur_ms)

    def update(self, now):
        if self.sweep_from is not None:
            t = time.ticks_diff(now, self.sweep_start) / float(self.sweep_dur)
            if t < 0.0:
                t = 0.0
            elif t > 1.0:
                t = 1.0
            freq = self.sweep_from + (self.sweep_to - self.sweep_from) * t
            self.pwm.freq(int(freq) if freq >= 40 else 40)
        if self.active and self.off_at and time.ticks_diff(now, self.off_at) >= 0:
            self.off()
