# Gestión de DG-ID en YSF

## Controles y comportamiento

- En una memoria YSF o el VFO, pulsá **#** una vez. La primera fila del selector muestra el destino TX actual
  y que la recepción admite todos los DG-ID. Usá ▲ ▼ para elegir un alias, 00 ALL o Manual 00–99. Confirmá con
  la tecla izquierda y cancelá con la tecla de retroceso. La entrada manual reutiliza el teclado de DG-ID.
- **SK2** copia a TX el DG-ID de la última comunicación de voz YSF validada en la frecuencia actual. El siguiente
  PTT usa el destino seleccionado. Si todavía no hay una recepción válida en esa frecuencia, se muestra un aviso.
- En reposo se muestra TX. En la pantalla de llamada, RX y TX aparecen en filas distintas. Dual Watch muestra el TX
  de cada panel en su fila de detalle. Los DG-ID desconocidos aparecen con el número y la etiqueta DG-ID.
- La selección en una memoria es temporal. El VFO conserva la selección con sus otros ajustes. Los alias son
  globales para el equipo y persisten por separado del destino de un canal.

## Implementación y archivos

| Área | Archivos y función |
| --- | --- |
| Recepción y respuesta | `src/services/ysf_radio.c/.h` obtienen el DG-ID de la FICH. El último destino para responder se publica al completar una trama V/D 1 o 2 con FICH y DCH verificados, DG-ID entre 0 y 99 y al menos un bloque de voz dentro del umbral de error existente. Un encabezado con FICH y datos válidos puede mostrar RX antes de que se habilite la respuesta. |
| Radio | `src/services/radio_rx.c` asocia el último DG-ID a la frecuencia sintonizada y aplica cambios de destino aislados sin reiniciar el receptor YSF. `src/services/radio_tx.c` carga el DG-ID del canal efectivo al comenzar PTT. `src/app/tx_target.c` conserva los destinos existentes de otros modos. |
| Interfaz | `src/app/ysf_destinations.c/.h` reutilizan el selector de listas y la entrada numérica. `channel_screen.c` y `vfo_screen.c` usan las acciones existentes de # y SK2. `qso_panel.c/.h`, `dual_watch.c` y `src/ui/widgets/channel_panel.c` muestran las etiquetas con las fuentes, colores y márgenes del tema. |
| Persistencia y arranque | `src/services/ysf_aliases.c/.h` leen los registros desde Flash. `src/app/main.c` valida el bloque al iniciar. `src/services/custom_data.h` asigna su tipo. `src/services/cable_link.c` anuncia la capacidad 0x2000 mediante Radio Info. |
| Texto | `tools/text/languages/en.json` y tablas generadas en `src/ui/text/` agregan el título del selector y el aviso de respuesta. |
| CPS | `tools/cps/v0.13.1-ysf-aliases.patch` añade la vista de alias en `index.html`, `js/app.js` y `js/i18n.js`. `js/codeplug/ysf_aliases.js` valida y serializa el bloque. `js/codeplug/codeplug.js` lo integra en los archivos y `js/app.js` en la escritura por sectores. `tools/build-cps.sh` incorpora el parche al HTML. |
| Pruebas | `ysf/c/test-dgid.sh` y `ysf/c/test_dgid.c` ejecutan el decodificador y la lógica de selección en PC. El parche del CPS incluye `tools/web/tests/test-ysf-aliases.mjs`. |
| Documentación | `README.md`, `docs/manual.en.md` y este archivo. |

El firmware guarda un solo último DG-ID válido en RAM y lo asocia a la frecuencia RX para evitar responder a
una ruta escuchada en otra frecuencia. La pantalla de llamada puede mostrar el DG-ID de un encabezado válido
antes de que llegue la voz. La respuesta rápida requiere voz V/D validada. La recepción mantiene todos los DG-ID
disponibles y el usuario confirma cada cambio de TX. La doble pulsación existente de # conserva su asignación.

## Bloque de alias y compatibilidad

