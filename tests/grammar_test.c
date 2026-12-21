#include "../Leaf/grammar.h"
#include "../Leaf/topology.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void closed(Mesh *m) {
    MeshTopology t;
    assert(mesh_topology(m,1e-4f,&t));
    if(!t.watertight) fprintf(stderr,"bad topology: %zu edges, %zu manifold, %zu inconsistent, %zu degenerate\n",
                            t.boundary_edges,t.nonmanifold_edges,t.inconsistent_edges,t.degenerate_triangles);
    assert(t.watertight && t.signed_volume>0);
}
int main(void) {
    LeafGrammar window={.kind=GRAMMAR_MODULE,.as.name="window"};
    LeafGrammar repeat={.kind=GRAMMAR_REPEAT,.as.repeat={2,2,&window}};
    LeafGrammar pieces[]={{.kind=GRAMMAR_MODULE,.as.name="pier"},repeat,
                         {.kind=GRAMMAR_MODULE,.as.name="door"}};
    LeafGrammar seq={.kind=GRAMMAR_SEQ,.as.seq={pieces,3}};
    LeafGrammarTokens tokens={0},same={0};
    uint32_t seed=3,other=3;
    assert(grammar_expand(&seq,&seed,&tokens)&&grammar_expand(&seq,&other,&same));
    assert(tokens.count==4&&seed==other&&!strcmp(tokens.names[1],"window"));
    LeafGrammarModule modules[]={{"pier",1,1,1},{"window",2,1,3},{"door",1,1,2}};
    LeafGrammarLayout fit;
    assert(grammar_fit(&tokens,modules,3,8,&fit));
    assert(fit.count==4&&fabsf(fit.spans[3].start+fit.spans[3].width-8)<1e-5);
    assert(fit.spans[0].width==1&&!grammar_fit(&tokens,modules,3,20,&fit));
    assert(grammar_layout(&seq,modules,3,5,3,16,&fit));
    LeafGrammar door={.kind=GRAMMAR_MODULE,.as.name="door"};
    LeafGrammarChoice choices[]={{1,&window},{2,&door}};
    LeafGrammar pick={.kind=GRAMMAR_PICK,.as.pick={choices,2}};
    seed=3;
    assert(grammar_expand(&pick,&seed,&tokens)&&tokens.count==1);
    assert(!strcmp(tokens.names[0],"window"));
    LeafGrammar optional={.kind=GRAMMAR_MAYBE,.as.maybe={0,&door}};
    assert(grammar_expand(&optional,&seed,&tokens)&&tokens.count==0);
    optional.as.maybe.probability=1;
    assert(grammar_expand(&optional,&seed,&tokens)&&tokens.count==1);
    LeafGrammar overflow={.kind=GRAMMAR_REPEAT,.as.repeat={64,64,&repeat}};
    LeafGrammar overflow2={.kind=GRAMMAR_REPEAT,.as.repeat={64,64,&overflow}};
    assert(!grammar_expand(&overflow2,&seed,&tokens));
    LeafGrammar bad={.kind=GRAMMAR_REPEAT,.as.repeat={2,65,&window}};
    assert(!grammar_expand(&bad,&seed,&tokens));
    LeafArchScope s={mat_identity(),12,6,8},face,children[3];
    assert(scope_face(&s,SCOPE_RIGHT,&face)&&fabsf(face.root.m[12]-6)<1e-5&&face.width==8);
    assert(scope_split(&s,SCOPE_X,(float[]){1,2,3},3,children));
    assert(children[0].width==2&&children[1].width==4&&children[2].width==6);
    assert(children[0].root.m[12]==-5&&children[2].root.m[12]==3);
    assert(scope_split(&s,SCOPE_Y,(float[]){1,1},2,children)&&children[1].root.m[13]==3);
    assert(!scope_split(&s,SCOPE_Z,(float[]){0,1},2,children));
    LeafOpening opens[]={{OPENING_ARCH,-1.6f,0,1.5f,2.5f,24},
                         {OPENING_ROUND,1.6f,.5f,1.4f,1.4f,24}};
    Mesh m={0};Color c=RGB(.8f,.65f,.5f);
    assert(geo_wall_panel(&m,6,4,.3f,opens,2,c));
    closed(&m);
    MeshTopology t;
    assert(mesh_topology(&m,1e-4f,&t)&&t.euler==-2); /* two through holes */
    size_t old_count=m.count;
    LeafOpening invalid[]={{OPENING_RECT,-1,0,2,3,0},{OPENING_RECT,0,0,2,3,0}};
    assert(!geo_wall_panel(&m,6,4,.3f,invalid,2,c)&&m.count==old_count);
    assert(geo_opening_frame(&m,opens[0],.12f,.4f,c));closed(&m);
    assert(geo_opening_insert(&m,opens[1],.1f,c));closed(&m);
    assert(geo_hip_roof(&m,5,6,2,.65f,c));closed(&m);
    assert(geo_hip_roof(&m,5,6,2,0,c));closed(&m);
    assert(geo_hip_roof(&m,5,6,2,1,c));closed(&m);
    assert(geo_staircase(&m,2,3,5,10,c));closed(&m);
    mesh_free(&m);
    puts("Grammar: deterministic expansion, fit, scopes, apertures, roofs and stairs passed.");
}
