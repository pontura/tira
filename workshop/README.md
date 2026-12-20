# Taller TIRA: game design en una dimensión

Consola para un taller de game design con chicos de 9 a 15 años. Se arma un
juego paso a paso: cada paso es un archivo corto de código, y el resultado se
ve en vivo en una tira de 288 LEDs.

## Hardware

- **Raspberry Pi Pico** con MicroPython.
- **Tira WS2812B de 2 metros** (288 LEDs).
- **6 botones de jugadores:** 3 por jugador (izquierda, derecha, acción).
- **2 botones del tallerista:** paso anterior y paso siguiente.

Todos los pines están en `pico/config.py`:

| Qué | Pin |
|---|---|
| Datos de la tira | GPIO 15 |
| Jugador 1: izquierda, derecha, acción | GPIO 2, 3, 4 |
| Jugador 2: izquierda, derecha, acción | GPIO 6, 7, 8 |
| Paso anterior | GPIO 10 |
| Paso siguiente | GPIO 11 |

Los botones van entre el pin y GND (usa la resistencia pull-up interna).
`BRILLO` en `config.py` limita la intensidad de toda la tira (25% por
defecto): 288 LEDs a pleno encandilan y piden mucha corriente.

## Instalar

Copiar todos los archivos de `pico/` a la raíz de la Pico (por ejemplo con
Thonny). `main.py` arranca solo al prender la consola.

## Cómo se usa en el taller

- La consola arranca en el **paso 0** (la hoja en blanco).
- **Paso siguiente / paso anterior** cambian de paso. Al cambiar, la tira
  muestra unos instantes el número de paso (un LED tenue por paso) y después
  arranca el paso desde cero.
- Mientras tanto, en la compu se proyecta el archivo de ese paso. Cada paso es
  el anterior más unas pocas líneas nuevas, marcadas con `# NUEVO`.

## Los pasos

| Paso | Archivo | Qué se agrega |
|---|---|---|
| 0 | `paso00_hoja_en_blanco.py` | La tira apagada. Los dos momentos de un juego: `empezar()` y `cada_cuadro()` |
| 1 | `paso01_heroe.py` | El héroe: un LED en el medio. La idea de *posición* |
| 2 | `paso02_moverse.py` | Los botones mueven al héroe un LED por vez |

## Agregar un paso

1. Copiar el último `pasoXX_....py` con el número siguiente.
2. Agregar lo nuevo y marcarlo con `# NUEVO`.
3. Sumar el nombre del archivo a la lista `PASOS` en `main.py`.

## Lo que los chicos usan

```python
from tira import tira, BLANCO, ROJO, AZUL      # y VERDE, AMARILLO, VIOLETA, CELESTE, NARANJA
from botones import jugador1, jugador2

tira.prender(posicion, color)    # prende un LED
tira.apagar_todo()               # apaga toda la tira
tira.mostrar()                   # muestra los cambios
tira.largo, tira.medio           # 288 y 144

jugador1.izquierda.se_apreto()       # True solo en el instante en que se aprieta
jugador1.derecha.esta_apretado()     # True mientras se mantiene apretado
jugador1.accion.se_solto()           # True en el instante en que se suelta
```

`main.py`, `tira.py`, `botones.py` y `config.py` son el motor: los chicos no
necesitan leerlos.
