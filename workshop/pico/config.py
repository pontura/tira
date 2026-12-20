# Configuración de la consola del taller: pines y tamaño de la tira.
# Si cableás distinto, cambiá solo este archivo.

# Tira de LEDs: 2 metros, 144 LEDs por metro.
PIN_TIRA = 15
LARGO_TIRA = 288

# Brillo general (0.0 a 1.0). Bajo a propósito: 288 LEDs a pleno encandilan
# y piden mucha corriente.
BRILLO = 0.25

# Botones de los jugadores: 3 por jugador (izquierda, derecha, acción).
PINES_JUGADOR_1 = [2, 3, 4]
PINES_JUGADOR_2 = [6, 7, 8]

# Botones del tallerista: paso anterior y paso siguiente.
PIN_PASO_ANTERIOR = 10
PIN_PASO_SIGUIENTE = 11

# Los botones van entre el pin y GND, con la resistencia pull-up interna de la
# Pico: sin apretar el pin lee 1 y apretado lee 0.
VALOR_APRETADO = 0

# Cuántas veces por segundo se actualiza el juego.
CUADROS_POR_SEGUNDO = 60
