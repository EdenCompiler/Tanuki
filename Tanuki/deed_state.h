#ifndef TANUKI_DEED_STATE_H
#define TANUKI_DEED_STATE_H
#include <stdint.h>

/* Saved world ledger. Bitsets make collection and awards idempotent. */
enum { DEED_CHART_SIZE = 80, DEED_CHART_WORDS = 100 };
typedef struct {
    uint64_t chart[DEED_CHART_WORDS];
    uint32_t earned;
    uint32_t casts, book_casts, claws, drums, falls, rewinds, purchases, foes, imps, foe_kinds;
    uint16_t chart_reached, chart_last, praise;
    uint8_t hearts, won;
    float drum_end, drum_ready, drum_strike;
} DeedState;
#endif
