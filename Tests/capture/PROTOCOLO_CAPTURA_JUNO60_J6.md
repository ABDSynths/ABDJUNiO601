# Protocolo de captura — Juno-60 / Juno-6 real

Sesión de **una hora por unidad** para obtener las medidas que hoy no se pueden
sacar del código ni de las referencias software. No requiere modificar el
plugin: el resultado son WAV crudos + un manifiesto, y con ellos se decide qué
tablas/curvas cambian y cuáles no.

> **Alcance.** Este protocolo es para un **Juno-60 o un Juno-6**. El 106 tiene
> otra ruta de control (ROM/DAC) y no se cubre aquí. Si solo hay una unidad, las
> capturas dan el valor absoluto de ese modelo; las comparaciones 60 vs 6
> (§2.2 y §2.3 del informe del 60/6) necesitan repetir la sesión en la otra.
>
> **No se toca el interior del sintetizador.** Nada de trimmers, calibración
> interna ni ajustes de servicio. Solo mandos de panel.

## 1. Preparación

### 1.1 Material

- Juno-60 o Juno-6, fuente original o equivalente, cable de línea mono.
- Interfaz de audio con entrada de línea; evitar entrada de instrumento/DI con
  coloración. Si se usa DI, anotar modelo y ganancia.
- DAW con proyecto único a 96 kHz/24 bits (ver §1.2).
- Metrónomo/click a **60 BPM** (1 pulso = 1 s) o secuenciador DCB/MIDI si
  existe. En el Juno-6 no hay MIDI: la interpretación es manual.
- Afinador, cámara/teléfono para fotos del panel y hoja/manifiesto.
- Sin pedales, reverb, delay ni procesado externo. Chorus del sintetizador
  apagado salvo en el bloque de coro.

### 1.2 Formato de grabación

| Campo | Valor |
|---|---|
| Formato | WAV PCM, **mono**, sin compresión |
| Frecuencia | **96 kHz** preferida; 48 kHz aceptable si la interfaz no llega |
| Profundidad | **24 bits** |
| Nivel | pico entre **−12 y −6 dBFS**; nunca clipping |
| Procesado | ninguno: sin normalizar, limitar, ecualizar, comprimir, quitar DC ni dither |
| Duración por toma | 2 s de silencio antes y después, salvo las tomas largas indicadas |
| Ganancia | se fija una vez; no se mueve durante la sesión |
| Referencia | A4 al principio y al final, misma ganancia |
| Ruido de fondo | 10 s de silencio al principio, misma ganancia |

- Grabar **un archivo por captura**, no un único WAV con todo.
- Mantener también el proyecto de DAW; no recortar los WAV originales.
- Si se usa una interfaz estéreo, grabar **un solo canal** (el del Juno), no
  duplicar ni sumar canales.
- El Juno-60/6 tiene salida mono. No convertir a estéreo para la captura.
- Anotar en el manifiesto si la unidad es 60 o 6, número de serie, fecha,
  interfaz, ganancia y temperatura aproximada.

### 1.3 Patch base P0

Antes de cada bloque se vuelve a P0. Solo se cambia lo que indica la captura.

| Control | P0 |
|---|---|
| DCO RANGE | 8' |
| SAW | ON |
| PULSE | OFF |
| SUB | OFF |
| NOISE | OFF |
| PWM MODE | MAN |
| PWM | 0 |
| LFO RATE | 0 |
| LFO DELAY | 0 |
| LFO → DCO | 0 |
| VCF CUTOFF | 10 (abierto) |
| VCF RESONANCE | 0 |
| VCF ENV POLARITY | NORM |
| VCF ENV AMOUNT | 0 |
| VCF LFO | 0 |
| VCF KYBD | 0 |
| VCA MODE | ENV |
| VCA LEVEL | 10 si existe; si no, N/A |
| ENV A / D / S / R | 0 / 0 / 10 / 0 |
| HPF | 0 (60: FLAT; 6: 38,6 Hz) |
| CHORUS | OFF |
| ARP | OFF |
| MASTER VOLUME | 7,5 (fijo) |
| TUNE | centro |

