#include "physics.h"
static void change_mass(Body *b,float mass){float next=fmaxf(.05f,mass);b->velocity=vmul(b->velocity,fmaxf(.05f,b->mass)/next);b->mass=next;}
static void body_expire_overrides(Body *b,float dt){
    if (b->gravity_time > 0) {
        b->gravity_time -= dt;
        if (b->gravity_time <= 0)
            b->gravity_scale = 1;
    }
    if (b->mass_time > 0) {
        b->mass_time -= dt;
        if (b->mass_time <= 0)
            change_mass(b,b->base_mass);
    }
    if (b->friction_time > 0) {
        b->friction_time -= dt;
        if (b->friction_time <= 0)
            b->friction = b->base_friction;
    }
}
void body_step_traction(Body *b, Vec3 f, HeightFn ground, const void *ctx, float dt, float traction) {
    dt = clampf(dt, 0, .05f);
    body_expire_overrides(b,dt);
    float inv = 1 / fmaxf(.05f, b->mass);
    b->velocity = vadd(b->velocity, vmul(f, inv * dt));
    b->velocity.y -= 9.81f * (b->gravity_scale > 0 ? b->gravity_scale : 1) * dt;
    float drag = expf(-b->friction * clampf(traction, .1f, 4) * dt);
    b->velocity.x *= drag;
    b->velocity.z *= drag;
    b->pos = vadd(b->pos, vmul(b->velocity, dt));
    float floor = ground(ctx, b->pos.x, b->pos.z);
    b->grounded = b->pos.y <= floor + .001f;
    if (b->grounded) {
        b->pos.y = floor;
        if (b->velocity.y < 0)
            b->velocity.y = 0;
    }
}
void body_step(Body *b, Vec3 f, HeightFn ground, const void *ctx, float dt) {
    body_step_traction(b, f, ground, ctx, dt, 1);
}
void body_drive_step(Body *b,BodyDrive *d,Vec3 target,float rate,float gravity,
                     float dt,float traction,bool jumped,float fall_cap,HeightFn ground,const void *context){
    dt=clampf(dt,0,.05f);if(dt<=0)return;
    body_expire_overrides(b,dt);
    Vec3 current=V3(b->velocity.x,0,b->velocity.z);
    float mass=fmaxf(.05f,b->mass);
    if(!d->ready||vlen(vsub(b->pos,d->last_position))>.003f||fabsf(d->mass-mass)>.001f){
        *d=(BodyDrive){.motor=current,.mass=mass,.ready=true};
    }else{
        /* Post-movement powers can add velocity without touching the motor.
           Keep their momentum independently instead of braking it as input. */
        d->drift=vadd(d->drift,vsub(current,d->last_velocity));
    }
    float friction=clampf(b->friction/9.f,.05f,4.f);
    float control=fmaxf(.01f,rate*clampf(traction,.1f,4)*friction/mass);
    float decay=expf(-3.8f*friction*clampf(traction,.1f,4)*dt/mass);
    float kdt=3.8f*friction*clampf(traction,.1f,4)*dt/mass;
    Vec3 drift=vmul(d->drift,kdt>1e-5f?(1-decay)/kdt:1);
    d->drift=vmul(d->drift,decay);
    d->motor=vlerp(d->motor,target,1-expf(-control*dt));
    Vec3 velocity=vadd(d->motor,drift);
    b->velocity.x=velocity.x;b->velocity.z=velocity.z;
    if(!jumped)b->velocity.y-=gravity*(b->gravity_scale>0?b->gravity_scale:1)*dt;
    if(fall_cap>0)b->velocity.y=fmaxf(-fall_cap,b->velocity.y);
    b->pos=vadd(b->pos,vmul(b->velocity,dt));
    float floor=ground(context,b->pos.x,b->pos.z);
    b->grounded=b->pos.y<=floor;
    if(b->grounded){b->pos.y=floor;b->velocity.y=0;}
    d->last_velocity=velocity;d->last_position=b->pos;
}
void body_drive_finish(Body *b,BodyDrive *d){
    /* A collision, rail mount or teleport cancels the unrealized motor
       and drift; the next frame seeds itself from the resolved body. */
    if(d->ready&&(vlen(vsub(b->pos,d->last_position))>.003f||
       xzdist(b->velocity,d->last_velocity)>.003f))d->ready=false;
}
bool body_overlap(Body *a, Body *b) {
    Vec3 d = vsub(a->pos, b->pos);
    d.y = 0;
    float k = vlen(d), r = a->radius + b->radius;
    if (k >= r)
        return false;
    if (k < .001f)
        d = V3(1, 0, 0);
    else
        d = vmul(d, 1 / k);
    float t = r - k;
    a->pos = vadd(a->pos, vmul(d, t * .5f));
    b->pos = vsub(b->pos, vmul(d, t * .5f));
    return true;
}
float body_contact(Body *a, Body *b, bool static_b, float restitution) {
    Vec3 d = vsub(a->pos, b->pos);
    d.y = 0;
    float squared = vdot(d, d), sum = a->radius + b->radius;
    if (squared >= sum * sum)
        return 0;
    float distance = sqrtf(squared);
    Vec3 relative = vsub(a->velocity, static_b ? V3(0, 0, 0) : b->velocity);
    if (distance > .0001f)
        d = vmul(d, 1 / distance);
    else {
        d = V3(-relative.x, 0, -relative.z);
        d = vlen(d) > .0001f ? vunit(d) : V3(1, 0, 0);
    }
    float ia = 1 / fmaxf(.05f, a->mass), ib = static_b ? 0 : 1 / fmaxf(.05f, b->mass);
    float push = (sum - distance) / (ia + ib);
    a->pos = vadd(a->pos, vmul(d, push * ia));
    if (!static_b)
        b->pos = vsub(b->pos, vmul(d, push * ib));
    float closing = -vdot(relative, d);
    if (closing <= 0)
        return 0;
    float impulse = (1 + clampf(restitution, 0, 1)) * closing / (ia + ib);
    a->velocity = vadd(a->velocity, vmul(d, impulse * ia));
    if (!static_b)
        b->velocity = vsub(b->velocity, vmul(d, impulse * ib));
    return closing;
}

