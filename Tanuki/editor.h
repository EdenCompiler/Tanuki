#ifndef TANUKI_EDITOR_H
#define TANUKI_EDITOR_H
#include <stdbool.h>
#include <stddef.h>
#include "magic.h"

enum { EDITOR_HISTORY_LIMIT = 24 };
typedef struct {
    char source[SPELL_MAX_SOURCE];
    size_t caret;
    School school;
} EditorSnapshot;
typedef struct {
    EditorSnapshot undo[EDITOR_HISTORY_LIMIT], redo[EDITOR_HISTORY_LIMIT];
    unsigned undo_count, redo_count;
} EditorHistory;
void editor_history_reset(EditorHistory *history);
void editor_snapshot(EditorSnapshot *snapshot, School school, const char *source, size_t caret);
bool editor_history_record(EditorHistory *history, const EditorSnapshot *before, School school,
                           const char *source);
bool editor_history_undo(EditorHistory *history, const EditorSnapshot *current,
                         EditorSnapshot *out);
bool editor_history_redo(EditorHistory *history, const EditorSnapshot *current,
                         EditorSnapshot *out);
size_t editor_line_start(const char *text, size_t caret);
size_t editor_line_end(const char *text, size_t caret);
size_t editor_vertical(const char *text, size_t caret, int direction);
/* Return byte range for a visual row without rewriting the source. */
bool editor_visual_line(const char *text,unsigned row,unsigned width,size_t *start,size_t *length);
size_t editor_visual_position(const char *text, unsigned row, unsigned col, unsigned width);
void editor_visual_coords(const char *text, size_t caret, unsigned width, unsigned *row,
                          unsigned *col);
/* UI-only palette, shared by filters, inspector and input hit testing.
   Entries describe the native compiler grammar; recipes remain optional. */
typedef enum { PALETTE_ALL, PALETTE_FORMS, PALETTE_VERBS, PALETTE_NOUNS,
               PALETTE_MINE, PALETTE_RECIPES, PALETTE_COUNT } PaletteTab;
typedef enum { GLYPH_FORM, GLYPH_VERB, GLYPH_NOUN, GLYPH_NUMBER, GLYPH_RECIPE, GLYPH_SAVED } GlyphKind;
typedef struct {
    const char *name, *hint;
    GlyphKind kind;
    unsigned arity;
} GlyphEntry;
#define GLYPH_PALETTE_MAX 128
int editor_palette(School school, PaletteTab tab, const char *source, size_t caret,
                   const char *query, const GlyphEntry **out, int capacity);
const GlyphEntry *editor_glyph(School school, const char *word);
const char *editor_glyph_kind(GlyphKind kind);
unsigned editor_token_count(const char *source);
#endif