Los mandos de esta tabla se llaman como las columnas del fixture del 60 (`Tests/fixtures/Juno60.csv`),
salvo `ARP`, `MASTER VOLUME` y `TUNE`, que no son de patch. La conversion de esas columnas a
`SynthParams`, letras de panel incluidas, esta en `INFORME_AUDITORIA_J60_J6.md` §11.4; aqui solo se
fija el estado de panel que se captura.

Notas:

- En el **Juno-6** el HPF es continuo; en el **Juno-60** es de cuatro
  posiciones. La posición 0 es el punto de partida en ambos.
- En el **Juno-60** el VCA LEVEL es canónico; en el **Juno-6** la ficha sólo
  lista el selector de señal, así que el mando se mantiene como **extra visible**
  del plugin y no se oculta. Las tomas `VCA-*` sirven para comprobar si existe
  físicamente; si no, se marca `N/A` en el manifiesto.
- El **Juno-60** tiene DCB, no MIDI. Si se usa un secuenciador, comprobar que
  las notas llegan sin latencia variable; si no, tocar a mano con click.
- No usar memoria de patch para “arreglar” P0: poner los mandos a mano y hacer
  una foto. En el 60 se puede partir de un patch inicializado, pero hay que
  verificar los mandos uno a uno.

### 1.4 Convenciones de interpretación

- **C4 = Do central = MIDI 60.** C3 = MIDI 48; C2 = 36; C5 = 72.
- Las duraciones se cuentan con click a 60 BPM: **1 pulso = 1 s**.
- Cada toma empieza con 2 s de silencio; la nota empieza después. Las tomas
  con release largo incluyen el silencio de cola indicado. Las duraciones de
  las tablas son de nota: el archivo añade 2 s antes y 2 s después, salvo las
  tomas de silencio.
- Pulsar las teclas con la misma fuerza y sin aftertouch (el 6/60 no lo tiene).
- No mover el volumen maestro ni la ganancia de la interfaz entre tomas.
- Hacer una foto del panel en P0 y otra por cada bloque con switches raros
  (PWM, LFO trigger, chorus, VCA). La foto es parte de la evidencia.

## 2. Agenda de una hora

| Minuto | Bloque | Contenido |
|---:|---|---|
| 00:00–00:12 | Preparación | Encender, calentar, cables, interfaz, 96/24, nivel, fotos, A4 inicial |
| 00:12–00:16 | Baseline | Silencio, P0, A4; comprobar que no hay clipping |
| 00:16–00:24 | DCO/PWM/SUB | PWM 0/5/10, PWM ENV, SUB |
| 00:24–00:32 | VCF | Key tracking C2–C5; resonancia 0/5/10 |
| 00:32–00:42 | ADSR/VCA | Ataque, decay y release en extremos; VCA level |
| 00:42–00:52 | LFO | Rate 0/5/10; delay 0/10; trigger AUTO/MAN; profundidad máxima |
| 00:52–00:56 | Coro | Off, I, II, I+II |
| 00:56–01:00 | Cierre | Repetición de control, A4 final, silencio, backup y manifiesto |

Las tomas **sin** la marca `OPC` son las **CORE**: son las que cierran una
pregunta abierta o son necesarias para interpretar las demás. Si se acaba
antes, hacer las `OPC`; si se va justo, no sacrificar las CORE.

## 3. Tomas

### 3.1 Atajos de ajustes

Cada atajo parte de **P0** y cambia solo lo indicado:

