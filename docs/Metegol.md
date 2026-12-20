# Metegol

## Resumen

Metegol clásico llevado a la tira: 6 jugadores rojos contra 6 azules, cada uno representado por un único LED sobre un fondo verde casi negro, más una pelota (LED blanco) que rueda con fricción y que solo se puede patear en el momento justo. Gana el primer equipo que llega a 5 goles.

## Formación

- El arquero de cada equipo está fijo a 6 LEDs de su punta de la tira (rojo cerca del LED 0, azul cerca del último LED).
- 4 jugadores por equipo (`MG_TEAM_SIZE`, se puede volver a 6). Los jugadores de campo se reparten parejos entre los dos arqueros, con cada arquero acompañado de un defensor propio pegado a él, y recién después alternando equipos. De izquierda a derecha (R = rojo, A = azul): `R R A R A R A A` — arquero rojo, defensor rojo, delantero azul, delantero rojo, delantero azul, delantero rojo, defensor azul, arquero azul. Cada equipo: arquero + 1 defensor + 2 delanteros. (Con 6 por equipo: `R R A R A R A R A R A A`, arquero + 2 defensores + 3 delanteros.)

## Intro de arranque de partido

- Cada vez que arranca un partido nuevo (al entrar al juego y cada vez que termina uno con marcador 0-0 de nuevo), primero se ve la cancha vacía (grass + los 2 arcos, siempre en blanco 100% opaco en el primer y último LED) y los jugadores van saliendo caminando desde el centro de la tira hacia su lugar: primero los 2 arqueros, y después el resto de los jugadores de campo del más lejano al más cercano al centro (los delanteros de cada extremo salen antes que los defensores, que son los últimos en llegar). Suena una melodía mientras tanto.
- Los jugadores salen de a uno cada 0,2 segundos sin esperar a que el anterior haya llegado, así que se ven varios caminando superpuestos a la vez.
- Cuando el último jugador llega a su lugar, aparece la pelota en el centro y queda rebotando sola (sin fricción) entre los 2 jugadores más cercanos al centro (uno de cada equipo), sin salir disparada hacia ningún lado, hasta que alguno de esos jugadores logra patearla — recién ahí arranca el juego normal con la física y fricción de siempre.

## Cómo se juega

- Cada equipo maneja de a un grupo por vez: **arquero + defensores** o **los delanteros** (ver Controles). Los jugadores del grupo elegido se ven al 100% de opacidad y los del otro grupo del equipo al 20%, así siempre se ve con quiénes vas a patear.
- Cada jugador está en **reposo** (con el brillo de su grupo, 100% o 20%) o **pateando** (100% opaco). Arranca en reposo.
- Al apretar un botón, los 3 jugadores del grupo elegido hacen una secuencia de 3 movimientos, siempre sobre su propio LED de origen ("home"):
  1. **Amague**: retrocede 6 LEDs hacia su propio arco (los arqueros, 3), rápido al arrancar y frenando (mantiene el brillo de su grupo).
  2. **Patada**: se pone 100% opaco y avanza hacia el arco rival (lento → rápido → lento), terminando 6 LEDs pasado su posición original (los arqueros, 3).
  3. **Vuelta**: se atenúa a la mitad del brillo de su grupo y regresa a su posición original, lento al arrancar y acelerando; esta vuelta dura el doble que el amague o la patada.
- Mientras un jugador está en amague, patada o vuelta, ignora cualquier nuevo botón hasta terminar el ciclo completo y volver a reposo.
- Los 2 grupos de un mismo equipo son independientes: se puede cambiar de grupo y patear con el otro sin esperar a que el primero termine su animación.

## La pelota

- Tiene fricción: arranca fuerte y se va frenando de a poco, pero nunca llega a quedar completamente quieta — por debajo de cierta velocidad mínima sigue moviéndose muy despacio en la misma dirección hasta que alguien la vuelva a patear.
- Un jugador solo la patea si en ese instante está en el tramo de **patada** (100% opaco), todavía no le pegó en esa misma animación (un jugador nunca golpea la pelota dos veces en la misma patada) y el tramo que recorrió en ese frame se cruza con el que recorrió la pelota — en reposo, amague o vuelta la pelota lo ignora y pasa de largo. Se chequea el recorrido de ambos (no solo dónde terminan) para que ni la pelota ni el jugador se salten al otro cuando se mueven varios LEDs de golpe en un mismo frame. Al patearla, sale disparada hacia el arco rival de ese jugador (el lado contrario al de su propio arquero).
- La fuerza del golpe depende de dónde está la pelota respecto al home del jugador en el momento del contacto: si lo agarra justo en su LED de origen sale lo más fuerte posible, y cuanto más cerca del límite de su recorrido de patada (±6 LEDs del home, ±3 los arqueros) la golpee, más despacio sale. El delantero de más adelante de cada equipo (el más cerca del arco rival) le pega 1.3 veces más fuerte (`MG_TOP_FWD_POWER`).
- Si la pelota ya viaja hacia el mismo lado al que patea el jugador, esa fuerza se suma a la velocidad que ya traía (nunca se la resta); si venía detenida o yendo para el otro lado, la patada le fija esa velocidad directamente.
- Cada patada suena en el master con un sonido que arranca grave y cae a super grave (40 Hz): de la mitad al máximo de fuerza arranca en 220 Hz y dura 113 ms; de la mitad para abajo arranca en 140 Hz y dura 80 ms. Ya no se reenvía a los joysticks.

