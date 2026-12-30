#ifndef YORADIO_IRMODE_H
#define YORADIO_IRMODE_H

// Include user settings early: IRREMOTE_FULL / IRREMOTE_MIN and optional
// IR_MIN_DECODE_* overrides are defined in myoptions.h.
#if __has_include("../../myoptions.h")
#include "../../myoptions.h"
#endif

#if defined(IRREMOTE_MIN)
  // Minimal IR build: NEC + RC5 + RC6 + Sony + raw hash (UNKNOWN).
  // Each protocol can be disabled/enabled in myoptions.h:
  //   #define IR_MIN_DECODE_NEC  0
  //   #define IR_MIN_DECODE_RC5  1
  //   #define IR_MIN_DECODE_RC6  1
  //   #define IR_MIN_DECODE_SONY 1
  //   #define IR_MIN_DECODE_HASH 1
  #ifndef IR_MIN_DECODE_NEC
    #define IR_MIN_DECODE_NEC  1
  #endif
  #ifndef IR_MIN_DECODE_RC5
    #define IR_MIN_DECODE_RC5  1
  #endif
  #ifndef IR_MIN_DECODE_RC6
    #define IR_MIN_DECODE_RC6  1
  #endif
  #ifndef IR_MIN_DECODE_SONY
    #define IR_MIN_DECODE_SONY 1
  #endif
  #ifndef IR_MIN_DECODE_HASH
    #define IR_MIN_DECODE_HASH 1
  #endif

  #ifndef _IR_ENABLE_DEFAULT_
    #define _IR_ENABLE_DEFAULT_ false
  #endif
  #ifndef DECODE_NEC
    #define DECODE_NEC  IR_MIN_DECODE_NEC
  #endif
  #ifndef DECODE_RC5
    #define DECODE_RC5  IR_MIN_DECODE_RC5
  #endif
  #ifndef DECODE_RC6
    #define DECODE_RC6  IR_MIN_DECODE_RC6
  #endif
  #ifndef DECODE_SONY
    #define DECODE_SONY IR_MIN_DECODE_SONY
  #endif
  #ifndef DECODE_HASH
    #define DECODE_HASH IR_MIN_DECODE_HASH
  #endif
#else
  // Full IR build (default, backwards compatible).
  #ifndef IRREMOTE_FULL
    #define IRREMOTE_FULL
  #endif
  #ifndef _IR_ENABLE_DEFAULT_
    #define _IR_ENABLE_DEFAULT_ true
  #endif
#endif

#endif
