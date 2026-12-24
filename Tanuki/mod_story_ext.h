#ifndef TANUKI_MOD_STORY_EXT_H
#define TANUKI_MOD_STORY_EXT_H
#include "mod_content_ext.h"
#include "mod_world.h"
#include "mod_events.h"
enum { MOD_STORY_DEFS=24,MOD_STORY_PAGES=12,MOD_STORY_CHOICES=4,MOD_STORY_CONDITIONS=4,MOD_STORY_EFFECTS=4,MOD_STORY_STEPS=32 };
typedef struct {
    char key[96];float value;ModEventCompare compare;
} ModStoryCondition;
typedef struct {
    char id[40],label[96],next[40];
    ModStoryCondition when[MOD_STORY_CONDITIONS];
    ModWorldAction effects[MOD_STORY_EFFECTS];
    uint8_t nwhen,neffects;
} ModStoryChoice;
typedef struct {
    char id[40],speaker[64],text[384],next[40];
    ModStoryCondition when[MOD_STORY_CONDITIONS];
    ModWorldAction effects[MOD_STORY_EFFECTS];
    ModStoryChoice choices[MOD_STORY_CHOICES];
    uint8_t nwhen,neffects,nchoices;
    bool entry,shop;
} ModStoryPage;
typedef struct {
    char id[48],namespace_id[48],title[80],actor[48],start[40];
    ModWorldAction effects[MOD_STORY_EFFECTS];
    ModStoryPage pages[MOD_STORY_PAGES];
    int owner;
    uint8_t npages,neffects;
    bool conversation;
} ModStoryDef;
typedef struct {int count;ModStoryDef defs[MOD_STORY_DEFS];} ModStoryExt;
#include "mod_story_state.h"
typedef struct {
    const char *id,*title,*speaker,*text,*actor;
    const char *choice[MOD_STORY_CHOICES];
    unsigned nchoices,page,count;
    bool conversation,shop;
} ModStoryView;
typedef enum { MOD_STORY_REJECTED,MOD_STORY_NEXT,MOD_STORY_CLOSED,MOD_STORY_SHOP } ModStoryResult;
bool mod_story_keyword(const char *keyword);
bool mod_story_parse(ModStoryExt *,const char *mod_id,int owner,const char *keyword,ModExtParser *);
bool mod_story_validate(const ModStoryExt *,int owner,char error[160]);
bool mod_story_state_valid(const ModStoryState *);
bool mod_story_begin(const ModStoryExt *,uint32_t active,Game*,ModStoryState*,const char *id);
bool mod_story_begin_near(const ModStoryExt *,uint32_t active,Game*,ModStoryState*,float reach);
bool mod_story_poll(const ModStoryExt *,uint32_t active,Game*,ModStoryState*);
bool mod_story_view(const ModStoryExt *,uint32_t active,const Game*,const ModStoryState*,ModStoryView*);
ModStoryResult mod_story_advance(const ModStoryExt *,uint32_t active,Game*,ModStoryState*,int choice);
ModStoryResult mod_story_dismiss(const ModStoryExt *,uint32_t active,Game*,ModStoryState*);
void mod_story_cancel(ModStoryState*);
#endif
