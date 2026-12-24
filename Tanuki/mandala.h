#ifndef TANUKI_MANDALA_H
#define TANUKI_MANDALA_H
#include "magic.h"

/* Covenant surface language. Bounded lowering to the existing typed VM
   grammar, with byte-level source maps for compiler diagnostics and glyphs. */
enum { MANDALA_LOWER_CAP = SPELL_MAX_SOURCE * 4 };
typedef struct {
    char text[MANDALA_LOWER_CAP];
    uint16_t origin[MANDALA_LOWER_CAP];
    size_t length;
} MandalaLowered;
bool mandala_legacy(const char *source);
bool mandala_lower(const char *source,MandalaLowered *out,SpellError *error);
bool loom_program_source(const char *source);
bool loom_program_lower(const char *source,MandalaLowered *out,SpellError *error);
void mandala_remap_error(const char *source,const MandalaLowered *lowered,SpellError *error);
size_t mandala_lowered_caret(const MandalaLowered *lowered,size_t source_caret);
/* Reference-like semantic ring tree, derived from the authored phrases.
   Connective grammar words do not create extra magical operands. */
enum { MANDALA_ART_CAP=96 };
typedef enum {ART_RING=-1,ART_OTHER,ART_VERB,ART_NOUN,ART_FORM,ART_NUMBER,ART_NAME} MandalaArtKind;
typedef struct {int parent,kind;size_t offset;} MandalaArtNode;
typedef struct {MandalaArtNode nodes[MANDALA_ART_CAP];int count,root,hot;} MandalaArt;
void mandala_art(const char *source,size_t caret,MandalaArt *art);
#endif
