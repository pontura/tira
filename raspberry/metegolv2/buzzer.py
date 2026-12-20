from machine import Pin, PWM
import random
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
        self.sweep_noise = 0.0
        self.freq = 0
        self.volume = 0.0
        # Otros Buzzer en el mismo slice de PWM del RP2040 (slice = gpio // 2):
        # comparten la frecuencia, asi que lo que cambie uno le cambia el
        # tono al otro. Ver link_slice().
        self.siblings = []

    def tone(self, freq, volume=1.0):
        if freq < 40:
            freq = 40
        elif freq > 20000:
            freq = 20000
        if volume < 0.0:
            volume = 0.0
        elif volume > 1.0:
            volume = 1.0
        self.freq = int(freq)
        self.volume = volume
        self.pwm.freq(self.freq)
        self.pwm.duty_u16(int(volume * 65535))
        self.active = True

    def off(self):
        self.pwm.duty_u16(0)
        was_sweeping = self.sweep_from is not None
        self.active = False
        self.off_at = 0
        self.sweep_from = None
        # Si este buzzer venia barriendo la frecuencia del slice (golpe) y el
        # otro del mismo slice sigue sonando (ej. una nota de la melodia),
        # el otro quedo arrastrado a la ultima frecuencia del barrido (super
        # grave): se le devuelve la suya, si no queda ese grave colgado hasta
        # su proxima nota.
        if was_sweeping:
            for b in self.siblings:
                if b.active and b.sweep_from is None:
                    b.pwm.freq(b.freq)
                    b.pwm.duty_u16(int(b.volume * 65535))

    # Marca a estos Buzzer como del mismo slice de PWM (ver siblings).
    @staticmethod
    def link_slice(buzzers):
        for b in buzzers:
            b.siblings = [o for o in buzzers if o is not b]

    def play(self, freq, volume, dur_ms, now):
        self.sweep_from = None  # cancela cualquier barrido en curso
        self.tone(freq, volume)
        self.off_at = time.ticks_add(now, dur_ms)

    # Tono con la frecuencia bajando de freq_from a freq_to a lo largo de
    # dur_ms (para efectos tipo "sonido descendente"). noise (0..1) agrega
    # ruido: en cada update la frecuencia se corre al azar hasta +-noise
    # (fraccion) de la que le tocaria en el barrido.
    def play_sweep(self, freq_from, freq_to, volume, dur_ms, now, noise=0.0):
        self.sweep_from = freq_from
        self.sweep_to = freq_to
        self.sweep_start = now
        self.sweep_dur = dur_ms
        self.sweep_noise = noise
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
            if self.sweep_noise > 0.0:
                freq *= 1.0 + (random.random() * 2.0 - 1.0) * self.sweep_noise
            self.pwm.freq(int(freq) if freq >= 40 else 40)
        if self.active and self.off_at and time.ticks_diff(now, self.off_at) >= 0:
            self.off()
