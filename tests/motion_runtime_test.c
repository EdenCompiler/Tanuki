#include "../Leaf/motion.h"
#include "../Tanuki/poses.h"
#include "../Tanuki/encounters.h"
#include "../Tanuki/deeds.h"
#include "../Tanuki/combat.h"
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
static bool near(float a,float b){return fabsf(a-b)<.001f;}
static void check_ik(Vec3 hip,Vec3 goal,Vec3 pole,bool clamped){
    LeafTwoBone x=leaf_solve_two_bone(hip,goal,pole,.2f,.12f);
    assert(near(vlen(vsub(x.knee,hip)),.2f));assert(near(vlen(vsub(x.ankle,x.knee)),.12f));
    assert(x.clamped==clamped);
}
static float flat(const void *unused,float x,float z){(void)unused;(void)x;(void)z;return 0;}
static void source_locomotion(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,37,TANUKI,WAVES);trial_start(g,TRIAL_SIEGE,TRIAL_NORMAL,1);
    for(int i=0;i<69;i++)game_step(g,(MoveInput){0},1.f/30);
    for(int i=0;i<g->creature_count;i++){g->creatures[i].rooting=1;g->creatures[i].status_time=1000;}
    float apex=0;
    for(int i=0;i<125;i++){
        MoveInput in={0};
        if(i<15)in.forward=1;
        else if(i>=25&&i<37){in.forward=1;in.sprint=true;}
        else if(i==47){in.forward=-1;in.dodge=true;}
        else if(i==75)in.jump=true;
        else if(i>=77&&i<88)in.forward=1;
        game_step(g,in,1.f/30);Body b=g->hero.body;float y=b.pos.y-terrain_height(t,b.pos.x,b.pos.z);
        apex=fmaxf(y,apex);
        if(i==14)assert(near(b.pos.z,-2.7640f)&&near(b.velocity.z,6.9997f));
        if(i==24)assert(near(b.pos.z,-2.5948f)&&near(b.velocity.z,.0014f));
        if(i==36)assert(near(b.pos.z,1.5718f)&&near(b.velocity.z,11.4940f));
        if(i==47)assert(g->combat.rolling&&near(b.pos.z,1.5264f)&&near(b.velocity.z,-9.6954f));
        if(i==62)assert(near(b.pos.z,-3.5809f)&&near(b.velocity.z,-2.2096f));
        if(i==75)assert(near(y,.2833f)&&near(b.velocity.y,8.5f)&&!b.grounded);
        if(i==84)assert(near(y,1.5333f)&&near(b.pos.z,-2.5182f));
        if(i==100)assert(b.grounded&&near(b.pos.z,-1.1705f));
    }
    assert(near(apex,1.5444f)||fabsf(apex-1.54f)<.05f);
    assert(game_save(g,"build/player-drive.bin")&&game_load(g,t,"build/player-drive.bin")&&g->hero_drive.ready);
    remove("build/player-drive.bin");
    free(g);free(t);
    /* External impulse is integrated separately from the input target.
       Idle braking 26 must not swallow a genuine two metre/s push. */
    Body b={.mass=1,.friction=9,.gravity_scale=1,.grounded=true};BodyDrive d={0};
    body_drive_step(&b,&d,V3(0,0,0),26,26,1.f/30,1,false,0,flat,NULL);
    b.velocity.x+=2;
    body_drive_step(&b,&d,V3(0,0,0),26,26,1.f/30,1,false,0,flat,NULL);
    assert(b.velocity.x>1.8f&&b.pos.x>.06f&&d.motor.x==0);
    body_drive_step(&b,&d,V3(0,0,0),26,26,1.f/30,1,false,0,flat,NULL);
    assert(b.velocity.x>1.6f&&b.pos.x>.11f&&d.motor.x==0);
    body_override(&b,0,.5f,.10f);b.velocity.y=8.5f;
    body_drive_step(&b,&d,V3(0,0,0),26,26,1.f/30,1,true,0,flat,NULL);
    float initial=b.velocity.y;
    body_drive_step(&b,&d,V3(0,0,0),7,26,1.f/30,1,false,0,flat,NULL);
    assert(near(initial-b.velocity.y,13.f/30)&&b.gravity_time>0);
    printf("Source 125-frame player oracle: walk, brake, run, roll, jump, independent drift and gravity override passed.\n");
}
/* Same inputs and time step as the original Lisp player's move-player. */
static void source_actions(void){
    Game *g=calloc(1,sizeof *g);Terrain *t=calloc(1,sizeof *t);assert(g&&t);
    game_init(g,t,37,TANUKI,WAVES);trial_start(g,TRIAL_SIEGE,TRIAL_NORMAL,1);
    for(int i=0;i<69;i++)game_step(g,(MoveInput){0},1.f/30);
    for(int j=0;j<g->creature_count;j++){
        g->creatures[j].body.pos=V3(10,0,10);
        g->creatures[j].rooting=1;g->creatures[j].status_time=1000;
    }
    unsigned strikes=0,drums=0;
    for(int i=0;i<125;i++){
        MoveInput in={0};
        if(i==0||i==17||i==26){in.attack=true;in.forward=1;}
        if(i==2){in.dodge=true;in.forward=-1;}
        if(i==35)in.drum=true;
        if(i==70)in.jump=true;
        if(i>=72&&i<83)in.forward=1;
        game_step(g,in,1.f/30);
        float z=g->hero.body.pos.z;
        if(i==0)assert(g->combat.slashing&&g->hero.combo==1&&near(z,-5.8554f));
        if(i==2)assert(g->hero_wish==WISH_DODGE&&g->combat.slashing);
        if(i==5)assert(g->combat.strikes==1);
        if(i==6)assert(g->combat.rolling&&near(z,-5.2638f));
        if(i==17)assert(g->hero_wish==WISH_CLAW&&g->combat.rolling);
        if(i==22)assert(g->combat.slashing&&g->hero.combo==1&&near(z,-.0226f));
        if(i==28)assert(g->combat.slashing&&g->hero.combo==2&&near(z,.4008f));
        if(i==35)assert(g->hero_wish==WISH_DRUM);
        if(i==39)assert(drum_busy(g)&&near(z,.7229f));
        if(i==56)assert(g->deeds.drum_strike>0);
        if(i==57)assert(g->deeds.drum_strike==0);
        if(i==70)assert(!g->hero.body.grounded&&near(g->hero.body.velocity.y,8.5f));
        strikes=g->combat.strikes;
        if(drum_busy(g)&&g->deeds.drum_strike==0)drums++;
    }
    assert(strikes==3&&drums>0);
    /* Presses during frozen simulation wait without aging. */
    g->combat.hitstop=.04f;float now=g->time;
    game_step(g,(MoveInput){.dodge=true,.attack=true},.02f);
    assert(g->time==now&&g->hero_wish==WISH_DODGE);
    game_step(g,(MoveInput){0},.02f);game_step(g,(MoveInput){0},.02f);
    assert(g->combat.rolling&&g->hero_wish==WISH_NONE);
    free(t);free(g);
    puts("125-frame source action oracle: claw, buffered dodge, roll recovery, combo reset, buffered drum and jump passed.");
}
int main(void){
    source_locomotion();
    source_actions();
    const LeafMotionKey scalars[]={LEAF_SCALAR_KEY(.5f,0),LEAF_SCALAR_KEY(1.5f,10),LEAF_SCALAR_KEY(2.5f,0)};
    LeafMotionTrack t={scalars,3,LEAF_SCALAR,true,false};
    assert(leaf_track_valid(&t));assert(near(leaf_track_sample(&t,1).scalar,5));assert(near(leaf_track_sample(&t,-1).scalar,5));
    t.smooth=true;assert(near(leaf_track_sample(&t,.75f).scalar,1.5625f));
    t.loop=false;assert(near(leaf_track_sample(&t,100).scalar,0));
    const LeafMotionKey bad[]={LEAF_SCALAR_KEY(1,0),LEAF_SCALAR_KEY(1,1)};
    assert(!leaf_track_valid(&(LeafMotionTrack){bad,2,LEAF_SCALAR,false,false}));
    const LeafMotionKey rotations[]={LEAF_ROTATION_KEY(0,0,0,0,1),LEAF_ROTATION_KEY(1,0,1,0,0)};
    LeafMotionTrack r={rotations,2,LEAF_ROTATION,false,false};
    Quat q=leaf_track_sample(&r,.25f).rotation;
    assert(near(q.y,sinf(LEAF_PI/8)));assert(near(q.w,cosf(LEAF_PI/8)));
    Skeleton sk={0};Transform rest={V3(0,0,0),V3(1,1,1),{0,0,0,1}};
    assert(skeleton_add(&sk,"root",-1,rest));rest.translation=V3(0,1,0);assert(skeleton_add(&sk,"child",0,rest));
    const LeafMotionKey positions[]={LEAF_VECTOR_KEY(0,0,0,0),LEAF_VECTOR_KEY(1,2,0,0)};
    const LeafRigChannel channels[]={{0,LEAF_TRANSLATE,{positions,2,LEAF_VECTOR,false,false}},{1,LEAF_ROTATE,r}};
    LeafRigClip clip={channels,2};assert(leaf_rig_clip_valid(&sk,&clip));
    Pose p;leaf_rig_sample(&sk,&clip,.5f,&p);assert(near(p.world[1].m[12],1));assert(near(p.world[1].m[13],1));
    float mask[LEAF_MAX_BONES]={1,0};leaf_rig_crossfade(&sk,NULL,0,&clip,1,.5f,mask,&p);
    assert(near(p.world[1].m[12],1));assert(near(p.local[1].rotation.w,1));
    check_ik(V3(0,0,0),V3(0,-.25f,0),V3(0,-.1f,0),false);
    check_ik(V3(0,0,0),V3(0,-2,0),V3(0,-1,0),true);
    check_ik(V3(1,1,1),V3(1,1,1),V3(1,1,1),true);
    assert(leaf_contact_phase(-.8f,.6f).stance);assert(!leaf_contact_phase(.8f,.6f).stance);
    Vec3 target=leaf_stride_target(.3f,.6f,.2f,.1f,1);assert(near(target.y,0));assert(near(target.z,0));
    target=leaf_stride_target(.8f,.6f,.2f,.1f,1);assert(near(target.y,.1f));assert(near(target.z,0));
    PokoPose base=PokoPose_rest(),right=poko_action(base,POSE_CLAW,.38f,1),left=poko_action(base,POSE_CLAW,.38f,2);
    assert(near(right.hip_fr,1.55f));assert(near(left.hip_fl,1.55f));assert(near(right.twist,-left.twist));assert(near(right.lunge,.28f));
    PokoPose spin=poko_action(base,POSE_CLAW,1,3);assert(near(spin.twist,LEAF_TAU));
    PokoPose roll=poko_action(base,POSE_ROLL,.5f,0);assert(near(roll.spin,LEAF_PI));assert(near(roll.curl,1));assert(near(roll.squash,.78f));
    PokoPose roar=poko_action(base,POSE_DRUM,.66f,0);assert(near(roar.belly,1.2f));assert(near(roar.hand_tap_l,1));assert(near(roar.glow,1.05f));
    PokoPose cast=poko_pose((PokoPoseInput){.cast=1});assert(near(cast.pitch,-.78f)&&near(cast.hand_contact,1));
    PokoPose glide=poko_pose((PokoPoseInput){.glide=1});assert(near(glide.leaf_size,3.3f));
    PokoPose greet=poko_pose((PokoPoseInput){.talking=true,.talk_age=.4f});assert(near(greet.pitch,-.52f));
    PokoPose sit=poko_pose((PokoPoseInput){.rest=1});assert(near(sit.tail_curl,.9f));
    for(int a=0;a<=POSE_HURT;a++)for(int n=0;n<=100;n++){
        PokoPose pose=poko_pose((PokoPoseInput){.time=2,.stride=3,.speed=1.4f,.action=(PokoAction)a,.progress=n/100.f,.combo=3});
#define FINITE(NAME,DEFAULT) assert(isfinite(pose.NAME));
        POKO_CHANNELS(FINITE)
#undef FINITE
    }
    puts("Leaf motion tracks, spherical interpolation, sparse skeletal clips, crossfade, exact IK, original 41-channel pose layers and action curves passed.");
}
