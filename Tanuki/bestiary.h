#ifndef TANUKI_BESTIARY_H
#define TANUKI_BESTIARY_H
#include "world.h"
#include "actor_pose.h"
typedef enum {
    ATTACK_SLASH,
    ATTACK_SLAM,
    ATTACK_CURSE,
    ATTACK_CHARGE,
    ATTACK_FAN,
    ATTACK_SUMMON,
    ATTACK_ANNULUS,
    ATTACK_EDICT,
    ATTACK_BLINK,
    ATTACK_LEAP,
    ATTACK_SWEEP,
    ATTACK_RAIN,
    ATTACK_NOVA,
    ATTACK_BITE
} AttackKind;
typedef struct {
    const char *name;
    float hp, speed, radius, damage;
    uint8_t pattern[3][4], length[3];
    bool boss;
} BeastSpec;
/* Source phase data. A positive strike uses the shared committed-contact
 * timeline; spit transitions directly from warning to recovery. */
typedef struct {float aggro,reach,windup,strike,recover,lunge,radius,track,beat;bool charger;} BeastMove;
BeastMove beast_source_move(Species species);
typedef struct{Species species;uint8_t stage;AttackKind attack;float windup,strike,recover,radius,range;} SourceBeastAttack;
const SourceBeastAttack *beast_source_profile(Species species,int stage,AttackKind attack);
bool beast_source_impact_hits(const SourceBeastAttack *a,Vec3 origin,Vec3 tele,Vec3 aim,Vec3 target);
bool beast_kinematic(const Game *g,const Creature *c);
int beast_tactical_role(const Creature *c);
float beast_ready_utility(const Game *g,const Creature *c);
const BeastSpec *beast_spec(Species species);
float beast_visual_height(Species species);
bool beast_is_boss(Species species);
void beast_anchor_head(Creature *head, Vec3 center);
bool beast_begin_gape(Game *g, Creature *head);
bool beast_close_gaping(Game *g, float reach);
void beast_release_brood(Game *g, const Creature *summoner);
bool beast_source_encounter(const Game *g,const Creature *c);
void beast_source_emerged(Game *g,Creature *c);
int beast_source_phase(const Game *g,const Creature *c);
FoePose beast_redactor_pose(const Game*,const Creature*,FoePose fallback);
void beast_source_stun(Game *g,Creature *c,float duration);
bool beast_step(Game *g, Creature *c, float dt, Vec3 *desired, float *speed);
void beast_model(Mesh *m, const Creature *c, ModelRoot r, float time, float speed);
typedef bool (*BeastSourcePartSink)(void*,const char*,Mat4,Color,float);
void beast_source_part_sink(BeastSourcePartSink,void*);
bool beast_source_art(Mesh*,Species,ModelRoot,FoePose,unsigned stage,bool lite);
bool beast_source_art_attack(Mesh*,Species,ModelRoot,FoePose,unsigned stage,AttackKind,bool lite,bool split);
const Mesh *beast_redactor_source_mesh(const char*,bool lite);
void beast_model_pose(Mesh *m,const Creature *c,ModelRoot root,FoePose pose,bool lite);
/* Render-only glow tags must be extracted after whole-model grounding. */
void beast_model_render_pose(Mesh *m,const Creature *c,ModelRoot root,FoePose pose,bool lite);
void beast_imp_glow_extract(Mesh *model,size_t first,Mesh *glow);
void beast_model_quality(Mesh *m,const Creature *c,ModelRoot r,float time,float speed,bool lite);
void beast_models_destroy(void);
void beast_warning(Mesh *m,const Game *g,const Creature *c,bool low);
void beast_enemy_shot(Game *g, Vec3 pos, Vec3 dir, float power, Element element);
#endif