- `PWM(n)`: PULSE ON, SAW OFF, PWM MODE MAN, PWM = n.
- `PWM-ENV`: PULSE ON, SAW OFF, PWM MODE ENV, PWM = 5, ENV A0 D5 S0 R0.
- `SUB`: SAW OFF, PULSE OFF, SUB = 10.
- `KEY(n)`: SAW OFF, NOISE = 5, VCF CUTOFF = 5, VCF KYBD = 10, VCA MODE = GATE.
- `RES(r)`: SAW OFF, NOISE = 5, VCF CUTOFF = 5, VCF KYBD = 0, RES = r, VCA MODE = GATE.
- `ADSR(A,D,S,R)`: VCA MODE ENV, VCF CUTOFF 10, RES 0, ENV AMOUNT 0, A/D/S/R indicados.
- `VCA(l)`: VCA LEVEL = l.
- `LFO(rate,delay,depth,trig)`: SAW ON, VCF CUTOFF 10, LFO RATE = rate, LFO DELAY = delay, LFO→DCO = depth, trigger = AUTO/MAN; VCA ENV A0 D0 S10 R0.
- `CHORUS(m)`: SAW ON, VCF CUTOFF 10, VCA MODE GATE, CHORUS = m.
- `HPF(p)`: SAW ON, VCF CUTOFF 10, HPF = p.

`GATE` significa VCA MODE = GATE. Si una unidad no tiene ese switch, usar
ENV A0 D0 S10 R0 y anotarlo. Las tomas de ruido usan el ruido del Juno como
excitación y la nota solo para abrir la puerta. En los atajos, los decimales
se escriben con punto (`2.5`), porque la coma separa argumentos.

### 3.2 Baseline

| ID | Ajuste | Nota / duración | Cierra |
|---|---|---|---|
| `BASE-SILENCE` | P0, sin nota | 10 s de silencio | Ruido de fondo / QA |
| `BASE-A4` | P0 | A4, 2 s | Afinación inicial |
| `BASE-P0` | P0 | C3, 3 s | Referencia de nivel/timbre |
| `BASE-PANEL` | P0 | Foto frontal + número de serie | Presencia de VCA LEVEL en el 6; estado de switches |

### 3.3 DCO / PWM / SUB

| ID | Ajuste | Nota / duración | Cierra |
|---|---|---|---|
| `DCO-PWM-00` | `PWM(0)` | C3, 3 s | N2/§8: rango PWM; J1/J6: comparador y polaridad |
| `DCO-PWM-05` | `PWM(5)` | C3, 3 s | N2: punto medio del mando |
| `DCO-PWM-10` | `PWM(10)` | C3, 3 s | N2: extremo; el manual del 60 da 50–95 % (validar) |
| `DCO-PWM-ENV` | `PWM-ENV` | C3, 4 s | J4: PWM MODE ENV en 6/60 |
| `DCO-SUB` | `SUB` | C3, 3 s | J1: sub del Juno-6 y nivel |
| `DCO-PWM-25` | `PWM(2.5)` | C3, 3 s | **OPC**: forma de la curva |
| `DCO-PWM-75` | `PWM(7.5)` | C3, 3 s | **OPC**: forma de la curva |

**Lectura:** mide la fracción de tiempo en nivel alto (duty) y el signo del
pulso. A PWM 0, un 50 % apoya el rango 50–95 %; un 5 % apoya el rango 5–95 %.
La polaridad del pulso del 6 se compara con la del 60 en las mismas tomas.

### 3.4 VCF

| ID | Ajuste | Nota / duración | Cierra |
|---|---|---|---|
| `VCF-KEY-C2` | `KEY(C2)` | C2, 3 s | `kybdTracking` (~92 %) |
| `VCF-KEY-C3` | `KEY(C3)` | C3, 3 s | `kybdTracking` |
| `VCF-KEY-C4` | `KEY(C4)` | C4, 3 s | `kybdTracking` |
| `VCF-KEY-C5` | `KEY(C5)` | C5, 3 s | `kybdTracking` |
| `VCF-RES-00` | `RES(0)` | C3, 5 s | §2.2: curva de resonancia del 60 |
| `VCF-RES-05` | `RES(5)` | C3, 5 s | §2.2: punto medio |
| `VCF-RES-10` | `RES(10)` | C3, 5 s | §2.2: extremo |
| `VCF-RES-25` | `RES(2.5)` | C3, 5 s | **OPC**: forma de la curva |
| `VCF-RES-75` | `RES(7.5)` | C3, 5 s | **OPC**: forma de la curva |

