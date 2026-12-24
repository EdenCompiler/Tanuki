#include "intro.h"
#include "hero_models.h"
#include "models.h"
#include "camera.h"
#include "../Leaf/geometry.h"
#include <stdlib.h>

static const float shot_end[] = {4.5f, 9.f, 15.f, 18.5f, 23.5f, 28.5f, INTRO_DURATION};
static IntroShot shot_at(float clock) {
    for (int i = 0; i < INTRO_HANDOFF; i++)
        if (clock < shot_end[i])
            return (IntroShot)i;
    return INTRO_HANDOFF;
}
float intro_advance(float clock, float dt, bool advance, bool skip) {
    if (skip)
        return INTRO_DURATION;
    clock = clampf(clock, 0, INTRO_DURATION);
    return advance ? shot_end[shot_at(clock)] : fminf(INTRO_DURATION, clock + fmaxf(0, dt));
}
static Vec3 ground(const Game *g, float x, float z, float y) {
    return V3(x, terrain_height(g->terrain, x, z) + y, z);
}
static float village_yaw(void) {
    return atan2f(town_defs[0].pos.x, town_defs[0].pos.z);
}
static Vec3 village(const Game *g, float x, float z, float y) {
    Vec3 p = vadd(town_defs[0].pos, rotate_y(V3(1.5f * x, 0, 1.5f * (z - 15)), village_yaw()));
    return ground(g, p.x, p.z, y);
}
static Vec3 end_point(const Game *g) {
    return ground(g, OPENING_X, OPENING_Z, 0);
}
static float end_yaw(void) {
    return OPENING_YAW;
}
static Vec3 poko_point(const Game *g, IntroShot shot, float u) {
    Vec3 end = end_point(g);
    float rem = shot == INTRO_HANDOFF ? 1 - smoothstep(.17f, .79f, u) : 1;
    return ground(g, end.x - 1.65f * rem, end.z + rem, 0);
}
static Vec3 cho_point(const Game *g, const IntroFrame *f) {
    Vec3 p = poko_point(g, f->shot, f->progress);
    float near = f->shot == INTRO_WAKE ? smoothstep(.8f, 3.2f, f->age) : 1;
    float a = .8f + f->age * .65f;
    Vec3 c = vadd(p, V3(-lerpf(3.8f, .85f, near) + .12f * sinf(a),
                        lerpf(2.5f, 1.05f, near) + .09f * cosf(f->age * 2.3f),
                        -lerpf(1.8f, .55f, near) + .12f * cosf(a)));
    if (f->shot == INTRO_HANDOFF)
        c = vlerp(c,
                  vadd(p, V3(1.3f * cosf(f->time * 1.25f), 2.3f + .25f * sinf(f->time * 2.1f),
                             1.3f * sinf(f->time * 1.25f))),
                  smoothstep(.65f, 1, f->progress));
    return c;
}
static const char *subtitle(IntroShot shot, float age) {
    switch (shot) {
    case INTRO_VALLEY:
        return age > 1.1f ? "Every spring, a single lantern lit the road between two villages."
                          : NULL;
    case INTRO_TRADE:
        return age < 2.4f ? "Petalbrook gave its light. Sunreed gave its grain."
                          : "Neither village walked the dark road alone.";
    case INTRO_THEFT:
        return age > 4.2f ? "Then something took the light." : NULL;
    case INTRO_COURT:
        return "The valley's words began to unravel.";
    case INTRO_WAKE:
        return age > 3.1f ? "Cho: Poko? Wake up." : NULL;
    case INTRO_CHO:
        return age < 2.7f ? "Cho: The lanterns have forgotten how to burn."
                          : "Cho: Bunbuku is waiting in the stone circle. Come on!";
    default:
        return NULL;
    }
}
void intro_frame(const Game *g, float clock, IntroFrame *f) {
    clock = clampf(clock, 0, INTRO_DURATION);
    IntroShot shot = shot_at(clock);
    float start = shot ? shot_end[shot - 1] : 0, end = shot_end[shot], age = clock - start,
          duration = end - start;
    float u = clampf(age / duration, 0, 1), ease = smoothstep(0, 1, u), light = .74f;
    *f = (IntroFrame){.shot = shot,
                      .time = clock,
                      .progress = u,
                      .age = age,
                      .light = light,
                      .haze = 1,
                      .fog = RGB(.59f, .58f, .67f),
                      .subtitle = subtitle(shot, age),
                      .location = shot == INTRO_VALLEY ? "MOONPETAL ORCHARD" : NULL};
    f->fade = fmaxf(1 - smoothstep(0, shot == INTRO_VALLEY ? .8f : .15f, age),
                    shot == INTRO_HANDOFF ? 0 : smoothstep(duration - .15f, duration, age));
    f->bars = shot == INTRO_HANDOFF ? 46 * (1 - smoothstep(.73f, 1, u)) : 46;
    f->title_alpha =
        shot == INTRO_HANDOFF ? smoothstep(0, .25f, u) * (1 - smoothstep(.64f, .94f, u)) : 0;
    switch (shot) {
    case INTRO_VALLEY:
        f->eye = village(g, lerpf(-28, -13, ease), lerpf(-18, -10, ease), lerpf(22, 13, ease));
        f->target = village(g, lerpf(4, 0, ease), 13, 2.5f);
        f->fov = .79f;
        break;
    case INTRO_TRADE:
        f->eye =
            village(g, lerpf(-1.5f, .7f, ease), lerpf(5.6f, 4.7f, ease), lerpf(2.4f, 1.8f, ease));
        f->target = village(g, 0, 0, 1.12f);
        f->fov = .65f;
        break;
    case INTRO_THEFT:
        f->eye =
            village(g, lerpf(3.1f, 2, ease), lerpf(5.1f, 4.6f, ease), lerpf(2.55f, 2.1f, ease));
        f->target = village(g, .35f, -.65f, 1.48f);
        f->fov = .76f;
        break;
    case INTRO_COURT:
        f->eye = ground(g, lerpf(-42, -24, ease), lerpf(25, 31, ease), lerpf(5, 4.1f, ease));
        f->target = ground(g, -30, 18, 1.1f);
        f->fov = .80f;
        break;
    case INTRO_WAKE:
    case INTRO_CHO: {
        bool wake = shot == INTRO_WAKE;
        Vec3 p = poko_point(g, shot, u);
        float angle = wake ? lerpf(2.12f, 2.42f, ease) : lerpf(2.42f, 2.60f, ease);
        float distance = wake ? lerpf(3.1f, 2.3f, ease) : lerpf(2.3f, 3.9f, ease);
        float y = wake ? lerpf(1.48f, 1.42f, ease) : lerpf(1.42f, 2, ease);
        f->eye = vadd(p, V3(distance * sinf(angle), y, distance * cosf(angle)));
        f->target = vadd(p, V3(0, .48f + (wake ? 0 : .38f * ease), 0));
        f->fov = .59f;
        break;
    }
    case INTRO_HANDOFF: {
        Vec3 p = poko_point(g, shot, u);
        float s = smoothstep(.08f, 1, u), last = smoothstep(.90f, 1, u);
        float yaw = lerpf(2.60f, end_yaw() + LEAF_PI, s), dist = lerpf(3.9f, 5.10f, s);
        float pitch = lerpf(.26f, .40f, s);
        Vec3 focus = vadd(p, V3(0, lerpf(.86f, .70f, s), 0));
        Hero fresh=g->hero;fresh.body.pos=end_point(g);fresh.body.velocity=V3(0,0,0);fresh.yaw=end_yaw();
        CameraRig rig;camera_opening(&rig,&fresh);
        /* Same orbit math as live gameplay, rather than a separate close
           lens which used to jump at the end of the cinematic. */
        Vec3 live_aim=rig.focus;
        Vec3 live_eye=vadd(live_aim,rotate_y(V3(0,11*sinf(rig.pitch),-11*cosf(rig.pitch)),rig.yaw));
        live_eye.y=fmaxf(live_eye.y,terrain_height(g->terrain,live_eye.x,live_eye.z)+1.f);
        f->eye = vlerp(vadd(focus, V3(dist * cosf(pitch) * sinf(yaw), dist * sinf(pitch),
                                      dist * cosf(pitch) * cosf(yaw))),live_eye,last);
        f->target=vlerp(focus,live_aim,last);
        f->fov=lerpf(.59f,.85f,s);
        break;
    }
    }
    f->eye.y = fmaxf(f->eye.y, terrain_height(g->terrain, f->eye.x, f->eye.z) + .25f);
    if (shot == INTRO_VALLEY || shot == INTRO_TRADE) {
        f->fog = RGB(.73f, .50f, .52f);
        f->light = .83f;
    } else if (shot == INTRO_THEFT) {
        float dark = smoothstep(0, .42f, u);
        f->fog = color_mix(RGB(.68f, .48f, .5f), RGB(.20f, .13f, .29f), dark);
        f->light = lerpf(.80f, .44f, dark);
        f->haze = 1 + .8f * dark;
    } else if (shot == INTRO_COURT) {
        f->fog = RGB(.30f, .24f, .40f);
        f->light = .50f;
        f->haze = 1.4f;
    } else if (shot == INTRO_HANDOFF) {
        f->fog = color_mix(f->fog, RGB(.77f, .84f, .77f), ease);
        f->light = lerpf(f->light, 1, ease);
    }
}

