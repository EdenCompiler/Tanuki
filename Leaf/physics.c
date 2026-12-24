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

/* Source sweep-disc-slide (leaf/geometry.lisp), in single precision.
   Contact ordering and the 1 mm retreat are part of the gameplay contract. */
DiscContact leaf_disc_contact(Vec3 from,Vec3 delta,float radius,const float *packed,size_t count,DiscContact best){
    float a=delta.x*delta.x+delta.z*delta.z;
    if(a<1e-10f)return best;
    for(size_t i=0;i<count;i++){
        float x=packed[i*3],z=packed[i*3+1],r=radius+packed[i*3+2];
        if(x<fminf(from.x,from.x+delta.x)-r||x>fmaxf(from.x,from.x+delta.x)+r||
           z<fminf(from.z,from.z+delta.z)-r||z>fmaxf(from.z,from.z+delta.z)+r)continue;
        float ox=from.x-x,oz=from.z-z,qb=ox*delta.x+oz*delta.z,qc=ox*ox+oz*oz-r*r;
        float disc=qb*qb-a*qc;
        if(qb<0&&disc>=0){
            float u=fmaxf(0,(-qb-sqrtf(disc))/a);
            if(u<best.time)best=(DiscContact){u,x,z,true};
        }
    }
    return best;
}
void leaf_disc_slide_contact(Vec3 *p,Vec3 *d,DiscContact c){
    if(!c.hit){*p=vadd(*p,*d);*d=V3(0,0,0);return;}
    float a=d->x*d->x+d->z*d->z,u=fmaxf(0,c.time-.001f/sqrtf(a));
    float nx=p->x+c.time*d->x-c.x,nz=p->z+c.time*d->z-c.z;
    float len=fmaxf(.0001f,sqrtf(nx*nx+nz*nz)),kx=nx/len,kz=nz/len;
    p->x+=u*d->x;p->z+=u*d->z;d->x*=1-c.time;d->z*=1-c.time;
    float inward=fminf(0,d->x*kx+d->z*kz);d->x-=inward*kx;d->z-=inward*kz;
}
DiscSweep leaf_sweep_disc_slide(Vec3 from,Vec3 delta,float radius,const float *packed,size_t count){
    delta.y=0;
    Vec3 p=leaf_resolve_circles(from,radius,packed,count);
    bool hit=p.x!=from.x||p.z!=from.z;
    for(int pass=0;pass<3;pass++){
        if(delta.x*delta.x+delta.z*delta.z<1e-10f)break;
        DiscContact c=leaf_disc_contact(p,delta,radius,packed,count,(DiscContact){.time=1});
        leaf_disc_slide_contact(&p,&delta,c);hit|=c.hit;if(!c.hit)break;
    }
    return (DiscSweep){p,hit};
}
Vec3 leaf_clamp_world_circle(Vec3 p,float radius){
    float d=sqrtf(p.x*p.x+p.z*p.z);if(d>radius){p.x*=radius/d;p.z*=radius/d;}return p;
}
void body_source_override(Body *b,int field,float value,float seconds,bool conserve_horizontal){
    Vec3 velocity=b->velocity;body_override(b,field,value,seconds);
    b->velocity.y=velocity.y;
    if(!conserve_horizontal){b->velocity.x=velocity.x;b->velocity.z=velocity.z;}
}
void body_source_expire(Body *b,float dt,bool conserve_horizontal){
    Vec3 velocity=b->velocity;body_expire_overrides(b,dt);b->velocity.y=velocity.y;
    if(!conserve_horizontal){b->velocity.x=velocity.x;b->velocity.z=velocity.z;}
}
Vec3 body_source_momentum_step(Vec3 *p,float m,float f,float dt){
    m=fmaxf(.05f,m);float kdt=3.8f*f/m*dt,decay=expf(-kdt);
    float avg=kdt>1e-5f?(1-decay)/kdt:1;
    Vec3 v=V3(p->x*avg/m,0,p->z*avg/m);
    p->x*=decay;p->z*=decay;p->y=0;
    if(p->x*p->x+p->z*p->z<=.0121f)*p=V3(0,0,0);
    return v;
}
void body_source_push(Body *b,Vec3 impulse,float cap){
    float m=fmaxf(.05f,b->mass),px=b->velocity.x*m+impulse.x,pz=b->velocity.z*m+impulse.z;
    float scale=fmaxf(1,sqrtf(px*px+pz*pz)/cap);
    b->velocity.x=px/scale/m;b->velocity.z=pz/scale/m;
}
/* Source body-sweep: every segment is at most a quarter pace. Preserve
   ground-relative height while searching horizontally. */