**Lectura:** con ruido y la puerta abierta, el corte se mide por el punto
−3 dB del espectro; el tracking se calcula como desplazamiento del corte por
octava de la nota. La resonancia se mide por altura y Q del pico.

### 3.5 ADSR / VCA

| ID | Ajuste | Nota / duración | Cierra |
|---|---|---|---|
| `ADSR-ATK-00` | `ADSR(0,0,10,0)` | C3, 4 s | §2.3: ataque del 60 vs 6; J6 sin escalones DAC |
| `ADSR-ATK-10` | `ADSR(10,0,10,0)` | C3, 6 s | §2.3: ataque máximo |
| `ADSR-DEC-00` | `ADSR(0,0,0,0)` | C3, 2 s + 2 s de cola | §2.3: decay mínimo |
| `ADSR-DEC-10` | `ADSR(0,10,0,0)` | C3, 2 s + 13 s de cola | §2.3: decay máximo; continuidad del 6/60 |
| `ADSR-REL-00` | `ADSR(0,0,10,0)` | C3, 2 s + 2 s de cola | §2.3: release mínimo |
| `ADSR-REL-10` | `ADSR(0,0,10,10)` | C3, 2 s + 14 s de cola | §2.3: release máximo; continuidad del 6/60 |
| `ADSR-ATK-05` | `ADSR(5,0,10,0)` | C3, 5 s | **OPC**: forma de la curva |
| `ADSR-DEC-05` | `ADSR(0,5,0,0)` | C3, 2 s + 8 s de cola | **OPC**: forma de la curva |
| `ADSR-REL-05` | `ADSR(0,0,10,5)` | C3, 2 s + 8 s de cola | **OPC**: forma de la curva |
| `VCA-LEVEL-00` | `VCA(0)` | C3, 3 s | §3: `vcaLevel` en el 6 (si existe) |
| `VCA-LEVEL-10` | `VCA(10)` | C3, 3 s | §3: `vcaLevel` en el 6; referencia 60 |

**Lectura:** ataque = tiempo 10→90 %; decay/release = tiempo hasta −40 dB
respecto al pico/sustain. La cola se graba entera, sin recortar. La presencia
de escalones en el 6/60 es evidencia de que `adsrDacSteps` no debe aplicarse
a esas rutas.

### 3.6 LFO

| ID | Ajuste | Nota / duración | Cierra |
|---|---|---|---|
| `LFO-RATE-00` | `LFO(0,0,5,AUTO)` | C4, 20 s | J2/§7.1: tasa mínima |
| `LFO-RATE-05` | `LFO(5,0,5,AUTO)` | C4, 10 s | J2/§7.1: punto medio (~2,04 Hz esperado) |
| `LFO-RATE-10` | `LFO(10,0,5,AUTO)` | C4, 8 s | J2/§7.1: tasa máxima |
| `LFO-DELAY-00` | `LFO(5,0,5,AUTO)` | C4, 8 s | J2/§12.5: delay mínimo |
| `LFO-DELAY-10` | `LFO(5,10,5,AUTO)` | C4, 8 s | J2/§12.5: delay máximo (medir; manuales 1,5/2/2,5 s) |
| `LFO-TRIG-AUTO` | `LFO(5,5,5,AUTO)` | C4 2 s + 1 s + C4 2 s | J2/F2: LFO libre |
| `LFO-TRIG-MAN` | `LFO(5,5,5,MAN)` | C4 2 s + 1 s + C4 2 s | J2/F2: rearme por tecla |
| `LFO-DEPTH-MAX` | `LFO(5,0,10,AUTO)` | C4, 6 s | N1/§7.1: profundidad máxima (~2,526 st) |
| `LFO-RATE-02` | `LFO(2.5,0,5,AUTO)` | C4, 12 s | **OPC**: forma de la curva |
| `LFO-RATE-07` | `LFO(7.5,0,5,AUTO)` | C4, 8 s | **OPC**: forma de la curva |
| `LFO-DELAY-05` | `LFO(5,5,5,AUTO)` | C4, 8 s | **OPC**: forma del RC |

