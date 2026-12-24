#include "../Tanuki/mod_api.h"
#include "../Tanuki/mod_material_ext.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char source[]=
"mod painting { api=8; "
"material glazed { roughness=.25; metalness=.8; emission=.1; smooth=1; specular=.7; reflection=.4; fuzz=.1; translucency=.2; "
"pattern=stripes; pattern-scale=4; pattern-amount=.2; pattern-color=(.1,.4,.9); "
"field base {op=fbm; period=4; octaves=3; seed=7;} "
"field ridges {op=ridged; a=base;} "
"field mix {op=mix; a=base; b=ridges; c=base;} "
"pigment=mix; height=ridges; roughness-field=base; "
"ramp(0,(.1,.2,.3)); ramp(.5,(.4,.6,.8)); ramp(1,(.8,.9,1)); "
"texture-size=32; repeat=2; normal-strength=.3; "
"surface-shader=\"surface { rgb=vec3(red*.8,green,blue); }\"; vertex-shader=\"vertex { offset=vec3(0,.1*sin(time+x),0); }\"; } "
"material aura {blend=glow; alpha=.6; effect-shader=\"effect { rgb=vec3(.2,.8,1); alpha=opacity; }\";} "
"model stand { material=glazed; box (0,1,0) (.2,.2,.2) (1,1,1); } "
"rig lantern { part foot {mesh=\"box\"; material=glazed; } part halo {mesh=\"sphere\"; material=aura; at=(0,1,0); bob=(0,.1,0); frequency=2;} } "
"placement stage { rig=lantern; at=(0,0,0); } }";
static bool submit(void *ctx,const Mesh *mesh,const char *id){
    const ModMaterialRegistry *r=ctx;const ModMaterial*m=mod_material_find(r,1,id);assert(m&&mesh->count);
    return true;
}
int main(void){
    ModRegistry *r=calloc(1,sizeof *r);assert(r);char error[160];
    if(!mod_compile(r,source,error)){fprintf(stderr,"%s\n",error);return 1;}
    assert(r->materials.count==2&&r->model_count==1&&!strcmp(r->models[0].material,"painting.glazed"));
    const ModMaterial *m=mod_material_find(&r->materials,1,"painting.glazed");assert(m&&m->count==3&&m->stop_count==3&&m->metalness_field==-1);
    assert(!mod_material_find(&r->materials,0,"painting.glazed"));
    assert(!strcmp(r->extension.rigs[0].parts[1].material,"painting.aura"));
    LeafMaterialMaps maps={0};assert(mod_material_bake(m,&maps));
    unsigned variety=0,normal_variety=0;
    for(unsigned i=4;i<32*32*4;i+=4){variety+=maps.albedo[i]!=maps.albedo[0];normal_variety+=maps.normal[i]!=maps.normal[0];}
    assert(variety>100&&normal_variety>100);leaf_material_free(&maps);
    Mesh mesh={0};mesh_box(&mesh,V3(0,0,0),V3(.5f,.5f,.5f),0,RGB(1,1,1));
    mod_material_paint(m,&mesh,0,true);assert(mesh.v[0].surface[1]>180&&mesh.v[0].art[1]==255&&mesh.v[0].color.r<1);
    mesh_clear(&mesh);mod_ext_render_placements_materials(&r->extension,1,&mesh,V3(0,0,0),0,NULL,NULL,submit,&r->materials);
    assert(mesh.count==0);
    assert(!mod_compile(r,"mod bad {api=8;material fail { surface-shader=\"surface { rgb=vec3(call(),0,0); }\";}}",error));
    assert(!mod_compile(r,"mod bad {api=8;material fail {field a {op=warp; a=a; b=a;}}}",error));
    assert(!mod_compile(r,"mod bad {api=8;material fail {blend=glow; surface-shader=\"surface { rgb=vec3(1,0,0); }\";}}",error));
    assert(!mod_compile(r,"mod bad {api=8;model fail {material=unknown;box (0,0,0) (1,1,1) (1,1,1);}}",error));
    assert(r->count==1&&r->materials.count==2);
    mesh_free(&mesh);mod_ext_cache_clear();free(r);
    puts("ModC API8 material graph, maps, shader stages, geometry bindings, validation and registry rollback passed.");
}
