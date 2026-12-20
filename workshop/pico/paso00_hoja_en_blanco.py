# PASO 0: la hoja en blanco
#
# Todo juego arranca así: una pantalla vacía. Nuestra pantalla es una tira de
# 288 LEDs, todos apagados.
#
# Un juego tiene dos momentos:
#   empezar()      pasa una sola vez, al principio
#   cada_cuadro()  pasa 60 veces por segundo, todo el tiempo
#
# Por ahora no hacen nada: la tira queda apagada.

from tira import tira


def empezar():
    pass


def cada_cuadro():
    tira.apagar_todo()
    tira.mostrar()
