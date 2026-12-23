// lz4.h - compressore LZ4 (blocco puro), scritto da zero dalla descrizione pubblica del formato - SkIzZoLFs / LfsCrew - GPL v3
#pragma once
#include "base.h"
/// Comprime src in 'out'. false se il risultato non e' piu' corto di src (allora conviene mandare il crudo).
bool comprimiLZ4(const uint8_t *src, size_t n, Byti &out);
