#include "../Leaf/precision.h"
#include "../Leaf/surface.h"
#include "railway.h"
#include "community.h"
#include "kinetics.h"
#include "../Leaf/architecture.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
const Landmark rail_stations[3] = {{"Sunreed Station", {320, 0, 166}, ""},
                                   {"Whitepine Station", {-80, 0, 397}, ""},
                                   {"Goldgrain Station", {-535, 0, 326}, ""}};
static const int towns[3] = {1, 2, 4};
static const Vec3 way0[] = {{320, 0, 166}, {280, 0, 166}, {210, 0, 202}, {140, 0, 268},
                            {55, 0, 343},  {-32, 0, 397}, {-80, 0, 397}};
static const Vec3 way1[] = {{-80, 0, 397},  {-128, 0, 397}, {-230, 0, 386},
                            {-337, 0, 352}, {-465, 0, 326}, {-535, 0, 326}};
enum { RAIL_FARE=5 };
static const float max_grade=.12f;
static float grade(const Terrain *t, float x, float z) {
    return fmaxf(WATER_LEVEL + 1.25f, terrain_height(t, x, z) + .24f);
}
/* The lower envelope is raised, never clipped into the ground. A two-pass
   slope constraint creates physically continuous grades across valleys. */
static void grade_path(ArcPath *p){
    for(int i=1;i<p->count;i++){
        float step=xzdist(p->points[i],p->points[i-1])*max_grade;
        p->points[i].y=fmaxf(p->points[i].y,p->points[i-1].y-step);
    }
    for(int i=p->count-2;i>=0;i--){
        float step=xzdist(p->points[i],p->points[i+1])*max_grade;
        p->points[i].y=fmaxf(p->points[i].y,p->points[i+1].y-step);
    }
    p->length=0;p->distances[0]=0;
    for(int i=1;i<p->count;i++){
        p->length+=vlen(vsub(p->points[i],p->points[i-1]));p->distances[i]=p->length;
    }
}
/* Keep source float expression association: the exact half-period is a
   discontinuity in train direction, so even a small length error matters. */
