#ifndef LEAF_GRAMMAR_H
#define LEAF_GRAMMAR_H
#include "foundry.h"

/* Bounded declarative shape grammar, suitable for repeated procedural facade
   generation. Token names and rule arrays are borrowed from the caller. */
#define LEAF_GRAMMAR_LIMIT 512
typedef enum { GRAMMAR_MODULE, GRAMMAR_SEQ, GRAMMAR_PICK, GRAMMAR_REPEAT,
               GRAMMAR_MAYBE } LeafGrammarKind;
typedef struct LeafGrammar LeafGrammar;
typedef struct { float weight; const LeafGrammar *rule; } LeafGrammarChoice;
struct LeafGrammar {
    LeafGrammarKind kind;
    union {
        const char *name;
        struct { const LeafGrammar *items; size_t count; } seq;
        struct { const LeafGrammarChoice *choices; size_t count; } pick;
        struct { unsigned min, max; const LeafGrammar *rule; } repeat;
        struct { float probability; const LeafGrammar *rule; } maybe;
    } as;
};
typedef struct { const char *name; float width, min_width, max_width; } LeafGrammarModule;
typedef struct { const char *name; float start, width; } LeafModuleSpan;
typedef struct { const char *names[LEAF_GRAMMAR_LIMIT]; size_t count; } LeafGrammarTokens;
typedef struct { LeafModuleSpan spans[LEAF_GRAMMAR_LIMIT]; size_t count; } LeafGrammarLayout;
bool grammar_expand(const LeafGrammar *rule, uint32_t *seed, LeafGrammarTokens *out);
bool grammar_fit(const LeafGrammarTokens *tokens, const LeafGrammarModule *modules,
                 size_t count, float length, LeafGrammarLayout *out);
bool grammar_layout(const LeafGrammar *rule, const LeafGrammarModule *modules,
                    size_t count, float length, uint32_t seed, unsigned attempts,
                    LeafGrammarLayout *out);

typedef struct { Mat4 root; float width, height, depth; } LeafArchScope;
typedef enum { SCOPE_FRONT, SCOPE_BACK, SCOPE_RIGHT, SCOPE_LEFT } LeafScopeFace;
typedef enum { SCOPE_X, SCOPE_Y, SCOPE_Z } LeafScopeAxis;
bool scope_face(const LeafArchScope *scope, LeafScopeFace side, LeafArchScope *out);
bool scope_split(const LeafArchScope *scope, LeafScopeAxis axis, const float *weights,
                 size_t count, LeafArchScope *out);

typedef enum { OPENING_RECT, OPENING_ARCH, OPENING_ROUND } LeafOpeningKind;
typedef struct {
    LeafOpeningKind kind;
    float cx, cy, width, height;
    unsigned segments; /* 0 = 24 */
} LeafOpening;
bool opening_outline(LeafContour *out, LeafOpening o);
bool geo_wall_panel(Mesh *out, float width, float height, float thickness,
                    const LeafOpening *openings, size_t count, Color color);
bool geo_opening_frame(Mesh *out, LeafOpening opening, float border,
                       float thickness, Color color);
bool geo_opening_insert(Mesh *out, LeafOpening opening, float thickness, Color color);
bool geo_hip_roof(Mesh *out, float width, float depth, float height, float ridge, Color color);
bool geo_staircase(Mesh *out, float width, float rise, float run, unsigned steps, Color color);
#endif
