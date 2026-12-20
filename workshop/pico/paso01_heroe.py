# PASO 1: el héroe
#
# Nuestro héroe es un LED prendido. Para saber dónde dibujarlo, el juego
# guarda su POSICIÓN: un número que dice en qué LED está.
#
# La tira va del LED 0 al LED 287. El del medio es el 144.

from tira import tira, BLANCO

heroe = 0   # la posición del héroe


def empezar():
    global heroe
    heroe = tira.medio   # NUEVO: el héroe arranca en el medio de la tira


def cada_cuadro():
    tira.apagar_todo()
    tira.prender(heroe, BLANCO)   # NUEVO: dibujamos al héroe
    tira.mostrar()
