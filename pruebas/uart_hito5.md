# Prueba en placa de los comandos UART

Extracto de la consola compartida por el equipo en la prueba de MANUAL. Se usó MCU-Link VCOM a 115200 baudios.

```text
---- Sent utf8 encoded message: "TEMP\r" ----
OK
TEMP,29.8,349.3
---- Sent utf8 encoded message: "MEAS\r" ----
OK
D,42888,0.0,6.7,29.9
---- Sent utf8 encoded message: "STATUS\r" ----
OK
STATUS,MANUAL,0.0,200,29.9
---- Sent utf8 encoded message: "STOP\r" ----
OK
D,79788,0.0,6.7,29.9
```

El equipo observó que STOP detiene el giro en curso y que una nueva orden permite volver a mover el motor.

## PA-1. Arranque

El monitor mostró SonarStep y Modo: MANUAL. La primera lectura con temperatura válida apareció a **1,099 s** del arranque, dentro del límite de 3 s.

```text
SonarStep
Modo: MANUAL
D,1099,0.0,10.0,31.3
D,1199,0.0,10.0,31.3
D,1299,0.0,10.0,31.3
```

## PA-2. Movimiento a 135° por el teclado

La consola registra la secuencia A, 1, 3, 5, # en MANUAL. El primer registro a **135,0°** apareció a los **14999 ms**. El equipo detuvo la captura después de observar que el motor había parado. También reportó que el LCD mostró A:135 antes de la prueba sin eco.

Extracto de las pulsaciones y la llegada.

```text
A
D,1399,0.0,60.1,32.0
1
D,3099,0.0,59.2,32.1
3
D,4399,0.0,60.1,32.0
5
D,4799,0.0,60.1,32.1
#
D,5799,0.0,60.5,32.1
```

```text
D,14899,134.0,9.3,32.0
D,14999,135.0,9.3,31.9
D,15099,135.0,9.3,31.9
D,15199,135.0,9.3,31.9
```

## PA-3. Objeto a 50 cm durante 10 s

La ventana de **277899 a 287899 ms** contiene **101 lecturas en 10,0 s**. Todas quedaron entre **49,7 y 51,0 cm**, dentro del intervalo exigido de 49 a 51 cm. La captura completa dura **64,8 s**, conserva sus **649 lecturas** y contiene **9 valores fuera de rango**, todos anteriores al tramo estable de 31,3 s que empieza en 277899 ms. [CSV completo de PA-3](pa03_distancia_50cm.csv)

## PA-4. Ausencia de eco

La pantalla mostró **FALLA** y **D:---.-cm A:0°** mientras el ultrasónico apuntaba al vacío. El monitor siguió publicando mediciones sin eco y respondió **OK** al comando **STATUS**, que devolvió **FALLA**. Con esta repetición se verificaron las dos condiciones de PA-4.

[Foto del LCD durante la repetición](pa04_lcd_sin_eco.jpeg).

```text
D,364899,0.0,---,31.2
D,364999,0.0,---,31.3
D,365099,0.0,---,31.2
D,365199,0.0,---,31.2
D,365299,0.0,---,31.3
D,365399,0.0,---,31.3
D,365499,0.0,---,31.3
D,365599,0.0,---,31.3
D,365699,0.0,---,31.2
D,365799,0.0,---,31.3
D,365899,0.0,---,31.3
D,365999,0.0,---,31.1
---- Sent utf8 encoded message: "STATUS\r" ----
OK
STATUS,FALLA,0.0,17,31.1
D,366099,0.0,---,31.2
```

En una prueba física posterior hubo diez lecturas consecutivas sin eco entre 6380 y 7280 ms. El LCD mostró **FALLA** y el equipo observó que el LED de estado parpadeaba en rojo. El sensor volvió a obtener distancias válidas y el comando `STATUS` respondió `OK` y `STATUS,FALLA,0.0,200,30.3`.

**Resultado: PA-4 aprobada en la repetición en placa.**

## PA-7. Paro y recuperación