static Vec3 source_plan_point(const Vec3 *p,int n,float t){
    float q=clampf(t,0,1)*(n-1);int i=(int)fminf(n-2,floorf(q));float u=q-i,u2=u*u,u3=u2*u;
    Vec3 a=p[i?i-1:i],b=p[i],c=p[i+1],d=p[i+2<n?i+2:i+1];
    Vec3 ac=vsub(c,a);
    Vec3 term2=vadd(vadd(vsub(vmul(a,2),vmul(b,5)),vmul(c,4)),vmul(d,-1));
    Vec3 term3=vadd(vsub(vadd(vmul(a,-1),vmul(b,3)),vmul(c,3)),d);
    return vmul(vadd(vadd(vadd(vmul(b,2),vmul(ac,u)),vmul(term2,u2)),vmul(term3,u3)),.5f);
}
void railway_generate(Railway *r, const Terrain *t) {
    if (r->ready && r->seed == t->seed && r->grid_cells==t->reference_cells)return;
    memset(r,0,sizeof *r);r->seed=t->seed;r->grid_cells=t->reference_cells;
    for(int k=0;k<2;k++){
        RailRoute *rr=&r->routes[k];rr->a=k;rr->b=k+1;
        rr->source=t->reference_grid;
        const Vec3 *way=k?way1:way0;int n=k?6:7;
        if(rr->source){
            for(int i=0;i<=90;i++)rr->plan[i]=source_plan_point(way,n,i/90.f);
            ArcPath *path=&rr->rail;path->length=0;path->count=1025;
            for(int i=0;i<path->count;i++){
                Vec3 *p=&path->points[i];*p=source_plan_point(way,n,i/1024.f);p->y=fmaxf(WATER_LEVEL+1.25f,terrain_visual_height(t,p->x,p->z)+.24f);
                if(i)path->length+=vlen(vsub(*p,path->points[i-1]));
                path->distances[i]=path->length;
            }
            continue;
        }
        path_sample(&rr->rail,way,n,1024);
        for(int i=0;i<rr->rail.count;i++){
            Vec3 *p=&rr->rail.points[i];p->y=grade(t,p->x,p->z);
        }
        grade_path(&rr->rail);
    }
    if(t->reference_grid){r->ready=true;return;}
    ArcPath *a=&r->routes[0].rail,*b=&r->routes[1].rail;
    float joint=fmaxf(a->points[a->count-1].y,b->points[0].y);
    a->points[a->count-1].y=b->points[0].y=joint;grade_path(a);grade_path(b);
    r->ready=true;
}
float railway_station_height(const Railway *r,int station){
    if(!r||!r->ready||station<0||station>2)return 0;
    const ArcPath *p=&r->routes[station==2?1:0].rail;
    return p->points[station==0?0:p->count-1].y;
}
RailTrainPose railway_train_pose(const RailRoute *r,float clock,float offset){
    const ArcPath *p=&r->rail;float margin=fminf(9.4f,p->length*.2f);
    float travel=r->source?p->length/22.f:fmaxf(.1f,(p->length-2*margin)/22),half=travel+7;
    float cycle=fmodf(clock,2*half);if(cycle<0)cycle+=2*half;
    bool reverse=cycle>=half;float local=reverse?cycle-half:cycle;
    float f=clampf((local-7)/travel,0,1),d=margin+(p->length-2*margin)*(reverse?1-f:f);
    int sign=reverse?-1:1;float car=clampf(d-sign*offset,0,p->length);
    if(r->source){float u=lerpf(9.4f/p->length,1.f-9.4f/p->length,reverse?1.f-f:f);d=u*p->length;car=clampf(u-sign*offset/p->length,0,1)*p->length;}
    Vec3 axis,pos=path_at(p,car,&axis);pos.y+=.24f;
    if(r->source)axis=vsub(path_at(p,car+.002f*p->length,NULL),path_at(p,car-.002f*p->length,NULL));
    float yaw=r->source?atan2f(axis.x,axis.z)+(reverse?LEAF_PI:0):atan2f(sign*axis.x,sign*axis.z);
    return (RailTrainPose){pos,yaw,d,
        local<7?7-local:0,sign,local<7};
}
bool railway_available(const Game *g, int k) {
    if (k < 0 || k > 1)
        return false;
    if(g->terrain->reference_grid)return g->mode==STORY||g->mode==SANDBOX;
    return !g->towns[towns[k]].destroyed && !g->towns[towns[k + 1]].destroyed && !g->border_war[towns[k]][towns[k+1]] &&
           (g->mode == SANDBOX ||
            (g->towns[towns[k]].road_level >= 2 && g->towns[towns[k + 1]].road_level >= 2));
}
/* Conservative swept railway corridor for scenery placement. Use the
   same sampled spline that renders the actual rails and train. */
