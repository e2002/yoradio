#include "../core/irmode.h"

#if defined(IRREMOTE_MIN)

#include <stdint.h>

// Minimal replacement for IRutils.cpp used by IRREMOTE_MIN builds.
uint64_t reverseBits(uint64_t input, uint16_t nbits) {
  if (nbits <= 1) return input;
  if (nbits > (uint16_t)(sizeof(input) * 8)) nbits = sizeof(input) * 8;
  uint64_t output = 0;
  for (uint16_t i = 0; i < nbits; i++) {
    output <<= 1;
    output |= (input & 1);
    input >>= 1;
  }
  return (input << nbits) | output;
}

#endif
