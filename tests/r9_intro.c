#include "../Tanuki/intro.h"
#include "../Tanuki/camera.h"
#include "../Tanuki/landmarks.h"
#include "../Tanuki/hero_models.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
    Game *g = calloc(1, sizeof *g);
    Game *before = calloc(1, sizeof *before);
    Terrain *t = malloc(sizeof *t);
    assert(g && t && before);
    game_init(g, t, 12345, TANUKI, STORY);
    landmarks_init(g);
    *before = *g;
    Mesh actors = {0}, particles = {0};
    assert(hero_models_init());
    float clock = 0;
    for (int i = 0; i <= INTRO_HANDOFF; i++) {
        IntroFrame f;
        intro_frame(g, clock + .70f, &f);
        assert((int)f.shot == i);
        assert(isfinite(f.eye.y) && isfinite(f.target.y) && f.fov > .5f);
        assert(xzdist(f.eye, f.target) > 1);
        assert(f.eye.y >= terrain_height(t, f.eye.x, f.eye.z) + .24f);
        mesh_clear(&actors);
        mesh_clear(&particles);
        intro_models(g, &f, &actors);
        intro_particles(g, &f, &particles);
        assert(actors.count > 0 || i == INTRO_VALLEY);
        assert(particles.count >= 45 * 6 && !particles.failed);
        clock = intro_advance(clock, 0, true, false);
    }
    assert(clock == INTRO_DURATION && intro_advance(7, 0, false, true) == INTRO_DURATION);
    assert(memcmp(g, before, sizeof *g) == 0);
    IntroFrame ending;
    intro_frame(g, INTRO_DURATION, &ending);
    intro_finish(g);
    assert(g->time == before->time);
    assert(g->hero.body.pos.x == 0 && g->hero.body.pos.z == 8);
    assert(g->hero.body.grounded);
    CameraRig rig;camera_opening(&rig,&g->hero);
    TanukiCamera live=camera_orbit(&rig,g,0);
    assert(vlen(vsub(live.target,ending.target))<.01f);
    assert(vlen(vsub(live.eye,ending.eye))<.26f && fabsf(live.fov-ending.fov)<.01f);
    mesh_free(&actors);
    mesh_free(&particles);
    hero_models_destroy();
    free(g);
    free(t);
    free(before);
    puts("R9 cinematic seven-shot seek, render meshes and gameplay handoff passed.");
    return 0;
}
