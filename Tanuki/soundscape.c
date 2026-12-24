#include "soundscape.h"
#include "climate.h"
#include "creative.h"
#include "dungeons.h"
#include "encounters.h"
#include "hydrology.h"

/* Native translation of soundscape.lisp and Leaf spatial-gain-pan.
   Emission is from real simulation events, never raw key presses. */
void sound_emit(Game *g,LeafCue cue,Vec3 position,float strength,bool spatial){
    if(!g||(unsigned)cue>=LEAF_CUE_COUNT||strength<=0||!isfinite(strength))return;
    uint32_t sequence=++g->sound.sequence;
    g->sound.events[(sequence-1)%SOUND_EVENT_LIMIT]=(SoundEvent){
        cue,position,clampf(strength,0,1),g->time,sequence,spatial};
}
LeafCue sound_element(Element e){
    switch(e){
    case WATER:return LEAF_CUE_WATER;
    case COLD:case ICE:return LEAF_CUE_ICE;
    case FIRE:case STEAM:return LEAF_CUE_FIRE;
    case CHARGE:case CONDUCTIVE:return LEAF_CUE_LIGHTNING;
    default:return LEAF_CUE_IMPACT;
    }
}
void sound_spatial(Vec3 listener,float yaw,Vec3 source,float *gain,float *pan){
    float dx=source.x-listener.x,dz=source.z-listener.z,d=sqrtf(dx*dx+dz*dz);
    float u=clampf(d/34,0,1);
    *gain=1-u*u*(3-2*u);
    *pan=clampf((dx*cosf(yaw)-dz*sinf(yaw))/fmaxf(4,d),-1,1);
}
static LeafMusicRegion audio_region(RegionId id){
    static const LeafMusicRegion regions[REGION_COUNT]={
        [REGION_WILDS]=LEAF_REGION_WILDS,[REGION_HOLLOW]=LEAF_REGION_MEADOW,
        [REGION_COMMA]=LEAF_REGION_MARSH,[REGION_DUNES]=LEAF_REGION_DUNES,
        [REGION_PEAKS]=LEAF_REGION_PEAKS,[REGION_WOOD]=LEAF_REGION_WOOD,
        [REGION_BARRENS]=LEAF_REGION_BARRENS,[REGION_DOJO]=LEAF_REGION_BARRENS,
        [REGION_ORCHARD]=LEAF_REGION_ORCHARD,[REGION_STEPPE]=LEAF_REGION_STEPPE,
        [REGION_TUNDRA]=LEAF_REGION_TUNDRA,[REGION_FEN]=LEAF_REGION_FEN,
        [REGION_BASIN]=LEAF_REGION_WATER,[REGION_CRAGS]=LEAF_REGION_PEAKS,
        [REGION_JADE]=LEAF_REGION_WOOD,[REGION_SABLE]=LEAF_REGION_DUNES,
        [REGION_CROWN]=LEAF_REGION_BARRENS};
    return (unsigned)id<REGION_COUNT?regions[id]:LEAF_REGION_WILDS;
}
static bool live_screen(SoundScreen s){return s==SOUND_PLAY||s==SOUND_DRAW;}
SoundDirection sound_direction(const Game *g,SoundView view){
    RegionId region=region_at(g->hero.body.pos);
    SoundDirection d={.music=LEAF_MUSIC_WORLD,.region=audio_region(region),
        .ambience=LEAF_AMBIENCE_AUTO,.music_gain=1,.ambient_gain=1};
    if(view.screen==SOUND_INTRO){d.music=LEAF_MUSIC_INTRO;d.ambient_gain=0;}
    else if(view.screen==SOUND_TITLE){d.music=LEAF_MUSIC_TITLE;d.ambient_gain=.35f;}
    else if(trial_active(g)||g->mode==ARENA||g->mode==WAVES||region==REGION_DOJO)d.music=LEAF_MUSIC_ARENA;
    else if(live_screen(view.screen)){
        for(int i=0;i<g->creature_count;i++){
            const Creature *c=&g->creatures[i];
            if(c->alive&&c->hostile&&xzdist(c->body.pos,g->hero.body.pos)<15){d.music=LEAF_MUSIC_BATTLE;break;}
        }
        if(d.music==LEAF_MUSIC_WORLD&&dungeon_near(g->hero.body.pos,2)>=0)d.music=LEAF_MUSIC_RUINS;
    }
    if(view.screen==SOUND_TALK)d.music_gain=.65f;
    else if(view.screen==SOUND_DRAW)d.music_gain=.82f;
    else if(view.screen==SOUND_JOURNAL||view.screen==SOUND_SHOP)d.music_gain=.72f;
    if(view.screen==SOUND_TALK||view.screen==SOUND_JOURNAL||view.screen==SOUND_SHOP||view.screen==SOUND_MENU)d.ambient_gain=.55f;
    Weather w=creative_weather(g,weather_at(region,g->time));
    if(d.music!=LEAF_MUSIC_TITLE&&d.music!=LEAF_MUSIC_INTRO&&d.music!=LEAF_MUSIC_ARENA&&w.kind==WEATHER_RAIN)
        d.ambience=LEAF_AMBIENCE_RAIN;
    return d;
}
SoundObservation sound_observe(const Game *g,SoundView view){
    const Hero *h=&g->hero;
    return (SoundObservation){.view=view,.pos=h->body.pos,.time=g->time,.hp=h->hp,
        .stride=g->combat.stride,.vy=h->body.velocity.y,.drum=g->deeds.drum_end,
        .sound_sequence=g->sound.sequence,.visited=g->exploration.visited,.seed=g->seed,
        .defeats=g->defeated,.colours=g->colours,.strikes=g->combat.strikes,
        .grounded=h->body.grounded,.rolling=g->combat.rolling};
}
static void add(SoundCues *out,LeafCue kind,float gain,float pan){
    if(gain<=.035f||(unsigned)kind>=LEAF_CUE_COUNT)return;
    /* Keep one strongest instance of each sound in a crowded tick. */
    for(int i=0;i<out->count;i++)if(out->cues[i].kind==kind){
        if(gain>out->cues[i].gain)out->cues[i]=(SoundCue){kind,gain,pan};return;
    }
    if(out->count<8)out->cues[out->count++]=(SoundCue){kind,gain,pan};
}
static LeafCue foot_sound(const Game *g){
    Vec3 p=g->hero.body.pos;RegionId region=region_at(p);
    WaterSample water=water_sample(g->terrain,p.x,p.z);
    if(water.wet&&p.y<=water.level+.2f)return LEAF_CUE_STEP_WATER;
    switch(region){
    case REGION_TUNDRA:case REGION_PEAKS:return LEAF_CUE_STEP_SNOW;
    case REGION_DUNES:case REGION_STEPPE:case REGION_SABLE:return LEAF_CUE_STEP_SAND;
    case REGION_BARRENS:case REGION_DOJO:case REGION_CRAGS:case REGION_CROWN:return LEAF_CUE_STEP_STONE;
    default:return LEAF_CUE_STEP_GRASS;
    }
}
SoundCues sound_cues(const SoundObservation *old,const Game *g,SoundView view){
    SoundCues out={0};if(!old)return out;
    SoundObservation now=sound_observe(g,view);
    if(view.screen!=old->view.screen||view.selection!=old->view.selection)add(&out,LEAF_CUE_UI,.19f,0);
    if(view.screen==SOUND_TALK&&old->view.screen==SOUND_TALK&&!view.instant_dialogue&&
       view.reveal>old->view.reveal&&view.reveal-old->view.reveal<=5&&
       (int)view.reveal/4!=(int)old->view.reveal/4)add(&out,LEAF_CUE_SPEECH,.13f,0);
    if(now.seed!=old->seed||now.time+1e-4f<old->time||!live_screen(view.screen))return out;
    if(view.casting&&!old->view.casting)add(&out,LEAF_CUE_CAST,.48f,0);
    uint32_t delta=now.sound_sequence-old->sound_sequence;
    if(delta<0x80000000u)for(uint32_t i=delta>SOUND_EVENT_LIMIT?delta-SOUND_EVENT_LIMIT:0;i<delta;i++){
        uint32_t serial=old->sound_sequence+i+1;
        const SoundEvent *event=&g->sound.events[(serial-1)%SOUND_EVENT_LIMIT];
        if(event->sequence!=serial||event->born<old->time-.001f)continue;
        float gain=1,pan=0;
        if(event->spatial)sound_spatial(now.pos,view.camera_yaw,event->position,&gain,&pan);
        add(&out,event->kind,event->gain*gain,pan);
    }
    if(now.hp<old->hp-.001f)add(&out,LEAF_CUE_HURT,.72f,0);
    if(now.defeats>old->defeats||now.colours>old->colours||(now.visited&~old->visited))add(&out,LEAF_CUE_REWARD,.57f,0);
    if(view.screen==SOUND_PLAY&&old->view.screen==SOUND_PLAY&&xzdist(now.pos,old->pos)<3){
        if(now.grounded&&old->grounded&&now.stride>=old->stride&&
           (int)(now.stride/1.15f)!=(int)(old->stride/1.15f))
            add(&out,foot_sound(g),vlen(g->hero.body.velocity)>5?.43f:.26f,0);
        if(old->grounded&&!now.grounded&&now.vy>0)add(&out,LEAF_CUE_JUMP,.48f,0);
        if(!old->grounded&&now.grounded&&old->vy<-2)add(&out,LEAF_CUE_LAND,.52f,0);
        if(now.rolling&&!old->rolling)add(&out,LEAF_CUE_DODGE,.48f,0);
        if(now.strikes>old->strikes)add(&out,LEAF_CUE_STRIKE,.32f,0);
        if(now.drum>old->drum&&now.drum>now.time)add(&out,LEAF_CUE_DRUM,.58f,0);
    }
    return out;
}
SoundCues sound_mix(LeafAudio *audio,const Game *g,SoundView view,const SoundObservation *before,const Settings *s){
    SoundDirection d=sound_direction(g,view);
    leaf_audio_scene(audio,d.region,d.music,d.ambience,s->master/100.f,
        s->music/100.f*d.music_gain,s->ambience/100.f*d.ambient_gain,s->effects/100.f);
    if(view.screen==SOUND_INTRO&&(!before||before->view.screen!=SOUND_INTRO||
       view.intro-before->view.intro>.55f))leaf_audio_seek(audio,view.intro,44100);
    SoundCues cues=sound_cues(before,g,view);
    for(int i=0;i<cues.count;i++)leaf_audio_cue(audio,cues.cues[i].kind,cues.cues[i].gain,cues.cues[i].pan);
    return cues;
}
