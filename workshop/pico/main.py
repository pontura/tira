# Motor del taller: corre el paso actual y cambia de paso con los botones del
# tallerista (anterior / siguiente). Los chicos no necesitan leer este
# archivo: el código de cada paso está en los archivos pasoXX.py.
#
# Cada paso es un archivo con dos funciones:
#   empezar()      se llama una vez, cuando se entra al paso
#   cada_cuadro()  se llama 60 veces por segundo mientras el paso está activo

import time
import config
import botones
from tira import tira, BLANCO

# Los pasos del taller, en orden. Para sumar uno nuevo: crear el archivo y
# agregarlo a esta lista.
PASOS = [
    "paso00_hoja_en_blanco",
    "paso01_heroe",
    "paso02_moverse",
]

# Al cambiar de paso, la tira muestra su número unos instantes (un LED
# tenue por paso, desde el principio de la tira) antes de arrancarlo.
AVISO_DE_PASO_MS = 700


def cargar(numero):
    nombre = PASOS[numero]
    paso = __import__(nombre)
    print("Paso", numero, "-", nombre)
    return paso


def mostrar_numero(numero):
    tira.apagar_todo()
    for i in range(numero + 1):
        tira.prender(i * 3, (60, 60, 60))
    tira.mostrar()
    time.sleep_ms(AVISO_DE_PASO_MS)


def entrar(numero):
    mostrar_numero(numero)
    paso = cargar(numero)
    tira.apagar_todo()
    tira.mostrar()
    paso.empezar()
    return paso


actual = 0
paso = entrar(actual)
ms_por_cuadro = 1000 // config.CUADROS_POR_SEGUNDO

while True:
    inicio = time.ticks_ms()
    botones.leer_todos()

    if botones.paso_siguiente.se_apreto() and actual < len(PASOS) - 1:
        actual += 1
        paso = entrar(actual)
        continue
    if botones.paso_anterior.se_apreto() and actual > 0:
        actual -= 1
        paso = entrar(actual)
        continue

    paso.cada_cuadro()

    espera = ms_por_cuadro - time.ticks_diff(time.ticks_ms(), inicio)
    if espera > 0:
        time.sleep_ms(espera)
