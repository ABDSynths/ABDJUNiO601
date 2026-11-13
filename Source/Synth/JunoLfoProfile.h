// Source/Synth/JunoLfoProfile.h
#pragma once

// Shim del perfil de LFO compartido, segun la Fase 3 del workflow de promocion
// de ABDShared (Docs/architecture/DSP_MODULE_PROMOTION_WORKFLOW.md): el dato
// canonico vive en ABDShared/Code/SynthCore y aqui solo se reexporta. Ni una
// linea de algoritmo duplicada.
//
// Contiene el circuito del LFO del Juno-6/60 (TA75558S + Schmitt): frecuencia
// 0,14 ... 21,1 Hz, delay RC y trigger AUTO/MAN. El 106 NO usa esto: sigue con
// su tabla ROM de firmware.
#include "SynthCore/JunoLfoProfile.h"
