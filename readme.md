# Práctica 2L C3-2026 — SonarStep

**Asignatura:** Microcontroladores

**Equipo:** Jorge Alberto Ortiz Nieves, Thalia Aminisha Pimentel Suarez, Joseph Emmanuel Ramirez Santana
**Placa:** NXP FRDM-MCXA156 (Cortex-M33)

**Entorno:** MCUXpresso for VS Code y MCUXpresso SDK

**Lenguaje:** C99 o C11

**Estado de implementación:** el firmware parte del ejemplo `led_blinky` de NXP. El mapa recoge las reservas de pines del diseño. Los criterios de cierre y las métricas quedan pendientes de validación en la placa.

## Objetivo

Construir un radar ultrasónico que oriente un HC-SR04 con un motor paso a paso, mida la distancia con compensación por temperatura y muestre los datos en un LCD y por UART. Un potenciómetro ajusta el umbral de alarma y el DAC entrega un voltaje proporcional a la distancia o genera el tono de alarma. La aplicación integra GPIO, ADC, DAC, I2C, UART y TIMER.

## 1. Hardware y mapa de pines

Desconectar la alimentación antes de cambiar el cableado. Compartir GND entre la placa, la fuente del motor, el HC-SR04 y el LCD. Antes de energizar, comprobar que **ninguna señal de 5 V llegue directamente al MCU**.

| Señal                             | Pin del MCU   | Conector físico       | Periférico            | Dirección / conexión                                     |
| --------------------------------- | ------------- | --------------------- | --------------------- | -------------------------------------------------------- |
| Consola TX / RX                   | P0_3 / P0_2   | MCU-Link VCOM         | LPUART0               | Salida / entrada                                         |
| Temperatura SDA / SCL             | P0_16 / P0_17 | P3T1755 U5 integrado  | LPI2C0                | Bus I2C, dirección de 7 bits `0x48`                      |
| Paro de emergencia                | P1_7          | SW2 integrado         | GPIO, IRQ por flanco  | Entrada                                                  |
| Estado del sistema                | Por confirmar | LED RGB D12 integrado | GPIO                  | Salidas RGB                                              |
| Teclado R1 / R2 / R3 / R4         | P2_7 / P2_20 / P3_11 / P3_10 | J3-1 / J3-3 / J3-5 / J3-7 | GPIO | Salidas de escaneo |
| Teclado C1 / C2 / C3 / C4         | P3_9 / P3_8 / P3_7 / P3_6    | J3-9 / J3-11 / J3-13 / J3-15 | GPIO | Entradas con pull-up |
| LCD SDA | P3_28 | J5-6 (SDA) | LPI2C3 | Datos bidireccionales mediante adaptación de nivel |
| LCD SCL | P3_27 | J5-5 (SCL) | LPI2C3 | Reloj I2C mediante adaptación de nivel |
| LCD VCC / GND | No aplica | J5-7 (5V0) / J5-8 (GND) | Alimentación | 5 V si el módulo es de 5 V; tierra común |
| HC-SR04 multimodo SDA / SCL | P3_28 / P3_27 | J5-6 / J5-5 | LPI2C3 | Dirección de 7 bits `0x57`, bus compartido con el LCD |
| Motor IN1 / IN2 / IN3 / IN4 | P3_16 / P3_15 / P3_14 / P3_13 | J1-7 / J1-9 / J1-11 / J1-13 | GPIO3, tick CTIMER0 | Salidas hacia ULN2003, en bajo al arrancar |
| Cursor del potenciómetro de 10 kΩ | Por asignar   | Por asignar           | ADC                   | Entrada, extremos a 3.3 V y GND                          |
| Salida analógica y tono           | Por asignar   | Por asignar           | DAC                   | Salida hacia instrumento, zumbador pasivo o amplificador |

