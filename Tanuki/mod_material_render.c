#include "mod_material_render.h"
bool mod_material_submit(const ModMaterialRegistry *registry,uint32_t active,Renderer *renderer,const Mesh *source,const char *id){
    const ModMaterial *m=mod_material_find(registry,active,id);
    if(!m||!source||!source->count||source->failed||!renderer)return false;
    uint64_t key=mod_material_key(m);unsigned program=0;Mesh copy={0};
    if(!mesh_append_vertices(&copy,source->v,source->count))return false;
    const GpuMaterial *maps=renderer_custom_texture_find(renderer,key);
    if(!maps&&m->count){
        LeafMaterialMaps b={0};
        if(mod_material_bake(m,&b))maps=renderer_custom_texture_upload(renderer,key,b.albedo,b.normal,b.orm,b.width,b.height,m->repeat,m->normal_strength);
        leaf_material_free(&b);
    }
    if(m->shader[0]||m->effect[0]||m->vertex[0])program=renderer_custom_pipeline(renderer,key,(LeafShaderSources){
        .effect=m->effect[0]?m->effect:NULL,.surface=m->shader[0]?m->shader:NULL,.vertex=m->vertex[0]?m->vertex:NULL},NULL);
    mod_material_paint(m,&copy,0,!maps);
    renderer_custom_mesh(renderer,&copy,program,maps,(LeafCustomBlend)m->blend);
    mesh_free(&copy);return true;
}
