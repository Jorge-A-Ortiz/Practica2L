# M3. Tasa de medición en MANUAL

La captura inicial contiene 24 intervalos de 100 ms. La tasa medida fue **10,0 Hz** (24 intervalos en 2,400 s), igual al mínimo del mandato.

El firmware ahora programa un disparo cada **65 ms** en MANUAL, con una tasa nominal de **15,38 Hz**. El intervalo se controla con el tick del firmware. El tiempo máximo de espera del eco sigue siendo de 30 ms y FALLA se activa después de cinco lecturas consecutivas sin eco.

**Procedimiento de validación en placa.** Con un objeto plano a 50 cm, capturar por UART al menos 10 s de líneas `D` en MANUAL. Calcular la tasa dividiendo los intervalos entre el tiempo del primer al último registro y verificar que se alcancen **15 Hz o más**. En la misma captura se puede verificar PA-3, que exige 10 s de lecturas entre 49 y 51 cm.

[CSV de la medición inicial a 100 ms](m2_m3_manual_50cm.csv).

## Resultado en placa

Con 65 ms se recibieron 155 líneas `D` en MANUAL entre la primera y la última marca, separadas por 10,010 s. La tasa de **15,38 Hz** se calculó con 154 intervalos sobre ese tiempo. Todas las lecturas de esta captura tuvieron eco. [Datos crudos de M3 en placa](m3_manual_65ms_placa.csv).
