# OpenDMR de Nahü para Baofeng DM-32 / DM-32UV

Esta guía cubre los cambios de la rama `dual-watch-aprs`. Para la instalación inicial y el resto de las funciones,
consultá la [guía de instalación](installation.en.md) y el [manual de OpenDMR](manual.en.md).

## Instalar o actualizar

Guardá una copia de ambas memorias SPI antes de instalar. El respaldo incluye la calibración de tu equipo.
Seguí el procedimiento de la [guía de instalación](installation.en.md) para tu caso.

| Archivo | Uso |
| --- | --- |
| `opendmr.bin` | Actualización desde OpenDMR encendido con `tools/debug/fw_update.py`. |
| `opendmr_BFUV32.bin` | Cargador Baofeng en modo actualización, con PTT + SK1 al encender. |
| `opendmr.elf` y `opendmr.map` | Símbolos de depuración y mapa de memoria de esa compilación. |
| `opendmr-cps-nahu.html` | Editor de codeplug **OpenDMR CPS · Nahü**. |

En Linux, un ejemplo de actualización desde OpenDMR con el cable en `/dev/ttyUSB0` es el siguiente. Reemplazá
la ruta del binario y el puerto según tu equipo.

```bash
python3 tools/debug/fw_update.py /ruta/al/build/opendmr.bin --port /dev/ttyUSB0
```

## CPS y pantalla de inicio

Abrí el HTML en Chrome o Edge con Web Serial para conectar la radio. En una ventana angosta, el menú lateral
se convierte en el selector **Sección**. Para modificar la configuración del equipo, leé primero el codeplug y
usá **Escribir radio** después de editar.

- **General → Imagen de inicio → Tiempo en pantalla** permite elegir de 0,5 a 10 segundos. El valor
  predeterminado es 1,8 segundos. El ajuste también está en **Radio options → Boot duration** en el handy.
  Activá **Pantalla de inicio** en los ajustes de radio y cargá una imagen para que se muestre. Podés saltarla
  con una tecla.
- **Canales** y **VFO** permiten elegir **YSF**, configurar el **DG-ID de TX** (0–99) con sugerencias de alias
  y ajustar el squelch. El editor muestra el ancho de banda fijo de 12,5 kHz. El indicativo se edita en
  **General → Identidad**. El CSV de canales conserva el DG-ID y el squelch.
- **Ajustes de radio → Panel analógico** permite habilitar por separado el diagnóstico de recepción, las últimas
  recepciones y el estado APRS. Los dos ajustes del CPS requieren un firmware compatible.

## Recepción APRS

Asigná un perfil APRS a una memoria **FM** y dejá abierta esa memoria en **single watch**, sin escaneo.
La fila **APRS RX** muestra la última trama AX.25 válida recibida a **1200 baudios AFSK** en ese canal.
**Mensajes → APRS** conserva en RAM hasta diez indicativos completos, incluido el SSID. Cada trama nueva
actualiza la entrada del mismo indicativo y la mueve al principio. El historial se borra al apagar.

El texto acepta UTF-8 y recupera acentos de Latin-1 y Windows-1252 en campos de texto conocidos. El firmware
conserva el texto recibido en bytes crudos para depurar el formato. Los controles y símbolos sin glifo pueden
verse como `?`.

Si se oye el burst pero la fila no cambia, comprobá el modo FM, los 1200 baudios y la frecuencia de recepción.
El indicativo del transmisor se toma de **CPS → General → Identidad → Indicativo**. El SSID va en el perfil APRS.
Las tramas con un remitente vacío, direcciones AX.25 inválidas o FCS incorrecto se descartan.
La [guía de APRS](../tools/aprs/README.md) incluye una muestra WAV, pruebas sin radio y contadores de diagnóstico.

## Compilar en Linux

Usá Bash, Git, GNU Make, Python 3 y el compilador Linux C-SKY GCC 14.2.0 para CK803S. Dejá el compilador en
`toolchain/csky-elf/bin/` o definí `OPENDMR_CROSS` con el prefijo absoluto del compilador, incluido `csky-elf-`.
Desde la raíz del repositorio:

```bash
bash tools/build-linux.sh
P25=0 bash tools/build-linux.sh
bash tools/build-cps.sh
python3 tools/aprs/test_firmware_rx.py
```

La primera compilación incluye P25. La segunda genera una salida separada identificada como `-nop25`.
Con esa variante, las memorias P25 se conservan en el codeplug pero quedan inactivas. YSF sigue usando la
corrección de errores compartida del submódulo P25.

El script imprime las rutas de salida. Por defecto guarda los builds de firmware y el CPS en
`~/Work/OpenDMR-build/builds/` y las dependencias en `~/Work/OpenDMR-build/dependencies/`. Se puede cambiar con `OPENDMR_BUILD_DIR`. La primera compilación requiere acceso a
GitHub si los submódulos o las fuentes del CPS todavía no están disponibles localmente.
