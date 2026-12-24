#include "../Tanuki/editor.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    static EditorHistory h;
    EditorSnapshot before, after, result;
    editor_snapshot(&before, MANDALA, "seal A {\n  mend 1;\n}", 10);
    editor_snapshot(&after, LOOM, "seal", 4);
    assert(editor_history_record(&h, &before, after.school, after.source));
    assert(editor_history_undo(&h, &after, &result));
    assert(!strcmp(result.source, before.source) && result.school == MANDALA && result.caret == 10);
    assert(editor_history_redo(&h, &result, &before));
    assert(!strcmp(before.source, "seal") && before.school == LOOM);
    assert(editor_line_start("abc\ndef\n", 6) == 4);
    assert(editor_vertical("abc\nx\n12345", 3, 1) == 5);
    unsigned row, col;
    editor_visual_coords("abcdefgh\nxyz", 10, 4, &row, &col);
    assert(row == 2 && col == 1);
    assert(editor_visual_position("abcdefgh\nxyz", 2, 1, 4) == 10);
    for (unsigned i=0;i<100;i++) {
        editor_snapshot(&before, MANDALA, "a", 1);
        assert(editor_history_record(&h,&before,MANDALA,"b"));
    }
    assert(h.undo_count==EDITOR_HISTORY_LIMIT);
    editor_visual_coords("abcdefgh",4,4,&row,&col);assert(row==1&&col==0);
    size_t start,n;assert(editor_visual_line("long word next",1,8,&start,&n)&&start==5&&n==5);
    const GlyphEntry *glyphs[GLYPH_PALETTE_MAX];
    int count=editor_palette(LOOM,PALETTE_ALL,"warp 2 2 2 thread ",18,"",glyphs,GLYPH_PALETTE_MAX);
    assert(count==2&&!strcmp(glyphs[0]->name,"wind")&&!strcmp(glyphs[1]->name,"ink"));
    count=editor_palette(LOOM,PALETTE_ALL,"",0,"cast",glyphs,GLYPH_PALETTE_MAX);
    assert(count==1&&!strcmp(glyphs[0]->name,"cast-off"));
    count=editor_palette(MANDALA,PALETTE_NOUNS,"",0,"radi",glyphs,GLYPH_PALETTE_MAX);
    assert(count==2&&!strcmp(glyphs[0]->name,"radiance")&&!strcmp(glyphs[1]->name,"radial-momentum"));
    count=editor_palette(MANDALA,PALETTE_NOUNS,"",0,"radianc",glyphs,GLYPH_PALETTE_MAX);
    assert(count==1&&!strcmp(glyphs[0]->name,"radiance"));
    count=editor_palette(MANDALA,PALETTE_NOUNS,"",0,"gravity-percent",glyphs,GLYPH_PALETTE_MAX);
    assert(count==1&&!strcmp(glyphs[0]->name,"gravity-percent"));
    assert(editor_token_count("warp 2 2 2\nthread wind")==6);
    const char *draft="radiance of nearest-lantern ";
    count=editor_palette(MANDALA,PALETTE_ALL,draft,strlen(draft),"",glyphs,GLYPH_PALETTE_MAX);
    assert(count==3&&!strcmp(glyphs[0]->name,"becomes"));
    puts("Editor snapshots, undo/redo, caret and wrapped click positions passed.");
}