static DiscSweep prop_sweep(Body *b,Vec3 delta,HeightFn ground,BodySweepFn sweep,const void *ctx,float wade,float limit){
    Vec3 p=b->pos;float y=fmaxf(0,p.y-ground(ctx,p.x,p.z));bool blocked=false;
    int n=(int)fmaxf(1,ceilf(hypotf(delta.x,delta.z)/.25f));
    Vec3 step=vmul(delta,1.f/n);step.y=0;
    for(int i=0;i<n;i++){
        DiscSweep motion=sweep?sweep(ctx,p,step,b->radius):(DiscSweep){vadd(p,step),false};
        Vec3 q=leaf_clamp_world_circle(motion.pos,limit);float h=ground(ctx,q.x,q.z);
        if(h<wade||h-ground(ctx,p.x,p.z)>y+.24f){blocked=true;break;}
        Vec3 diff=vsub(q,vadd(p,step));diff.y=0;
        blocked=motion.hit||vdot(diff,diff)>.0025f;p=q;
        if(blocked)break;
    }
    p.y=b->pos.y;
    return (DiscSweep){p,blocked};
}
bool body_source_prop_step(Body *b,HeightFn ground,BodySweepFn sweep,const void *ctx,float dt,SourcePropSpec spec){
    body_source_expire(b,dt,true);
    Vec3 p=b->pos;float floor=ground(ctx,p.x,p.z),y=fmaxf(0,p.y-floor),vy=b->velocity.y,m=fmaxf(.05f,b->mass);
    float px=b->velocity.x*m,pz=b->velocity.z*m,friction=b->friction*spec.traction;
    float gravity=-spec.gravity*(b->gravity_scale>0?b->gravity_scale:1);
    if(y<.02f){
        float gx=ground(ctx,p.x+.5f,p.z)-ground(ctx,p.x-.5f,p.z),gz=ground(ctx,p.x,p.z+.5f)-ground(ctx,p.x,p.z-.5f);
        if(sqrtf(gx*gx+gz*gz)>.27f*friction){px+=gravity*gx*m*dt;pz+=gravity*gz*m*dt;}
    }
    if(px*px+pz*pz<.0064f&&fabsf(vy)<.04f&&y<.012f){
        b->velocity=V3(0,0,0);b->pos.y=floor;b->grounded=true;return false;
    }
    float decay=expf(-(y>.05f?.24f:2.15f*friction)*dt);
    DiscSweep move=prop_sweep(b,V3(dt*(px/m),0,dt*(pz/m)),ground,sweep,ctx,spec.wade_limit,spec.world_radius);
    float next_ground=ground(ctx,move.pos.x,move.pos.z);
    vy+=gravity*dt;float abs_y=floor+y+vy*dt;
    b->grounded=abs_y<=next_ground;
    b->pos=V3(move.pos.x,fmaxf(abs_y,next_ground),move.pos.z);
    b->velocity=V3(px*decay*(move.hit?-.20f:1)/m,b->grounded?(vy<-1.2f?-vy*spec.bounce:0):vy,pz*decay*(move.hit?-.20f:1)/m);
    return true;
}
float body_source_pair(Body *a,Body *b,HeightFn ground,BodySweepFn sweep,const void *ctx,float cap_a,float cap_b){
    Vec3 pa=a->pos,pb=b->pos;float r=a->radius+b->radius,dx=pb.x-pa.x,dz=pb.z-pa.z,d=sqrtf(dx*dx+dz*dz);
    if(d>=r||fabsf(pa.y-pb.y)>=.7f)return 0;
    float ux=d>.001f?dx/d:1,uz=d>.001f?dz/d:0,ia=1/fmaxf(.05f,a->mass),ib=1/fmaxf(.05f,b->mass);
    float penetration=.015f+r-d,relative=ux*(b->velocity.x-a->velocity.x)+uz*(b->velocity.z-a->velocity.z);
    float j=relative<0?-1.25f*relative/(ia+ib):0;
    float ya=pa.y-ground(ctx,pa.x,pa.z),yb=pb.y-ground(ctx,pb.x,pb.z);
    DiscSweep sa=prop_sweep(a,V3(-ux*penetration*ia/(ia+ib),0,-uz*penetration*ia/(ia+ib)),ground,sweep,ctx,-1.2f,1782);
    DiscSweep sb=prop_sweep(b,V3(ux*penetration*ib/(ia+ib),0,uz*penetration*ib/(ia+ib)),ground,sweep,ctx,-1.2f,1782);
    a->pos=V3(sa.pos.x,ground(ctx,sa.pos.x,sa.pos.z)+ya,sa.pos.z);
    b->pos=V3(sb.pos.x,ground(ctx,sb.pos.x,sb.pos.z)+yb,sb.pos.z);
    if(j>.001f){body_source_push(a,V3(-ux*j,0,-uz*j),cap_a);body_source_push(b,V3(ux*j,0,uz*j),cap_b);}
    return j;
}

