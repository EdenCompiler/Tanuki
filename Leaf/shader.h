#ifndef LEAF_SHADER_H
#define LEAF_SHADER_H
#include <stdbool.h>
#include <stddef.h>
/* Small, bounded expression language for procedural effect shaders.  Source
   is validated then lowered to GLSL ES, never concatenated as raw GLSL. */
enum { LEAF_SHADER_SOURCE_MAX=4096, LEAF_SHADER_GLSL_MAX=8192 };
typedef enum { LEAF_SHADER_EFFECT, LEAF_SHADER_SURFACE, LEAF_SHADER_VERTEX } LeafShaderStage;
typedef struct { const char *effect,*surface,*vertex; } LeafShaderSources;
typedef struct {
    LeafShaderStage stage;
    char glsl[LEAF_SHADER_GLSL_MAX];
    char error[128];
    unsigned line, column;
} LeafShader;
bool leaf_shader_compile(const char *source,LeafShader *out);
const char *leaf_default_effect_source(void);
#endif