El bloque de datos personalizados tiene tipo `0x4454000B` y 412 bytes de contenido. La cabecera contiene
versión 1, cantidad y dos bytes reservados. Hay espacio para 24 registros ordenados por DG-ID. Cada registro
usa un byte para el DG-ID y 16 bytes GB2312 para el nombre con relleno cero cuando sobra espacio. El bloque
completo, incluida la cabecera de datos personalizados, ocupa **420 bytes de Flash de datos**. El firmware
conserva la dirección y la cantidad en memoria y lee los registros desde Flash. La longitud fija permite editar
y borrar alias reescribiendo el mismo bloque.

Un codeplug sin el bloque tiene la tabla vacía. Los formatos del canal y del VFO conservan sus 56 bytes
originales. El CPS guarda la tabla dentro del archivo `.opendmr` y mezcla los cambios de alias con la imagen
actual de la radio al escribir. Preserva bloques con versiones desconocidas y requiere la capacidad 0x2000
para escribir alias en el equipo. El historial general de DMR/P25 queda fuera de esta integración porque sus
registros usan IDs numéricos y carecen de los campos de YSF.

DGIdGateway reescribe la FICH válida que reenvía a RF con el DG-ID local de la ruta, con una excepción para
su tráfico de control WIRES-X. El handy usa el número recibido por RF. La versión y la configuración del
hotspot WPSD determinan el comportamiento observado en el equipo. [Código de DGIdGateway](https://github.com/g4klx/YSFClients/blob/master/DGIdGateway/DGIdGateway.cpp)

## Opciones YSF de canal en el CPS

El parche `tools/cps/v0.13.1-ysf-channel-options.patch` completa el editor YSF en **Canales** y **VFO**.
Reutiliza el selector de squelch, muestra el ancho de banda fijo de 12,5 kHz y sugiere los alias configurados
al ingresar el DG-ID de TX. El CSV conserva el squelch del canal YSF. Usa el mismo formato de codeplug.

## Memoria

Comparación del build estándar previo `20261202-011843-8522ea9-pbvZtJro-ysf-baseline` con
`20261202-013455-8522ea9-a12k6gWg-ysf-destinations`, ambos en `~/Work/OpenDMR-build/builds/`.
La variante con P25 es la referencia de este delta.

| Región | Antes | Después | Delta |
| --- | ---: | ---: | ---: |
| Flash de programa usada, de 999.424 B | 838.420 B | 840.312 B | +1.892 B |
| RAM residente hasta el final de la pila IRQ | 213.252 B | 213.284 B | +32 B |
| .bss residente | 183.744 B | 183.776 B | +32 B |
| Margen residente hasta 0x44400 | 764 B | 732 B | −32 B |
| AMBE, P25 y M17 en la región común | 54.808 / 69.448 / 63.832 B | 54.808 / 69.448 / 63.832 B | 0 B |
| NXDN, DMR por software y YSF después de AMBE | 20.872 / 20.560 / 15.656 B | 20.872 / 20.560 / 15.656 B | 0 B |

El firmware estándar deja 159.112 B de Flash de programa. El build final sin P25 deja 216.872 B
de Flash y 2.364 B de margen de RAM residente. En ambos casos, la región de YSF tiene 6.336 B hasta 0x57000.
El mapa mide memoria residente y overlays. El uso máximo de las pilas de tareas requiere medición en el equipo.

## Pruebas en PC

- Compilación C-SKY estándar antes del cambio y compilaciones estándar y sin P25 después. Los límites
  comprobados por el enlazador quedaron satisfechos.
- `bash ysf/c/test-dgid.sh` con los submódulos inicializados. Si se usa la caché de compilación, pasar
  `VOCODER_DIR` y `P25_DIR` con las carpetas de las revisiones de `git rev-parse :vocoder` y
  `git rev-parse :p25` dentro de `~/Work/OpenDMR-build/dependencies/`. El test usa tramas DN generadas
  por el códec real, incluidas tramas incompletas, FICH o DCH defectuosa y DG-ID fuera de rango. También
  comprueba el selector, los alias ausentes y la respuesta explícita.
- Pruebas Node del codeplug, CSV y bloque de alias. Prueba en Chromium con puerto serie simulado del alta,
  edición, borrado, validación, escritura, reinicio y nueva lectura. También se simuló un firmware anterior.
- Renderizado de la pantalla de 240 × 320 con los alias del caso de prueba. Se comprobó que los rótulos RX
  y TX se distinguen y que Kansas City Wide entra completo en el canal.

## Pruebas pendientes en los DM32UV

1. Guardá un respaldo del codeplug. Actualizá primero un solo DM32UV con el build estándar. Abrí el CPS nuevo,
   pulsá **Read radio** y cargá en **Alias YSF** los DG-ID 10, 11 y 12 con los nombres del hotspot. Guardá
   el archivo del codeplug y pulsá **Write radio**. Al reiniciar, volvé a leer para comprobar la persistencia.
2. En la misma frecuencia YSF, seleccioná TX 12 con **#**. Generá o escuchá llamadas sucesivas de las
   rutas 10 y 11. En recepción comprobá el número y alias de RX y que TX siga en 12. Compará el número RX
   del equipo con la ruta que indica DGIdGateway. Para una prueba directa podés usar el segundo DM32UV.
3. Durante o después de voz válida de la ruta 11, pulsá **SK2**. Verificá que TX cambie a 11, que no se
   active el indicador de transmisión y que en el siguiente PTT el hotspot registre el DG-ID 11.
4. Probá seleccionar un alias y un DG-ID sin alias, como 07, desde una memoria y cada VFO. Cancelá el
   selector y la entrada manual para confirmar que conservan el TX previo. Tras apagar y encender o al pasar
   a otra frecuencia sin recepción válida, probá SK2 y verificá el aviso.
5. Editá y borrá un alias en el CPS y volvé a leer tras escribir. Probá abrir un codeplug anterior y leer
   una radio sin la tabla. En el canal recibido solo debería aparecer el número.
6. Comprobá FM y DMR en ambos sentidos, respuesta a un TG DMR, Dual Watch con una ruta YSF y otra FM/DMR,
   la edición del VFO y un pase de satélite. Repetí las verificaciones relevantes con la variante sin P25
   si se usa en el segundo equipo.

Las pruebas por RF y por cable real quedan pendientes.

# Identificación de operadores en RX YSF

En **Canal** y **VFO**, la pantalla de recepción conserva la distintiva en el encabezado grande. Debajo agrega el
nombre, la ciudad con la provincia o estado y el país, cuando están disponibles. Las filas RX y TX muestran sus
propios DG-ID. Los nombres de reflectores o grupos vienen de los alias locales configurados en el CPS. El prefijo
`~` señala una entidad aproximada a partir de la distintiva. La selección de destino y las asignaciones de teclas
siguen las descritas arriba.

## Origen de la distintiva

`src/services/ysf_radio.c:on_end()` publica `call.src` a partir del canal de datos con CRC válido. En el encabezado
CSD1, los primeros 10 bytes contienen el destino y los siguientes 10, el origen. En entrada tardía V/D 2, la trama
FN 0 lleva el destino y FN 1 lleva el origen. En V/D 1, la trama FN 0 lleva ambos en CSD1. La consulta usa
`call.src` y el alias RX se resuelve por el DG-ID de la FICH. MMDVM-Host también separa ambos campos al construir el
encabezado. El equipo identifica la estación indicada en la trama que recibió. Si un enlace sustituye el origen,
la trama por sí sola no permite recuperar la distintiva previa. [MMDVM-Host](https://github.com/g4klx/MMDVM-Host/blob/master/YSFControl.cpp)

## Implementación, formato y compatibilidad

| Archivo | Función |
| --- | --- |
| `src/services/dmr_ids.c/.h` | Lookup por distintiva sobre ODID. El decodificador por ID conserva la referencia de lugar y consulta sus tablas una vez para el registro final. También omite nombres literales de registros intermedios al recorrer el bloque comprimido. |
| `src/services/amateur_callsign.c/.h` | Normalización, sufijos portátiles y tabla conservadora basada en las series de la UIT. La regla específica más larga gana. Las asignaciones ambiguas y los prefijos compuestos desconocidos dejan la entidad en blanco. |
| `src/app/qso_panel.c` | Renderizado con las fuentes y el tema existentes. Comparte el espacio de detalle con DMR. Guarda la última distintiva normalizada y la revisión de la base, incluidos resultados sin datos. Hace la búsqueda desde la tarea de interfaz, de prioridad inferior a la de audio. Respeta el ajuste existente de ocultar ciudad y provincia. |
| `src/services/cable_link.c` | Anuncia el soporte de la región ampliada mediante el bit `0x1000` de Radio Info. |
| `tools/ids/id_db.py` | Genera el mismo índice que el CPS, comprueba el tamaño y el CRC antes de escribir y consulta la capacidad del equipo si la imagen usa la región ampliada. `build --no-callsign-index` genera la imagen ODID anterior. |
| `tools/cps/v0.13.1-callsign-index.patch` | `js/codeplug/oddb.js` genera el índice, `js/app.js` selecciona el formato según Radio Info y muestra la cantidad de distintivas indexadas, y `js/i18n.js` incorpora la etiqueta. |
| `tools/build-cps.sh` | Añade el parche al generar `opendmr-cps-nahu.html`. |
| `tools/ids/test_callsign.py`, `ysf/c/test_dgid.c` | Pruebas de Flash simulada y de la extracción de origen y destino de tramas YSF. |

ODID ya comprime los registros en bloques de 4 KiB ordenados por ID DMR. Un índice de los primeros IDs localiza
el bloque. El cuerpo guarda diferencias de ID, distintivas con prefijos compartidos y tablas de nombres y
ubicaciones. El CPS importa el CSV de RadioID, aplica el filtro por prefijo numérico si se eligió uno y genera
la base. El registro contiene distintiva, nombre de pila, ciudad, provincia o estado y país.

El índice de distintivas es una sección opcional de **ODID versión 1**. El offset de 32 bits en el byte 28 del
encabezado pasa de reservado a indicar el inicio de `CIX1` desde la base de ODID. Un cero conserva el formato
anterior. `CIX1` empieza con la firma y dos enteros de 32 bits, cantidad de entradas y de grupos hash. Sigue un
directorio de `grupos + 1` posiciones de 32 bits y una entrada de cuatro bytes por distintiva. Los tres bytes
bajos guardan el ID DMR y el byte alto una huella. Todos los enteros son little-endian. El índice queda incluido
en el CRC del cuerpo. El CPS verifica los sectores y activa la base escribiendo el encabezado al final.

El FNV-1a de la distintiva normalizada elige uno de 16 a 4096 grupos. Una búsqueda binaria dentro del grupo usa
la huella y verifica un máximo de 16 candidatos contra sus registros DMR originales. Si hay varios IDs para la
misma distintiva, se indexa el registro con más campos completos. En igualdad se elige el menor ID. Primero se
prueba la distintiva completa, luego la base si termina en `/P`, `/M`, `/MM`, `/AM` o `/QRP`. Se admiten hasta los
10 caracteres de la trama YSF, sin espacios internos. El firmware conserva el resultado actual en RAM y lee
el índice desde Flash a demanda.

La Flash de datos ampliada para ODID ocupa desde `0x400000` hasta `0x8FEFFF` en la ventana del firmware. El
sector `0x8FF000` sigue reservado al encabezado. La ventana OpenGD77 usada por el CPS termina antes de
`0x400000`. El CPS escribe la base ODID original para un firmware anterior que admite ODID y mantiene el
formato OpenGD77 en los equipos que lo requieren. Si el índice falta o su estructura es incompatible, sigue
disponible la consulta DMR y YSF sigue mostrando la distintiva, con el país aproximado cuando es posible.

La tabla de prefijos cubre las asignaciones incluidas en el firmware. Indica una entidad de la distintiva y
puede diferir de la ubicación del operador, especialmente en móvil o portable. [UIT, Apéndice 42](https://www.itu.int/gladapp/Allocation/CallSigns) · [Formatos amateur, boletín UIT 1350](https://www.itu.int/dms_pub/itu-t/opb/sp/T-SP-RR.25.1-2026-PDF-E.pdf)

## Memoria y validación

Medición del firmware estándar contra el build de DG-ID del 2 de diciembre de 2026. La Flash interna se mide
con el tamaño de `opendmr.bin`. El margen de RAM estática es la distancia de `g_top_irqstack` al inicio del área
compartida de actualización y códecs.

| Región | Antes | Con lookup YSF | Diferencia |
| --- | ---: | ---: | ---: |
| Flash interna usada | 840.312 B | 843.912 B | +3.600 B |
| Flash interna libre | 159.112 B | 155.512 B | −3.600 B |
| `.bss` residente | 183.776 B | 183.792 B | +16 B |
| RAM estática libre antes del área compartida | 732 B | 716 B | −16 B |
| Overlay RX YSF | 15.656 B | 15.656 B | 0 B |
| Overlay RX NXDN | 20.872 B | 20.872 B | 0 B |
| Overlay RX DMR por software | 20.560 B | 20.560 B | 0 B |
| Flash de datos, lista internacional | 3.239.936 B | 4.440.064 B | +1.200.128 B |
| Flash de datos, lista Argentina | 40.960 B | 49.152 B | +8.192 B |

Los finales en RAM del vocoder (`0x51A18`), P25 (`0x55348`) y M17 (`0x53D58`) coinciden con la referencia.
El CSV internacional utilizado tiene 318.998 registros, 188 países y 295.572 distintivas indexadas. La lista
Argentina tiene 2548 registros y 2453 distintivas indexadas. Los tamaños incluyen el encabezado y el padding
de sector. [CSV de RadioID](https://radioid.net/static/user.csv)

Pruebas ejecutadas en PC:

- `python3 -B tools/ids/test_callsign.py` verifica resultados exactos, mayúsculas, espacios, prioridad de sufijos,
  duplicados, colisiones, bases filtradas, ODID anterior, OpenGD77, índice corrupto y ausencia de base.
- `python3 -B tools/ids/test_callsign.py --csv /ruta/a/user.csv` verifica 600 distintivas estadounidenses de la
  lista internacional y 600 argentinas de la lista filtrada. Compara además 600 registros por ID de cada
  base contra el lector Python. La primera consulta YSF promedió 180 lecturas de Flash simuladas en la lista
  internacional y 159 en la filtrada. Las lecturas simuladas no miden latencia en el equipo.
- El generador del CPS y el de Python produjeron la misma imagen internacional. También pasaron las pruebas web
  de la base indexada, los formatos con y sin índice, y el resto de las pruebas web del CPS.
- Pasaron las pruebas de APRS y de YSF, incluidos el encabezado, la entrada tardía, orígenes sucesivos y DCH inválido.
- La pantalla RX se renderizó a 240 × 320 en PC. La validación RF y la temporización del audio requieren el DM32UV.

## Prueba manual en DM32UV

1. Instalá el firmware estándar. En **CPS → DMR IDs**, abrí el CSV de RadioID. Filtrá por `722` para Argentina
   o dejá el campo vacío para la base internacional. Confirmá que el resumen muestra distintivas indexadas y
   escribí la base.
2. En VFO o en una memoria YSF, escuchá a dos operadores sucesivos. Compará el encabezado con el origen mostrado
   en el hotspot. Revisá el nombre, la ciudad, la provincia y el país. Usá un DG-ID con alias y otro sin alias
   para comprobar que el nombre de grupo y el DG-ID RX se muestran por separado de TX.
3. Escuchá un operador con sufijo, uno ausente de la lista y uno con más de un ID. Confirmá que el sufijo se
   mantiene visible y que los datos se actualizan al cambiar de operador. En una base filtrada, una estación
   extranjera desconocida puede mostrar `~` y la entidad si su prefijo está cubierto.
4. Escuchá varias transmisiones seguidas y una con entrada tardía. Prestá atención a cortes o demoras al comenzar
   a hablar, especialmente con la lista internacional. Confirmá una recepción DMR conocida en la misma base.
5. Probá con una imagen anterior o sin base en un equipo de prueba. Confirmá que se sigue mostrando la distintiva
   YSF y que el país aproximado aparece cuando corresponde.