float sweep_circle(Vec3 from, Vec3 to, float radius, Vec3 center) {
    Vec3 delta = vsub(to, from), offset = vsub(from, center);
    delta.y = offset.y = 0;
    float c = vdot(offset, offset) - radius * radius;
    if (c <= 0)
        return 0;
    float a = vdot(delta, delta), b = vdot(offset, delta), disc = b * b - a * c;
    if (a < 1e-8f || b >= 0 || disc < 0)
        return -1;
    float t = (-b - sqrtf(disc)) / a;
    return t <= 1 ? t : -1;
}

bool circle_box(Vec3 p, float r, Vec3 c, Vec3 h) {
    float dx = p.x - clampf(p.x, c.x - h.x, c.x + h.x),
          dz = p.z - clampf(p.z, c.z - h.z, c.z + h.z);
    return dx * dx + dz * dz < r * r;
}

void body_override(Body *b, int field, float value, float seconds) {
    switch (field) {
    case 0:
        b->gravity_scale = value;
        b->gravity_time = seconds;
        break;
    case 1:
        if (b->mass_time <= 0)
            b->base_mass = b->mass;
        change_mass(b,value);
        b->mass_time = seconds;
        break;
    case 2:
        if (b->friction_time <= 0)
            b->base_friction = b->friction;
        b->friction = value;
        b->friction_time = seconds;
        break;
    default:
        break;
    }
}

/* Source Matterweaving: gravity component down the actual slope, static
   friction at rest, weaker drag in air, momentum cap and material bounce.
   Character locomotion retains the separate body_step_traction solver. */
bool body_prop_step(Body *b,Vec3 force,HeightFn ground,const void *ctx,float dt,
                    float traction,PropPhysics spec){
    dt=clampf(dt,0,.05f);
    if(b->gravity_time>0&&(b->gravity_time-=dt)<=0)b->gravity_scale=1;
    if(b->mass_time>0&&(b->mass_time-=dt)<=0)change_mass(b,b->base_mass);
    if(b->friction_time>0&&(b->friction_time-=dt)<=0)b->friction=b->base_friction;
    float mass=fmaxf(.05f,b->mass),floor=ground(ctx,b->pos.x,b->pos.z);
    float gravity=fmaxf(0,spec.gravity)*(b->gravity_scale>0?b->gravity_scale:1);
    bool resting=b->pos.y<=floor+.02f&&b->velocity.y<.04f;
    float friction=fmaxf(.015f,b->friction)*clampf(traction,.1f,4);
    if(resting){
        float dx=ground(ctx,b->pos.x+.5f,b->pos.z)-ground(ctx,b->pos.x-.5f,b->pos.z);
        float dz=ground(ctx,b->pos.x,b->pos.z+.5f)-ground(ctx,b->pos.x,b->pos.z-.5f);
        if(hypotf(dx,dz)>.27f*friction)force=vadd(force,V3(-gravity*dx*mass,0,-gravity*dz*mass));
        if(hypotf(b->velocity.x,b->velocity.z)*mass<.08f&&fabsf(b->velocity.y)<.04f&&vlen(force)<.003f){
            b->velocity=V3(0,0,0);b->pos.y=floor;b->grounded=true;return false;
        }
    }
    b->velocity=vadd(b->velocity,vmul(force,dt/mass));
    b->velocity.y-=gravity*dt;
    float speed=hypotf(b->velocity.x,b->velocity.z);
    float cap=spec.momentum_cap/mass;
    if(cap>0&&speed>cap){float f=cap/speed;b->velocity.x*=f;b->velocity.z*=f;}
    float decay=expf(-(resting?2.15f*friction:.24f)*dt/mass);
    b->pos=vadd(b->pos,vmul(b->velocity,dt));
    b->velocity.x*=decay;b->velocity.z*=decay;
    floor=ground(ctx,b->pos.x,b->pos.z);
    b->grounded=b->pos.y<=floor+.001f;
    if(b->grounded){
        b->pos.y=floor;
        b->velocity.y=b->velocity.y<-1.2f?-b->velocity.y*clampf(spec.bounce,0,.8f):0;
        if(b->velocity.y>.04f)b->grounded=false;
    }
    return true;
}


bool leaf_circle_push(Vec3 *p,float radius,float x,float z,float obstacle_radius){
    float dx=p->x-x,dz=p->z-z,r=radius+obstacle_radius,d2=dx*dx+dz*dz;
    if(d2>=r*r)return false;
    if(d2>1e-10f){float scale=r/sqrtf(d2);p->x=x+dx*scale;p->z=z+dz*scale;}
    else{p->x=x+r;p->z=z;}
    return true;
}
Vec3 leaf_resolve_circles(Vec3 p,float radius,const float *packed,size_t count){
    for(size_t i=0;i<count;i++)leaf_circle_push(&p,radius,packed[3*i],packed[3*i+1],packed[3*i+2]);
    return p;
}
