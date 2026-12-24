#include "../Tanuki/bestiary.h"
#include "../Tanuki/encounters.h"
#include "../Tanuki/magic.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void tick(Game *g, float seconds) {
    for (float t = 0; t < seconds; t += .025f)
        game_step(g, (MoveInput){0}, .025f);
}
static void defeat_enemies(Game *g) {
    for (int i = 0; i < g->creature_count; ++i) {
        game_damage(g, &g->creatures[i], 100000);
        if (g->creatures[i].gape > 0)
            assert(beast_close_gaping(g, 32));
    }
    tick(g, .025f);
}
int main(int argc, char **argv) {
    assert(argc == 2);
    Game *g = calloc(1, sizeof *g);
    Terrain *terrain = malloc(sizeof *terrain);
    assert(g && terrain);
    Spell program;
    SpellError error;
    for (unsigned p = 0; p < TRIAL_PRESETS; ++p)
        for (unsigned school = 0; school < 2; ++school)
            for (unsigned n = 0; n < TRIAL_SLOTS; ++n) {
                const char *code = trial_preset_code(p, (School)school, n);
                if (!spell_compile((School)school, code, &program, &error)) {
                    fprintf(stderr, "Preset %d/%d/%d: %s: %s\n", p, school, n, error.message, code);
                    return 1;
                }
            }
    /* Each actual loadout page must run, not merely parse. Test costs with
       a fresh 12-Ink ring, ordinary enemies, and a gaping head for Seal. */
    game_init(g,terrain,37,TANUKI,ARENA);
    for(unsigned preset=0;preset<TRIAL_PRESETS;preset++)for(unsigned slot=0;slot<5;slot++){
        trial_start(g,TRIAL_GAUNTLET,TRIAL_NORMAL,preset);
        assert(g->hero.ink==12&&g->hero.rice==2&&g->hero.pots==2);
        g->trial.phase=TRIAL_FIGHT;
        g->hero.hp=65;
        g->hero.body.pos=V3(0,0,0);
        Creature *target=game_spawn(g,IMP,V3(0,0,3),true,false,-1);
        Creature *neighbor=game_spawn(g,IMP,V3(1,0,4),true,false,-1);
        game_spawn(g,IMP,V3(2,0,4),true,false,-1);
        game_spawn(g,IMP,V3(3,0,5),true,false,-1);
        assert(target&&neighbor);target->rooting=1;target->status_time=3;
        if(slot==4){Creature *head=game_spawn(g,OPEN_PARENTHESIS,V3(0,0,5),true,false,-1);game_damage(g,head,10000);}
        School school=g->hero.spell_slot_school[slot];const char *code=g->hero.spell_slots[slot];
        TrialSpellInfo info={0};assert(trial_stock_info(g,school,code,&info));
        assert(trial_spell_target(g,info.target));
        assert(spell_compile(school,code,&program,&error));
        if(!spell_cast(g,&program,&error)){
            fprintf(stderr,"Live preset %u/%u: %s\n",preset,slot,error.message);return 1;
        }
        if(fabsf(g->hero.ink-(12-info.ink))>.001f){
            fprintf(stderr,"Live preset %u/%u: expected %d ink, actual %.1f\n",preset,slot,info.ink,12-g->hero.ink);return 1;
        }
        if(preset==1&&slot==1)assert(neighbor->hp<neighbor->max_hp);
        if(preset==2&&slot==2)assert(neighbor->hp<neighbor->max_hp&&neighbor->heat>0);
        if(preset==2&&slot==3){float hp=target->hp;game_damage(g,target,1);assert(target->hp<=hp-9);}
    }
    /* Exact source 30 Hz no-input oracle: rise -> chase on its own tick;
       then each imp advances .16m per frame, and the wave toast expires. */
    game_init(g,terrain,37,TANUKI,WAVES);
    trial_start(g,TRIAL_SIEGE,TRIAL_NORMAL,1);
    for(int n=0;n<102;n++){
        game_step(g,(MoveInput){0},1.f/30);
        if(n==95){assert(g->creature_count==3);assert(fabsf(g->creatures[0].body.pos.z-6)<.002f);}
    }
    assert(fabsf(g->time-3.4f)<.001f);
    assert(fabsf(g->creatures[0].body.pos.z-5.04f)<.025f&&fabsf(g->creatures[0].body.pos.x)<.025f);
    assert(fabsf(g->creatures[1].body.pos.x+4.7666f)<.025f&&fabsf(g->creatures[2].body.pos.x-4.3648f)<.025f);
    assert(fabsf(g->creatures[0].phase*.25f-.96f)<.025f);
    assert(fabsf(game_notice_alpha(g)-.0486f)<.005f);
    assert(!strcmp(g->notice,"WAVE 1: 3 challengers"));
    /* Knockback is independent of the previous commanded 4.8m/s motor. */
    g->creatures[0].body.velocity.x+=2.f;
    game_step(g,(MoveInput){0},1.f/30);
    assert(g->creatures[0].body.pos.x>.035f);
    assert(game_save(g,"build/trial-motor.bin")&&game_load(g,terrain,"build/trial-motor.bin"));
    assert(vlen(g->trial_motor[0])>4.7f&&g->notice_duration==1.2f);
    remove("build/trial-motor.bin");
    printf("Source imp pursuit: .96m/6 steps, preserved independent knockback and fading 1.2s wave notice.\n");
    game_init(g, terrain, 37, TANUKI, WAVES);
    assert(g->trial.kind == TRIAL_SIEGE && g->trial.phase == TRIAL_READY && !trial_can_act(g));
    tick(g, 2.3f);
    assert(g->trial.phase == TRIAL_FIGHT && g->creature_count == 3);
    assert(g->creatures[0].species == IMP && g->creatures[2].species == IMP);
    assert(trial_spawn_age(g,&g->creatures[0])>=0&&trial_spawn_age(g,&g->creatures[0])<.1f);
    Vec3 start=g->creatures[0].body.pos;tick(g,.55f);
    assert(trial_spawn_age(g,&g->creatures[0])<.9f&&g->creatures[0].attack==0&&xzdist(start,g->creatures[0].body.pos)<.02f);
    assert(game_save(g,"build/trial-birth.bin")&&game_load(g,terrain,"build/trial-birth.bin"));
    assert(trial_spawn_age(g,&g->creatures[0])>.5f);remove("build/trial-birth.bin");

    for (int i = 1; i <= 10; ++i) {
        assert(g->wave == i);
        if (i == 3)
            g->hero.pots = 0;
        if (i == 5)
            assert(g->creatures[0].species == RIVAL_GAMA);
        if (i == 10)
            assert(g->creatures[0].species == RIVAL_DARUMA);
        if(i==1){g->hero.ink=1;g->hero.hp=50;g->hero.mirror_until=100;g->hero.ward_until=100;}
        defeat_enemies(g);
        if(i==1)assert(g->hero.hp==80&&g->hero.ink>6&&g->hero.ink<6.1f&&g->hero.mirror_until<0&&g->hero.ward_until<0);
        if (i < 10) {
            assert(g->trial.phase == TRIAL_REST);
            if (i == 3)
                assert(g->hero.pots == 1);
            tick(g, 2.2f);
            assert(g->trial.phase == TRIAL_FIGHT);
        }
    }
    assert(g->trial.phase == TRIAL_WON && g->trial.cleared == 10 && g->trial.score >= 10000);
    Mesh mesh = {0};
    trial_mesh(&mesh, g);
    assert(mesh.count > 5000 && !mesh.failed);
    for (size_t i = 0; i < mesh.count; ++i)
        assert(isfinite(mesh.v[i].position.x) && isfinite(mesh.v[i].position.y) &&
               isfinite(mesh.v[i].position.z));
    mesh_free(&mesh);
    Mesh glow={0},shell={0},paint={0};
    trial_inlays(&glow,g,false);assert(glow.count==4*64*6);
    /* Source glow strength is not ordinary stone or emissive pigment. */
    assert(glow.v[0].surface[0]>90&&glow.v[0].color.r==1&&glow.v[0].color.g==.49f);
    mesh_clear(&glow);g->trial.phase=TRIAL_FIGHT;g->wave=1;g->duel_stats.fight_age=.4f;
    assert(trial_spawn_art(&glow,&shell,&paint,g,V3(1,0,0),V3(0,1,0),true,false)==3);
    assert(glow.count>2000&&shell.count&&paint.count);
    mesh_clear(&glow);mesh_clear(&shell);mesh_clear(&paint);g->duel_stats.fight_age=1.2f;
    assert(!trial_spawn_art(&glow,&shell,&paint,g,V3(1,0,0),V3(0,1,0),true,false)&&!glow.count&&!shell.count);
    mesh_free(&glow);mesh_free(&shell);mesh_free(&paint);
    g->trial.phase=TRIAL_WON;g->wave=10;
    TrialScorebook book = {0}, read = {0};
    TrialRecord record = trial_record_add(&book, g);
    assert(record.wins == 1 && record.best_wave == 10 && record.medal == 3);
    assert(trial_scorebook_save(&book, argv[1]) && trial_scorebook_load(&read, argv[1]));
    assert(read.data[TRIAL_SIEGE][TRIAL_NORMAL].best_score == record.best_score);
    assert(!trial_rival_unlocked(&read, TRIAL_DARUMA));

    trial_start(g, TRIAL_RUSH, TRIAL_FIERCE, 1);
    tick(g, 2.3f);
    assert(trial_enemy_damage(g) == 1.5f && trial_ink_regen(g) == .7f);
    assert(g->creatures[0].hp == 1.5f * beast_spec(IMP)->hp);
    g->trial.elapsed = 89.99f;
    tick(g, .05f);
    assert(g->trial.phase == TRIAL_TIMEOUT);

    /* The real Moon Dojo starts with a source-sized ink pool and five
       independently compiled pages. Verify target selection and paid costs. */
    trial_start(g,TRIAL_GAMA,TRIAL_NORMAL,0);
    assert(g->hero.max_ink==8&&g->hero.ink==8&&g->hero.rice==0&&g->hero.pots==0);
    for(int k=0;k<5;k++){
        assert(g->hero.spell_slots[k][0]);
        if(!spell_compile(MANDALA,g->hero.spell_slots[k],&program,&error)){
            fprintf(stderr,"Dojo page %d: %s\n",k,error.message);return 1;
        }
    }
    tick(g,1.32f);assert(g->creature_count==1&&g->trial.phase==TRIAL_READY);
    tick(g,1.12f);assert(g->trial.phase==TRIAL_FIGHT);
    g->hero.body.pos.z=0;g->creatures[0].body.pos.z=2;
    assert(spell_compile(MANDALA,g->hero.spell_slots[2],&program,&error));
    assert(spell_cast(g,&program,&error)&&g->hero.ink==5&&g->creatures[0].rooting>0);
    assert(spell_compile(MANDALA,g->hero.spell_slots[3],&program,&error));
    float before_hp=g->creatures[0].hp;
    assert(spell_cast(g,&program,&error)&&g->hero.ink==1&&g->creatures[0].hp<before_hp-15);
    assert(g->duel_stats.casts==2);
    assert(!spell_cast(g,&program,&error)&&g->hero.ink==1&&g->duel_stats.casts==2);
    g->hero.ink=8;
    assert(spell_compile(MANDALA,g->hero.spell_slots[4],&program,&error));
    assert(spell_cast(g,&program,&error)&&g->hero.ink==5&&g->hero.mirror_until>g->time);
    Hero saved=g->hero;memset(saved.spell_slots,0,sizeof saved.spell_slots);
    assert(spell_slot_put(&saved,2,LOOM,"seal",&error));
    trial_duel_book(g,&saved);
    assert(g->hero.spell_slots[0][0]==0&&g->hero.spell_slot_school[2]==LOOM&&!strcmp(g->hero.spell_slots[2],"seal"));
    float clock=g->time;defeat_enemies(g);clock=g->time;tick(g,1);
    assert(g->trial.phase==TRIAL_KO&&fabsf(g->time-clock-.35f)<.03f);
    tick(g,1.1f);assert(g->trial.phase==TRIAL_READY&&g->hero.ink==8&&g->hero.mirror_until<0);
    assert(g->duel_stats.casts==3);

    for (TrialKind k = TRIAL_GAMA; k < TRIAL_DARUMA; ++k) {
        trial_start(g, k, TRIAL_NORMAL, 0);
        assert(g->hero.hp == 60);
        tick(g, 2.45f);
        defeat_enemies(g);
        assert(g->trial.phase == TRIAL_KO && g->trial.round_wins == 1);
        tick(g, 2.05f);
        assert(g->trial.phase == TRIAL_READY);
        tick(g, 2.45f);
        g->hero.hp = 0;
        tick(g, .025f);
        assert(g->trial.phase == TRIAL_KO && g->trial.round_losses == 1);
        tick(g, 2.05f);
        assert(g->trial.phase == TRIAL_READY);
        tick(g, 2.45f);
        defeat_enemies(g);
        tick(g, 2.05f);
        assert(g->trial.phase == TRIAL_WON && g->trial.round_wins == 2);
        assert(trial_record_add(&book, g).wins == 1);
    }
    assert(trial_rival_unlocked(&book, TRIAL_DARUMA));
    /* Enemy core really commits a telegraphed strike. A dodge at contact
     * avoids it and a target left in the warning takes damage. */
    trial_start(g, TRIAL_GAMA, TRIAL_NORMAL, 0);
    tick(g, 2.5f);
    Creature *rival = &g->creatures[0];
    assert(rival->species == RIVAL_GAMA);
    g->hero.body.pos = V3(0, 0, -1);
    rival->body.pos = V3(0, 0, 1);
    rival->recover = 0;
    Vec3 desired;
    float speed;
    assert(beast_step(g, rival, .025f, &desired, &speed));
    assert(rival->attack_duration > 0 && rival->attack > 0);
    g->hero.dodge = .35f;
    rival->attack = .01f;
    assert(beast_step(g, rival, .025f, &desired, &speed));
    assert(g->hero.hp == 60);
    g->hero.dodge = 0;
    rival->attack_duration = .6f;
    rival->attack = .01f;
    rival->attack_kind = ATTACK_SWEEP;
    rival->tele_origin = rival->body.pos;
    assert(beast_step(g, rival, .025f, &desired, &speed));
    assert(g->hero.hp < 60 && rival->last_attack_hit);

    /* Original Kakko and Great Asterisk boss mechanics. */
    game_init(g, terrain, 37, TANUKI, STORY);
    g->creature_count = 0;
    Vec3 den = V3(64, 0, -60);
    Creature *body = game_spawn(g, KAKKO_BODY, den, false, false, -1);
    Creature *head = game_spawn(g, OPEN_PARENTHESIS, vadd(den, V3(8, 0, 0)), true, false, -1);
    assert(body && head);
    beast_anchor_head(head, body->body.pos);
    assert(head->boss_anchored);
    game_damage(g, head, head->hp);
    assert(head->hp == 0 && head->alive && head->gape == 9);
    g->hero.body.pos = head->body.pos;
    assert(beast_step(g, head, 9.1f, &desired, &speed));
    assert(head->hp == head->max_hp * .5f && head->gape == 0);
    game_damage(g, head, head->hp);
    /* At max rank, sealing cannot also refill ink through a rank promotion. */
    g->hero.rank=5;
    float ink = g->hero.ink;
    assert(spell_compile(MANDALA, "seal Closing { close nearest-gaping; }", &program, &error));
    assert(spell_cast(g, &program, &error));
    assert(!head->alive && body->alive && g->hero.ink <= ink - .9f);
    head = game_spawn(g, OPEN_PARENTHESIS, g->hero.body.pos, true, false, -1);
    assert(head);
    game_damage(g, head, head->hp);
    assert(spell_compile(LOOM, "seal", &program, &error));
    assert(spell_cast(g, &program, &error) && !head->alive);
    Creature *star = game_spawn(g, GREAT_ASTERISK, den, true, false, -1);
    star->timer = 0;
    assert(beast_step(g, star, .05f, &desired, &speed) && star->attack > 1);
    assert(beast_step(g, star, 1.5f, &desired, &speed));
    unsigned summoned = 0;
    for (int i = 0; i < g->creature_count; ++i)
        if (g->creatures[i].alive && g->creatures[i].owner_seed == star->seed) {
            assert(g->creatures[i].species == COMMA);
            ++summoned;
        }
    assert(summoned == 2);
    beast_model(&mesh, star, (ModelRoot){star->body.pos, 0, 1}, 1, 0);
    beast_model(&mesh, body, (ModelRoot){body->body.pos, 0, 1}, 1, 0);
    assert(mesh.count > 5000 && !mesh.failed);
    mesh_free(&mesh);
    game_damage(g, star, star->hp);
    assert(!star->alive);
    for (int i = 0; i < g->creature_count; ++i)
        assert(!g->creatures[i].alive || g->creatures[i].owner_seed != star->seed);
    free(terrain);
    free(g);
    puts("PASS: all 50 presets compile and 25 stock pages execute at exact displayed cost; ten waves, timer, difficulty, three-round duels and "
         "scorebook, Kakko seals and Asterisk brood.");
    return 0;
}
