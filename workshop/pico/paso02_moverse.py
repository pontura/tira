# PASO 2: moverse
#
# Mover al héroe es cambiar su posición:
#   restarle 1 lo mueve un LED hacia la izquierda
#   sumarle 1 lo mueve un LED hacia la derecha
#
# Cada vez que el jugador aprieta un botón, el héroe da un paso.

from tira import tira, BLANCO
from botones import jugador1

heroe = 0   # la posición del héroe


def empezar():
    global heroe
    heroe = tira.medio


def cada_cuadro():
    global heroe

    # NUEVO: los botones mueven al héroe
    if jugador1.izquierda.se_apreto():
        heroe = heroe - 1
    if jugador1.derecha.se_apreto():
        heroe = heroe + 1

    tira.apagar_todo()
    tira.prender(heroe, BLANCO)
    tira.mostrar()