**Lectura:** la tasa se mide por periodo de la modulación de pitch (no por
cruces de la onda de audio). El delay es el tiempo hasta que la modulación
alcanza el 63 % de su valor. AUTO/MAN se compara por la fase al inicio de la
segunda nota: en MAN debe rearmarse; en AUTO no.

### 3.7 Coro

| ID | Ajuste | Nota / duración | Cierra |
|---|---|---|---|
| `CHORUS-OFF` | `CHORUS(off)` | C4, 6 s | Referencia seca |
| `CHORUS-I` | `CHORUS(I)` | C4, 20 s | §7.2/§12.4: tasa I |
| `CHORUS-II` | `CHORUS(II)` | C4, 30 s | §7.2/§12.4: tasa II (0,842 vs 0,863) |
| `CHORUS-BOTH` | `CHORUS(I+II)` | C4, 10 s | §7.2/§12.4: tasa I+II (7,85 vs 9,75) |
| `CHORUS-CLICK-I` | `CHORUS(I)` + VCA ENV A0 D0 S0 R0 | C3, ~100 ms + 2 s | **OPC**: retardo base / depths |
| `CHORUS-CLICK-II` | `CHORUS(II)` + VCA ENV A0 D0 S0 R0 | C3, ~100 ms + 2 s | **OPC**: retardo base / depths |
| `CHORUS-CLICK-BOTH` | `CHORUS(I+II)` + VCA ENV A0 D0 S0 R0 | C3, ~100 ms + 2 s | **OPC**: retardo base / depths |

**Lectura:** con una nota sostenida, la separación de las bandas laterales da
la tasa de modulación; la anchura de las bandas da la profundidad. La toma II
es de 30 s a propósito: 0,842 y 0,863 Hz están a 2,5 %, y con 8 s no se
distinguen con seguridad. Si la incertidumbre supera 0,02 Hz, repetir II con
60 s (usar el tiempo opcional).

### 3.8 Opcionales de HPF y control

| ID | Ajuste | Nota / duración | Cierra |
|---|---|---|---|
| `HPF-00` | `HPF(0)` | C3, 3 s | J3/§2.1: validación del HPF |
| `HPF-05` | `HPF(5)` | C3, 3 s | **OPC**, solo J6: continuo |
| `HPF-10` | `HPF(10)` | C3, 3 s | **OPC**, solo J6: continuo |
| `HPF-60-1` | `HPF(1)` | C3, 3 s | **OPC**, solo J60: conmutado |
| `HPF-60-2` | `HPF(2)` | C3, 3 s | **OPC**, solo J60: conmutado |
| `HPF-60-3` | `HPF(3)` | C3, 3 s | **OPC**, solo J60: conmutado |

### 3.9 Cierre y repetibilidad

| ID | Ajuste | Nota / duración | Cierra |
|---|---|---|---|
| `REPEAT-PWM-00` | `PWM(0)` | C3, 3 s | Repetibilidad de la toma de PWM |
| `REPEAT-ADSR-DEC-10` | `ADSR(0,10,0,0)` | C3, 2 s + 13 s de cola | **OPC**: repetibilidad del decay largo |
| `BASE-A4-END` | P0 | A4, 2 s | Deriva de afinación de la sesión |
| `FINAL-SILENCE` | P0, sin nota | 10 s de silencio | Ruido de fondo final |

## 4. Manifiesto

