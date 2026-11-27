// Source/Synth/JunoDcoLfoDepth.h
#pragma once

// Shim del perfil de profundidad LFO -> DCO compartido, segun la Fase 3 del
// workflow de promocion de ABDShared: el dato canonico vive en
// ABDShared/Code/SynthCore y aqui solo se reexporta.
//
// 6: tabla medida (max ~2,526 st); 60 la comparte por la asignacion de KR-106, pendiente de medida propia. 106: taper del pot + +/-4 st.
#include "SynthCore/JunoDcoLfoDepth.h"
