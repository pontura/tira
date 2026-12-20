# BeachVolley

## Resumen

Vóley playa 2 contra 2 jugado sobre la tira de LEDs. Cada uno de los 2 controles maneja un equipo (azul o rojo); cada equipo tiene 2 jugadores, pero solo uno de ellos —el "manejado"— se mueve y toca la pelota, mientras el otro es un compañero fijo cerca de la red que recibe y arma automáticamente (nunca falla) los 2 pases intermedios de cada punto.

## Cómo se juega

- La red es un LED blanco en el centro de la tira. El fondo de la cancha es negro.
- Cada equipo tiene su color: equipo 1 (mitad izquierda) azul, equipo 2 (mitad derecha) rojo. Todo lo que pertenece a un equipo (su jugador manejado, su compañero fijo, sus casilleros del marcador) se pinta de ese color.
- Los 4 players (el compañero fijo y el manejado de cada equipo) se dibujan como un bloque de 2 LEDs. El compañero fijo queda siempre quieto a un puñado de LEDs de la red, sólido; el manejado (que es también su zona válida de pique) se mueve dentro de su mitad con la inclinación del control y titila rápido todo el tiempo para distinguirlo del compañero — salvo mientras está "recibiendo" (ver paso 1 de la secuencia de un punto), que crece a 6 LEDs y queda sólido.
- La pelota es blanca, 100% opaca, y se dibuja siempre por encima de todo lo demás. Tiene una sombra tenue y azul que viaja a velocidad constante mientras la pelota misma arranca lenta y se va acelerando durante todo el vuelo (nunca frena): por eso va siempre atrás de su sombra, y recién la alcanza justo en el instante del pique. La sombra se dibuja siempre por debajo de todo lo demás.
- Como el juego está filmado desde arriba, un globo que toma altura se ve más ancho (no más alto): la pelota crece en LEDs durante la primera mitad del vuelo y vuelve a achicarse en la segunda, con el punto más ancho a mitad de camino, y siempre vuelve a medir 1 solo LED en el instante exacto de picar. Cuánto crece depende solo de qué tan lento viaja ese vuelo en particular (distancia / tiempo): más lento, más alto (hasta un máximo de 5 LEDs de ancho en el pico); de cierta velocidad para arriba ya no crece nada y queda un vuelo raso.
- El saque funciona igual que en TiraTenis: el equipo que saca debe golpear en el momento justo mientras la pelota va y viene desde la posición de su jugador manejado (ver Controles). Una vez conectado el saque, arranca la secuencia de toques de ese punto.

### Secuencia de un punto

1. **Vuelo hacia el receptor**: la pelota viaja desde quien la mandó hacia la mitad del equipo rival. El único que puede recibirla es el jugador manejado de ese equipo, en su zona de pique — 2 LEDs de base, o 6 LEDs durante 1 segundo si aprieta su botón para "tirarse" a recibir (queda congelado, sin poder moverse, mientras dura). Si el pique cae dentro de esa zona la recepción se da por buena, sin ningún potenciómetro de por medio; si cae fuera, pierde el punto ese equipo.
2. **Pase al compañero**: apenas la recepción es buena, la pelota viaja sola —nunca falla, no chequea nada— hacia el compañero fijo de ese mismo equipo, cerca de la red. Es un pase lento a propósito, así que suele salir de globo (ver más arriba).
3. **Armado**: apenas llega al compañero, este arma automáticamente —tampoco falla— un segundo pase hacia un punto al azar en la propia mitad (entre un par de LEDs detrás de su posición y la mitad del propio campo). Recién cuando ESTE pase llega es que se chequea si el jugador manejado está a tiempo en su zona base de 2 LEDs (acá ya no cuenta la recepción): tuvo los 2 pases automáticos completos para moverse desde donde recibió.
4. **Remate**: si el manejado llegó a tiempo, la pelota queda quieta ahí esperando su golpe (ver Controles) — si no llegó a tiempo, pierde el punto ese equipo.
5. Un remate exitoso dispara un nuevo vuelo hacia el equipo rival, que pasa a ser el receptor — y la secuencia vuelve al paso 1 para ese equipo.

- Al perder el punto, el juego se congela un segundo: la pelota queda marcada en el LED exacto donde picó (o donde se la frenó, si se fue de la cancha en pleno vuelo), titilando en rojo, y los 2 jugadores del equipo que perdió (su manejado y su compañero fijo) se pintan de rojo sólido; el equipo que ganó se sigue viendo normal. Pasado ese segundo se muestra una pantalla de resultados (5 casilleros por equipo, en su color, que se llenan desde cada extremo hacia el centro, el punto recién anotado titilando con un tonito descendente) durante un segundo y medio, y recién ahí sigue el próximo saque.
- Gana la partida el primer equipo en llegar a 5 puntos: la mitad ganadora se rellena LED a LED en su propio color, y a continuación esa mitad se apaga de a LEDs aleatorios antes de que el juego reinicie solo.

## Controles

- **Inclinación adelante/atrás del control (eje Y)**: mueve al jugador manejado de tu equipo a lo largo de su mitad de la tira (más inclinación = más velocidad). El compañero fijo no se controla, siempre queda cerca de la red.
- **Recepción**: mientras la pelota viaja hacia tu equipo (el primer golpe desde que cambia de cancha), apretar cualquiera de los 2 botones manda al jugador manejado a "tirarse" a recibir: por 1 segundo su zona de pique crece de 2 a 6 LEDs, sólida (no titila) y sin poder moverse. Pasado ese segundo sin que llegue la pelota, vuelve solo a la normalidad y se puede volver a intentar.
- **Saque y remate**: los 2 son la misma animación (igual que la patada de Metegol: retroceso → pegada → vuelta) disparada con cualquiera de los 2 botones — el saque con un retroceso de 10 LEDs, el remate con uno de 5 (un golpe más corto y seco); dónde conecta dentro de la pegada decide la fuerza (más cerca del centro del recorrido, más fuerte). En el remate la pelota espera quieta en el punto donde llegó el armado: no hay límite de tiempo para conectar, pero si el jugador no está bien ubicado puede llegar a fallar el golpe.
  - El destino del remate siempre es un punto al azar en la mitad de atrás de la cancha rival (entre la mitad de su campo y su propio extremo) — la fuerza del contacto no cambia adónde llega, cambia cuánto tarda: floja (lejos del centro) = más lento = un globito bien desfasado de su sombra; fuerte (justo en el centro) = casi directo, apenas desfasado de la sombra, aunque llegue al mismo punto.
- Tanto el saque como el remate largan una lluvia de chispas verdes desde el punto de contacto, hacia el lado contrario al que sale la pelota.

## Modo 1 jugador (IA)

- Si al entrar al juego solo hay un control conectado, el equipo sin control pasa a jugarlo una IA básica; con los 2 controles conectados (o ninguno) se juega igual que siempre. Esta detección se repite cada medio segundo durante toda la partida.
- La IA persigue la pelota todo el tiempo (más lento cuanto más cerca esté, más rápido cuanto más lejos, con techo de velocidad) y se detiene mientras está en medio de un golpe animado o "recibiendo". Cada vez que le toca algo (sacar, tirarse a recibir, o rematar), lo intenta ~85% de las veces.
