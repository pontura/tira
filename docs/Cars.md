# Cars

## Resumen

Juego en construcción, hermano de Racers: un auto recorre una pista infinita que "pasa" por debajo suyo. A diferencia de Racers, acá no hay ninguna mecánica de color — el auto acelera solo y el desafío es mantener el botón presionado exactamente mientras pasa por las curvas.

## Cómo se juega (por ahora)

- 2 jugadores, cada uno en su mitad de la tira: player 1 en la primera mitad (del LED 1 hacia el centro) y player 2 en la segunda, espejado (del último LED hacia el centro). Cada uno maneja su propio auto con su botón.
- La pista es la misma para los 2: las curvas y las marcas aparecen en exactamente los mismos lugares. Ambos arrancan a la misma velocidad y se van desfasando según cuán bien lo haga cada uno.
- El auto ocupa un solo LED, siempre blanco sólido (el verde/rojo del botón se ve en las chispas y el trazo, ver abajo) — pero a diferencia de Racers, no queda fijo en pantalla: funciona como su propio velocímetro. A velocidad 0 está en el primer LED de su mitad (el extremo de la tira); a medida que acelera se va deslizando hacia el centro, y al llegar al 100% de la velocidad máxima queda en el LED 20 de su mitad (la posición "de siempre"). Arranca detenido (velocidad 0).
- La pista mide 2000 LEDs. Arranca con una recta de 200 LEDs, y de ahí en más se alternan hasta el final (una curva que pasaría el final se corta ahí):
  1. **Curva**: un bloque de entre 5 y 30 LEDs (al azar), encendido entero en blanco al 5% para que se distinga de lejos.
  2. **Recta**: entre 30 y 100 LEDs (al azar) hasta la próxima curva.
- Marcas de distancia: una marca fija cada 5 LEDs, independientes de las curvas (si una cae dentro de una curva no se dibuja). Son cromáticas: su color depende de en qué parte de la pista están, recorriendo todo el espectro de colores de punta a punta de los 2000 LEDs — la pista pasa en fade por todos los colores. Siempre al 4% de opacidad, sin titilar.
- Perspectiva: la pista se ve desde el centro de la tira (lejos, el horizonte) hacia los extremos (cerca, donde está el auto). En los primeros 20 LEDs desde cada extremo la escala es la máxima y no cambia: 2 marcas consecutivas quedan a 10 LEDs de distancia. De ahí hacia el centro se va achicando de a poco, hasta que en el centro quedan juntas (una al lado de la otra). Las curvas siguen la misma escala: en el extremo se ven largas y en el centro cortas. El auto y sus chispas no tienen perspectiva.
- Llegada: después de los 2000 LEDs de pista dejan de salir marcas y curvas. Cuando ese tramo vacío llega al extremo de la mitad de un jugador (ya no queda ninguna marca a la vista), su auto deja de responder al botón y se desliza solo hasta el centro de la tira, con un movimiento que arranca muy rápido y termina muy lento, mientras se va apagando de 100% a 0%. En el centro queda esperando al otro. Cuando llegaron los 2, el próximo botón de cualquiera reinicia la carrera desde cero para ambos.
- El auto acelera solo, a un ritmo constante, hasta la velocidad máxima. El giroscopio no se usa.
- El único control es mantener presionado el botón (hold), y lo que importa es dónde está el frente del auto (dentro o fuera del bloque de la curva):
  - **Hold dentro de la curva**: bien — las chispas se pintan de verde, sigue acelerando, y deja un trazo verde en la pista.
  - **Sin hold dentro de la curva**: castigo.
  - **Hold fuera de la curva** (apretar antes de tiempo, o seguir apretando después de salir de la curva): castigo todo el tiempo que siga el hold fuera de la curva. No importa si el press empezó dentro o fuera: solo cuenta dónde está el auto en cada momento (un hold que arrancó afuera, al entrar a la curva pasa a verde).
  - Mientras dura el castigo, el auto deja de acelerar y desacelera (un tercio más fuerte que antes), sus chispas se pintan de rojo y deja un trazo rojo en la pista.
- El trazo (rojo o verde, al 40% de opacidad) queda pintado sobre las posiciones de la pista que pisó el auto y se va alejando hacia atrás con ella. Andando normal (blanco) no deja trazo.
- Por ahora el auto no choca nunca (antes chocaba al pasar una curva a más del 50% de la velocidad máxima; eso lo reemplaza el castigo). La secuencia de choque sigue en el código por si se vuelve a usar.
- Piso de velocidad: una vez que la velocidad pasó el 50% de la máxima en la carrera actual, ya no puede volver a bajar del 40% por más castigo que reciba.
- Mientras el auto está en movimiento, tira chispas hacia atrás todo el tiempo, con velocidad propia proporcional a la velocidad actual del auto — más rápido va, más rápido (y más "largas") se ven; en velocidad 0 no sale ninguna.

## Controles

- **Botón, player 1 y player 2**: cada uno, mantenerlo presionado mientras su auto pasa por una curva, y soltarlo fuera de ella.