bool railway_clearance(const Railway *r,const Game *g,float x,float z,float radius){
    if(!r||!r->ready||!g||radius<0)return false;
    if(g->terrain->reference_grid){
        if(x< -550||x>335||z<150||z>415)return false;
        for(int i=0;i<3;i++)if(fabsf(x-rail_stations[i].pos.x)<8+radius&&fabsf(z-rail_stations[i].pos.z-3.25f)<4+radius)return true;
        for(int k=0;k<2;k++)for(int j=1;j<=90;j++){
            Vec3 a=r->routes[k].plan[j-1],b=r->routes[k].plan[j];
            if(x<fminf(a.x,b.x)-radius||x>fmaxf(a.x,b.x)+radius||z<fminf(a.z,b.z)-radius||z>fmaxf(a.z,b.z)+radius)continue;
            float dx=b.x-a.x,dz=b.z-a.z,u=clampf(((x-a.x)*dx+(z-a.z)*dz)/fmaxf(.001f,dx*dx+dz*dz),0,1);
            float px=x-a.x-u*dx,pz=z-a.z-u*dz;if(px*px+pz*pz<radius*radius)return true;
        }
        return false;
    }
    float reach=1.35f+radius,reach2=reach*reach;
    for(int k=0;k<2;k++)if(railway_available(g,k)){
        const ArcPath *p=&r->routes[k].rail;
        for(int j=1;j<p->count;j++){
            Vec3 a=p->points[j-1],b=p->points[j];
            if(x<fminf(a.x,b.x)-reach||x>fmaxf(a.x,b.x)+reach||z<fminf(a.z,b.z)-reach||z>fmaxf(a.z,b.z)+reach)continue;
            float dx=b.x-a.x,dz=b.z-a.z,den=dx*dx+dz*dz;
            float t=clampf(((x-a.x)*dx+(z-a.z)*dz)/fmaxf(den,.0001f),0,1);
            float px=x-a.x-t*dx,pz=z-a.z-t*dz;if(px*px+pz*pz<=reach2)return true;
        }
    }
    return false;
}
int railway_near_station(const Game *g, float reach) {
    bool source=g->terrain->reference_grid;
    if(source){
        if((g->mode!=STORY&&g->mode!=SANDBOX)||(g->ring_started&~g->ring_cleared)||(g->pilgrimage.started&&!g->pilgrimage.accomplished))return -1;
        reach=5;
    }
    for (int i = 0; i < 3; i++)
        if (xzdist(g->hero.body.pos, vadd(rail_stations[i].pos,V3(0,0,source?3.25f:0))) < reach &&
            (railway_available(g, i) || railway_available(g, i - 1)))
            return i;
    return -1;
}
const char *railway_ticket_block(const Game *g,int from,int to){
    if(from<0||from>2||to<0||to>2||from==to)return "Current station";
    if(g->terrain->reference_grid){
        if(g->mode!=STORY&&g->mode!=SANDBOX)return "Rail travel unavailable";
        const Town *x=&g->towns[towns[from]],*y=&g->towns[towns[to]];
        if(g->mode!=SANDBOX&&(x->trust<0||y->trust<0||community_source_suspicion(g,towns[from])>=25||community_source_suspicion(g,towns[to])>=25))return "Station refuses passage";
        if(y->destroyed||y->population<=0)return "Destination is closed";
        if(g->mode!=SANDBOX&&g->hero.coins<RAIL_FARE)return "Not enough mon";
        return NULL;
    }
    int a=from<to?from:to,b=from>to?from:to;
    for(int i=a;i<b;i++)if(!railway_available(g,i))return "Connection unavailable";
    if(g->mode!=SANDBOX){
        const Town *x=&g->towns[towns[from]],*y=&g->towns[towns[to]];
        if(x->trust<0||y->trust<0||community_source_suspicion(g,towns[from])>=25||community_source_suspicion(g,towns[to])>=25)return "Station refuses passage";
        if(g->hero.coins<RAIL_FARE)return "Not enough mon";
    }
    return NULL;
}
static Railway collision_rail;
static float platform_top(const Railway *r,int station){return railway_station_height(r,station)+.40f;}
static float ramp_end(const Railway *r,const Game *g,int station){
    Vec3 p=rail_stations[station].pos;float ground=terrain_height(g->terrain,p.x,p.z+11);
    return 5.1f+fmaxf(6,2.5f*fabsf(platform_top(r,station)-ground));
}
bool railway_surface(const Railway *r,const Game *g,Vec3 p,float *height){
    if(!r||!r->ready||!height||p.x< -560||p.x>350||p.z<150||p.z>455)return false;
    float best=-1e9f;
    for(int i=0;i<3;i++)if(railway_available(g,i)||railway_available(g,i-1)){
        Vec3 q=rail_stations[i].pos;float x=p.x-q.x,z=p.z-q.z,top=platform_top(r,i);
        if(fabsf(x)<=7&&z>=1.1f&&z<=5.1f)best=fmaxf(best,top);
        if(fabsf(x)<=1.35f&&z>=5.1f){
            float end=ramp_end(r,g,i);
            if(z<=end){
                float floor=terrain_height(g->terrain,q.x,q.z+end);
                best=fmaxf(best,top+(floor-top)*((z-5.1f)/(end-5.1f)));
            }
        }
    }
    for(int k=0;k<2;k++)if(railway_available(g,k)){
        const ArcPath *path=&r->routes[k].rail;
        for(int i=1;i<path->count;i++){
            Vec3 a=path->points[i-1],b=path->points[i];
            if(p.x<fminf(a.x,b.x)-1.25f||p.x>fmaxf(a.x,b.x)+1.25f||
               p.z<fminf(a.z,b.z)-1.25f||p.z>fmaxf(a.z,b.z)+1.25f)continue;
            Vec3 d=vsub(b,a);float u=clampf(((p.x-a.x)*d.x+(p.z-a.z)*d.z)/fmaxf(.0001f,d.x*d.x+d.z*d.z),0,1);
            Vec3 q=vlerp(a,b,u);
            if(xzdist(p,q)<=1.25f)best=fmaxf(best,q.y+.095f);
        }
    }
    if(best< -1e8f)return false;
    *height=best;return true;
}
bool railway_resolve(Game *g,Body *body,Vec3 before){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return false;
    if(g->terrain->reference_grid)return false; /* Source rails are scenery, terrain remains authoritative. */
    if(body->pos.x< -560||body->pos.x>350||body->pos.z<150||body->pos.z>455)return false;
    railway_generate(&collision_rail,g->terrain);
    float floor,previous;
    if(!railway_surface(&collision_rail,g,body->pos,&floor))return false;
    if(floor<terrain_height(g->terrain,body->pos.x,body->pos.z)-.05f)return false;
    bool held=railway_surface(&collision_rail,g,before,&previous)&&fabsf(before.y-previous)<.4f;
    bool reached=before.y>=floor-.48f&&body->pos.y<=floor+.10f;
    if(body->velocity.y<=.1f&&(reached||(held&&body->pos.y<=floor+.20f))){
        body->pos.y=floor;body->velocity.y=0;body->grounded=true;return true;
    }
    return false;
}
bool railway_ride(Game *g,int from,int to){
    const char *blocked=railway_ticket_block(g,from,to);
    if(blocked){game_notice(g,blocked);return false;}
    if(g->mode!=SANDBOX)g->hero.coins-=RAIL_FARE;
    if(g->terrain->reference_grid){
        Vec3 p=rail_stations[to].pos;p.z+=5.35f;p.y=terrain_height(g->terrain,p.x,p.z);
        Body *b=&g->hero.body;b->pos=p;b->velocity=V3(0,0,0);b->grounded=true;
        b->mass=1;b->friction=9;b->gravity_scale=1;b->gravity_time=b->mass_time=b->friction_time=0;
        b->base_mass=b->base_friction=0;
        g->hero_drive=(BodyDrive){0};source_hero_clear_physics(g);g->hero.dodge=g->hero.attack_cd=g->hero.combo_until=0;g->hero.combo=0;
        g->time+=from==1||to==1?24.f:48.f;
        char notice[96];snprintf(notice,sizeof notice,"Rail arrival: %s.",town_defs[towns[to]].name);game_notice_for(g,notice,4);return true;
    }
    railway_generate(&collision_rail,g->terrain);
    Vec3 p=rail_stations[to].pos;p.z+=4;
    p.y=platform_top(&collision_rail,to);
    g->hero.body.pos=p;g->hero.body.velocity=V3(0,0,0);g->hero.body.grounded=true;
    g->time+=24*abs(to-from);game_notice(g,rail_stations[to].name);
    return true;
}
static void rail_beam(Mesh *m, Vec3 a, Vec3 b, float width, float height, Color c) {
    Vec3 axis = vunit(vsub(b, a)), side = vunit(vcross(V3(0, 1, 0), axis));
    Vec3 up = vunit(vcross(axis, side));
    Vec3 v[8];
    for (int i = 0; i < 8; i++)
        v[i] = vadd(i & 4 ? b : a,
                    vadd(vmul(side, i & 1 ? width : -width), vmul(up, i & 2 ? height : -height)));
    static const int faces[6][4] = {{0, 4, 6, 2}, {1, 3, 7, 5}, {0, 1, 5, 4},
                                    {2, 6, 7, 3}, {0, 2, 3, 1}, {4, 5, 7, 6}};
    for (int i = 0; i < 6; i++) {
        const int *q = faces[i];
        mesh_flat(m, v[q[0]], v[q[1]], v[q[2]], c);
        mesh_flat(m, v[q[0]], v[q[2]], v[q[3]], c);
    }
}
void railway_render_track(const Railway *r, const Game *g, Mesh *m, Vec3 focus, float range) {
    for (int k = 0; k < 2; k++) {
        if (!railway_available(g, k))
            continue;
        const ArcPath *p = &r->routes[k].rail;
        bool source=r->routes[k].source;
        int segments=source?(int)ceilf(p->length/1.55f):(int)ceilf(p->length/1.65f);
        float step=source?p->length/segments:1.65f;
        for (int i=0;i<segments;i++) {
            float d=i*step;
            Vec3 axis, a = path_at(p, d, &axis);
            if (xzdist(a, focus) > range)
                continue;
            Vec3 b = path_at(p,d+step,NULL), mid=vlerp(a,b,.5f);if(source)axis=vunit(vsub(b,a));Vec3 side=vunit(V3(axis.z,0,-axis.x));
            rail_beam(m, vadd(a,V3(0,source?-.095f:-.14f,0)),vadd(b,V3(0,source?-.095f:-.14f,0)),source?1.35f:1.25f,source?.115f:.10f,
                      RGB(.40f, .38f, .34f));
            mesh_box(m,source?mid:vadd(a,V3(0,.02f,0)),V3(source?1.16f:1.13f,.075f,source?.24f:.23f), atan2f(axis.x,axis.z),
                     RGB(.43f, .27f, .16f));
            for (int j = -1; j <= 1; j += 2) {
                Vec3 o = vadd(vmul(side, j * .79f), V3(0, source?.15f:.13f, 0));
                rail_beam(m, vadd(a, o), vadd(b, o), .055f, .078f, RGB(.48f, .53f, .54f));
            }
            Vec3 pillar=source?mid:a;
            float ground=terrain_height(g->terrain,pillar.x,pillar.z),height=pillar.y-ground;
            if(source){if(height>.6f&&i%5==0)mesh_box(m,V3(pillar.x,ground+.5f*height,pillar.z),V3(.80f,.5f*height,.65f),0,RGB(.47f,.44f,.40f));continue;}
            if(height>.65f&&i%5==0){
                Vec3 base=V3(a.x,ground+height*.5f,a.z);float yaw=atan2f(axis.x,axis.z);
                mesh_beveled_box(m,base,V3(.74f,height*.5f,.64f),.08f,yaw,RGB(.47f,.44f,.40f));
                mesh_box(m,vadd(a,V3(0,-.35f,0)),V3(1.18f,.20f,.72f),yaw,RGB(.54f,.49f,.42f));
                if(height>2)for(int j=-1;j<=1;j+=2)
                    rail_beam(m,vadd(base,vmul(side,j*.55f)),vadd(vadd(a,vmul(side,j*1.12f)),V3(0,-.48f,0)),.09f,.10f,RGB(.31f,.29f,.27f));
            }
        }
    }
    for (int i = 0; i < 3; i++) {
        if (!railway_available(g, i) && !railway_available(g, i - 1))
            continue;
        Vec3 p = rail_stations[i].pos;
        if (xzdist(p, focus) > range)
            continue;
        if(g->terrain->reference_grid){
            p.z+=3.25f;p.y=terrain_height(g->terrain,p.x,p.z);
            Color stone=RGB(.52f,.49f,.43f),iron=RGB(.27f,.30f,.32f),red=RGB(.56f,.31f,.23f);
            mesh_box(m,vadd(p,V3(0,.15f,0)),V3(6.4f,.15f,1.4f),0,stone);
            mesh_box(m,vadd(p,V3(0,.31f,-1.25f)),V3(6.25f,.025f,.07f),0,RGB(.91f,.71f,.29f));
            mesh_box(m,vadd(p,V3(0,1.16f,.52f)),V3(2.40f,.83f,.72f),0,red);
            mesh_profile_roof(m,(ModelRoot){vadd(p,V3(0,1.98f,.52f)),0,1},1.87f,5.1f,.65f,ROOF_GABLE,iron);
            mesh_box(m,vadd(p,V3(0,1.2f,-.22f)),V3(.76f,.45f,.05f),0,RGB(.78f,.83f,.70f));
            mesh_box(m,vadd(p,V3(0,.73f,-.31f)),V3(.89f,.07f,.17f),0,iron);
            for(int j=0;j<4;j++){float x=j*3.1f-4.65f;mesh_tube(m,vadd(p,V3(x,.3f,-1.08f)),vadd(p,V3(x,2.38f,-1.08f)),.075f,.075f,10,iron);}
            mesh_box(m,vadd(p,V3(0,2.38f,-.75f)),V3(6.1f,.07f,1.03f),0,iron);
            mesh_tube(m,vadd(p,V3(5.9f,.30f,.40f)),vadd(p,V3(5.9f,2.50f,.40f)),.075f,.075f,10,iron);
            mesh_ellipsoid(m,vadd(p,V3(5.9f,2.43f,.40f)),V3(.13f,.16f,.13f),0,12,8,RGB(.40f,.90f,.49f));
            continue;
        }
        p.y=railway_station_height(r,i);
        Color stone=RGB(.54f,.50f,.43f),iron=RGB(.26f,.33f,.36f);
        mesh_box(m,vadd(p,V3(0,.15f,3.1f)),V3(7,.25f,2),0,stone);
        mesh_box(m,vadd(p,V3(0,.42f,1.22f)),V3(6.85f,.02f,.065f),0,RGB(.91f,.71f,.29f));
        float end=ramp_end(r,g,i),ground=terrain_height(g->terrain,p.x,p.z+end);
        Vec3 a=vadd(p,V3(0,.40f,5.1f)),b=V3(p.x,ground,p.z+end);
        rail_beam(m,vsub(a,V3(0,.10f,0)),vsub(b,V3(0,.10f,0)),1.35f,.10f,stone);
        for(int j=-1;j<=1;j+=2){
            Vec3 x=vadd(a,V3(j*1.37f,.72f,0)),y=vadd(b,V3(j*1.37f,.72f,0));
            rail_beam(m,x,y,.045f,.045f,iron);
            for(int k=0;k<4;k++){Vec3 q=vlerp(x,y,k/3.f);mesh_tube(m,vsub(q,V3(0,.72f,0)),q,.045f,.045f,8,iron);}
        }
        for(int j=0;j<4;j++){
            float x=-5.25f+j*3.5f;Vec3 base=vadd(p,V3(x,.40f,2.0f));
            mesh_tube(m,base,vadd(base,V3(0,2.45f,0)),.075f,.075f,10,iron);
        }
        mesh_profile_roof(m,(ModelRoot){vadd(p,V3(0,2.85f,3.05f)),LEAF_PI*.5f,1},2.2f,6.5f,.7f,ROOF_BARREL,iron);
        /* Open shelter with a small masonry ticket kiosk, glass and signal. */
        mesh_beveled_box(m,vadd(p,V3(-4.2f,1.10f,4.18f)),V3(1.12f,.70f,.55f),.08f,0,RGB(.62f,.34f,.26f));
        mesh_box(m,vadd(p,V3(-4.2f,1.28f,3.60f)),V3(.57f,.28f,.025f),0,RGB(.68f,.79f,.74f));
        mesh_tube(m,vadd(p,V3(5.95f,.4f,2.3f)),vadd(p,V3(5.95f,2.35f,2.3f)),.075f,.075f,10,iron);
        mesh_ellipsoid(m,vadd(p,V3(5.95f,2.35f,2.3f)),V3(.14f,.18f,.14f),0,12,8,RGB(.43f,.82f,.51f));
    }
}
static void locomotive(Mesh *mesh, ModelRoot root, float wheel_angle, bool wagon,bool low) {
    Color iron = RGB(.22f, .27f, .29f), brass = RGB(.78f, .59f, .30f), red = RGB(.57f, .23f, .19f),
          wood = RGB(.67f, .49f, .32f);
    PART_BOX(V3(0, .4f, 0), V3(.89f, .19f, 2.04f), iron);
    if (!wagon) {
        BONE(V3(0, .99f, -.9f), V3(0, .99f, 1.52f), .66f, .66f, iron);
        BONE(V3(0, .99f, 1.49f), V3(0, .99f, 1.55f), .63f, .61f, brass);
        BONE(V3(0, 1.43f, 1), V3(0, 2.24f, 1), .22f, .22f, iron);
        BONE(V3(0, 2.24f, 1), V3(0, 2.4f, 1), .3f, .25f, brass);
        PART_BOX(V3(0, 1.19f, -1.18f), V3(.77f, .78f, .71f), red);
        PART_BOX(V3(0, 2.03f, -1.18f), V3(.91f, .08f, .87f), iron);
        for(int side=-1;side<=1;side+=2){
            PART_BOX(V3(side*.783f,1.47f,-1.10f),V3(.03f,.29f,.34f),RGB(.65f,.79f,.77f));
        }
        ELLIPSOID(V3(0,1.67f,.02f),V3(.25f,.26f,.25f),16,brass);
        PART_BOX(V3(0,.28f,2.05f),V3(.74f,.12f,.30f),red);
        PART_BOX(V3(0,.40f,-2.20f),V3(.11f,.08f,.30f),iron);
        ELLIPSOID(V3(0, 1.65f, 1.55f), V3(.15f, .20f, .12f), 16, RGB(.99f, .83f, .47f));
    } else {
        PART_BOX(V3(0, 1.0f, 0), V3(.83f, .65f, 1.8f), wood);
        mesh_profile_roof(mesh,
                          (ModelRoot){model_point(root, V3(0, 1.65f, 0)), root.yaw, root.scale},
                          .90f, 1.96f, .32f, ROOF_BARREL, red);
        for (int i = -1; i <= 1; i += 2)
            for (int j = -1; j <= 1; j += 2)
                PART_BOX(V3(i * .86f, 1.2f, j * .83f), V3(.03f, .27f, .33f), RGB(.65f, .79f, .77f));
    }
    for (int i = -1; i <= 1; i += 2)
        for (int k = 0; k < 4; k++) {
            float z = k * .98f - 1.45f;
            if(!precision_tire_part(mesh,root,V3(i*.84f,.35f,z),.35f,i*LEAF_PI*.5f,wheel_angle,low,iron))
                BONE(V3(i*.76f,.35f,z),V3(i*.92f,.35f,z),.35f,.35f,iron);
            BONE(V3(i*.70f,.35f,z),V3(i*.95f,.35f,z),.085f,.085f,iron);
            /* Source hub is a chamfered annular gear, spinning on the axle. */
            float a=wheel_angle+i*.04f;
            if(!precision_gear_part(mesh,root,V3(i*.93f,.35f,z),.27f,0,i*LEAF_PI*.5f,a,low,red))
                BONE(V3(i*.91f,.35f,z),V3(i*.94f,.35f,z),.22f,.22f,red);
            BONE(V3(i * .95f, .35f + .25f * cosf(a), z + .25f * sinf(a)),
                 V3(i * .95f, .35f - .25f * cosf(a), z - .25f * sinf(a)), .025f, .025f, brass);
        }
}
void railway_render_trains(const Railway *r, const Game *g, Mesh *m, Vec3 focus, float range) {
    for (int k = 0; k < 2; k++) {
        if (!railway_available(g, k))
            continue;
        RailTrainPose train=railway_train_pose(&r->routes[k],g->time+k*28,0);
        Vec3 pos=train.pos,axis=V3(sinf(train.yaw),0,cosf(train.yaw));
        if(xzdist(pos,focus)>(r->routes[k].source?fminf(120,range+20):range+20))continue;
        locomotive(m,(ModelRoot){pos,train.yaw,1},r->routes[k].source?g->time*9.f:-train.distance/.35f,false,xzdist(pos,focus)>18);
        for(int j=1;j<=2;j++){
            float offset=r->routes[k].source?(j==1?4.8f:8.8f):j*4.8f;
            RailTrainPose car=railway_train_pose(&r->routes[k],g->time+k*28,offset);
            if(r->routes[k].source&&vlen(vsub(pos,car.pos))<.6f*offset)car.pos=vsub(pos,vmul(axis,offset));
            locomotive(m,(ModelRoot){car.pos,car.yaw,1},r->routes[k].source?g->time*9.f:-car.distance/.35f,true,xzdist(car.pos,focus)>18);
        }
        if(r->routes[k].source)continue;
        for (int i = 0; i < 8; i++) {
            float age = fmodf(g->time * .8f + i * .13f, 1);
            Vec3 q = vadd(pos, V3(-axis.x * age * 3, 2.6f + age * 2, -axis.z * age * 3));
            mesh_ellipsoid(m, q, V3(.2f + age * .22f, .17f + age * .18f, .17f + age * .2f), 0, 10,
                           5, RGBA(.52f, .54f, .50f, .45f));
        }
    }
}
