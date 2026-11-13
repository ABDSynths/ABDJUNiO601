#pragma once

namespace abd::midi
{

// ============================================================================
// Filtro de canal de entrada (Sprint 18, G7 / F12)
//
// `midiChannel` estaba en la lista de calibracion pero nadie lo miraba: el
// plugin respondia a los 16 canales aunque estuviera en el 3. Se filtra en
// processBlock, antes de repartir notas, CC y pitch bend.
//
//   - parametro 0  -> OMNI, pasa todo;
//   - mensaje 0    -> no tiene canal (SysEx), pasa siempre;
//   - resto        -> debe coincidir.
// ============================================================================

inline bool acceptsChannel(int paramChannel, int messageChannel) noexcept
{
    if (messageChannel <= 0) return true;
    if (paramChannel <= 0) return true;
    return paramChannel == messageChannel;
}

} // namespace abd::midi
