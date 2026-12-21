#include "../Tanuki/soundscape.h"
#include "../Tanuki/elemental.h"
#include "../Tanuki/magic.h"
#include "../Tanuki/climate.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static bool cue(SoundCues c,LeafCue kind){for(int i=0;i<c.count;i++)if(c.cues[i].kind==kind)return true;return false;}
int main(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);
    for(int i=0;i<g->creature_count;i++)g->creatures[i].alive=false;
    g->hero.body.pos=V3(0,terrain_height(t,0,0),0);
    float gain,pan;
    sound_spatial(V3(0,0,0),0,V3(10,0,0),&gain,&pan);
    assert(gain>.7f&&gain<1&&pan>.99f);
    sound_spatial(V3(0,0,0),0,V3(-10,0,0),&gain,&pan);assert(pan<-.99f);
    sound_spatial(V3(0,0,0),0,V3(34,0,0),&gain,&pan);assert(gain==0);
    SoundView view={.screen=SOUND_PLAY};
    SoundDirection world=sound_direction(g,view);
    assert(world.music==LEAF_MUSIC_WORLD);
    Creature *foe=game_spawn(g,IMP,V3(4,0,4),true,false,-1);assert(foe);
    assert(sound_direction(g,view).music==LEAF_MUSIC_BATTLE);
    SoundView talk={.screen=SOUND_TALK};assert(sound_direction(g,talk).music_gain==.65f);
    SoundView intro={.screen=SOUND_INTRO};assert(sound_direction(g,intro).ambient_gain==0);
    SoundObservation old=sound_observe(g,view);
    g->hero.rank=5;g->hero.ink=g->hero.max_ink=100;
    Spell s;SpellError e;SpellPreview preview;
    assert(spell_compile(MANDALA,"inscribe Rain\nwetness of nearest-foe becomes 1",&s,&e));
    uint32_t seq=g->sound.sequence;
    assert(spell_preview(g,&s,&preview,&e)&&g->sound.sequence==seq);
    assert(spell_cast(g,&s,&e));
    SoundCues cues=sound_cues(&old,g,view);assert(cue(cues,LEAF_CUE_WATER)&&cue(cues,LEAF_CUE_CAST));
    bool directional=false;for(int i=0;i<cues.count;i++)if(cues.cues[i].kind==LEAF_CUE_WATER)directional=cues.cues[i].pan>0;
    assert(directional);
    old=sound_observe(g,view);assert(sound_cues(&old,g,view).count==0);
    elemental_contact(g,foe,COLD,3);assert(cue(sound_cues(&old,g,view),LEAF_CUE_ICE));
    old=sound_observe(g,view);elemental_shatter(g,foe);assert(cue(sound_cues(&old,g,view),LEAF_CUE_SHATTER));
    old=sound_observe(g,view);for(int i=0;i<40;i++)sound_emit(g,LEAF_CUE_FIRE,foe->body.pos,.68f,true);
    cues=sound_cues(&old,g,view);assert(cues.count==1&&cue(cues,LEAF_CUE_FIRE));
    old=sound_observe(g,view);sound_emit(g,LEAF_CUE_FIRE,V3(100,0,0),1,true);assert(!cue(sound_cues(&old,g,view),LEAF_CUE_FIRE));
    old=sound_observe(g,view);g->time+=1;g->combat.stride+=1.2f;g->hero.body.grounded=old.grounded=true;
    assert(cue(sound_cues(&old,g,view),LEAF_CUE_STEP_GRASS));
    talk.reveal=3;old=sound_observe(g,talk);talk.reveal=4;assert(cue(sound_cues(&old,g,talk),LEAF_CUE_SPEECH));
    talk.instant_dialogue=true;assert(!cue(sound_cues(&old,g,talk),LEAF_CUE_SPEECH));
    assert(game_save(g,"build/sound-save.bin")&&game_load(g,t,"build/sound-save.bin")&&g->sound.sequence==0);
    remove("build/sound-save.bin");
    puts("Soundscape parity: region and battle themes, dialogue ducking, spatial attenuation and pan, preview isolation, actual elemental cues, bounded deduplication, silent saves.");
    free(g);free(t);
}
