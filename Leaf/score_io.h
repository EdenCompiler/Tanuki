#ifndef LEAF_SCORE_IO_H
#define LEAF_SCORE_IO_H
#include "audio.h"
#include <stdio.h>

typedef struct { float beat, bpm; } LeafTempoPoint;
typedef struct {
    const LeafTempoPoint *tempo;
    size_t tempo_count;
    /* Zero initializes to 4/4. MIDI denominator must be a power of two. */
    unsigned meter_top, meter_bottom;
} LeafScoreTiming;

/* Use binary streams. The caller owns the streams, including successful
   closing/flushing and deletion of any incomplete output on I/O failure.
   WAV emits one score cycle plus tail seconds; pass -1 for a full mix or
   a LeafInstrument for a solo stem. All stems are time-aligned. */
bool leaf_score_write_wav(FILE *out, const LeafScore *score, const LeafScoreTiming *timing,
                          int rate, int bits, float tail, int stem);
bool leaf_score_write_midi(FILE *out, const LeafScore *score, const LeafScoreTiming *timing,
                           unsigned ppq);
const char *leaf_score_stem_name(LeafInstrument instrument);
#endif