Cada archivo se registra en `Tests/capture/manifest_template.csv` (cabecera
lista para copiar). Columnas:

`session_id,capture_id,file,model,serial,date,operator,block,settings,note,gate_s,total_s,sample_rate,bit_depth,channels,peak_dbfs,closes,status,notes`

- `session_id`: `J60-AAAAMMDD-01` o `J6-AAAAMMDD-01`; una sesión por unidad y fecha.
- `capture_id`: el ID de la tabla de §3.
- `file`: `<session_id>_<capture_id>.wav`, sin espacios. En `BASE-PANEL` (sin audio), el nombre de la foto; `total_s` = 0.
- `model`: `J60` o `J6`.
- `date`: `AAAA-MM-DD`; `operator`: iniciales o alias.
- `block`: `baseline`, `DCO`, `VCF`, `ADSR`, `LFO`, `coro`, `HPF` o `cierre`.
- `note`: nota interpretada (`C3`, `A4`, `—` si no hay nota).
- `settings`: el atajo (`PWM(5)`, `ADSR(0,10,0,0)`, etc.) y cualquier desvío.
- `gate_s` / `total_s`: duración de la nota y del archivo.
- `closes`: referencias separadas por `;` (`N2;J1;J6`).
- `status`: `ok`, `repeat` o `reject`.
- `notes`: ruido, hum, golpes, cambio de gain, etc.
- Si `settings` o `notes` contienen comas, entrecomillar el campo CSV.

Guardar los WAV en `Tests/capture/raw/<session_id>/` (ignorado por git) y una
copia fuera del repo. El manifiesto de la sesión puede vivir junto a los WAV;
la plantilla versionada no lleva datos personales.

## 5. Qué [A CONFIRMAR] cierra cada bloque

| Pregunta abierta | Tomas | Criterio de cierre |
|---|---|---|
| **N2 / §8 — rango PWM del 6** | `DCO-PWM-00/05/10` (60 como control) | **60 cerrado documentalmente**: manual de servicio, sierra en (−) y VR6/VR7 a 50/95 % ⇒ rango 50–95 %. Para el 6, duty ≈50 % a PWM 0 y ≈95 % a PWM 10 ⇒ 50–95; duty ≈5 % a PWM 0 ⇒ 5–95. Si 6 y 60 difieren, mapeo por modelo. |
| **J1 / J6 — comparador y polaridad del 6** | `DCO-PWM-00/10` | Signo del pulso y duty en las mismas condiciones que el 60. Si el 6 invierte, no reutilizar el comparador del 106. |
| **J4 — PWM MODE ENV en 6/60** | `DCO-PWM-ENV` | El duty debe seguir a la envolvente; si no cambia, la posición ENV no es canónica. |
| **J1 — SUB del Juno-6** | `DCO-SUB` | Fundamental una octava por debajo y nivel audible; si no aparece, el sub no es canónico. |
| **`kybdTracking` ~92 %** | `VCF-KEY-C2..C5` | Corte −3 dB en cada nota; ajustar la pendiente en octavas y comparar con 1 octava/octava. Desviación >2 % ⇒ revisar `0.375`/`vcfWidth`. |
| **§2.2 — resonancia del 60** | `VCF-RES-00/05/10` | Frecuencia y Q del pico; si el 60 difiere del 6 >5 %, necesita curva propia. |
| **§2.3 — ADSR del 60** | `ADSR-ATK-*`, `ADSR-DEC-*`, `ADSR-REL-*` | Tiempos 10–90 % / −40 dB. Si 60 vs 6 difiere >5 % y supera 2× la repetibilidad, tabla propia del 60. |
| **J6 — DAC en 6/60** | `ADSR-DEC-10`, `ADSR-REL-10` | La envolvente debe ser continua; escalones visibles ⇒ no aplicar `adsrDacSteps` a 6/60. |
| **§3 — `vcaLevel` en el 6** | `VCA-LEVEL-00/10` + foto | **Decidido: extra visible**; la ficha no lista el mando. La captura sólo confirma si existe físicamente y si el RMS cambia; si no existe, se mantiene etiquetado como extra, no se oculta. |
| **J2 / §7.1 — tasa del LFO 60/6** | `LFO-RATE-00/05/10` | A mitad de mando, ~2,04 Hz (no 4,76). Comparar 0,14 / 2,04 / 21,1 Hz con tolerancia 2 %. |
| **J2 / §12.5 — delay del LFO** | `LFO-DELAY-00/10` | Medir el tope y la forma RC; los manuales dan 1,5/2/2,5 s y no se asume 0–2 s. No usar el holdoff del firmware del 106. |
| **J2 / F2 — trigger AUTO/MAN** | `LFO-TRIG-AUTO/MAN` | En MAN la fase se rearma por tecla; en AUTO sigue libre. |
| **N1 — profundidad máxima 60/6** | `LFO-DEPTH-MAX` | Desviación máxima en cents; objetivo ~2,526 st; si difiere, tabla por modelo. |
| **§7.2 / §12.4 — tasas del coro II/I+II** | `CHORUS-I/II/BOTH` | II: decidir 0,842 vs 0,863 (necesita 30 s); I+II: decidir 7,85 vs 9,75. Si 60 y 6 difieren, reparto por modelo. |
| **J7 — coro del 60/6** | `CHORUS-*` | Profundidad, forma del LFO y retardo; el hardware es mono. El estéreo del plugin no se usa para esta comparación. |
| **§7.2 / §12.3 — retardo base** | `CHORUS-CLICK-*` (OPC) | Retardo del pico/click; contraste con 3,3 ms. |
| **J3 — HPF del 6** | `HPF-*` (OPC) | Continuidad y puntos de la curva; validación, no bloqueante. |