- **Cableado del teclado:** usar la hilera de pines impares de J3. Desde J3-1, el orden es R1, R2, R3, R4, C1, C2, C3 y C4. Confirmar el orden del conector del teclado con su ficha o con un multímetro en continuidad antes de cablear. [Manual UM12121, figura 16](https://www.nxp.com/docs/en/user-manual/UM12121.pdf#page=25)
- Seleccionar el modo I2C según la revisión del ultrasónico. Conectar ECHO/TX/SDA a J5-6 y TRIG/RX/SCL a J5-5, del lado de 3.3 V del adaptador de nivel del LCD, con tierra común y pull-ups a 3.3 V. Confirmar que el módulo sea compatible con la tensión del bus.
- Alimentar el motor mediante el ULN2003 con 5 V, preferiblemente de una fuente externa. Si se usa el 5 V de la placa, documentar la corriente medida. No usar el pin de 3.3 V para el motor.
- **LCD HD44780 16×2 con adaptador I2C:** reservar LPI2C3 (P3_28 SDA y P3_27 SCL, J5-6 y J5-5), compartido con el ultrasónico de dirección `0x57`. Bus a 100 kHz, reloj FRO12M de 12 MHz, modo maestro. Confirmar el modelo del expansor y su dirección de 7 bits en placa (habitualmente `0x27` o `0x3F` para PCF8574/PCF8574A). RS, E y D4–D7 se controlan desde el expansor en modo de 4 bits; RW se mantiene en 0 mediante el expansor, no se cablea al MCU. No conectar RW a GND directamente si está unido a una salida del adaptador. Ajustar el contraste con el potenciómetro del módulo.
- Si el adaptador se alimenta a 5 V, usar un conversor bidireccional I2C de 3.3 V a 5 V con pull-ups al voltaje correspondiente de cada lado; conectar LV a 3.3 V (J6-7, VDD_BOARD en configuración de 3.3 V), HV a 5 V y compartir GND. No conectar SDA/SCL con pull-ups a 5 V directamente al MCU. [Manual UM12121, figura 17](https://www.nxp.com/docs/en/user-manual/UM12121.pdf#page=26)
- El equipo solo dispone de un LCD HD44780 con adaptador I2C. El profesor aceptó este montaje para el requisito GPIO-02. El HD44780 opera en modo de 4 bits y el expansor maneja sus señales GPIO.
- En el Hito 1, completar y contrastar el mapa con el pin mux y el manual de la placa. Para cada señal, registrar el pin del MCU, header y número, periférico y canal, y dirección. Registrar también reloj e IRQ donde correspondan. [Manual UM12121 de NXP](https://www.nxp.com/docs/en/user-manual/UM12121.pdf)

## 2. Importación, compilación y carga

1. Importar la carpeta raíz en **MCUXpresso for VS Code** con **Import MCUXpresso for VS Code Project**. Asociar el SDK para FRDM-MCXA156 y la cadena ARM GCC. Cada integrante conserva su propio `mcux_include.json` y la configuración de VS Code fuera de Git. Antes de compilar por terminal, comprobar que existe ese archivo local y que `SdkRootDirPath`, `ARMGCC_DIR` y `MCUX_VENV_PATH` apuntan a las herramientas de su equipo. `SdkRootDirPath` apunta a la carpeta que contiene `mcuxsdk`. [Guía de importación de NXP](https://docs.mcuxpresso.nxp.com/mcux-vscode/26.09/Project-Management.html#import-existing-project)

2. Desde la raíz del proyecto, usar los [presets de CMake](CMakePresets.json).

   ```powershell
   cmake --preset debug
   cmake --build --preset debug
   ```

3. Conectar el USB de **MCU-Link**, programar la placa desde **Debug** en VS Code y abrir MCU-Link VCOM a **115200 baudios, 8N1, sin control de flujo**.

## 3. Plan de implementación en serie

Trabajar con un solo hito activo. Cada integrante toma el commit de cierre anterior, comprueba que puede compilarlo y ejecuta sus pruebas de cierre antes de pasar el turno. Completar las casillas al validar en la placa. Todos los integrantes deben aportar commits.

En cada relevo, registrar el **responsable, hash del commit, configuración o cableado que cambió, pasos de prueba, resultado y pendientes**. Guardar ese registro junto con la evidencia de cada hito y consolidar en el README el mapa final y los resultados al preparar la entrega. Si una prueba de cierre falla, dejar el fallo reproducible y resolverlo antes de usar ese hito como base del siguiente.

| Hito | Resultado que deja listo |
| --- | --- |
| [Base, UART, teclado y LCD](#hito-1-base-uart-teclado-y-lcd) | Consola y controles locales listos para mostrar mediciones. |
| [Distancia y temperatura](#hito-2-distancia-y-temperatura) | Distancia compensada y temperatura visibles en el LCD. |
| [Motor y paro de emergencia](#hito-3-motor-y-paro-de-emergencia) | Movimiento a un ángulo y paro inmediato por SW2. |
| [Umbral por ADC y salida por DAC](#hito-4-umbral-por-adc-y-salida-por-dac) | Los seis periféricos demostrados por separado. |
| [Integración y métricas](#hito-5-integración-y-métricas) | Modos, protocolo y fallas integrados, con resultados PA-1 a PA-7 y M1 a M6. |
| [Demostración y entrega](#hito-6-demostración-y-entrega) | Repositorio, evidencia, informe y demo preparados. |

### Hito 1. Base, UART, teclado y LCD

**Punto de partida:** proyecto base `led_blinky` y placa FRDM-MCXA156.

1. Importar y compilar el proyecto base. Registrar la versión del SDK y reservar en el mapa los pines, canales y temporizadores de todos los módulos. Confirmar que el pin elegido para ECHO admite captura CTIMER. Anotar reloj, canal e IRQ donde corresponda.
2. Configurar el tick de 1 ms por interrupción de timer. Usarlo para programar tareas del bucle principal, comenzando por el escaneo del teclado.
3. Configurar LPUART0 por MCU-Link VCOM a 115200 8N1. Recibir bytes por interrupción en un búfer circular y ensamblar líneas CRLF en el bucle principal. Usar una respuesta de diagnóstico para verificar el transporte. El protocolo completo se integra en el Hito 5.
4. Escribir el driver del teclado 4×4. Activar una fila a la vez, leer las cuatro columnas con pull-up y emitir un evento por pulsación después de al menos 20 ms de estabilidad. Validar también la liberación antes de aceptar una nueva pulsación.
5. Escribir el driver del HD44780 en modo de 4 bits mediante su adaptador I2C (LPI2C3). Inicializar el LCD y mostrar `SonarStep` en la primera línea y `Modo: MANUAL` en la segunda. Emitir ambos textos una vez por la consola UART existente y comprobar las dos salidas al reiniciar la placa. Dejar una función para actualizar ambas líneas en el Hito 2. En operación normal, programar las escrituras sin esperas bloqueantes superiores a 1 ms.

- [ ] **Cierre en placa:** compilar con `-Wall -Wextra` sin advertencias. Comprobar el tick con una señal o un conteo medible, recibir varias líneas CRLF, probar las 16 teclas y pulsaciones repetidas, verificar que una tecla sostenida emite un solo evento y mostrar texto en ambas líneas.
- **Relevo:** mapa inicial de pines, reloj e IRQ, captura de la consola y evidencia del teclado y LCD. Quedan definidos el mecanismo de eventos de tecla y la interfaz para actualizar el LCD.

### Hito 2. Distancia y temperatura

**Punto de partida:** tick, consola y LCD validados en el Hito 1.

> La versión I2C lee la distancia que calcula el módulo y conserva la lectura de temperatura por separado. El driver usa el formato RCWL-9610 de milésimas de milímetro. Para una revisión que entregue milímetros, compilar con `HCSR04_COUNTS_PER_MM=1`. La captura CTIMER de ECHO y la compensación externa descritas en el plan original requieren verificación aparte para el requisito TMR-01.

1. Montar el HC-SR04 con tierras comunes y el divisor o convertidor de nivel en ECHO. Confirmar el cableado antes de energizar.
2. Escribir el driver del HC-SR04. Generar TRIG, capturar la subida y la bajada de ECHO con CTIMER a 1 µs de resolución y publicar el ancho del pulso al bucle principal. Si no se completa la captura en 30 ms, publicar una lectura sin eco y habilitar el siguiente disparo.
3. Escribir el driver del P3T1755 en LPI2C0 a la dirección de 7 bits `0x48`. Convertir la lectura a °C. Si falla la transacción, usar 20 °C para calcular la distancia y emitir un aviso por UART.
4. Combinar el ancho del eco y la temperatura con la fórmula de la sección 4. Mostrar ambos valores en el LCD. Registrar una lectura válida y una sin eco por la consola de diagnóstico.

- [ ] **Cierre y revisión del día 2:** mostrar distancia y temperatura en vivo en el LCD. Colocar un objeto a una distancia medida con cinta, retirarlo para ver `D:---.-cm` y volver a colocarlo para comprobar que la captura se recupera. Provocar un error I2C controlado y verificar los 20 °C y el aviso UART.
- **Relevo:** cableado de TRIG y ECHO, configuración de canal y reloj CTIMER, muestra de tiempo de eco y distancia, y trazas de timeout y fallo I2C. Dejar disponible el resultado de medición con su indicador de validez para la aplicación.

### Hito 3. Motor y paro de emergencia

**Punto de partida:** medición y base de tiempo operativas, con los pines del motor y SW2 reservados.

La prueba inicial se activa con MOTOR por UART a 115200 baudios. Ejecuta 256 medios pasos por sentido a intervalos de 6 ms y apaga las bobinas al terminar.

1. Conectar el 28BYJ-48 al ULN2003 y comprobar la alimentación de 5 V y la tierra común. Identificar el orden de las cuatro fases y comprobar ambos sentidos a baja velocidad.
2. Implementar pasos por interrupción de timer y llevar la cuenta de pasos para convertir los objetivos de 0° a 180° en posiciones relativas al arranque. Ajustar y documentar los pasos por vuelta del montaje. Apagar las bobinas cuando termine el movimiento.
3. Configurar SW2 por flanco. En el momento del paro, desenergizar las bobinas, cancelar el movimiento e impedir que una interrupción de timer pendiente vuelva a activar una fase. Dejar señalizado el motivo para que la aplicación entre en FALLA en el Hito 5.
4. Exponer a la aplicación la orden de movimiento, el ángulo actual, la indicación de llegada y el estado de paro. El barrido utilizará la llegada al objetivo para pedir una medición.

- [ ] **Cierre en placa:** recorrer 0° → 90° → 180° → 0°, medir el error de retorno y verificar bobinas apagadas en reposo. Durante un giro, pulsar SW2 y comprobar que cesan los pulsos y que el motor sigue desenergizado sin reiniciar el firmware.
- **Relevo:** secuencia de fases, fuente usada, calibración, error observado y evidencia del paro. Documentar cómo consultar la posición y el estado del motor.

### Hito 4. Umbral por ADC y salida por DAC

**Punto de partida:** medición, LCD, consola y motor operativos. El mapa reserva el canal de ADC y la salida DAC.

1. Conectar el cursor del potenciómetro al ADC y los extremos a 3.3 V y GND. Tomar las conversiones sin detener el bucle principal, promediar al menos 8 muestras y usar ese promedio para obtener el umbral de 5 a 200 cm.
2. Configurar el DAC y comprobar la escala con entradas de diagnóstico de 0, 150 y 300 cm. Los valores esperados son 0, 1.5 y 3.0 V, respectivamente. Registrar los valores observados con el instrumento utilizado.
3. Generar el tono con actualizaciones periódicas del DAC, sin esperas en el bucle principal. Probar por separado la activación del tono, su apagado y el regreso a la salida proporcional. El Hito 5 decide cuándo cambiar de salida según el umbral.

- [ ] **Cierre y revisión del día 4:** demostrar GPIO con teclado, LCD o motor, ADC con el umbral en ambos extremos y en un punto intermedio, DAC con los tres voltajes y el tono, I2C con la temperatura, UART con la consola y TIMER con la captura de ECHO y los pasos del motor.
- **Relevo:** tabla de posición del potenciómetro y umbral, tabla de voltajes DAC esperados y medidos, y evidencia del tono. Dejar disponible la lectura del umbral y el control de selección de salida DAC.

### Hito 5. Integración y métricas

**Punto de partida:** los seis periféricos validados por separado y sus interfaces disponibles.

1. Implementar el arranque con la bienvenida de 1 s, posición relativa de 0° y entrada a MANUAL. Conectar teclado y UART a la misma lógica de modos. En MANUAL, validar el ángulo confirmado con `#`, mover y medir de forma continua.
2. Implementar BARRIDO como una secuencia de mover, confirmar llegada, medir y enviar la línea CSV. Recorrer 0°, 5°, …, 180° y comprobar que salen los 37 registros en orden. En ALARMA, mantener el motor fijo y comparar la última distancia válida con el umbral del ADC.
3. Actualizar el LCD con ángulo, distancia y temperatura en los tres modos. Integrar el LED RGB y la selección del DAC entre voltaje proporcional y tono. Contar los ecos ausentes consecutivos y reiniciar el contador al recibir uno válido. Entrar en FALLA por SW2 o por cinco ausencias seguidas, apagar el motor y hacer parpadear el LED rojo. Verificar la recuperación con `*` y `RESET`.
4. Implementar y validar los comandos y respuestas de la sección 5. Verificar CRLF, ángulos de 0° y 180°, un comando desconocido (`ERR 1`), un ángulo fuera de rango (`ERR 2`) y la línea CSV de un eco ausente.
5. Ejecutar PA-1 a PA-7 y medir M1 a M6 según la sección 6. Medir por separado la tasa en MANUAL y el tiempo de barrido. Si una medición no llega al mínimo, registrar el resultado, ajustar la causa y repetir la prueba con el mismo procedimiento.

- [ ] **Cierre en placa:** aprobar las siete pruebas de aceptación, verificar que cuatro ausencias seguidas mantienen el sistema operativo y que la quinta lleva a FALLA, y comprobar que ambas vías de recuperación funcionan. Confirmar los seis mínimos de métricas y la compilación sin advertencias.
- **Relevo:** commit del firmware integrado, matriz PA-1 a PA-7, CSV crudos de M1 a M6, traza de los 37 puntos de barrido y evidencia del paro y la recuperación. Anotar las condiciones de montaje usadas para repetir las mediciones.

### Hito 6. Demostración y entrega

**Punto de partida:** firmware integrado y evidencia del Hito 5.

1. Revisar los eliminatorios con el montaje final y repetir el procedimiento de importación, compilación y carga desde una copia limpia del código. Verificar que el mapa de pines coincide con el cableado presentado.
2. Completar el README con los pines reales, configuración del entorno, resultados y enlaces a la evidencia. Incorporar los CSV crudos y preparar el informe de máximo 2 páginas con método, valores obtenidos y comparación contra metas y mínimos.
3. Ensayar una demo en vivo de 10 minutos que cubra el arranque, MANUAL, BARRIDO, ALARMA y el paro con recuperación. Acordar quién opera la placa y quién explica el firmware y las métricas. Cada integrante debe poder explicar el código y sus aportes.

- [ ] **Cierre:** el commit final compila y carga, están los commits de todos, el README y el mapa corresponden al montaje, el informe y los CSV están listos, y el ensayo cabe en 10 minutos.
- **Entrega:** repositorio con README y mapa de pines, informe de hasta 2 páginas, datos crudos CSV y demo en vivo.

### Reglas de firmware

- Separar los drivers de `keypad`, `lcd`, `hcsr04`, `stepper` y `p3t1755` de la máquina de estados y el intérprete UART. Usar los controladores de periférico `fsl_*` del SDK o registros directos. Documentar la configuración y los aportes propios.
- Las ISR capturan datos o señalizan eventos. El bucle principal procesa las lecturas, comandos y transiciones. El paro SW2 debe cortar el motor de inmediato, incluso si hay un paso pendiente.
- Compilar con `-Wall -Wextra` sin advertencias. Fuera de la inicialización, evitar retardos bloqueantes superiores a 1 ms. Los drivers de dispositivo son propios.
- Antes de la demo, verificar los eliminatorios GPIO-01, GPIO-04, I2C-01, UART-01 y TMR-01, las reglas eléctricas y las dos restricciones de compilación y temporización. Un eliminatorio fallado limita la nota a 59 y la aprobación requiere al menos 70.

## 4. Máquina de estados y medición

Al encender, mostrar `SonarStep` durante 1 s, tomar la posición actual como 0° y entrar en MANUAL.

| Estado  | Entrada                                                    | Comportamiento esperado                                                                                                                                             |
| ------- | ---------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| MANUAL  | `A` o `MODE MAN`                                           | Introducir un ángulo de 0° a 180° y confirmar con `#`, o enviarlo con `GOTO`. Moverse al objetivo y medir continuamente.                                            |
| BARRIDO | `B` o `MODE SCAN`                                          | Recorrer 0° a 180° en incrementos de 5°. Medir y enviar una lectura por UART en cada uno de los 37 puntos.                                                          |
| ALARMA  | `C` o `MODE ALARM`                                         | Mantener el motor fijo. Cuando la distancia baja del umbral, sonar por DAC y encender el LED rojo. Al despejarse, apagar el tono y retomar el voltaje de distancia. |
| FALLA   | SW2 desde cualquier modo o 5 lecturas consecutivas sin eco | Apagar el motor y hacer parpadear el LED rojo. Recuperar con `*` o `RESET`.                                                                                         |

El teclado usa `0`–`9` para introducir datos y `*` para borrar la entrada fuera de FALLA. En los tres modos, el LCD muestra ángulo, distancia y temperatura. El LED D12 indica normal en verde, advertencia en amarillo y alarma o falla en rojo.

La distancia compensada se calcula con `d_cm = t_us × (331.3 + 0.606 × T_c) / 20000`, donde `t_us` es el ancho del ECHO y `T_c` la temperatura en °C. Si falla la lectura I2C, usar 20 °C y avisar por UART. Si no hay eco, mostrar `D:---.-cm` en el LCD.

## 5. Protocolo UART

Comandos ASCII terminados en CRLF (`\r\n`). Cada comando responde `OK` o `ERR`, además de los datos solicitados cuando corresponda.

| Comando                               | Acción                                                      |
| ------------------------------------- | ----------------------------------------------------------- |
| `MODE MAN`, `MODE SCAN`, `MODE ALARM` | Seleccionar modo                                            |
| `GOTO <grados>`                       | Mover a un ángulo entre 0° y 180°                           |
| `MEAS`                                | Devolver una medición                                       |
| `TEMP`                                | Devolver la temperatura y la velocidad del sonido utilizada |
| `STATUS`                              | Devolver modo, ángulo, umbral y temperatura                 |
| `STOP`                                | Detener el motor                                            |
| `RESET`                               | Salir de FALLA                                              |

`ERR 1` indica comando desconocido. `ERR 2` indica un valor fuera de rango.

Enviar una línea CSV por medición. Formato y ejemplos del mandato:

```text
D,t_ms,ang_deg,dist_cm,temp_c
D,152340,90.0,123.4,25.5
D,152540,95.0,---,25.5
```

## 6. Pruebas de aceptación y métricas

| ID   | Prueba en la placa                                          | Resultado esperado                                             |
| ---- | ----------------------------------------------------------- | -------------------------------------------------------------- |
| PA-1 | Encender o reiniciar                                        | Bienvenida, temperatura válida y MANUAL en menos de 3 s        |
| PA-2 | Pulsar `A`, `1`, `3`, `5`, `#`                              | Motor en 135° y ángulo visible en LCD                          |
| PA-3 | Colocar un objeto a 50 cm durante 10 s                      | Lecturas entre 49 y 51 cm                                      |
| PA-4 | Apuntar al vacío                                            | Aparece `---` en LCD y el sistema sigue respondiendo           |
| PA-5 | Barrer con tres objetos                                     | Los tres se detectan con error angular de hasta ±5°            |
| PA-6 | Acercar la mano por debajo del umbral en ALARMA y retirarla | Tono y LED rojo al acercarla, ambos se desactivan al retirarla |
| PA-7 | Pulsar SW2 durante el barrido y enviar `RESET`              | Paro inmediato, entrada a FALLA y recuperación                 |

Para las mediciones de distancia, usar un objeto plano de al menos 20 × 20 cm, de frente al sensor.

| ID  | Procedimiento                                                               | Meta            | Mínimo  | Resultado |
| --- | --------------------------------------------------------------------------- | --------------- | ------- | --------- |
| M1  | 5 lecturas a 10, 50, 100 y 200 cm. Error promedio respecto a cinta métrica. | ≤ 1 cm          | ≤ 3 cm  | Pendiente |
| M2  | 20 lecturas a 50 cm. Restar la menor a la mayor.                            | ≤ 1 cm          | ≤ 3 cm  | Pendiente |
| M3  | Contar líneas `D` por segundo en MANUAL.                                    | ≥ 15 Hz         | ≥ 10 Hz | Pendiente |
| M4  | 10 idas y vueltas entre 0° y 180°. Medir desviación al regresar a 0°.       | ≤ 1°            | ≤ 3°    | Pendiente |
| M5  | Cronometrar el barrido de 37 puntos, de 0° a 180°.                          | ≤ 10 s          | ≤ 20 s  | Pendiente |
| M6  | Enviar 50 comandos, 35 válidos y 15 inválidos, y verificar las respuestas.  | 100 % correctas | ≥ 95 %  | Pendiente |

Guardar los datos crudos en CSV y añadir al README las trazas y el video de demostración cuando estén disponibles. Preparar el informe de hasta 2 páginas con los resultados y la demo en vivo de 10 minutos.

**Bonus opcional después de cerrar los requisitos obligatorios:** perfil trapezoidal del motor (+3), visualizador de radar por UART en PC (+3), configuración en Flash o EEPROM I2C (+2) y pruebas unitarias en PC para comandos y cálculo de distancia (+2). La nota total tiene un máximo de 100.
