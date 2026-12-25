#pragma once
#include <array>
#include <atomic>
#include <cstddef>

namespace Cal
{
/** Secuencia de publicacion de una tabla de calibracion (patron seqlock).
    El hilo de mensajes es el unico que escribe estas tablas: invalida la
    secuencia, copia valores y flag, y la vuelve a publicar. Los getters que
    usa el hilo de audio leen entre las dos marcas, asi que nunca ven media
    tabla nueva mezclada con media vieja (ni un import a medio copiar). */
struct TableSequence
{
    std::atomic<unsigned> ticket{0};

    void beginWrite() noexcept { ticket.fetch_add(1, std::memory_order_acq_rel); }
    void endWrite() noexcept { ticket.fetch_add(1, std::memory_order_release); }
    unsigned load() const noexcept { return ticket.load(std::memory_order_acquire); }
    static bool isValid(unsigned value) noexcept { return (value & 1u) == 0u; }
};

/** Publica la tabla y su flag de activacion juntos: cualquier lector ve la
    tabla anterior completa o la nueva completa. */
template <typename T, std::size_t N>
inline void publishTable(TableSequence& sequence, std::array<T, N>& table, bool& active,
                         const std::array<T, N>& values, bool isActive)
{
    sequence.beginWrite();
    table  = values;
    active = isActive;
    sequence.endWrite();
}

/** Cambia solo el flag, dentro de la misma secuencia. */
inline void publishActive(TableSequence& sequence, bool& active, bool isActive) noexcept
{
    sequence.beginWrite();
    active = isActive;
    sequence.endWrite();
}

/** Aplica una tabla de `_tables`: ausente no toca nada, desactivada apaga
    la tabla y activada sustituye sus valores. */
template <typename T, std::size_t N>
inline void applyTable(TableSequence& sequence, std::array<T, N>& table, bool& active,
                       const std::array<T, N>& staged, bool present, bool enabled)
{
    if (!present)
        return;

    if (enabled)
        publishTable(sequence, table, active, staged, true);
    else
        publishActive(sequence, active, false);
}

/** Lee un valor de una tabla publicada: el de la tabla si esta activa, el de
    `factory` si no, pero solo si la secuencia no cambio durante la lectura.
    Si un import esta en curso y no acaba en unos pocos intentos, cae a
    `factory` (un estado valido) en vez de dejar el hilo de audio esperando. */
template <typename T, std::size_t N, typename Factory>
inline T readPublished(const TableSequence& sequence, const std::array<T, N>& table,
                       const bool& active, std::size_t index, Factory&& factory)
{
    // Un import mantiene la secuencia invalida solo durante la copia de la
    // tabla (16 KB en la DAC), asi que en la practica basta un reintento.
    // El limite evita que el hilo de audio espere para siempre si el hilo
    // de mensajes queda desalojado a mitad de la publicacion.
    constexpr int kAttempts = 1024;

    for (int attempt = 0; attempt < kAttempts; ++attempt)
    {
        const unsigned before = sequence.load();
        if (!TableSequence::isValid(before))
            continue;

        const T value = active ? table[index] : static_cast<T>(factory());
        if (sequence.load() == before)
            return value;
    }

    return static_cast<T>(factory());
}
} // namespace Cal
