#include "../Leaf/shader.h"
#include "../Leaf/vfx.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    LeafShader c;
    assert(leaf_shader_compile(leaf_default_effect_source(),&c));
    assert(strstr(c.glsl,"leaf_effect")&&strstr(c.glsl,"lc_energy"));
    assert(leaf_shader_compile("effect { let glow=sin(time)+0.5; rgb=vec3(red*glow,green*glow,blue); alpha=clamp(opacity,0,1); }",&c));
    assert(!leaf_shader_compile("effect { rgb=vec3(red, unknown, blue); }",&c)&&c.line==1&&c.column>1);
    assert(!leaf_shader_compile("effect { rgb=vec3(red,green,blue); } uniform float injected;",&c));
    assert(!leaf_shader_compile("effect { let a=a+1; rgb=vec3(a,a,a); }",&c));
    assert(!leaf_shader_compile("effect { rgb=vec3(red, green, blue); alpha=pow(1); }",&c));
    assert(!leaf_shader_compile("effect { rgb=vec3(red,green,blue); rgb=vec3(red,green,blue); }",&c));
    assert(!leaf_shader_compile("effect { alpha=opacity; }",&c));
    assert(leaf_shader_compile("surface { let grain=sin(x)+1; rgb=vec3(red*grain,green,blue); roughness=0.8; emission=0.1; }",&c));
    assert(c.stage==LEAF_SHADER_SURFACE && strstr(c.glsl,"leaf_surface")&&strstr(c.glsl,"optics.r"));
    assert(leaf_shader_compile("vertex { offset=vec3(0.2*sin(time+x),ny*0.03,0); }",&c));
    assert(c.stage==LEAF_SHADER_VERTEX&&strstr(c.glsl,"leaf_vertex")&&strstr(c.glsl,"clamp(offset"));
    assert(!leaf_shader_compile("vertex { rgb=vec3(1,1,1); }",&c));
    assert(!leaf_shader_compile("vertex { offset=vec3(red,0,0); }",&c));
    assert(!leaf_shader_compile("surface { alpha=0; }",&c));
    assert(!leaf_shader_compile("effect { rgb=vec3(nx,ny,nz); }",&c));
    assert(!leaf_shader_compile("surface { roughness=.5; roughness=.3; }",&c));
    LeafVfxGraph graph=leaf_vfx_spell(RGB(1,.5f,.1f),LEAF_EMBER);
    assert(graph.count==3);
    Mesh alpha={0},add={0};LeafVfxPass pass;
    LeafVfxInstance in={V3(0,0,0),0,1,1,12};
    leaf_vfx_begin(&pass,V3(0,2,5),V3(0,0,0),false,50,15);
    leaf_vfx_paint(&graph,&in,&pass,&alpha,&add,.65f);
    assert(alpha.count&&add.count&&pass.particles.remaining<50);
    size_t a=alpha.count,b=add.count;unsigned budget=pass.particles.remaining;
    in.position=V3(100,0,0);leaf_vfx_paint(&graph,&in,&pass,&alpha,&add,.65f);
    assert(alpha.count==a&&add.count==b&&pass.particles.remaining==budget);
    LeafVfxGraph bad={0};assert(!leaf_vfx_add(&bad,(LeafVfxLayer){0}));
    mesh_retain_color(&add,0,.75f);assert(add.v[0].art[0]==191);
    mesh_free(&alpha);mesh_free(&add);
    puts("Leaf Shader: effect, material and vertex stages with bounded diagnostics; VFX: composite alpha/additive graph, range and shared budgets.");
}
