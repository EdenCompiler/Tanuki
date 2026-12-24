#include "matter_props.h"
#include "mod_api.h"
#include "mod_world.h"
#include "landmarks.h"
#include "community.h"
#include <sys/stat.h>
#include <errno.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#endif
#include "../Leaf/geometry.h"
#include "../Leaf/architecture.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#endif
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* ModC: a bounded C-like declarative content language. No arbitrary native
   calls, filesystem access, untrusted machine code, or game memory pointers. */
typedef struct {
    const char *p;
    char tok[SPELL_MAX_SOURCE];
    char *error;
    int line;
    bool bad, string, api6, api7, api8;
} Parser;
static bool error(Parser *p, const char *s) {
    if (!p->bad)
        snprintf(p->error, 160, "Line %d: %.130s", p->line, s);
    p->bad = true;
    return false;
}
static void lex(Parser *p) {
    while (isspace((unsigned char)*p->p) || (*p->p == '/' && p->p[1] == '/')) {
        if (*p->p == '/') {
            while (*p->p && *p->p != '\n')
                p->p++;
        } else {
            if (*p->p == '\n')
                p->line++;
            p->p++;
        }
    }
    p->string = false;
    int n = 0;
    char c = *p->p;
    if (c == '"') {
        p->string = true;
        p->p++;
        while (*p->p && *p->p != '"') {
            char a = *p->p++;
            if (a == '\n' || a == '\r') {
                error(p, "Use a newline escape inside a ModC string");
                break;
            }
            if (a == '\\') {
                if (!*p->p) {
                    error(p, "Trailing escape");
                    break;
                }
                a = *p->p++;
                if (a == 'n')
                    a = '\n';
                else if (a != '"' && a != '\\') {
                    error(p, "Unsupported escape");
                    break;
                }
            }
            if (n >= SPELL_MAX_SOURCE - 1) {
                error(p, "String too long");
                break;
            }
            p->tok[n++] = a;
        }
        if (*p->p == '"')
            p->p++;
        else
            error(p, "Unterminated string");
    } else if (c && strchr("{}();=,+", c)) {
        p->tok[n++] = *p->p++;
    } else {
        while (*p->p && !isspace((unsigned char)*p->p) && !strchr("{}();=,+\"", *p->p)) {
            if (n >= SPELL_MAX_SOURCE - 1) {
                error(p, "Token too long");
                break;
            }
            p->tok[n++] = *p->p++;
        }
    }
    p->tok[n] = 0;
}
static bool take(Parser *p, const char *s) {
    if (p->string || strcmp(p->tok, s))
        return false;
    lex(p);
    return true;
}
static bool want(Parser *p, const char *s) {
    if (take(p, s))
        return true;
    char buf[80];
    snprintf(buf, sizeof buf, "Expected %s", s);
    return error(p, buf);
}
static bool name(Parser *p, char *d, size_t n) {
    if (p->string || !p->tok[0] || strlen(p->tok) >= n)
        return error(p, "Missing or oversized identifier");
    for (const char *s = p->tok; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-')
            return error(p, "Identifier must be letters, numbers, dash or underscore");
    strcpy(d, p->tok);
    lex(p);
    return true;
}
static bool str(Parser *p, char *d, size_t n) {
    if (!p->string || strlen(p->tok) >= n)
        return error(p, "Expected quoted string within size limit");
    strcpy(d, p->tok);
    lex(p);
    return true;
}
static float num(Parser *p, float lo, float hi) {
    char *e;
    float v = strtof(p->tok, &e);
    if (p->string || e == p->tok || *e || !isfinite(v) || v < lo || v > hi) {
        error(p, "Number outside limit");
        return 0;
    }
    lex(p);
    return v;
}
static Vec3 vec(Parser *p, float lo, float hi) {
    if (!want(p, "("))
        return V3(0, 0, 0);
    float x = num(p, lo, hi);
    want(p, ",");
    float y = num(p, lo, hi);
    want(p, ",");
    float z = num(p, lo, hi);
    want(p, ")");
    return V3(x, y, z);
}
static bool qualified(Parser *p, char out[48], const char *mod);
static bool parse_model(Parser *p, ModRegistry *r, const ModMetadata *m) {
    if (r->model_count >= MOD_CONTENT)
        return error(p, "Too many models");
    ModModel *model = &r->models[r->model_count];
    char id[40];
    if (!name(p, id, sizeof id) || !want(p, "{"))
        return false;
    if (strlen(m->id) + strlen(id) + 2 > sizeof model->id)
        return error(p, "Qualified model ID too long");
    memcpy(model->id, m->id, strlen(m->id));
    model->id[strlen(m->id)] = '.';
    strcpy(model->id + strlen(m->id) + 1, id);
    while (p->tok[0] && strcmp(p->tok, "}") && !p->bad) {
        if (take(p, "origin")) {
            if (!want(p, "="))
                return false;
            model->origin = vec(p, -1780, 1780);
            if (!want(p, ";"))
                return false;
            continue;
        }
        if(take(p,"material")){p->api8=true;if(model->material[0]||!want(p,"=")||!qualified(p,model->material,m->id)||!want(p,";"))return false;continue;}
        if (model->count >= MOD_PARTS)
            return error(p, "Model part limit");
        ModPart *part = &model->parts[model->count++];
        if (take(p, "box"))
            part->shape = MOD_BOX;
        else if (take(p, "ellipsoid"))
            part->shape = MOD_ELLIPSOID;
        else if (take(p, "tube"))
            part->shape = MOD_TUBE;
        else if (take(p, "arch"))
            part->shape = MOD_ARCH;
        else if (take(p, "roof"))
            part->shape = MOD_ROOF;
        else if (take(p, "leaf"))
            part->shape = MOD_LEAF;
        else
            return error(p, "Unknown model primitive");
        part->at = vec(p, -30, 30);
        part->size = vec(p, .01f, 20);
        Vec3 c = vec(p, 0, 1);
        part->color = RGBA(c.x, c.y, c.z, 1);
        if (!want(p, ";"))
            return false;
    }
    if (!want(p, "}"))
        return false;
    r->model_count++;
    return true;
}
static bool parse_spell(Parser *p, ModRegistry *r, const ModMetadata *m) {
    if (r->spell_count >= MOD_CONTENT)
        return error(p, "Too many spells");
    ModSpell *s = &r->spells[r->spell_count];
    char id[40];
    if (!name(p, id, sizeof id) || !want(p, "{"))
        return false;
    if (strlen(m->id) + strlen(id) + 2 > sizeof s->id)
        return error(p, "Qualified spell ID too long");
    memcpy(s->id, m->id, strlen(m->id));
    s->id[strlen(m->id)] = '.';
    strcpy(s->id + strlen(m->id) + 1, id);
    if (!want(p, "school") || !want(p, "="))
        return false;
    if (take(p, "loom"))
        s->school = LOOM;
    else if (take(p, "mandala"))
        s->school = MANDALA;
    else
        return error(p, "Expected loom or mandala");
    if (!want(p, ";") || !want(p, "source") || !want(p, "=") ||
        !str(p, s->source, sizeof s->source) || !want(p, ";") || !want(p, "}"))
        return false;
    r->spell_count++;
    return true;
}
static bool parse_species(Parser *p, Species *out) {
    static const char *const species[] = {
        "tanuki",       "serpent",    "human",          "fox",          "deer",         "crane",
        "wolf",         "wisp",       "guardian",       "otter",        "lantern-moth", "briar-maw",
        "paper-mantis", "glass-wisp", "archive-warden", "red-sentinel", "astronomer", "redactor", "imp","shell","spitter","dash","head","rival-gama","rival-kon","rival-fukuro","rival-daruma","hare","songbird","hawk","great-asterisk","kakko-body","comma","tilde","dagger","ampersand","moth-spirit"};
    int i;
    for (i = 0; i < (int)(sizeof species / sizeof *species); i++)
        if (!strcmp(p->tok, species[i]))
            break;
    if (i == (int)(sizeof species / sizeof *species))
        return error(p, "Unknown species");
    *out = (Species)i;
    lex(p);
    return true;
}
static bool parse_spawn(Parser *p, ModRegistry *r, const ModMetadata *m) {
    if (r->spawn_count >= MOD_CONTENT)
        return error(p, "Too many creature placements");
    ModSpawn *s = &r->spawns[r->spawn_count];
    char id[40];
    if (!name(p, id, sizeof id) || !want(p, "{"))
        return false;
    if (strlen(m->id) + strlen(id) + 2 > sizeof s->id)
        return error(p, "Qualified creature ID too long");
    memcpy(s->id, m->id, strlen(m->id));
    s->id[strlen(m->id)] = '.';
    strcpy(s->id + strlen(m->id) + 1, id);
    if (!want(p, "species") || !want(p, "=") || !parse_species(p, &s->species))
        return false;
    if (!want(p, ";") || !want(p, "name") || !want(p, "=") || !str(p, s->name, sizeof s->name) ||
        !want(p, ";") || !want(p, "at") || !want(p, "="))
        return false;
    s->position = vec(p, -1780, 1780);
    if (!want(p, ";") || !want(p, "hostile") || !want(p, "="))
        return false;
    if (take(p, "true"))
        s->hostile = true;
    else if (!take(p, "false"))
        return error(p, "Expected boolean");
    if (!want(p, ";"))
        return false;
    if (take(p, "health")) {
        if (!want(p, "="))
            return false;
        s->health = num(p, 1, 300);
        if (!want(p, ";"))
            return false;
    }
    if (!want(p, "}"))
        return false;
    r->spawn_count++;
    return true;
}
static bool qualified(Parser *p, char out[48], const char *mod);
static bool parse_quest(Parser *p, ModRegistry *r, const ModMetadata *m) {
    if (r->quest_count >= MOD_CONTENT)
        return error(p, "Quest limit");
    ModQuest *q = &r->quests[r->quest_count];
    char id[40];
    if (!name(p, id, sizeof id) || !want(p, "{"))
        return false;
    if (strlen(m->id) + strlen(id) + 2 > sizeof q->id)
        return error(p, "Quest ID too long");
    memcpy(q->id, m->id, strlen(m->id));
    q->id[strlen(m->id)] = '.';
    strcpy(q->id + strlen(m->id) + 1, id);
    if (!want(p, "name") || !want(p, "=") || !str(p, q->name, sizeof q->name) || !want(p, ";") ||
        !want(p, "description") || !want(p, "=") ||
        !str(p, q->description, sizeof q->description) || !want(p, ";") || !want(p, "goal") ||
        !want(p, "="))
        return false;
    if (take(p, "visit")) {
        q->goal = QUEST_VISIT;
        q->at = vec(p, -1780, 1780);
    } else if (take(p, "defeat")) {
        q->goal = QUEST_DEFEAT;
        q->amount = (int)num(p, 1, 100);
    } else if (take(p, "gather")) {
        q->goal = QUEST_GATHER;
        q->material = (int)num(p, 0, MATERIAL_COUNT - 1);
        if (!want(p, ","))
            return false;
        q->amount = (int)num(p, 1, 99);
    } else if (take(p, "region")) {
        p->api6 = true;
        q->goal = QUEST_REGION;
        if (!qualified(p, q->target, m->id)) return false;
    } else if(take(p,"sanctuary")){
        p->api6=true;q->goal=QUEST_SANCTUARY;
        if(!qualified(p,q->target,m->id))return false;
    } else if (take(p, "encounter")) {
        p->api6 = true;
        q->goal = QUEST_ENCOUNTER;
        if (!qualified(p, q->target, m->id)) return false;
    } else
        return error(p, "Unknown quest goal");
    if (!want(p, ";") || !want(p, "coins") || !want(p, "="))
        return false;
    q->coins = (int)num(p, 0, 100);
    if (!want(p, ";") || !want(p, "xp") || !want(p, "="))
        return false;
    q->xp = (int)num(p, 0, 50);
    q->trust_town=-1;
    if(!want(p,";"))return false;
    while(p->tok[0]&&strcmp(p->tok,"}")){
        if(take(p,"trust")){
            if(!want(p,"="))return false;q->trust_town=(int)num(p,0,TOWN_COUNT-1);
            if(!want(p,","))return false;q->trust_delta=(int)num(p,-20,20);
            if(!want(p,";"))return false;
        }else if(take(p,"requires-shrine")){
            static const char *const names[]={"lantern-court","stone-garden","moon-pool","blight-heart","reed-court","mirage-garden","quiet-bell","quote-grove"};
            if(!want(p,"="))return false;
            unsigned slot=0;while(slot<8&&strcmp(p->tok,names[slot]))slot++;
            if(slot==8)return error(p,"Unknown core shrine");
            q->requires_shrine=1u<<slot;lex(p);if(!want(p,";"))return false;
        }else if(take(p,"notice")){
            if(!want(p,"=")||!str(p,q->notice,sizeof q->notice)||!want(p,";"))return false;
        }else return error(p,"Unknown quest effect");
    }
    if(!want(p,"}"))return false;
    r->quest_count++;
    return true;
}
static bool qualified(Parser *p,char out[48],const char *mod){
    char id[40];if(!name(p,id,sizeof id)||strlen(mod)+strlen(id)+2>48)return error(p,"Qualified content ID too long");
    size_t base=strlen(mod);memcpy(out,mod,base);out[base]='.';strcpy(out+base+1,id);return true;
}
static bool parse_lore(Parser *p,ModRegistry *r,const ModMetadata *m){
    if(r->lore_count>=MOD_CONTENT)return error(p,"Lore limit");
    ModLore *l=&r->lore[r->lore_count];memset(l,0,sizeof *l);
    if(!qualified(p,l->id,m->id)||!want(p,"{")||!want(p,"name")||!want(p,"=")||!str(p,l->name,sizeof l->name)||!want(p,";")||
       !want(p,"text")||!want(p,"=")||!str(p,l->text,sizeof l->text)||!want(p,";")||!want(p,"at")||!want(p,"="))return false;
    l->at=vec(p,-1780,1780);if(!want(p,";")||!want(p,"}"))return false;r->lore_count++;return true;
}
static bool parse_object(Parser *p,ModRegistry *r,const ModMetadata *m){
    if(r->object_count>=MOD_CONTENT)return error(p,"Object limit");
    ModObject *o=&r->objects[r->object_count];*o=(ModObject){.mass=1};
    if(!qualified(p,o->id,m->id)||!want(p,"{")||!want(p,"kind")||!want(p,"="))return false;
    const char *kinds[]={"lantern","sprout","stone","log","water","ember","crate","barrel","pot","withered"};
    const ObjectKind types[]={OBJECT_LANTERN,OBJECT_SPROUT,OBJECT_STONE,OBJECT_LOG,OBJECT_WATER,OBJECT_EMBER,OBJECT_CRATE,OBJECT_BARREL,OBJECT_POT,OBJECT_WITHERED};
    int k=0;while(k<10&&strcmp(p->tok,kinds[k]))k++;
    if(k==10)return error(p,"Unknown object kind");o->kind=types[k];
    const MatterShape *shape=matter_shape(o->kind);if(shape){o->mass=shape->mass;o->movable=true;}lex(p);
    if(!want(p,";")||!want(p,"at")||!want(p,"="))return false;
    o->at=vec(p,-1780,1780);if(!want(p,";"))return false;
    while(p->tok[0]&&strcmp(p->tok,"}")){
        if(take(p,"mass")){if(!want(p,"="))return false;o->mass=num(p,.1f,100);}
        else if(take(p,"radiance")){if(!want(p,"="))return false;o->radiance=num(p,0,1);}
        else if(take(p,"growth")){if(!want(p,"="))return false;o->growth=num(p,0,1);}
        else if(take(p,"movable")){if(!want(p,"="))return false;if(take(p,"true"))o->movable=true;else if(!take(p,"false"))return error(p,"Expected boolean");}
        else return error(p,"Unknown object field");
        if(!want(p,";"))return false;
    }
    if(!want(p,"}"))return false;r->object_count++;return true;
}
static bool parse_dialogue(Parser *p, ModRegistry *r, const ModMetadata *m) {
    if (r->dialogue_count >= MOD_CONTENT)
        return error(p, "Dialogue limit reached");
    ModDialogue *d = &r->dialogues[r->dialogue_count];
    if (!qualified(p, d->id, m->id) || !want(p, "{") ||
        !want(p, "actor") || !want(p, "=") || !qualified(p, d->actor, m->id) ||
        !want(p, ";") || !want(p, "name") || !want(p, "=") ||
        !str(p, d->name, sizeof d->name) || !want(p, ";") ||
        !want(p, "text") || !want(p, "=") || !str(p, d->text, sizeof d->text) ||
        !want(p, ";") || !want(p, "}"))
        return false;
    r->dialogue_count++;
    return true;
}
static bool parse_region(Parser *p, ModRegistry *r, const ModMetadata *m) {
    if (r->region_count >= MOD_CONTENT)
        return error(p, "Region limit reached");
    ModRegion *d = &r->regions[r->region_count];
    if (!qualified(p, d->id, m->id) || !want(p, "{") ||
        !want(p, "name") || !want(p, "=") || !str(p, d->name, sizeof d->name) ||
        !want(p, ";") || !want(p, "description") || !want(p, "=") ||
        !str(p, d->description, sizeof d->description) || !want(p, ";") ||
        !want(p, "center") || !want(p, "="))
        return false;
    d->center = vec(p, -1780, 1780);
    if (!want(p, ";") || !want(p, "radius") || !want(p, "="))
        return false;
    d->radius = num(p, 1, 128);
    if (!want(p, ";") || !want(p, "}"))
        return false;
    r->region_count++;
    return true;
}
static bool integer(Parser *p, int lo, int hi, int *out) {
    float f = num(p, lo, hi);
    if (p->bad) return false;
    if (f != (int)f) return error(p, "Expected whole number");
    *out = (int)f;
    return true;
}
static bool parse_encounter(Parser *p, ModRegistry *r, const ModMetadata *m) {
    if (r->encounter_count >= MOD_MAX)
        return error(p, "Encounter limit reached");
    ModEncounter *d = &r->encounters[r->encounter_count];
    *d = (ModEncounter){0};
    if (!qualified(p, d->id, m->id) || !want(p, "{") ||
        !want(p, "name") || !want(p, "=") || !str(p, d->name, sizeof d->name) ||
        !want(p, ";") || !want(p, "at") || !want(p, "="))
        return false;
    d->at = vec(p, -1780, 1780);
    if (!want(p, ";") || !want(p, "radius") || !want(p, "=")) return false;
    d->radius = num(p, 3, 40);
    if (!want(p, ";")) return false;
    if (take(p, "requires-region")) {
        p->api6 = true;
        if (!want(p, "=") || !qualified(p, d->require_region, m->id) || !want(p, ";"))
            return false;
    }
    if(take(p,"requires-quest")){
        p->api6=true;
        if(!want(p,"=")||!qualified(p,d->require_quest,m->id)||!want(p,";"))return false;
    }
    if(take(p,"intro")){p->api8=true;if(!want(p,"=")||!qualified(p,d->intro,m->id)||!want(p,";"))return false;}
    if(take(p,"clear-story")){p->api8=true;if(!want(p,"=")||!qualified(p,d->clear_story,m->id)||!want(p,";"))return false;}
    while (take(p, "wave")) {
        if (d->wave_count >= MOD_WAVES) return error(p, "Too many encounter waves");
        ModWave *w = &d->waves[d->wave_count++];
        if (!want(p, "=")) return false;
        do {
            if (w->group_count == MOD_WAVE_GROUPS) return error(p, "Too many wave groups");
            if (w->group_count) p->api6 = true;
            ModWaveGroup *group = &w->groups[w->group_count++];
            if (!parse_species(p, &group->species) || !want(p, ",") ||
                !integer(p, 1, 8, &group->count)) return false;
            w->total += group->count;
            if (w->total > 8) return error(p, "Too many enemies in one wave");
        } while (take(p, "+"));
        if (!want(p, ";")) return false;
    }
    if (!d->wave_count) return error(p, "Encounter requires at least one wave");
    if (take(p, "coins") && (!want(p, "=") || !integer(p, 0, 500, &d->coins) ||
        !want(p, ";"))) return false;
    if (take(p, "xp") && (!want(p, "=") || !integer(p, 0, 500, &d->xp) ||
        !want(p, ";"))) return false;
    if (!want(p, "}")) return false;
    r->encounter_count++;
    return true;
}
static bool parse_offer(Parser *p, ModRegistry *r, const ModMetadata *m) {
    if (r->offer_count >= MOD_CONTENT) return error(p, "Offer limit reached");
    ModOffer *o = &r->offers[r->offer_count];
    if (!qualified(p, o->id, m->id) || !want(p, "{") ||
        !want(p, "actor") || !want(p, "=") || !qualified(p, o->actor, m->id) || !want(p, ";") ||
        !want(p, "label") || !want(p, "=") || !str(p, o->label, sizeof o->label) || !want(p, ";") ||
        !want(p, "description") || !want(p, "=") ||
        !str(p, o->description, sizeof o->description) || !want(p, ";") ||
        !want(p, "price") || !want(p, "=") || !integer(p, 1, 500, &o->price) || !want(p, ";") ||
        !want(p, "limit") || !want(p, "=") || !integer(p, 1, 99, &o->limit) || !want(p, ";") ||
        !want(p, "effect") || !want(p, "=")) return false;
    int limit = 100;
    if (take(p, "ink")) o->effect = OFFER_INK;
    else if (take(p, "heal")) o->effect = OFFER_HEAL;
    else if (take(p, "max-ink")) { o->effect = OFFER_MAX_INK; limit = 20; }
    else return error(p, "Unknown merchant effect");
    if (!integer(p, 1, limit, &o->amount) || !want(p, ";") || !want(p, "}")) return false;
    r->offer_count++;
    return true;
}
typedef bool (*ContentParser)(Parser *, ModRegistry *, const ModMetadata *);
typedef struct { const char *word, *subsystem; ContentParser parse; } ContentDecl;
static const ContentDecl content_declarations[] = {
    {"model", "assets", parse_model},
    {"spell", "spells", parse_spell},
    {"creature", "world", parse_spawn},
    {"object", "world", parse_object},
    {"offer", "world", parse_offer},
    {"region", "world", parse_region},
    {"quest", "stories", parse_quest},
    {"event", "stories", parse_quest},
    {"lore", "stories", parse_lore},
    {"dialogue", "stories", parse_dialogue},
    {"encounter", "stories", parse_encounter}
};
static const ContentDecl *find_declaration(const Parser *p) {
    if (p->string) return NULL;
    for (unsigned i = 0; i < sizeof content_declarations / sizeof *content_declarations; ++i)
        if (!strcmp(p->tok, content_declarations[i].word)) return &content_declarations[i];
    return NULL;
}
static void ext_lex(void *p){lex(p);}
static bool ext_error(void *p,const char *msg){return error(p,msg);}
static bool api8_keyword(const char*s){return mod_combat_keyword(s)||mod_story_keyword(s)||!strcmp(s,"lesson")||!strcmp(s,"material");}
static bool parse_api7(Parser *p,ModRegistry *r,const ModMetadata *m,const char *group){
    if(p->string)return false;
    if(api8_keyword(p->tok)){
        char kind[24];snprintf(kind,sizeof kind,"%s",p->tok);
        bool combat=mod_combat_keyword(kind),story=mod_story_keyword(kind);
        bool material=!strcmp(kind,"material");const char*subsystem=combat?"combat":story?"stories":material?"assets":"training";
        if(group&&strcmp(group,subsystem))return error(p,"API8 declaration in wrong subsystem");
        lex(p);p->api8=true;ModExtParser bridge={p,p->tok,&p->string,ext_lex,ext_error};
        if(combat)return mod_combat_parse(&r->combat_ext,m->id,r->count,kind,&bridge);
        if(story)return mod_story_parse(&r->stories,m->id,r->count,kind,&bridge);
        if(material)return mod_material_parse(&r->materials,m->id,r->count,&bridge);
        return mod_lesson_parse(&r->lessons,m->id,r->count,&bridge);
    }
    if(!strcmp(p->tok,"hook")){
        if(group&&strcmp(group,"events")&&strcmp(group,"stories"))return error(p,"Hook belongs to events subsystem");
        const char *end=NULL;char diagnostic[160]={0};p->api7=true;
        if(!mod_event_compile(&r->events,m->id,p->p-4,&end,diagnostic))return error(p,diagnostic);
        for(const char*q=p->p;q<end;q++)if(*q=='\n')p->line++;
        p->p=end;lex(p);return !p->bad;
    }
    if(!strcmp(p->tok,"library")){
        if(group&&strcmp(group,"spells"))return error(p,"Library belongs to spells subsystem");
        lex(p);p->api7=true;ModExtParser bridge={p,p->tok,&p->string,ext_lex,ext_error};
        return mod_spell_ext_parse(&r->spell_extensions,m->id,r->count,&bridge);
    }
    if(mod_ext_keyword(p->tok)){
        bool asset=!strcmp(p->tok,"rig")||!strcmp(p->tok,"mesh")||!strcmp(p->tok,"placement");
        if(group&&strcmp(group,asset?"assets":"content"))return error(p,"Declaration not allowed in this subsystem");
        char kind[24];snprintf(kind,sizeof kind,"%s",p->tok);lex(p);p->api7=true;
        ModExtParser bridge={p,p->tok,&p->string,ext_lex,ext_error};
        return mod_ext_parse(&r->extension,m->id,r->count,kind,&bridge);
    }
    return error(p,"Unknown ModC declaration");
}
static bool parse_subsystem(Parser *p, ModRegistry *r, const ModMetadata *m) {
    char group[16];
    if (!name(p, group, sizeof group) || !want(p, "{")) return false;
    if (strcmp(group, "world") && strcmp(group, "stories") && strcmp(group, "spells") &&
        strcmp(group, "assets") && strcmp(group,"events") && strcmp(group,"content") && strcmp(group,"combat") && strcmp(group,"training")) return error(p, "Unknown ModC subsystem");
    while (p->tok[0] && strcmp(p->tok, "}")) {
        const ContentDecl *decl = find_declaration(p);
        if(!decl){if(!parse_api7(p,r,m,group))return false;continue;}
        if(strcmp(decl->subsystem,group))return error(p,"Declaration not allowed in this subsystem");
        lex(p);if(!decl->parse(p,r,m))return false;
    }
    return want(p, "}");
}
bool mod_compile(ModRegistry *r, const char *text, char err[160]) {
    err[0] = 0;
    if (strlen(text) > 65535) {
        snprintf(err, 160, "Mod exceeds 64 KiB");
        return false;
    }
    if (r->count >= MOD_MAX) {
        snprintf(err, 160, "Too many mods");
        return false;
    }
    /* Work on a copy to prevent partially registered content. */
    ModRegistry *trial = malloc(sizeof *trial);
    if (!trial) { snprintf(err, 160, "Out of memory"); return false; }
    *trial = *r;
    Parser p = {.p = text, .error = err, .line = 1};
    lex(&p);
    ModMetadata *m = &trial->mods[trial->count];
    *m = (ModMetadata){.enabled = true,
                       .model_first = trial->model_count,
                       .spawn_first = trial->spawn_count,
                       .spell_first = trial->spell_count,
                       .quest_first = trial->quest_count,
                       .lore_first=trial->lore_count,.object_first=trial->object_count,
                       .dialogue_first=trial->dialogue_count,.region_first=trial->region_count,
                       .encounter_first=trial->encounter_count,.offer_first=trial->offer_count,.api = 3};
    bool ok = want(&p, "mod") && name(&p, m->id, sizeof m->id) && want(&p, "{");
    for (int i = 0; ok && i < trial->count; i++)
        if (!strcmp(trial->mods[i].id, m->id))
            ok = error(&p, "Duplicate mod id");
    bool used_subsystem = false;
    while (ok && p.tok[0] && strcmp(p.tok, "}")) {
        const ContentDecl *decl = find_declaration(&p);
        if (decl) {
            lex(&p);
            ok = decl->parse(&p, trial, m);
        } else if (take(&p, "subsystem")) {
            used_subsystem = true;
            ok = parse_subsystem(&p, trial, m);
        }
        else if (take(&p, "api")) {
            ok = want(&p, "=");
            if (ok) {
                ok = integer(&p, 3, 8, &m->api) && want(&p, ";");
            }
        } else if(!p.string&&(!strcmp(p.tok,"hook")||!strcmp(p.tok,"library")||mod_ext_keyword(p.tok)||api8_keyword(p.tok))){
            ok=parse_api7(&p,trial,m,NULL);
        } else {
            char *dst = NULL;
            size_t n = 0;
#define META(KEY, FIELD)                                                                           \
    if (take(&p, KEY)) {                                                                           \
        dst = m->FIELD;                                                                            \
        n = sizeof m->FIELD;                                                                       \
    }
            META("author", author)
            else META("license", license) else META("version", version) else META(
                "description",
                description) else META("requires",
                                       requires) else META("contributors",
                                                           contributors) else META("url", url)
#undef META
                if (!dst) ok = error(&p, "Unknown ModC declaration");
            else ok = want(&p, "=") && str(&p, dst, n) && want(&p, ";");
        }
    }
    if (ok)
        ok = want(&p, "}") && !p.tok[0] && !p.bad;
    if (ok && m->api < 5 && (used_subsystem || trial->dialogue_count > m->dialogue_first ||
        trial->region_count > m->region_first || trial->encounter_count > m->encounter_first))
        ok = error(&p, "Subsystem, dialogue, region and encounter declarations require api = 5");
    for (int i = m->dialogue_first; ok && i < trial->dialogue_count; ++i) {
        const ModDialogue *d = &trial->dialogues[i];
        bool found = false;
        for (int j = m->spawn_first; j < trial->spawn_count; ++j)
            if (!strcmp(trial->spawns[j].id, d->actor) && !trial->spawns[j].hostile) found = true;
        if (!found) ok = error(&p, "Dialogue actor must be a nonhostile creature in this mod");
        for (int j = m->dialogue_first; ok && j < i; ++j)
            if (!strcmp(trial->dialogues[j].actor, d->actor))
                ok = error(&p, "Only one starting dialogue per creature");
    }
    if (ok && m->api < 6 && (p.api6 || trial->offer_count > m->offer_first))
        ok = error(&p, "Offers, referenced goals, mixed waves and region gates require api = 6");
    if(ok&&p.api8&&m->api<8)ok=error(&p,"Advanced gameplay declarations require api = 8");
    for(int i=0;ok&&i<trial->extension.rig_count;i++)if(trial->extension.rigs[i].owner==trial->count)for(int k=0;k<trial->extension.rigs[i].count;k++)if(trial->extension.rigs[i].parts[k].material[0]&&m->api<8)ok=error(&p,"Custom materials require api = 8");
    if(ok&&!mod_material_validate_rigs(&trial->materials,&trial->extension,trial->count,err))ok=false;
    for(int i=m->model_first;ok&&i<trial->model_count;i++)if(trial->models[i].material[0]&&!mod_material_find(&trial->materials,UINT32_C(1)<<trial->count,trial->models[i].material))ok=error(&p,"Unknown local material binding");
    if(ok&&p.api8&&(!mod_combat_validate(&trial->combat_ext,trial->count,err)||!mod_story_validate(&trial->stories,trial->count,err)))ok=false;
    for(int i=0;ok&&i<trial->combat_ext.foe_count;i++){const ModCombatFoe*f=&trial->combat_ext.foes[i];if(f->owner!=trial->count)continue;bool found=false;for(int j=m->spawn_first;j<trial->spawn_count;j++)if(!strcmp(f->actor,trial->spawns[j].id)&&trial->spawns[j].hostile)found=true;if(!found)ok=error(&p,"Custom foe must bind to a hostile actor in this mod");}
    for(int i=0;ok&&i<trial->stories.count;i++){const ModStoryDef*d=&trial->stories.defs[i];if(d->owner!=trial->count||!d->conversation)continue;bool found=false;for(int j=m->spawn_first;j<trial->spawn_count;j++)if(!strcmp(d->actor,trial->spawns[j].id)&&!trial->spawns[j].hostile)found=true;if(!found)ok=error(&p,"Custom conversation must bind to a friendly actor in this mod");}
    if(ok&&p.api7&&m->api<7)ok=error(&p,"Hooks and advanced content require api = 7");
    if(ok&&p.api7&&!mod_ext_validate(&trial->extension,trial->count,err))ok=false;
    for(int i=0;ok&&i<trial->extension.placement_count;i++){
        const ModExtPlacement *place=&trial->extension.placements[i];
        if(place->owner!=trial->count||!place->actor[0])continue;
        bool found=false;for(int j=m->spawn_first;j<trial->spawn_count;j++)if(!strcmp(place->actor,trial->spawns[j].id))found=true;
        if(!found)ok=error(&p,"Rig placement actor must be a creature in this mod");
    }
    for (int i = m->offer_first; ok && i < trial->offer_count; ++i) {
        bool found = false;
        for (int j = m->spawn_first; j < trial->spawn_count; ++j)
            if (!strcmp(trial->spawns[j].id, trial->offers[i].actor) && !trial->spawns[j].hostile)
                found = true;
        if (!found) ok = error(&p, "Offer actor must be a nonhostile creature in this mod");
    }
    for (int i = m->quest_first; ok && i < trial->quest_count; ++i) {
        const ModQuest *q = &trial->quests[i];
        if (q->goal == QUEST_REGION || q->goal==QUEST_SANCTUARY) {
            bool found = false;
            for (int j = m->region_first; j < trial->region_count; ++j)
                if (!strcmp(q->target, trial->regions[j].id)) found = true;
            if (!found) ok = error(&p, "Quest region must exist in this mod");
        } else if (q->goal == QUEST_ENCOUNTER) {
            bool found = false;
            for (int j = m->encounter_first; j < trial->encounter_count; ++j)
                if (!strcmp(q->target, trial->encounters[j].id)) found = true;
            if (!found) ok = error(&p, "Quest encounter must exist in this mod");
        }
    }
    for (int i = m->encounter_first; ok && i < trial->encounter_count; ++i) {
        const ModEncounter*enc=&trial->encounters[i];const char*story_ids[]={enc->intro,enc->clear_story};
        for(int k=0;ok&&k<2;k++)if(story_ids[k][0]){bool found=false;for(int j=0;j<trial->stories.count;j++)if(trial->stories.defs[j].owner==trial->count&&!trial->stories.defs[j].conversation&&!strcmp(story_ids[k],trial->stories.defs[j].id))found=true;if(!found)ok=error(&p,"Encounter story must exist in the same mod");}
        const char *id = trial->encounters[i].require_region;
        if(id[0]){
            bool found=false;
            for(int j=m->region_first;j<trial->region_count;j++)if(!strcmp(id,trial->regions[j].id))found=true;
            if(!found)ok=error(&p,"Encounter region must exist in this mod");
        }
        id=trial->encounters[i].require_quest;
        if(id[0]){
            bool found=false;
            for(int j=m->quest_first;j<trial->quest_count;j++)if(!strcmp(id,trial->quests[j].id))found=true;
            if(!found)ok=error(&p,"Encounter quest must exist in this mod");
        }
    }
    if (ok && m->requires[0]) {
        char deps[128];
        snprintf(deps, sizeof deps, "%s", m->requires);
        for (char *dep = strtok(deps, ","); dep; dep = strtok(NULL, ",")) {
            while (isspace((unsigned char)*dep))
                dep++;
            char *end = dep + strlen(dep);
            while (end > dep && isspace((unsigned char)end[-1])) *--end = 0;
            bool found = !strcmp(dep, "core");
            for (int i = 0; i < trial->count; i++)
                if (!strcmp(dep, trial->mods[i].id)) {
                    m->dependencies |= UINT32_C(1) << i;
                    found = true;
                }
            if (!found) {
                char message[128];
                snprintf(message, sizeof message, "Required mod %.80s must load first", dep);
                ok = error(&p, message);
                break;
            }
        }
    }
    for(int i=m->spell_first;ok&&i<trial->spell_count;i++){
        ModSpell *sp=&trial->spells[i];SpellError e;
        uint32_t active=(mod_active_mask(trial)&m->dependencies)|(UINT32_C(1)<<trial->count);
        if(!spell_compile_with_mod_library(NULL,sp->school,sp->source,&trial->spell_extensions,m->api>=7?active:0,&sp->spell,&e))ok=error(&p,e.message);
    }
#define DUP_CHECK(FIELD, COUNT)                                                                    \
    for (int i = 0; ok && i < trial->COUNT; i++)                                                   \
        for (int j = 0; j < i; j++)                                                                \
            if (!strcmp(trial->FIELD[i].id, trial->FIELD[j].id))                                   \
                ok = error(&p, "Duplicate qualified content ID");
    DUP_CHECK(models, model_count)
    DUP_CHECK(spawns, spawn_count) DUP_CHECK(spells, spell_count) DUP_CHECK(quests, quest_count) DUP_CHECK(lore,lore_count) DUP_CHECK(objects,object_count)
    DUP_CHECK(dialogues, dialogue_count) DUP_CHECK(regions, region_count) DUP_CHECK(encounters, encounter_count) DUP_CHECK(offers, offer_count)
#undef DUP_CHECK
        if (ok) {
        m->model_count = trial->model_count - m->model_first;
        m->spawn_count = trial->spawn_count - m->spawn_first;
        m->spell_count = trial->spell_count - m->spell_first;
        m->quest_count = trial->quest_count - m->quest_first;
        m->lore_count=trial->lore_count-m->lore_first;
        m->object_count=trial->object_count-m->object_first;
        m->dialogue_count=trial->dialogue_count-m->dialogue_first;
        m->region_count=trial->region_count-m->region_first;
        m->encounter_count=trial->encounter_count-m->encounter_first;
        m->offer_count=trial->offer_count-m->offer_first;
        trial->count++;
        *r = *trial;
    }
    else if (!err[0]) snprintf(err, 160, "Unexpected trailing input");
    free(trial);
    return ok;
}
#define MOD_SOURCE_LIMIT 65535
#define MOD_SOURCE_FILES 33
#define MOD_PORTABLE_MAX (4u*1024u*1024u)
typedef struct {char name[96];const unsigned char*bytes;size_t size;} PortableSource;
#define MOD_INCLUDE_DEPTH 8
typedef struct {
    char *text;
    size_t used;
    const char *root;
    size_t prefix;
    char names[MOD_SOURCE_FILES][96];
    int count;
    char *error;
    const PortableSource *portable;int portable_count;
} ModSources;
static bool include_error(ModSources *src, const char *name, int line, const char *message) {
    snprintf(src->error, 160, "%.64s:%d: %.70s", name, line, message);
    return false;
}
static bool append_line(ModSources *src, const char *name, int line, const char *text, size_t n) {
    if (src->used + n + 1 > MOD_SOURCE_LIMIT)
        return include_error(src, name, line, "Expanded mod exceeds 64 KiB");
    memcpy(src->text + src->used, text, n);
    src->used += n;
    src->text[src->used++] = '\n';
    src->text[src->used] = 0;
    return true;
}
static bool valid_include(const char *name) {
    size_t len=strlen(name);if(len<4||len>=96||strcmp(name+len-3,".mc"))return false;
    int components=1;const char *start=name;
    for(const char*p=name;;p++){
        if(*p=='/'||!*p){size_t n=(size_t)(p-start);if(!n||start[0]=='.'||n>80)return false;
            for(const char*q=start;q<p;q++)if(!isalnum((unsigned char)*q)&&*q!='_'&&*q!='-'&&*q!='.')return false;
            if(!*p)break;if(++components>8)return false;start=p+1;}
    }
    return !strstr(name,"..");
}
static bool expand_file(ModSources *src,const char *path,const char *name,int depth) {
    char *buf=malloc(MOD_SOURCE_LIMIT+2);if(!buf)return include_error(src,name,1,"Out of memory");
    size_t n=0;bool ok=false;
    if(src->portable){
        for(int i=0;i<src->portable_count;i++)if(!strcmp(src->portable[i].name,name)){
            n=src->portable[i].size;ok=n<=MOD_SOURCE_LIMIT&&!memchr(src->portable[i].bytes,0,n);if(ok)memcpy(buf,src->portable[i].bytes,n);break;}
    }else{
        FILE*f=fopen(path,"rb");if(!f){free(buf);return include_error(src,name,1,"Cannot open mod source");}
        n=fread(buf,1,MOD_SOURCE_LIMIT+1,f);ok=!ferror(f)&&n<=MOD_SOURCE_LIMIT&&!memchr(buf,0,n);fclose(f);
    }
    if(!ok){free(buf);return include_error(src,name,1,"Unreadable, missing, binary or oversized mod source");}
    buf[n]=0;
    int number = 0;
    for (char *line = buf; *line && ok; ) {
        ++number;
        char *end = strchr(line, '\n');
        if (!end) end = line + strlen(line);
        char *p = line;
        while (p < end && isspace((unsigned char)*p)) ++p;
        if (end - p >= 8 && !strncmp(p, "include", 7) && isspace((unsigned char)p[7])) {
            char part[96], directive[128], local[512];
            size_t len = (size_t)(end - p);
            int consumed = 0;
            if (len >= sizeof directive) {
                ok = include_error(src, name, number, "Include directive too long"); break;
            }
            memcpy(directive, p, len);
            directive[len] = 0;
            if (sscanf(directive, "include \"%95[^\"]\";%n", part, &consumed) != 1 ||
                !consumed || !valid_include(part)) {
                ok = include_error(src, name, number, "Include requires a local .mc filename or safe mod-relative path"); break;
            }
            const char *tail = directive + consumed;
            while (isspace((unsigned char)*tail)) ++tail;
            if (*tail && strncmp(tail, "//", 2)) {
                ok = include_error(src, name, number, "Unexpected text after include"); break;
            }
            for (int i = 0; i < src->count && ok; ++i) {
#ifdef _WIN32
                bool duplicate = !_stricmp(src->names[i], part);
#else
                bool duplicate = !strcmp(src->names[i], part);
#endif
                if (duplicate) ok = include_error(src, name, number, "Duplicate or cyclic include");
            }
            if (!ok) break;
            if (depth >= MOD_INCLUDE_DEPTH || src->count == MOD_SOURCE_FILES ||
                src->prefix + strlen(part) >= sizeof local) {
                ok = include_error(src, name, number, "Mod include graph exceeds limit"); break;
            }
            strcpy(src->names[src->count++], part);
            memcpy(local, src->root, src->prefix);
            strcpy(local + src->prefix, part);
            ok = expand_file(src, local, part, depth + 1);
        } else {
            ok = append_line(src, name, number, line, (size_t)(end - line));
        }
        line = *end ? end + 1 : end;
    }
    free(buf);
    return ok;
}
static char* expand_sources(const char*path,const PortableSource*portable,int count,ModSources*result,char err[160]){
    char *text=calloc(MOD_SOURCE_LIMIT+1,1);if(!text){snprintf(err,160,"Out of memory");return NULL;}
    const char *slash=strrchr(path,'/'),*back=strrchr(path,'\\');if(back&&(!slash||back>slash))slash=back;
    const char*name=slash?slash+1:path;
    ModSources src={.text=text,.error=err,.root=path,.prefix=(size_t)(name-path),.count=1,.portable=portable,.portable_count=count};
    snprintf(src.names[0],sizeof src.names[0],"%s",name);
    if(!expand_file(&src,path,name,0)){free(text);return NULL;}
    if(portable&&src.count!=count){snprintf(err,160,"Archive contains undeclared source files");free(text);return NULL;}
    if(result)*result=src;return text;
}
static uint32_t portable_u32(const unsigned char*p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static bool portable_write_u32(FILE*f,uint32_t x){unsigned char b[]={x,x>>8,x>>16,x>>24};return fwrite(b,1,4,f)==4;}
static uint32_t portable_hash(const unsigned char*p,size_t n){uint32_t h=2166136261u;while(n--){h^=*p++;h*=16777619u;}return h;}
static unsigned char* portable_read(const char*path,size_t limit,size_t*n,char err[160]){
    FILE*f=fopen(path,"rb");if(!f){snprintf(err,160,"Cannot open mod source");return NULL;}
    unsigned char*b=malloc(limit+1);if(!b){fclose(f);snprintf(err,160,"Out of memory");return NULL;}
    *n=fread(b,1,limit+1,f);bool ok=!ferror(f)&&*n<=limit;fclose(f);
    if(!ok){free(b);snprintf(err,160,"Mod source exceeds limit or failed to read");return NULL;}return b;
}
static char* portable_expand(const void*bytes,size_t size,char err[160]){
    const unsigned char*b=bytes;PortableSource files[MOD_SOURCE_FILES]={0};
    if(!b||size<16||size>MOD_PORTABLE_MAX||memcmp(b,"TANUKIMC",8)||portable_u32(b+8)!=1){snprintf(err,160,"Not a native ModC archive (version 1)");return NULL;}
    unsigned count=portable_u32(b+12);size_t at=16;
    if(!count||count>MOD_SOURCE_FILES){snprintf(err,160,"Invalid archive source count");return NULL;}
    for(unsigned i=0;i<count;i++){
        if(size-at<12)goto bad;
        uint32_t name=portable_u32(b+at),len=portable_u32(b+at+4),hash=portable_u32(b+at+8);at+=12;
        if(!name||name>=sizeof files[i].name||len>MOD_SOURCE_LIMIT||name>size-at||len>size-at-name)goto bad;
        if(memchr(b+at,0,name))goto bad;memcpy(files[i].name,b+at,name);at+=name;
        if(!valid_include(files[i].name)||memchr(b+at,0,len)||portable_hash(b+at,len)!=hash)goto bad;
        for(unsigned j=0;j<i;j++)if(!strcmp(files[i].name,files[j].name))goto bad;
        files[i].bytes=b+at;files[i].size=len;at+=len;
    }
    if(at!=size||strcmp(files[0].name,"mod.mc"))goto bad;
    return expand_sources("mod.mc",files,(int)count,NULL,err);
bad:snprintf(err,160,"Malformed, oversized, duplicate or unsafe archive entry");return NULL;
}
bool mod_pack_portable(const char*entry,const char*output,char err[160]){
    ModSources src;char *expanded=expand_sources(entry,NULL,0,&src,err);if(!expanded)return false;free(expanded);
    FILE*f=fopen(output,"wb");if(!f){snprintf(err,160,"Cannot write portable mod archive");return false;}
    bool ok=fwrite("TANUKIMC",1,8,f)==8&&portable_write_u32(f,1)&&portable_write_u32(f,(uint32_t)src.count);
    for(int i=0;ok&&i<src.count;i++){
        char path[512];const char*name=i?src.names[i]:"mod.mc";
        if(i){if(src.prefix+strlen(src.names[i])>=sizeof path){ok=false;break;}memcpy(path,entry,src.prefix);strcpy(path+src.prefix,src.names[i]);}
        else snprintf(path,sizeof path,"%s",entry);
        size_t n;unsigned char*b=portable_read(path,MOD_SOURCE_LIMIT,&n,err);if(!b){ok=false;break;}
        size_t len=strlen(name);ok=portable_write_u32(f,(uint32_t)len)&&portable_write_u32(f,(uint32_t)n)&&portable_write_u32(f,portable_hash(b,n))&&fwrite(name,1,len,f)==len&&fwrite(b,1,n,f)==n;free(b);
    }
    if(fclose(f)!=0)ok=false;
    if(!ok){remove(output);if(!err[0])snprintf(err,160,"Could not package mod");}return ok;
}
static int portable_mkdir(const char*path){
#ifdef _WIN32
    return _mkdir(path);
#else
    return mkdir(path,0700);
#endif
}
static void portable_rmdir(const char*path){
#ifdef _WIN32
    _rmdir(path);
#else
    rmdir(path);
#endif
}
bool mod_import_portable(ModRegistry*r,const char*directory,const void*bytes,size_t size,char err[160]){
    char *text=portable_expand(bytes,size,err);if(!text)return false;
    ModRegistry*trial=malloc(sizeof *trial);if(!trial){free(text);snprintf(err,160,"Out of memory");return false;}*trial=*r;
    bool ok=mod_compile(trial,text,err);
    char folder[512],source[576],archive[576];folder[0]=source[0]=archive[0]=0;
    bool created=false;
    if(ok){const char*id=trial->mods[trial->count-1].id;
        if(strlen(directory)+strlen(id)+2>=sizeof folder){ok=false;snprintf(err,160,"Mod directory path too long");}
        if(ok&&portable_mkdir(directory)!=0&&errno!=EEXIST){ok=false;snprintf(err,160,"Cannot create private Mods directory");}
        if(ok){snprintf(folder,sizeof folder,"%s/%s",directory,id);created=portable_mkdir(folder)==0;ok=created;if(!ok)snprintf(err,160,"Mod already installed or directory unavailable");}
        if(ok){
            snprintf(source,sizeof source,"%s/mod.mc",folder);snprintf(archive,sizeof archive,"%s/source.tanukimod",folder);
            FILE*f=fopen(source,"wb");size_t n=strlen(text);ok=f!=NULL;if(f){ok=fwrite(text,1,n,f)==n;if(fclose(f)!=0)ok=false;}
            if(ok){f=fopen(archive,"wb");ok=f!=NULL;if(f){ok=fwrite(bytes,1,size,f)==size;if(fclose(f)!=0)ok=false;}}
            if(!ok)snprintf(err,160,"Cannot store portable mod");
        }
    }
    if(ok)*r=*trial;else if(created){if(source[0])remove(source);if(archive[0])remove(archive);portable_rmdir(folder);}
    free(trial);free(text);return ok;
}
bool mod_load_file(ModRegistry*r,const char*path,char err[160]){
    size_t n=strlen(path);char*expanded=NULL;
    if(n>=10&&!strcmp(path+n-10,".tanukimod")){
        size_t size;unsigned char*b=portable_read(path,MOD_PORTABLE_MAX,&size,err);if(!b)return false;
        expanded=portable_expand(b,size,err);free(b);
    }else expanded=expand_sources(path,NULL,0,NULL,err);
    if(!expanded)return false;bool ok=mod_compile(r,expanded,err);free(expanded);return ok;
}
static uint32_t content_key(const char *id, const char *kind);
bool mod_is_active(const ModRegistry *r, int index) {
    if (index < 0 || index >= r->count) return false;
    uint32_t active = 0;
    for (int i = 0; i <= index; ++i) {
        const ModMetadata *m = &r->mods[i];
        if (m->enabled && (m->dependencies & active) == m->dependencies)
            active |= UINT32_C(1) << i;
    }
    return (active & (UINT32_C(1) << index)) != 0;
}
uint32_t mod_active_mask(const ModRegistry*r){uint32_t mask=0;for(int i=0;i<r->count;i++)if(mod_is_active(r,i))mask|=UINT32_C(1)<<i;return mask;}
void mod_apply(const ModRegistry *r, Game *g) {
    mod_combat_activate(&r->combat_ext,mod_active_mask(r));
    for (int i = 0; i < r->count; i++) {
        const ModMetadata *m = &r->mods[i];
        if (!mod_is_active(r, i))
            continue;
        for(int k=0;k<m->object_count;k++){
            if(g->object_count>=MAX_OBJECTS)break;
            const ModObject *d=&r->objects[m->object_first+k];
            WorldObject *o=&g->objects[g->object_count++];
            g->source_object_ids[o-g->objects]=source_entity_create(g);if(!g->source_object_ids[o-g->objects])g->source_object_ids[o-g->objects]=source_living_allocate(g);
            const char *local=strchr(d->id,'.');if(local)mod_world_alias(g,m->id,local+1,g->source_object_ids[o-g->objects]);
            *o=(WorldObject){.body={.pos=V3(d->at.x,terrain_height(g->terrain,d->at.x,d->at.z)+d->at.y,d->at.z),
               .mass=d->mass,.friction=d->movable?2:9,.radius=.3f,.gravity_scale=1},.kind=d->kind,
               .active=true,.movable=d->movable,.integrity=20,.radiance=d->radiance,.growth=d->growth};
            const MatterShape *shape=matter_shape(d->kind);
            if(shape){o->body.radius=shape->radius;o->body.friction=d->movable?shape->friction:9;}
            g->object_rotation[o-g->objects]=(Quat){0,0,0,1};
            if(d->kind==OBJECT_WATER||d->kind==OBJECT_EMBER){o->element=d->kind==OBJECT_WATER?WATER:FIRE;o->element_time=1e6f;}
        }
        for (int k = 0; k < m->spawn_count; k++) {
            const ModSpawn *s = &r->spawns[m->spawn_first + k];
            Creature *c = game_spawn(g,s->species,s->position,s->hostile,!s->hostile&&s->species!=MOTH_SPIRIT,-1);
            if (c) {
                c->mod_actor = content_key(s->id, "actor");
                if(s->species==MOTH_SPIRIT)c->body.pos=V3(s->position.x,terrain_height(g->terrain,s->position.x,s->position.z),s->position.z);
                mod_combat_init_actor(g,c);
                if (s->health > 0) c->hp = c->max_hp = s->health;
            }
        }
    }
}
void mod_render_model(const ModModel*s,Mesh*m,Vec3 p){
            for (int k = 0; k < s->count; k++) {
                ModPart a = s->parts[k];
                a.at = vadd(a.at, s->origin);
                if (xzdist(p, a.at) > 40)
                    continue;
                switch (a.shape) {
                case MOD_BOX:
                    mesh_box(m, a.at, a.size, 0, a.color);
                    break;
                case MOD_ELLIPSOID:
                    mesh_ellipsoid(m, a.at, a.size, 0, 18, 9, a.color);
                    break;
                case MOD_ARCH:
                    mesh_arch(m, (ModelRoot){a.at, 0, 1}, V3(0, 0, 0), a.size.x, a.size.y, .20f,
                              a.size.z, 16, a.color);
                    break;
                case MOD_ROOF:
                    mesh_profile_roof(m, (ModelRoot){a.at, 0, 1}, a.size.x, a.size.z, a.size.y,
                                      ROOF_SWEPT, a.color);
                    break;
                case MOD_LEAF:
                    mesh_leaf(m, (ModelRoot){a.at, 0, 1}, a.size.x, a.size.z, a.size.y, a.color);
                    break;
                case MOD_TUBE:
                    mesh_tube(m, a.at, vadd(a.at, V3(0, a.size.y, 0)), a.size.x, a.size.z, 14,
                              a.color);
                    break;
                }
            }
}
void mod_render(const ModRegistry *r,Mesh*m,Vec3 p){
    for(int i=0;i<r->count;i++){
        const ModMetadata*d=&r->mods[i];if(!mod_is_active(r,i))continue;
        for(int j=0;j<d->lore_count;j++){Vec3 q=r->lore[d->lore_first+j].at;if(xzdist(p,q)<40)mesh_box(m,vadd(q,V3(0,.12f,0)),V3(.25f,.05f,.18f),.2f,RGBA(.96f,.79f,.47f,1));}
        for(int j=0;j<d->model_count;j++){const ModModel*s=&r->models[d->model_first+j];if(!s->material[0])mod_render_model(s,m,p);}
    }
}

static uint32_t quest_hash(const char *s) {
    uint32_t h = 2166136261u;
    for (; *s; s++) {
        h ^= (unsigned char)*s;
        h *= 16777619u;
    }
    return h ? h : 1;
}
bool mod_quest_complete(const Game *g, const ModQuest *q) {
    uint32_t h = quest_hash(q->id);
    for (int i = 0; i < 64; i++)
        if (g->completed_mod_quests[i] == h)
            return true;
    return false;
}
const ModLore *mod_find_lore(const ModRegistry *r,Game *g,float reach){
    for(int i=0;i<r->count;i++){
        const ModMetadata *m=&r->mods[i];if(!mod_is_active(r, i))continue;
        for(int j=0;j<m->lore_count;j++){
            const ModLore *l=&r->lore[m->lore_first+j];if(xzdist(l->at,g->hero.body.pos)>reach)continue;
            uint32_t hash=quest_hash(l->id);int available=-1;bool read=false;
            for(int k=0;k<64;k++){if(g->completed_mod_quests[k]==hash)read=true;else if(!g->completed_mod_quests[k]&&available<0)available=k;}
            if(!read&&available>=0){g->completed_mod_quests[available]=hash;game_history(g,l->name);return l;}
        }
    }return NULL;
}
static uint32_t content_key(const char *id, const char *kind) {
    uint32_t h = quest_hash(kind);
    for (; *id; ++id) h = (h ^ (unsigned char)*id) * UINT32_C(16777619);
    return h ? h : 1;
}
bool mod_actor_matches(const Creature *actor, const char *qualified_id) {
    return actor->mod_actor == content_key(qualified_id, "actor");
}
static bool record_content(Game *g, uint32_t key) {
    int free_slot = -1;
    for (int i = 0; i < 64; ++i) {
        if (g->completed_mod_quests[i] == key) return false;
        if (!g->completed_mod_quests[i] && free_slot < 0) free_slot = i;
    }
    if (free_slot < 0) return false;
    g->completed_mod_quests[free_slot] = key;
    return true;
}
const ModDialogue *mod_find_dialogue(const ModRegistry *r, const Game *g, float reach) {
    const ModDialogue *best = NULL;
    float distance = reach;
    for (int i = 0; i < r->count; ++i) {
        const ModMetadata *m = &r->mods[i];
        if (!mod_is_active(r, i)) continue;
        for (int j = 0; j < m->dialogue_count; ++j) {
            const ModDialogue *d = &r->dialogues[m->dialogue_first + j];
            uint32_t key = content_key(d->actor, "actor");
            for (int k = 0; k < g->creature_count; ++k) {
                const Creature *c = &g->creatures[k];
                if (!c->alive || c->hostile || c->mod_actor != key) continue;
                float ds = xzdist(c->body.pos, g->hero.body.pos);
                if (ds < distance && fabsf(c->body.pos.y - g->hero.body.pos.y) < reach) {
                    distance = ds;
                    best = d;
                }
            }
        }
    }
    return best;
}
static bool actor_near(const Game *g, const char *actor, float reach) {
    uint32_t key = content_key(actor, "actor");
    for (int i = 0; i < g->creature_count; ++i) {
        const Creature *c = &g->creatures[i];
        if (c->alive && !c->hostile && c->mod_actor == key &&
            xzdist(c->body.pos, g->hero.body.pos) < reach &&
            fabsf(c->body.pos.y - g->hero.body.pos.y) < reach)
            return true;
    }
    return false;
}
static int offer_stock_slot(const Game *g, uint32_t key) {
    int available = -1;
    for (int i = 0; i < MOD_CONTENT; ++i) {
        if (g->mod_offer_stock[i].id == key) return i;
        if (!g->mod_offer_stock[i].id && available < 0) available = i;
    }
    return available;
}
const ModOffer *mod_find_offer(const ModRegistry *r, const Game *g, float reach, int ordinal) {
    if (ordinal < 0) return NULL;
    for (int i = 0; i < r->count; ++i) {
        if (!mod_is_active(r, i)) continue;
        const ModMetadata *m = &r->mods[i];
        for (int j = 0; j < m->offer_count; ++j) {
            const ModOffer *o = &r->offers[m->offer_first + j];
            if (actor_near(g, o->actor, reach) && ordinal-- == 0) return o;
        }
    }
    return NULL;
}
int mod_offer_remaining(const Game *g, const ModOffer *o) {
    int i = offer_stock_slot(g, content_key(o->id, "offer"));
    return i >= 0 && g->mod_offer_stock[i].used < o->limit ?
           o->limit - g->mod_offer_stock[i].used : 0;
}
bool mod_buy_offer(const ModRegistry *r, Game *g, const ModOffer *o) {
    if (!o) return false;
    bool active = false;
    for (int i = 0; i < r->count && !active; ++i) {
        if (!mod_is_active(r, i)) continue;
        const ModMetadata *m = &r->mods[i];
        for (int j = 0; j < m->offer_count; ++j)
            if (o == &r->offers[m->offer_first + j]) { active = true; break; }
    }
    if (!active || !actor_near(g, o->actor, 3.5f) || g->hero.coins < o->price) return false;
    uint32_t key = content_key(o->id, "offer");
    int slot = offer_stock_slot(g, key);
    if (slot < 0 || g->mod_offer_stock[slot].used >= o->limit) return false;
    switch (o->effect) {
    case OFFER_INK:
        if (g->hero.ink >= g->hero.max_ink) return false;
        g->hero.ink = fminf(g->hero.max_ink, g->hero.ink + o->amount);
        break;
    case OFFER_HEAL:
        if (g->hero.hp >= 100) return false;
        g->hero.hp = fminf(100, g->hero.hp + o->amount);
        break;
    case OFFER_MAX_INK:
        g->hero.max_ink += o->amount;
        g->hero.ink = g->hero.max_ink;
        break;
    }
    g->hero.coins -= o->price;
    g->mod_offer_stock[slot].id = key;
    g->mod_offer_stock[slot].used++;
    game_notice(g, o->label);
    return true;
}
const ModRegion *mod_region_at(const ModRegistry *r, Vec3 pos) {
    const ModRegion *best = NULL;
    float closest = 1;
    for (int i = 0; i < r->count; ++i) {
        const ModMetadata *m = &r->mods[i];
        if (!mod_is_active(r, i)) continue;
        for (int j = 0; j < m->region_count; ++j) {
            const ModRegion *d = &r->regions[m->region_first + j];
            float rel = xzdist(d->center, pos) / d->radius;
            if (rel < closest) { best = d; closest = rel; }
        }
    }
    return best;
}
static bool has_record(const Game *g, uint32_t key) {
    for (int i = 0; i < 64; ++i)
        if (g->completed_mod_quests[i] == key) return true;
    return false;
}
static bool cleared_encounter(const ModRegistry *r, const Game *g, const char *id) {
    uint32_t key = content_key(id, "encounter");
    for (int i = 0; i < r->encounter_count; ++i) {
        const ModEncounter *d = &r->encounters[i];
        if (strcmp(id, d->id)) continue;
        for (int j = 0; j < MOD_MAX; ++j)
            if (g->mod_encounters[j].id == key)
                return g->mod_encounters[j].wave > d->wave_count;
    }
    return false;
}
static void encounter_story(Game*g,const ModEncounter*d,const char*id){
    const char*split=strchr(d->id,'.');if(!split||split-d->id>=48)return;char owner[48];memcpy(owner,d->id,(size_t)(split-d->id));owner[split-d->id]=0;
    if(id&&id[0]){const char*local=strchr(id,'.');if(local)mod_world_action(g,owner,"story",local+1,"",0,d->at);}
}
static void step_encounter(const ModEncounter *d, Game *g) {
    if (xzdist(d->at, g->hero.body.pos) >= d->radius ||
        (d->require_region[0] && !has_record(g, content_key(d->require_region, "region"))) ||
        (d->require_quest[0]&&!has_record(g,quest_hash(d->require_quest)))) return;
    uint32_t key = content_key(d->id, "encounter");
    int state = -1;
    for (int i = 0; i < MOD_MAX; ++i) {
        if (g->mod_encounters[i].id == key) { state = i; break; }
        if (!g->mod_encounters[i].id && state < 0) state = i;
    }
    if (state < 0) return;
    const unsigned wave = g->mod_encounters[state].wave;
    if (wave > (unsigned)d->wave_count) return;
    int free_slots = MAX_CREATURES - g->creature_count;
    for (int i = 0; i < g->creature_count; ++i) {
        const Creature *c = &g->creatures[i];
        if (!c->alive&&!g->life_journey[i]) ++free_slots;
        else if (c->mod_actor == key) return;
    }
    if (wave == (unsigned)d->wave_count) {
        g->mod_encounters[state].wave++;
        g->hero.coins += d->coins;
        g->hero.xp += d->xp;
        game_notice(g, d->name);
        game_history(g, d->name);
        const char*dot=strchr(d->id,'.');if(dot&&dot-d->id<48){char owner[48],flag[64];memcpy(owner,d->id,(size_t)(dot-d->id));owner[dot-d->id]=0;snprintf(flag,sizeof flag,"cleared-%s",dot+1);mod_world_action(g,owner,"flag",flag,"",1,d->at);}
        encounter_story(g,d,d->clear_story);
        return;
    }
    const ModWave *w = &d->waves[wave];
    if (free_slots < w->total) return;
    int index = 0;
    for (int j = 0; j < w->group_count; ++j) {
        const ModWaveGroup *group = &w->groups[j];
        for (int i = 0; i < group->count; ++i, ++index) {
            float angle = LEAF_TAU * (float)index / (float)w->total + (float)wave;
            float spacing = d->radius * .68f;
            Vec3 pos = V3(d->at.x + sinf(angle) * spacing, 0, d->at.z + cosf(angle) * spacing);
            Creature *c = game_spawn(g, group->species, pos, true, false, -1);
            c->mod_actor = key; /* Room checked for the whole wave before any spawn. */
        }
    }
    g->mod_encounters[state].id = key;
    g->mod_encounters[state].wave++;
    if (wave == 0){game_notice(g,d->name);encounter_story(g,d,d->intro);}
}
/* Sanctuary goals count the mod's declared subjects, not arbitrary
   nearby objects, so other mods or creative spawns cannot complete them. */
static bool sanctuary_done(const ModRegistry *r,const ModMetadata *m,const ModQuest *q,const Game *g){
    const ModRegion *region=NULL;unsigned count=0;
    for(int j=0;j<m->region_count;j++){
        const ModRegion *d=&r->regions[m->region_first+j];
        if(!strcmp(d->id,q->target))region=d;
    }
    if(!region||(g->shrine_solved&q->requires_shrine)!=q->requires_shrine)return false;
    for(int j=0;j<m->object_count;j++){
        const ModObject *d=&r->objects[m->object_first+j];
        if(xzdist(d->at,region->center)>region->radius||
          (d->kind!=OBJECT_LANTERN&&d->kind!=OBJECT_SPROUT&&d->kind!=OBJECT_WITHERED))continue;
        count++;bool ready=false;
        for(int k=0;k<g->object_count;k++){
            const WorldObject *o=&g->objects[k];
            if(o->active&&o->kind==d->kind&&xzdist(o->body.pos,d->at)<.01f&&
              (o->kind==OBJECT_LANTERN?o->radiance:o->growth)>=1){ready=true;break;}
        }
        if(!ready)return false;
    }
    for(int j=0;j<m->spawn_count;j++){
        const ModSpawn *d=&r->spawns[m->spawn_first+j];
        if(d->species!=MOTH_SPIRIT||d->hostile||xzdist(d->position,region->center)>region->radius)continue;
        count++;bool ready=false;
        for(int k=0;k<g->creature_count;k++){
            const Creature *c=&g->creatures[k];
            if(c->alive&&mod_actor_matches(c,d->id)&&c->harmony>=1){ready=true;break;}
        }
        if(!ready)return false;
    }
    return count>0;
}
typedef struct {const ModRegistry*r;Game*g;} ModHost;
static bool host_active(void*ctx,const char*owner){ModHost*h=ctx;for(int i=0;i<h->r->count;i++)if(!strcmp(owner,h->r->mods[i].id))return mod_is_active(h->r,i);return false;}
static bool host_query(void*ctx,const char*owner,const char*key,float*out){
    ModHost*h=ctx;const char*dot=strrchr(key,'.');if(!dot||dot==key||dot-key>=64)return false;
    char target[64];memcpy(target,key,(size_t)(dot-key));target[dot-key]=0;
    return mod_world_query(h->g,owner,target,dot+1,out);
}
static bool host_action(void*ctx,const char*owner,const ModEventAction*a,const ModEvent*e){
    ModHost*h=ctx;return mod_world_action(h->g,owner,a->op,!strcmp(a->target,"self")?e->id:a->target,a->arg,a->value,a->has_position?a->position:e->position);
}
static bool host_batch(void*ctx,const char*owner,const ModEventAction*a,unsigned count,const ModEvent*e){
    ModHost*h=ctx;if(count>MOD_WORLD_BATCH_LIMIT)return false;ModWorldAction actions[MOD_WORLD_BATCH_LIMIT]={0};
    for(unsigned i=0;i<count;i++){snprintf(actions[i].op,sizeof actions[i].op,"%s",a[i].op);snprintf(actions[i].target,sizeof actions[i].target,"%s",!strcmp(a[i].target,"self")?e->id:a[i].target);
        snprintf(actions[i].arg,sizeof actions[i].arg,"%s",a[i].arg);actions[i].value=a[i].value;actions[i].position=a[i].position;actions[i].has_position=a[i].has_position;}
    return mod_world_batch(h->g,owner,actions,count,e->position);
}
static void dispatch_hooks(const ModRegistry*r,Game*g,ModEventQueue*q){
    if(!r->events.count)return;
    ModHost host={r,g};ModEventHost callbacks={.context=&host,.action=host_action,.query=host_query,.active=host_active,.batch=host_batch};
    mod_event_dispatch(&r->events,&g->mod_event_state,q,g->time,&callbacks);
}
void mod_step(const ModRegistry *r, Game *g) {
    if (g->mode != STORY && g->mode != SANDBOX)
        return;
    ModEventQueue events={0};
    const ModRegion *region = mod_region_at(r, g->hero.body.pos);
    if(!g->mod_tracking){g->mod_tracking=true;g->mod_seen_drums=g->deeds.drums;g->mod_seen_casts=g->deeds.casts;g->mod_seen_foes=g->deeds.foes;g->mod_seen_shrines=g->shrine_solved;
        mod_event_enqueue(&events,"world-start","world",g->hero.body.pos,0);}
    if(g->deeds.drums>g->mod_seen_drums)mod_event_enqueue(&events,"drum","hero",g->hero.body.pos,(float)(g->deeds.drums-g->mod_seen_drums));
    if(g->deeds.casts>g->mod_seen_casts)mod_event_enqueue(&events,"cast","hero",g->hero.body.pos,(float)(g->deeds.casts-g->mod_seen_casts));
    if(g->deeds.foes>g->mod_seen_foes)mod_event_enqueue(&events,"defeat","hero",g->hero.body.pos,(float)(g->deeds.foes-g->mod_seen_foes));
    for(int i=0;i<SHRINE_COUNT;i++)if((g->shrine_solved&~g->mod_seen_shrines)&(1u<<i)){
        static const char*const ids[]={"lantern-court","stone-garden","moon-pool","open-parenthesis","reed-court","mirage-garden","quiet-bell","quote-grove"};
        const char *id=i<(int)(sizeof ids/sizeof ids[0])?ids[i]:shrine_defs[i].title;
        mod_event_enqueue(&events,"shrine-solved",id,V3(shrine_defs[i].x,0,shrine_defs[i].z),(float)i);
    }
    g->mod_seen_drums=g->deeds.drums;g->mod_seen_casts=g->deeds.casts;g->mod_seen_foes=g->deeds.foes;g->mod_seen_shrines=g->shrine_solved;
    if(region&&strcmp(g->mod_seen_region,region->id)){
        mod_event_enqueue(&events,"region-enter",region->id,g->hero.body.pos,0);
        if(g->mod_seen_region[0])mod_event_enqueue(&events,"region-leave",g->mod_seen_region,g->hero.body.pos,0);
    }else if(!region&&g->mod_seen_region[0])mod_event_enqueue(&events,"region-leave",g->mod_seen_region,g->hero.body.pos,0);
    snprintf(g->mod_seen_region,sizeof g->mod_seen_region,"%s",region?region->id:"");
    if (region && record_content(g, content_key(region->id, "region"))) {
        game_notice(g, region->name);
        game_history(g, region->name);
    }
    for (int i = 0; i < r->count; i++) {
        const ModMetadata *m = &r->mods[i];
        if (!mod_is_active(r, i))
            continue;
        for (int j = 0; j < m->encounter_count; ++j)
            step_encounter(&r->encounters[m->encounter_first + j], g);
        for (int j = 0; j < m->quest_count; j++) {
            const ModQuest *q = &r->quests[m->quest_first + j];
            if (mod_quest_complete(g, q))
                continue;
            bool done = false;
            switch (q->goal) {
            case QUEST_VISIT: done = xzdist(q->at, g->hero.body.pos) < 3; break;
            case QUEST_DEFEAT: done = g->defeated >= q->amount; break;
            case QUEST_GATHER: done = g->hero.materials[q->material] >= q->amount; break;
            case QUEST_REGION: done = has_record(g, content_key(q->target, "region")); break;
            case QUEST_ENCOUNTER: done = cleared_encounter(r,g,q->target); break;
            case QUEST_SANCTUARY: done=sanctuary_done(r,m,q,g); break;
            }
            if (done) {
                for (int k = 0; k < 64; k++)
                    if (!g->completed_mod_quests[k]) {
                        g->completed_mod_quests[k] = quest_hash(q->id);
                        g->hero.coins += q->coins;
                        g->hero.xp += q->xp;
                        if(q->trust_town>=0)g->towns[q->trust_town].trust=(int)clampf(g->towns[q->trust_town].trust+q->trust_delta,-100,100);
                        game_notice(g,q->notice[0]?q->notice:q->name);
                        game_history(g, q->name);
                        mod_event_enqueue(&events,"quest-complete",q->id,g->hero.body.pos,0);
                        if(q->goal==QUEST_SANCTUARY)mod_event_enqueue(&events,"shrine-solved",q->target,g->hero.body.pos,0);
                        break;
                    }
            }
        }
    }
    mod_event_enqueue(&events,"tick","world",g->hero.body.pos,g->time);dispatch_hooks(r,g,&events);
}
static int path_compare(const void *a, const void *b) {
    return strcmp(a, b);
}
void mod_discover(ModRegistry *r, const char *directory) {
    char paths[MOD_MAX][260] = {0};
    int n = 0;
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    char pattern[260];
    snprintf(pattern, sizeof pattern, "%s/*", directory);
    HANDLE search = FindFirstFileA(pattern, &fd);
    if (search == INVALID_HANDLE_VALUE)
        return;
    do {
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && fd.cFileName[0] != '.' &&
            n < MOD_MAX) {
            snprintf(paths[n++], 260, "%s/%.80s/mod.mc", directory, fd.cFileName);
        }
    } while (FindNextFileA(search, &fd));
    FindClose(search);
#else
    DIR *dir = opendir(directory);
    if (!dir)
        return;
    struct dirent *entry;
    while ((entry = readdir(dir)) && n < MOD_MAX) {
        if (entry->d_name[0] == '.')
            continue;
        snprintf(paths[n++], 260, "%s/%.80s/mod.mc", directory, entry->d_name);
    }
    closedir(dir);
#endif
    qsort(paths, n, sizeof paths[0], path_compare);
    bool done[MOD_MAX] = {0};
    for (int pass = 0; pass < n; pass++) {
        bool progress = false;
        for (int i = 0; i < n; i++) {
            if (done[i])
                continue;
            char error[160];
            if (mod_load_file(r, paths[i], error)) {
                done[i] = true;
                progress = true;
            } else if (strstr(error, "Duplicate mod id") || strstr(error, "Cannot open"))
                done[i] = true;
            else if (!strstr(error, "Required mod")) {
                fprintf(stderr, "%s: %s\n", paths[i], error);
                done[i] = true;
            }
        }
        if (!progress)
            break;
    }
}

static void print_mod(const ModMetadata *m) {
    printf("%s %s | API %d | %s | %s | models=%d creatures=%d spells=%d quests=%d "
           "lore=%d objects=%d dialogues=%d regions=%d encounters=%d offers=%d\n",
           m->id, m->version, m->api, m->author, m->license,
           m->model_count, m->spawn_count, m->spell_count, m->quest_count,
           m->lore_count, m->object_count, m->dialogue_count, m->region_count,
           m->encounter_count, m->offer_count);
}
int mod_cli(int argc, char **argv) {
    if (argc < 2) return -1;
    if (!strcmp(argv[1], "--list-api")) {
        puts("ModC SDK APIs 3–8\n"
             "Manifest: id, api, version, author, license, description, requires, contributors, url\n"
             "Assets: model | World: creature, object, region, offer | Magic: spell\n"
             "Stories: quest, event, lore, dialogue, encounter\nAPI 7: hook, rig, mesh, placement, translation, data; native world queries and effects\nAPI 8: attack, foe, lesson, story, conversation, material\n"
             "Includes are local .mc files. API 6 adds offers, referenced goals and mixed waves.\n"
             "Usage: --check-mod path/mod.mc [dependency/mod.mc ...]");
        return 0;
    }
    if(!strcmp(argv[1],"--pack-mod")){
        char err[160]={0};if(argc!=4)return 2;
        if(!mod_pack_portable(argv[2],argv[3],err)){fprintf(stderr,"%s\n",err);return 1;}puts("Portable ModC archive created.");return 0;
    }
    if(!strcmp(argv[1],"--import-mod")){
        if(argc!=4)return 2;char err[160]={0};size_t n=0;unsigned char*b=portable_read(argv[2],MOD_PORTABLE_MAX,&n,err);
        ModRegistry*r=calloc(1,sizeof *r);if(!b||!r){free(b);free(r);return 1;}mod_discover(r,argv[3]);
        bool ok=mod_import_portable(r,argv[3],b,n,err);free(b);free(r);if(!ok)fprintf(stderr,"%s\n",err);return ok?0:1;
    }
    if (strcmp(argv[1], "--check-mod")) return -1;
    int n = argc - 2;
    if (n < 1 || n > MOD_MAX) {
        fprintf(stderr, "Expected 1–%d ModC entry files after --check-mod\n", MOD_MAX);
        return 2;
    }
    ModRegistry *trial = calloc(1, sizeof *trial);
    if (!trial) { fputs("Out of memory\n", stderr); return 1; }
    bool done[MOD_MAX] = {0};
    char errors[MOD_MAX][160] = {{0}};
    int loaded = 0;
    for (int pass = 0; pass < n; ++pass) {
        int before = loaded;
        for (int i = 0; i < n; ++i) {
            if (done[i]) continue;
            if (mod_load_file(trial, argv[i + 2], errors[i])) {
                done[i] = true;
                ++loaded;
            } else if (!strstr(errors[i], "Required mod")) {
                fprintf(stderr, "%s: %s\n", argv[i+2], errors[i]);
                free(trial);
                return 1;
            }
        }
        if (loaded == before) break;
    }
    if (loaded == n) {
        for (int i = 0; i < trial->count; ++i) print_mod(&trial->mods[i]);
    } else {
        for (int i = 0; i < n; ++i)
            if (!done[i]) fprintf(stderr, "%s: %s (missing or circular dependency)\n",
                                  argv[i+2], errors[i]);
    }
    free(trial);
    return loaded == n ? 0 : 1;
}