Vec3 body_source_player_velocity(Vec3 velocity,Vec3 old_drift,Vec3 target,float rate,float mass,float friction,bool grounded,Vec3 drift,float dt){
    Vec3 motor=V3(velocity.x-old_drift.x,0,velocity.z-old_drift.z);
    float control=rate*(grounded?friction:1)/fmaxf(.05f,mass);
    return vadd(vlerp(motor,target,1-expf(-control*dt)),drift);
}
void body_source_player_vertical(Body *b,float before_y,float floor,float gravity,bool jumping,bool sailing,float dt){
    float vy=jumping?b->velocity.y:b->velocity.y-gravity*dt;
    if(sailing)vy=fmaxf(vy,-1.7f);
    float y=before_y+vy*dt;b->grounded=y<=floor;b->pos.y=fmaxf(y,floor);
    b->velocity.y=b->grounded?0:vy;
}

/* Original physics-foe-effects and physics-body-step. The AI command is a
   motor velocity, independent of exp-decaying external momentum. */
SourceFoeMotion body_source_foe_motion(Vec3 from,Vec3 old_drive,Vec3 target,Vec3 *momentum,
    float mass,float friction,float dt,float radius,bool active,HeightFn ground,BodyResolveFn resolve,BodyCragFn crag,const void *ctx){
    Vec3 drive=target,drift=V3(0,0,0);
    if(active){drive=vlerp(old_drive,target,1-expf(-14*friction/mass*dt));drift=body_source_momentum_step(momentum,mass,friction,dt);}
    Vec3 delta=vmul(vadd(drive,drift),dt),p=from;
    int steps=active?(int)fmaxf(1,ceilf(hypotf(delta.x,delta.z)/.30f)):1;
    Vec3 part=vmul(delta,1.f/steps);bool blocked=false;
    for(int k=0;k<steps;k++){
        Vec3 wanted=vadd(p,part),q=resolve?resolve(ctx,wanted,radius):leaf_clamp_world_circle(wanted,1782);
        float old=ground(ctx,p.x,p.z),h=ground(ctx,q.x,q.z);
        if((h<-1.2f&&h<=old)||(crag&&crag(ctx,q.x,q.z)&&h-old>.24f)){blocked=true;continue;}
        Vec3 diff=vsub(q,wanted);diff.y=0;if(vdot(diff,diff)>.0025f)blocked=true;p=q;
    }
    p.y=ground(ctx,p.x,p.z);
    Vec3 velocity=dt>0?vmul(vsub(p,from),1/dt):V3(0,0,0);velocity.y=0;
    if(blocked){drive=V3(0,0,0);*momentum=V3(0,0,0);}
    return (SourceFoeMotion){p,drive,velocity,blocked};
}
