#include "../Tanuki/camera.h"
#include "../Tanuki/resources.h"
#include "../Tanuki/encounters.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr,"camera line %d: %s\n",__LINE__,#c); exit(1); } } while(0)
int main(void) {
    Game *g=calloc(1,sizeof *g);
    Terrain *t=calloc(1,sizeof *t);
    CHECK(g&&t);
    game_init(g,t,12345678,TANUKI,STORY);
    CHECK(xzdist(g->hero.body.pos,V3(OPENING_X,0,OPENING_Z))<.001f);
    CHECK(fabsf(g->hero.yaw-OPENING_YAW)<.001f);
    CameraRig opening;camera_opening(&opening,&g->hero);
    TanukiCamera original=camera_orbit(&opening,g,0);
    CHECK(fabsf(original.target.y-2.5f)<.001f && original.eye.x<0 && original.eye.z>OPENING_Z);
    /* Render-space right equals the actual keyboard body direction. */
    Vec3 at=g->hero.body.pos,ray=V3(sinf(g->hero.yaw),0,cosf(g->hero.yaw));
    Vec3 right=vunit(vcross(ray,V3(0,1,0)));
    for(int n=0;n<12;n++)game_step(g,(MoveInput){.strafe=1},1.f/60);
    CHECK(vdot(vsub(g->hero.body.pos,at),right)>.1f);
    g->hero.body.velocity=V3(0,0,0);
    Vec3 home=V3(0,terrain_height(t,0,-3),-3);
    g->hero.body.pos=home;
    g->hero.yaw=0;
    CameraRig rig;
    camera_reset(&rig,&g->hero);
    CHECK(fabsf(rig.pitch-.38f)<.001f);
    TanukiCamera a=camera_orbit(&rig,g,0);
    CHECK(a.eye.z<a.target.z-9&&fabsf(a.fov-.85f)<.001f);
    Vec3 old=rig.focus;
    g->hero.body.pos.x+=.7f;
    g->hero.body.velocity=V3(11.5f,0,0);
    camera_step(&rig,g,.016f,false,false,false);
    CHECK(rig.focus.x>old.x&&rig.focus.x<g->hero.body.pos.x);
    CHECK(rig.body_yaw>.1f&&g->hero.yaw==0);
    for(int i=0;i<55;++i) camera_step(&rig,g,1.f/60,false,false,false);
    CHECK(rig.focus.x>g->hero.body.pos.x+1.95f); /* velocity lead caps at two paces */
    CHECK(camera_orbit(&rig,g,0).fov>.90f);
    camera_step(&rig,g,1.f/60,true,true,true);
    camera_step(&rig,g,.04f,true,false,true);
    CHECK(camera_orbit(&rig,g,0).target.y<rig.focus.y-.13f);
    for(int i=0;i<130;++i) camera_step(&rig,g,1.f/60,true,false,true);
    CHECK(rig.close>.99f&&rig.focus.y>home.y+2.25f);
    CHECK(fabsf(camera_look(&rig,0,.22f,.90f,.02f)-11)<.001f);
    g->hero.yaw=.22f;
    camera_step(&rig,g,.02f,false,false,true);
    CHECK(fabsf(rig.yaw-.22f)<.001f&&rig.pitch==1.1f);
    g->hero.body.pos.x+=99;
    g->hero.body.velocity=V3(0,0,0);
    camera_step(&rig,g,1.f/60,false,false,false);
    CHECK(fabsf(rig.focus.x-g->hero.body.pos.x)<.12f);

    Vec3 p=V3(0,terrain_height(t,0,0),0), q=V3(0,terrain_height(t,0,3),3);
    TanukiCamera talk=camera_social(g,p,q,1);
    CHECK(fabsf(talk.eye.x)>2.0f&&talk.fov==.92f);
    CHECK(fabsf(talk.target.z-1.62f)<.005f&&talk.target.y<talk.eye.y);
    /* Buildings use their exact rotated footprints instead of AABB corner samples. */
    int b=0;
    while(b<g->building_count&&!g->buildings[b].built) ++b;
    CHECK(b<g->building_count);
    Building *hall=&g->buildings[b];
    float z=hall->length*.5f;
    Vec3 from=vadd(hall->pos,rotate_y(V3(0,1.3f,z+1),hall->yaw));
    Vec3 to=vadd(hall->pos,rotate_y(V3(0,1.3f,-z-1),hall->yaw));
    TanukiCamera hidden={to,from,.85f};
    camera_clear_boom(g,&hidden);
    CHECK(xzdist(hidden.eye,from)<1.25f);
    SceneryOccluders scenery={.boxes={{{-1,1,-6},{1,5,-4}}},.count=1};
    TanukiCamera roof={V3(0,3,-10),V3(0,2,0),.85f};
    camera_clear_scenery(&scenery,&roof);
    CHECK(roof.eye.z>-4.f && roof.eye.z<-3.f);
    TanukiCamera clear={V3(0,3,10),V3(0,2,0),.85f};
    camera_clear_scenery(&scenery,&clear);CHECK(clear.eye.z==10);
    /* The managed grove is outside the ordinary scenery cache. Its trunk
       must be accounted for even on the first frame after a teleport. */
    ResourcePatch *grove=&g->resources[0];
    g->hero.body.pos=vadd(grove->pos,V3(0,0,-3.2f));
    g->hero.body.pos.y=terrain_height(t,g->hero.body.pos.x,g->hero.body.pos.z);g->hero.yaw=0;
    camera_reset(&rig,&g->hero);rig.step_dt=1.f/60;
    SceneryOccluders dynamic={0};
    resources_camera_occluders(g,g->hero.body.pos,&dynamic);
    CHECK(dynamic.count>=8&&dynamic.boxes[0].has_base);
    TanukiCamera desired=camera_orbit(&rig,g,0),avoided=desired;
    float before=camera_subject_visibility(g,NULL,&dynamic,desired.eye);
    camera_clear_exploration(&rig,g,NULL,&dynamic,&avoided);
    CHECK(rig.visible_fraction>=before&&rig.visible_fraction>.99f);
    CHECK(vlen(vsub(avoided.eye,desired.eye))>.2f);
    float contracted=rig.obstruction_distance;
    grove->stock=0;dynamic.count=0;resources_camera_occluders(g,g->hero.body.pos,&dynamic);
    CHECK(dynamic.count==0);
    avoided=desired;camera_clear_exploration(&rig,g,NULL,&dynamic,&avoided);
    CHECK(rig.obstruction_distance>=fminf(contracted,vlen(vsub(desired.eye,desired.target)))-.01f);
    for(int k=0;k<80;k++){avoided=desired;camera_clear_exploration(&rig,g,NULL,&dynamic,&avoided);}
    CHECK(vlen(vsub(avoided.eye,desired.eye))<.1f);
    printf("Camera: original orbit, input/landing/social parity; managed grove visibility %.1f -> %.1f, safe return.\n",before,rig.visible_fraction);
    /* Source trial and duel initial pitches differ from roaming camera. */
    trial_start(g,TRIAL_SIEGE,TRIAL_NORMAL,1);
    camera_reset_game(&rig,g);
    CHECK(fabsf(rig.pitch-.40f)<.001f);
    TanukiCamera arena=camera_orbit(&rig,g,0);arena.eye=trial_camera(arena.eye);
    CHECK(fabsf(hypotf(arena.eye.x,arena.eye.z)-14.45f)<.001f);
    CHECK(fabsf(arena.fov-.85f)<.001f);
    trial_start(g,TRIAL_GAMA,TRIAL_NORMAL,1);camera_reset_game(&rig,g);
    CHECK(fabsf(rig.pitch-.42f)<.001f);
    free(g); free(t);
}