## Gol

- Si la pelota llega a cualquiera de los dos extremos de la tira, es gol para el equipo que atacaba ese lado y el juego se congela: ningún botón mueve a nadie hasta que termine todo el festejo y se vuelva a jugar.
- El equipo que anotó se va agrandando desde el home de cada uno de sus jugadores hasta cubrir toda la tira; mientras tanto, los LEDs del equipo que lo recibió se apagan en fade (lo que no llegue a taparse por el avance del otro equipo, se apaga solo). Además, desde el arco donde entró la pelota salen chispas blancas viajando hacia el centro, por encima de todo lo demás. Suena una melodía de festejo en el master mientras tanto.
- En cuanto termina de cubrirse toda la tira, se muestra el marcador (ver más abajo) con el gol recién anotado ya sumado.
- Si ese gol no cierra el partido, tras unos segundos los jugadores vuelven a su home (en reposo) y, un segundo después, la pelota vuelve a aparecer rebotando en el centro entre los 2 jugadores más cercanos — igual que en la intro de arranque — hasta que alguno la patea.

## Marcador y fin del partido

- El marcador son 10 slots de 5 LEDs cada uno, separados por 3 LEDs: los 5 del equipo rojo pegados al extremo izquierdo (su propio arco) y los 5 del equipo azul pegados al derecho, llenándose desde la punta hacia el centro a medida que cada equipo anota.
- Los slots todavía no anotados quedan completamente apagados; el slot del gol recién anotado titila entre su color y apagado mientras se muestra el marcador, acompañado de un tonito corto y descendente en el master cada vez que se enciende.
- El primer equipo que llena sus 5 slots gana el partido: el marcador se queda unos segundos en pantalla y después una wave del color del equipo ganador recorre toda la tira — del primer al último LED si ganó el azul, del último al primero si ganó el rojo — y en cuanto llega al final vuelve a arrancar del principio, en loop, hasta que se aprieta un botón. La primera vuelta arranca con toda la tira apagada y la wave la va "revelando" a su paso; de la segunda vuelta en adelante ya queda toda encendida tenue y la wave solo pasa por arriba. Los botones quedan totalmente inactivos durante esa primera vuelta; pasada esa primera vuelta, cualquier botón de cualquier equipo arranca un partido nuevo desde cero (marcador 0-0, con su propia intro de arranque).

## Controles

- **Girar el control** elige con qué grupo vas a patear, como una palanca de cambios automática, y se ve en la cancha (el grupo elegido al 100%, el otro al 20%):
  - Inclinado hacia **adelante**: quedan elegidos el arquero y los defensores del equipo de ese control.
  - Inclinado hacia **atrás**: quedan elegidos los delanteros.
  - Cada cambio de grupo suena distinto en el master: 2 notas graves descendentes para los defensores, 2 agudas ascendentes para los delanteros (solo durante el juego, para no pisar la música de la intro ni los festejos).
  - Hay una pequeña zona muerta alrededor del control plano (`MG_TILT_THRESHOLD`): ahí se mantiene el grupo que ya estaba elegido, para que el ruido del acelerómetro no haga titilar la selección.
- **Cualquiera de los 2 botones** patea con el grupo que esté elegido en ese momento.

## Modo 1 jugador (IA)

- Si al entrar al juego solo hay un control conectado, el equipo sin control pasa a jugarlo una IA básica; con los 2 controles conectados (o ninguno) se juega igual que siempre. La IA también puede patear la pelota que rebota en el centro durante la intro de arranque o tras un gol.
- La IA no es infalible, pero es bastante efectiva: cada ~80ms evalúa si la pelota está lo bastante cerca del home de alguno de sus jugadores en reposo y, si es así, patea con él con un 90% de probabilidad — de vez en cuando llega tarde o no reacciona, pero conecta la mayoría de las pelotas que le llegan cerca.