El equipo pulsó SW2 durante BARRIDO y observó que el motor se detuvo. El comando RESET recuperó el sistema. La consola registró FALLA SW2 y respondió OK al comando de recuperación.

```text
FALLA SW2
D,3399,0.0,58.7,31.4
D,3499,0.0,58.6,31.3
```

```text
D,6999,0.0,59.9,31.3
D,7099,0.0,59.4,31.4
---- Sent utf8 encoded message: "RESET\r" ----
OK
```

## Apagado del tono y del LED al cruzar el umbral

1. Conectar el zumbador pasivo o el amplificador y abrir el monitor UART a 115200 baudios. Ajustar el potenciómetro hasta que STATUS muestre un umbral intermedio, por ejemplo, 20 cm.
2. Activar ALARMA con la tecla C o MODE ALARM. Mantener el sensor fijo y colocar un objeto plano a unos 10 cm. Confirmar el eco en el CSV, la línea ALARMA ACTIVA, el tono y el canal rojo encendido.
3. Alejar el mismo objeto hasta unos 40 cm y mantenerlo frente al sensor. Comprobar que el CSV sigue mostrando una distancia válida por encima del umbral, que aparece ALARMA INACTIVA y que se apagan el tono y el canal rojo. STATUS debe seguir indicando ALARMA.
4. Acercar de nuevo el objeto y comprobar que se reactivan el tono y el canal rojo. Registrar la consola y, si es posible, un video corto de las transiciones.

## Resultado en placa de PA-6

El equipo ajustó el umbral a **25 cm** y seleccionó ALARMA con **C**. En la prueba física, el equipo oyó el tono del buzzer y vio encenderse el canal rojo del LED con el objeto a **10,0 cm**, por debajo del umbral. Al alejar el objeto por encima de **25 cm**, comprobó que el buzzer dejó de sonar y que el canal rojo del LED se apagó. En la consola, la última lectura por debajo del umbral fue **18,3 cm** y la primera por encima fue **58,3 cm**, seguida de ALARMA INACTIVA. El barrido angular se mantuvo detenido en **0,0°**.

Extractos del monitor serial al activar ALARMA y al alejar el objeto.

```text
D,1299,0.0,10.0,31.3
Modo: ALARMA
D,1399,0.0,10.0,31.3
ALARMA ACTIVA
D,1499,0.0,10.0,31.3
```

```text
D,20399,0.0,8.6,31.3
D,20499,0.0,13.9,31.3
D,20599,0.0,18.3,31.3
D,20699,0.0,58.3,31.4
ALARMA INACTIVA
D,20799,0.0,58.7,31.3
```

**Resultado: PA-6 aprobada en placa.**

## PA-5. Barrido con tres objetos

Se realizó un barrido en placa con el sensor ultrasónico montado en el eje del motor. Se colocó un objeto de frente y uno a cada lado, en los ángulos físicos de referencia **−90°, 0° y +90°**. Al partir del extremo izquierdo, esas posiciones corresponden a **0°, 90° y 180°** en el firmware.

**Método de medición.** Se centró el transportador en el eje de giro del motor y se alineó su marca de **0°** con la dirección inicial del sensor. Durante el barrido se leyó en el transportador el ángulo físico del sensor al detectar cada objeto.

**Observación en campo.** Durante el recorrido se detectaron los tres objetos en las direcciones esperadas. El equipo reportó estos ángulos medidos en la escala de 0° a 180°.

| Ángulo de referencia | Ángulo medido en campo | Error absoluto |
| ---: | ---: | ---: |
| 0° | 1° | 1° |
| 90° | 92° | 2° |
| 180° | 180° | 0° |

**Resultado: PA-5 aprobada en la prueba de campo.** La desviación máxima medida con el transportador fue de **2°**, dentro de la tolerancia de **±5°**. Los ángulos de la tabla son mediciones de campo reportadas por el equipo. El CSV del modo BARRIDO etiqueta cada punto con su ángulo programado en incrementos de 5°.

La traza de 37 puntos enlazada abajo corresponde a la prueba de tiempo de barrido M5.

[Traza del barrido de 37 puntos](m5_barrido_4ms.csv).
