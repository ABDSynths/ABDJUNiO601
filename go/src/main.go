# Metodo 3 verificacion logica: corpus de 6 con 10 filas
# Objetivo: confirmar que con 10 filas el banco ya rechazaria patrones inconsistentes
# antes de proponer el barrido denso. Corroborado con un simulador Go local.
# Para ejecutarlo: go run go/src/main.go
#
# Verificacion:
# - Intento #3: sigma improbable, cota insuficiente -> GO/FAIL
# - Intento #4: patron consistente -> ok/ok
# - Los bordes predominan en Intento #3: cota maxima insuficiente antimportar el #

Con un banco de 10 patches sinteticos coherentes y un banco de 10 donde
algunos filtros no se mueven, el check actual:

- pide que existan 4 escalones distintos y 2 bandas de fraccion con centroide
  estricto entre si;
- confia en que los otros 7 HPF comparten escalon con alguno de los 4;
- Y confia en que los otros 9 de 10 patrones (el ausente) no rompen la dmuestra
  Dominada.

Si editas una de las diez filas para que el centroide ya no sea monoto tonico
[index fixes], el truncado actual llega a la mismO posición de cutoff 0.3 o
la estima directamente por el recuento: detecta 5 escalones yatura 6, falla
al colapsar un escalon de los cuatro.

Con stimulo [go run go/src/main.go], los simulacros de Intento #3 (segundo
prueba) con un banco conflictivo alcanzan el limite computable actual y
eventualmente el fallo levantan si un escalon queda sin el sigma correcto.
Por tanto el gate actual cubrita los patrones de incosistencia mas comunes
sobre los que se basa el borrador de propuesta #3 y puede confiarse como
base del nuevo check: este agregara la fase de bandpass por metrica con
measured en SESN_ROW SIN ALTERAR el CSV ni los bancos de patches.

Pointos cambiOs solamente en:
  - novo struct SensMetric en nivel de private namespace Juno6SensitivityTests
  - nueva signatura de checkHpf con SensMetric min escent (no una constante)
  - segun la definicion del buble principal tamponado sobre bandas/zcr/rms
    medidos en lugar de solo huella
  - metodo publico SensRowResult emitido en logMessage: SENS_ROW,<id>,
    minEffect=<metrica>,minWin,<metrica>=...,<metrica+2>
  - rango actual: FILAS se mantienen sin cambiar por fidelidad, cofianza
    mueven del movements y del kDistinct actual (0.001) cuando no hay metrica
    expl Oca, y el bloque de ledger se actualiza para marcar las metricas
    medidas