## 6. Criterios de calidad

Una toma no se usa si:

- hay clipping o el pico queda por debajo de −30 dBFS, salvo `BASE-SILENCE`,
  `FINAL-SILENCE` y `VCA-LEVEL-00` cuando el nivel cero sea silencio: ahí el
  silencio es el resultado esperado;
- se movió la ganancia, el volumen maestro o el mando de TUNE;
- se oye un golpe de mesa, hum o click externo;
- la nota no tiene la duración/altura anotada;
- el archivo no es 96/48 kHz y 24 bits, o no es mono.

Al cerrar:

1. Repetir **una** toma de control (`REPEAT-PWM-00` o `REPEAT-ADSR-DEC-10`) y
   comparar con la original; si no coincide, revisar la sesión.
2. Grabar A4 final y 10 s de silencio.
3. Verificar con `ffprobe` formato, frecuencia, canales y duración de cada WAV:
   ```bash
   ffprobe -v error -select_streams a:0 \
     -show_entries stream=sample_rate,channels,bits_per_sample \
     -show_entries format=duration -of default=nw=1 archivo.wav
   ```
4. Guardar SHA-256 de los WAV y dos copias (una fuera del repo).
5. Completar el manifiesto y anotar las tomas `reject`/`repeat`.
6. No commitear audio crudo. Solo se versionan este protocolo, la plantilla y,
   si se decide, un resumen sin números de serie.

## 7. Después de la sesión

- Copiar los WAV a `Tests/capture/raw/<session_id>/` (ignorado) y a un disco
  externo.
- Rellenar el manifiesto; no mezclar sesiones de 60 y 6 en el mismo CSV.
- Analizar con las métricas de §5 y anotar en el informe del 60/6 qué tabla o
  constante cambia. Si una pregunta no se cierra, dejarla abierta: una toma
  ambigua no es una medida.
- Si se repite en la otra unidad, usar el mismo interfaz, ganancia, cables y
  orden de tomas; comparar únicamente diferencias relativas.
- Las decisiones de código se toman después, con las dos unidades o con la
  evidencia suficiente; este protocolo no cambia defaults por sí solo.
