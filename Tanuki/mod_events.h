#ifndef TANUKI_MOD_EVENTS_H
#define TANUKI_MOD_EVENTS_H
#include "../Leaf/math.h"
#include <stdbool.h>
#include <stdint.h>
#define MOD_EVENT_RULES 64
#define MOD_EVENT_ACTIONS 12
#define MOD_EVENT_CONDITIONS 8
#define MOD_EVENT_STATE_KEYS 128
#define MOD_EVENT_QUEUE 32
#define MOD_EVENT_ID 48
/* All names are stable qualified ModC IDs, never registration-array offsets. */
typedef struct { char id[MOD_EVENT_ID]; float value; } ModEventStateEntry;
typedef struct { ModEventStateEntry values[MOD_EVENT_STATE_KEYS]; } ModEventState;
typedef struct { char type[MOD_EVENT_ID], id[MOD_EVENT_ID]; Vec3 position; float value; } ModEvent;
typedef struct { char op[24], target[64], arg[160]; float value; Vec3 position; bool has_position; } ModEventAction;
typedef enum { MOD_CMP_EQ,MOD_CMP_NE,MOD_CMP_LT,MOD_CMP_LE,MOD_CMP_GT,MOD_CMP_GE } ModEventCompare;
typedef struct { char key[64]; float value; ModEventCompare cmp; } ModEventCondition;
typedef struct {
    char id[MOD_EVENT_ID], owner[MOD_EVENT_ID], trigger[MOD_EVENT_ID], target[MOD_EVENT_ID];
    bool once;
    float cooldown;
    uint8_t ncondition, naction;
    ModEventCondition conditions[MOD_EVENT_CONDITIONS];
    ModEventAction actions[MOD_EVENT_ACTIONS];
} ModEventRule;
typedef struct { int count; ModEventRule rules[MOD_EVENT_RULES]; } ModEventRegistry;
typedef struct {
    ModEvent items[MOD_EVENT_QUEUE];
    unsigned read, count, dropped;
} ModEventQueue;
typedef bool (*ModEventActionFn)(void *,const char *mod_id,const ModEventAction *,const ModEvent *);
typedef bool (*ModEventQueryFn)(void *,const char *mod_id,const char *key,float *result);
typedef bool (*ModEventActiveFn)(void *,const char *mod_id);
typedef bool (*ModEventBatchFn)(void *,const char *mod_id,const ModEventAction *,unsigned,const ModEvent *);
typedef struct {
    void *context;
    ModEventActionFn action;
    ModEventQueryFn query;
    ModEventActiveFn active;
    ModEventBatchFn batch; /* optional: all-world-action rule transaction */
} ModEventHost;
/* Compiles exactly one leading 'hook' block. On failure registry is unchanged.
   Input may contain other declarations following this block; end is the first
   byte after the closing brace (before optional outer-parser whitespace). */
bool mod_event_compile(ModEventRegistry *,const char *mod_id,const char *source,
                       const char **end,char error[160]);
bool mod_event_enqueue(ModEventQueue *,const char *type,const char *id,Vec3 position,float value);
/* FIFO, source registration order, bounded work. New events emitted by rules are
   queued, never called recursively. Returns evaluated event count. */
unsigned mod_event_dispatch(const ModEventRegistry *,ModEventState *,ModEventQueue *,
                            float now,const ModEventHost *);
/* Values persist across game save/load; absent state is zero. State is private
   to owner, and internal hook keys cannot be forged with state operations. */
bool mod_event_state_valid(const ModEventState *);
bool mod_event_state_get(const ModEventState *,const char *owner,const char *name,float *value);
bool mod_event_state_set(ModEventState *,const char *owner,const char *name,float value);
#endif
