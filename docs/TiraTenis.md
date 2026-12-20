# TiraTenis

## Resumen

Un tenis 1 contra 1 jugado sobre la tira de LEDs: cada player controla un único LED en su mitad de la tira, con una "red" fija en el centro. La pelota rebota entre ambos lados hasta que alguien falla el golpe o deja que la pelota pase.

## Cómo se juega

- El fondo de la cancha es rojo casi apagado (~5% de opacidad), no negro puro.
- La tira se divide en dos mitades por una red (LED gris apagado en el centro).
- Cada player mueve su LED (blanco) dentro de su mitad.
- Cuando le toca sacar, el player debe golpear en el momento justo mientras la pelota (amarilla) va y viene desde su posición.
- Durante el rally, el player puede intentar golpear en cualquier momento; si la pelota está donde corresponde durante el golpe (ver Controles), la devuelve. Si no, pierde el punto.
- Al perder el punto, la pelota se pone roja mientras termina su recorrido y enseguida toda la mitad del player que perdió se pone roja; un instante después esa mitad se apaga de a LEDs aleatorios (rápido). En cuanto termina de apagarse se muestra una pantalla de resultados (igual que el marcador de Metegol: 5 slots por player que se llenan desde cada extremo hacia el centro, el punto recién anotado titilando con un tonito descendente) durante un segundo y medio, y recién ahí sigue el próximo saque.
- Gana la partida el primer player en llegar a 5 puntos: la última pantalla de resultados que se muestra ya refleja el partido ganado, y a continuación arranca la animación de cierre (wave) y el juego reinicia solo.

## Controles

- **Inclinación adelante/atrás del control (eje Y)**: mueve al player a lo largo de su mitad de la tira (más inclinación = más velocidad).
- **Golpe (saque o rally)**: apretar cualquiera de los 2 botones dispara siempre la misma animación, con los mismos tiempos que la patada de Metegol:
  1. **Retroceso**: sale un segundo LED que retrocede 10 LEDs hacia el propio extremo de la cancha, rápido al arrancar y frenando. En este tramo la pelota nunca impacta.
  2. **Pegada**: ese LED avanza 20 LEDs hacia la red (lento → rápido → lento), pasando por la posición original del player y terminando 10 LEDs adelantado. Acá sí puede impactar contra la pelota.
  3. Si **conecta**: el LED queda congelado un instante (0,2s) justo en el punto de contacto, y ahí la animación se resetea directo a la posición original del player (sin vuelta suave). Si **no conecta** (pasó de largo las 20 LEDs sin cruzarse con la pelota), **vuelve** de la forma normal: el LED regresa a la posición original del player, lento al arrancar y acelerando.
  - Mientras dura toda esta animación el player queda inactivo: no se mueve ni puede iniciar otro golpe hasta que termine.
  - La pelota nunca se pausa durante el golpe: sigue su trayectoria normal en paralelo, y si en algún instante de la fase de pegada se cruza con ese segundo LED, ahí conecta.
  - Un player no puede conectar 2 veces seguidas: después de pegarle, tiene que devolvérsela el otro antes de que pueda volver a tocarla (el saque es la excepción, siempre arranca el punto). Igual puede seguir haciendo el gesto del golpe mientras tanto, simplemente no le va a pegar a la pelota.
  - Dónde conecta dentro de la pegada decide el tipo de golpe: si todavía no llegó a la posición original del player (la primera mitad del recorrido) sale de **globo**; si ya la pasó (la segunda mitad, más cerca de la red) sale de **drive**. Cuanto más cerca del centro del recorrido (la posición original del player) sea el contacto, más fuerte sale; cuanto más cerca de cualquiera de los 2 extremos, más débil.
  - El drive viaja prácticamente a velocidad constante (arranca apenas, casi imperceptiblemente, más lento que el resto del recorrido); el globo en cambio acelera fuerte durante todo el vuelo, dándole esa sensación de "vuelo" más marcada.
  - Un golpe conectado larga una lluvia de chispas desde el punto de contacto hacia el lado contrario al que sale la pelota; el color de esas chispas es lo que indica qué tipo de golpe fue: verde para drive, azul para globo.
  - Un globo pasa la primera mitad de su vuelo demasiado alto para devolverlo: en ese tramo la pelota se ve naranja en vez de amarilla, y se va agrandando y achicando (3 LEDs subiendo, 5 LEDs en el punto más alto, 3 LEDs bajando) antes de volver a bajar a altura normal (1 solo LED amarillo, igual que un drive). Mientras está alta ningún golpe le pega, por más que el swing se cruce con su posición: hay que esperar a que baje y vuelva a medir 1 solo LED.

## Modo 1 jugador (IA)

- Si al entrar al juego solo hay un control conectado, el player sin control pasa a jugarlo una IA básica; con los 2 controles conectados (o ninguno) se juega igual que siempre. Esta detección se repite cada medio segundo durante toda la partida (no solo una vez al entrar), así que también reacciona si un control tarda en mandar su primer paquete o si se prende/apaga sobre la marcha.
- La IA no es infalible: persigue la pelota todo el tiempo (más lento cuanto más cerca esté, más rápido cuanto más lejos, con techo de velocidad, y se detiene mientras está en medio de un golpe), pero al sacar y al intentar el golpe en el rally solo lo intenta ~85% de las veces que la pelota está cerca (y nunca lo intenta si ya le pegó ella la última vez: respeta la misma regla de alternancia que un player humano) — el contacto real (y si sale de lob o drive) se decide igual que para cualquier player, según dónde la agarra el segundo LED durante la pegada.