static void pedestal(Mesh *m, ModelRoot r) {
    model_bone(m, r, V3(0, .03f, 0), V3(0, .20f, 0), .48f, .37f, RGB(.68f, .63f, .52f));
    model_bone(m, r, V3(0, .16f, 0), V3(0, .88f, 0), .19f, .14f, RGB(.43f, .29f, .19f));
    model_bone(m, r, V3(0, .82f, 0), V3(0, 1.02f, 0), .32f, .46f, RGB(.67f, .39f, .32f));
    model_ellipsoid(m, r, V3(0, .58f, .18f), V3(.095f, .10f, .025f), 18, RGB(1, .79f, .42f));
}
static void lamp_mesh(Mesh *m, ModelRoot r, float clock, float lit) {
    Color gold = RGB(.92f, .61f, .23f), brown = RGB(.55f, .34f, .15f);
    Color paper = color_mix(RGB(.33f, .24f, .4f), RGB(1, .83f, .32f), lit);
    model_ellipsoid(m, r, V3(0, 0, 0), V3(.39f, .43f, .39f), 26, paper);
    for (int i = 0; i < 6; i++) {
        float a = i * LEAF_TAU / 6;
        Vec3 foot = V3(sinf(a) * .22f, -.35f, cosf(a) * .22f);
        Vec3 shoulder = V3(sinf(a) * .414f, .0f, cosf(a) * .414f);
        Vec3 cap = V3(sinf(a) * .18f, .39f, cosf(a) * .18f);
        model_bone(m, r, foot, shoulder, .021f, .021f, brown);
        model_bone(m, r, shoulder, cap, .021f, .021f, brown);
        Vec3 petal = vadd(foot, V3(sinf(a) * .05f, -.046f, cosf(a) * .05f));
        model_bone(m, r, V3(0, -.46f, 0), petal, .045f, .08f, RGB(.96f, .51f, .56f));
    }
    model_bone(m, r, V3(0, .33f, 0), V3(0, .49f, 0), .24f, .11f, gold);
    model_bone(m, r, V3(0, .49f, 0), V3(0, .60f, 0), .04f, .03f, gold);
    if (lit > .05f) {
        float pulse = .92f + .08f * sinf(clock * 8);
        mesh_ring(m, model_point(r, V3(0, -.35f, 0)), .43f * r.scale, .029f * r.scale, 32,
                  shade(paper, pulse));
    }
}
static float rise_at(float age) {
    return smoothstep(.25f, 2.1f, age) * (1 - smoothstep(4.8f, 5.9f, age));
}
static Vec3 lamp_position(const Game *g, const IntroFrame *f) {
    if (f->shot != INTRO_THEFT)
        return village(g, 0, 0, 1.43f);
    float take = smoothstep(2.35f, 3.85f, f->age), sink = smoothstep(4, 5.55f, f->age);
    return village(g, .78f * take, -.20f * take - 1.20f * sink, (1.43f + .38f * take) * (1 - sink));
}
static void ink_wraith(Mesh *m, ModelRoot r, float clock, float rise, float reach) {
    Color dark = RGB(.085f, .035f, .15f), violet = RGB(.25f, .075f, .38f);
    float sway = .16f * sinf(clock * 3.4f);
    Vec3 core = V3(sway, .12f + 1.3f * rise, -.14f * rise);
    Vec3 skull = V3(sway - .13f * rise, .18f + 2.3f * rise, .4f * rise);
    model_ellipsoid(m, r, V3(0, .015f, 0), V3(.10f + 1.22f * rise, .025f, .10f + 1.22f * rise), 24,
                    dark);
    mesh_ring(m, model_point(r, V3(0, .04f, 0)), .2f + 1.25f * rise, .037f, 40, violet);
    model_bone(m, r, V3(0, .12f, 0), core, .25f * rise, .29f * rise, dark);
    model_bone(m, r, core, skull, .29f * rise, .34f * rise, dark);
    model_ellipsoid(m, r, skull, vmul(V3(.49f, .28f, .34f), rise), 26, dark);
    for (int i = -1; i <= 1; i += 2) {
        model_bone(m, r, vadd(skull, vmul(V3(.30f * i, .11f, 0), rise)),
                   vadd(skull, vmul(V3(.47f * i, .55f, -.12f), rise)), .16f * rise, .007f * rise,
                   dark);
        model_ellipsoid(m, r, vadd(skull, vmul(V3(.19f * i, .06f, .30f), rise)),
                        vmul(V3(.12f, .043f, .023f), rise), 16, RGB(1, .44f, .83f));
        Vec3 s = V3(.25f * rise * i, .13f + 1.3f * rise, 0);
        Vec3 e = V3((.55f * rise + .21f * reach) * i, .15f + 1.1f * rise, .58f * reach);
        Vec3 h = V3((.34f * rise + .06f * reach) * i, .18f + 1.47f * rise, 1.65f * reach);
        model_bone(m, r, s, e, .13f * rise, .09f * rise, dark);
        model_bone(m, r, e, h, .09f * rise, .045f * rise, dark);
        for (int k = -1; k <= 1; k++)
            model_bone(m, r, h,
                       vadd(h, vmul(V3(k * .045f, .04f - (float)abs(k) * .025f, .14f), rise)),
                       .020f * rise, .004f * rise, dark);
    }
}
void intro_models(const Game *g, const IntroFrame *f, Mesh *m) {
    float time = f->time;
    IntroShot shot = f->shot;
    if (shot == INTRO_TRADE || shot == INTRO_THEFT) {
        bool steal = shot == INTRO_THEFT;
        float rise = steal ? rise_at(f->age) : 0;
        float reach =
            steal ? smoothstep(1.25f, 3.1f, f->age) * (1 - smoothstep(4.1f, 5.8f, f->age)) : 0;
        float lit = steal ? 1 - smoothstep(2.85f, 4.3f, f->age) : 1;
        float yaw = village_yaw(), walk = steal ? smoothstep(.6f, 2.7f, f->age) : 0;
        float stride = steal && f->age < 2.8f ? .8f : 0;
        pedestal(m, (ModelRoot){village(g, 0, 0, 0), yaw, 1});
        if (!steal || f->age < 5.45f)
            lamp_mesh(m, (ModelRoot){lamp_position(g, f), yaw + .14f * sinf(time), 1}, time, lit);
        if (rise > .015f)
            ink_wraith(m, (ModelRoot){village(g, .85f, -1.45f, 0), yaw, 1}, time, rise, reach);
        model_character(m, FOX,
                        (ModelRoot){village(g, -1.15f - 2.4f * walk, .1f, 0),
                                    yaw + lerpf(1.05f, -1.2f, walk), 1.16f},
                        time, stride, 0, false, true);
        model_character(m, HUMAN,
                        (ModelRoot){village(g, 1.15f + 2.4f * walk, .1f, 0),
                                    yaw + lerpf(-1.05f, 1.2f, walk), 1.33f},
                        time, stride, 0, false, true);
    } else if (shot == INTRO_COURT) {
        int n = 0;
        for (int i = 0; i < g->object_count; i++) {
            const WorldObject *o = &g->objects[i];
            if (o->kind != OBJECT_LANTERN || o->shrine != 1)
                continue;
            float light = 1 - smoothstep(.3f + .62f * n, .9f + .62f * n, f->age);
            ModelRoot r = {o->body.pos, .22f * n, 1};
            pedestal(m, r);
            r.origin.y += 1.34f;
            lamp_mesh(m, r, time, light);
            n++;
        }
    } else if (shot >= INTRO_WAKE) {
        Vec3 p = poko_point(g, shot, f->progress), c = cho_point(g, f);
        float walk = 0, yaw = 2.35f, roll = 0, cast = 0;
        if (shot == INTRO_WAKE) {
            float waking = smoothstep(1.65f, 4.7f, f->age);
            roll = .72f * (1 - waking);
            cast = .13f * waking;
        } else if (shot == INTRO_CHO)
            cast = .13f * (1 - smoothstep(3.3f, 4.6f, f->age));
        else {
            float u = f->progress;
            walk = .80f * smoothstep(.12f, .25f, u) * (1 - smoothstep(.67f, .82f, u));
            yaw = lerpf(lerpf(2.35f, 2.115f, smoothstep(.02f, .22f, u)), end_yaw(),
                        smoothstep(.72f, .98f, u));
        }
        ModelRoot actor = {p, yaw, 1};
        if (g->hero.species == SERPENT)
            model_serpent_hero_outfit(m, actor, time, walk, cast, 0, roll, false, g->hero.outfit);
        else
            model_poko_outfit(m, actor, time, walk, cast, 0, roll, false, g->hero.outfit);
        float cy = atan2f(p.x - c.x, p.z - c.z);
        float scale =
            shot == INTRO_HANDOFF ? lerpf(1.35f, 2.4f, smoothstep(.65f, 1, f->progress)) : 1.35f;
        model_cho(m, (ModelRoot){c, cy, scale}, time, shot == INTRO_CHO ? 1.4f : .2f);
    }
}
static void motes(Mesh *m, const IntroFrame *f, Vec3 origin, uint32_t seed, int count, float reach,
                  float size, Color colour, float speed) {
    Vec3 right = vunit(vcross(vsub(f->target, f->eye), V3(0, 1, 0)));
    for (int i = 0; i < count; i++) {
        float x = leaf_rng(&seed) * 2 - 1, y = leaf_rng(&seed), z = leaf_rng(&seed) * 2 - 1;
        float t = f->time * speed + y * 9.1f;
        Vec3 p = vadd(origin, V3((x + .085f * sinf(t)) * reach, y * reach * .32f,
                                 (z + .078f * cosf(t)) * reach));
        float w = size * (.7f + y * .4f), fade = .32f + .55f * sinf(t) * sinf(t);
        Vec3 h = vmul(right, w), v = V3(0, w, 0);
        Color c = colour;
        c.a *= fade;
        mesh_flat(m, vadd(p, h), vadd(p, v), vsub(p, h), c);
        mesh_flat(m, vadd(p, h), vsub(p, h), vsub(p, v), c);
    }
}
void intro_particles(const Game *g, const IntroFrame *f, Mesh *m) {
    bool spring = f->shot == INTRO_VALLEY || f->shot == INTRO_TRADE;
    motes(m, f, vadd(f->target, V3(0, .35f, 0)), 61, 45, 13, .048f,
          spring ? RGBA(1, .72f, .73f, .90f) : RGBA(.95f, .78f, .53f, .77f), .45f);
    if (f->shot == INTRO_THEFT) {
        float a = rise_at(f->age);
        if (a > .02f) {
            motes(m, f, village(g, 0, -1.5f, .40f), 31, 98, .2f + 2 * a, .09f,
                  RGBA(.66f, .2f, .9f, .82f), 1.8f);
            motes(m, f, lamp_position(g, f), 37, 34, .64f, .032f, RGBA(1, .72f, .22f, .9f), 1.8f);
        }
    } else if (f->shot == INTRO_COURT)
        motes(m, f, f->target, 42, 42, 7, .086f, RGBA(.6f, .2f, .9f, .7f), 1.2f);
    else if (f->shot >= INTRO_WAKE)
        motes(m, f, cho_point(g, f), 7, 18, .60f, .032f, RGBA(1, .85f, .43f, .86f), 1.85f);
}
void intro_finish(Game *g) {
    g->hero.body.pos = end_point(g);
    g->hero.body.velocity = V3(0, 0, 0);
    g->hero.body.grounded = true;
    g->hero.yaw = end_yaw();
    game_notice(g, "Find Bunbuku in the stone circle. WASD move / E talk.");
}
