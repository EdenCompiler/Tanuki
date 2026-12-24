#include "projectile_trace.h"
#include "room_plan.h"
#include "room_doors.h"
#include "room_contents.h"
#include "resources.h"
#include "hydrology.h"
#include "models.h"
#include "kinetics.h"
#include "matter_props.h"

float shot_cylinder_entry(Vec3 from,Vec3 to,Vec3 center,float radius,float bottom,float top){
    Vec3 d=vsub(to,from),o=vsub(from,center);float a=d.x*d.x+d.z*d.z;
    float b=2*(o.x*d.x+o.z*d.z),c=o.x*o.x+o.z*o.z-radius*radius;
    float lo=0,hi=1;
    if(a<1e-10f){if(c>0)return -1;}
    else{
        float discriminant=b*b-4*a*c;if(discriminant<0)return -1;
        float r=sqrtf(discriminant);lo=fmaxf(lo,(-b-r)/(2*a));hi=fminf(hi,(-b+r)/(2*a));
    }
    if(fabsf(d.y)<1e-8f){if(from.y<bottom||from.y>top)return -1;}
    else{
        float x=(bottom-from.y)/d.y,y=(top-from.y)/d.y;
        lo=fmaxf(lo,fminf(x,y));hi=fminf(hi,fmaxf(x,y));
    }
    return lo<=hi&&lo<=1&&hi>=0?lo:-1;
}
static void consider(ShotHit *h,ShotKind kind,int index,float t){
    if(t>=0&&t<=1&&(h->kind==SHOT_NONE||t<h->t-1e-6f)){h->kind=kind;h->index=index;h->t=t;}
}
static bool building_wall(const Game *g,const Building *b,Vec3 from,Vec3 now){
    if(!b->built||b->hp<=0||b->role==FARM)return false;
    RoomPlan p=room_plan(b);Vec3 a=room_local(b,from),q=room_local(b,now);
    bool upper=p.upper&&q.y>=p.upper_floor-.13f;
    float base=upper?p.upper_floor:p.deck,height=upper?p.upper_height:p.level;
    if(q.y<-.12f||q.y>base+height+.22f)return false;
    if(q.y<base+.10f&&q.y>=base-.27f&&room_contains(p,upper,q,.12f))return true;
    if(q.y<base-.12f)return false;
    for(unsigned i=0;i<p.sides;i++){
        Vec3 x=room_corner(p,upper,i),y=room_corner(p,upper,(i+1)%p.sides),d=vsub(y,x);
        float len=xzdist(x,y),along=vdot(vsub(q,x),d)/fmaxf(.001f,len);
        if(along<-.18f||along>len+.18f)continue;
        if(i==0&&!upper&&fabsf(q.x)<p.gap*.5f-.16f&&q.y<base+p.door_height-.12f)continue;
        if(fabsf(room_signed_edge(x,y,q))<.22f)return true;
    }
    if(!upper&&room_door_crossed(g,b,a,q,.13f))return true;
    if(q.y>base+height-.12f&&room_contains(p,upper,q,.12f))return true;
    return false;
}
static ShotKind geometry_at(const Game *g,const Projectile *s,Vec3 previous,Vec3 p,
                            const uint32_t *ids,size_t count,int *index){
    WaterSample water=water_sample(g->terrain,p.x,p.z);float floor=terrain_height(g->terrain,p.x,p.z);
    if(p.y<=fmaxf(floor,water.wet?water.level:WATER_LEVEL))return SHOT_GROUND;
    for(size_t j=0;j<count;j++)if(building_wall(g,&g->buildings[ids[j]],previous,p)){
        *index=(int)ids[j];return SHOT_BUILDING;
    }
    if((g->mode==STORY||g->mode==SANDBOX)&&(opening_prop_blocks(g->terrain,p,.12f)||resources_blocks(g,p,.12f)))return SHOT_SCENERY;
    /* A weave can intercept any bolt that actually crosses its volume. */
    for(int j=0;j<MAX_FIELDS;j++)if(!g->fields[j].atmospheric&&field_contains_world(g,&g->fields[j],p)){
        *index=j;return SHOT_FIELD;
    }
    (void)s;return SHOT_NONE;
}
ShotHit shot_trace(const Game *g,const Projectile *s,Vec3 to){
    Vec3 from=s->pos;ShotHit hit={SHOT_NONE,-1,1,to};
    if(s->enemy){
        const Hero *h=&g->hero;
        consider(&hit,SHOT_HERO,0,shot_cylinder_entry(from,to,h->body.pos,s->element==NONE?.95f:.68f,h->body.pos.y-.12f,h->body.pos.y+1.4f));
    }else{
        for(int i=0;i<g->creature_count;i++){
            const Creature *c=&g->creatures[i];
            if(!c->alive||c->species==KAKKO_BODY||c->gape>0)continue;
            consider(&hit,SHOT_CREATURE,i,shot_cylinder_entry(from,to,c->body.pos,c->body.radius+.32f,c->body.pos.y-.22f,c->body.pos.y+2));
        }
        for(int i=0;i<TOWN_COUNT;i++){
            const HistoryMonument *m=&g->chronicle.monuments[i];
            if(m->placed&&m->hp>0)consider(&hit,SHOT_MONUMENT,i,shot_cylinder_entry(from,to,m->pos,.95f,m->pos.y-1.9f,m->pos.y+1.9f));
        }
        for(int i=0;i<MAX_CARAVANS;i++){
            const Caravan *c=&g->caravans[i];
            if(c->active)consider(&hit,SHOT_CARAVAN,i,shot_cylinder_entry(from,to,c->pos,1.4f,c->pos.y-.3f,c->pos.y+2.5f));
        }
    }
    for(int i=0;i<g->object_count;i++){
        const WorldObject *o=&g->objects[i];
        if(o->active)consider(&hit,SHOT_OBJECT,i,shot_cylinder_entry(from,to,o->body.pos,o->body.radius+.3f,o->body.pos.y-1.1f,o->body.pos.y+1.1f));
    }
    /* Storms intercept only material bolts, at the exact inner cylinder.
       Normal attacks can travel through the visible outer wind. */
    if(s->element!=NONE)for(int j=0;j<MAX_FIELDS;j++){
        const Field *f=&g->fields[j];
        if(f->active&&f->atmospheric)consider(&hit,SHOT_FIELD,j,shot_cylinder_entry(from,to,f->pos,.72f*f->radius,f->pos.y-1,f->pos.y+f->height));
    }
    RectXZ bounds={fminf(from.x,to.x)-.4f,fminf(from.z,to.z)-.4f,fmaxf(from.x,to.x)+.4f,fmaxf(from.z,to.z)+.4f};
    uint32_t ids[MAX_BUILDINGS];size_t n=game_building_candidates(g,bounds,ids,MAX_BUILDINGS);
    int steps=(int)ceilf(vlen(vsub(to,from))/.12f);if(steps<1)steps=1;
    Vec3 previous=from;float prev=0;
    /* Refine terrain, polygon wall and weave boundaries to the first point
       reached. Stop at the earliest analytic target, never damage a rear one. */
    for(int k=0;k<=steps;k++){
        float t=fminf(k/(float)steps,hit.t);
        Vec3 p=vlerp(from,to,t);int index=-1;
        ShotKind type=geometry_at(g,s,previous,p,ids,n,&index);
        if(type!=SHOT_NONE){
            float left=prev,right=t;
            for(int j=0;j<6;j++){
                float mid=(left+right)*.5f;Vec3 q=vlerp(from,to,mid);int id=-1;
                ShotKind sample=geometry_at(g,s,previous,q,ids,n,&id);
                if(sample!=SHOT_NONE){right=mid;type=sample;index=id;}else left=mid;
            }
            if(hit.kind==SHOT_NONE||right<=hit.t+1e-5f){hit.kind=type;hit.index=index;hit.t=right;}break;
        }
        if(t>=hit.t)break;
        previous=p;prev=t;
    }
    hit.point=vlerp(from,to,hit.t);return hit;
}

float source_circle_entry(Vec3 p,Vec3 q,Vec3 center,float radius){
    float dx=q.x-p.x,dz=q.z-p.z,ox=p.x-center.x,oz=p.z-center.z;
    float a=dx*dx+dz*dz,b=2*(ox*dx+oz*dz),c=ox*ox+oz*oz-radius*radius;
    float disc=b*b-4*a*c;if(c<=0)return 0;
    if(a<=1e-8f||disc<0)return -1;
    float u=(-b-sqrtf(disc))/(2*a);return u>=0&&u<=1?u:-1;
}
static float source_field_entry(const Game *g,const Field *f,Vec3 p,Vec3 q){
    for(int i=0;i<=10;i++){float u=i*.1f;Vec3 at=vlerp(p,q,u);
        at.y=terrain_height(g->terrain,at.x,at.z);
        if(field_contains_world(g,f,at))return u;}
    return -1;
}
ShotHit source_shot_trace(const Game *g,const Projectile *s,Vec3 to){
    Vec3 p=s->pos;ShotHit hit={SHOT_NONE,-1,2,to},carrier=hit,foe=hit,structure=hit;
    float wall=source_world_entry(g,p,to,s->enemy?.2f:.15f);
    if(terrain_height(g->terrain,to.x,to.z)<-1.2f&&(wall<0||wall>1))wall=1;
    if(s->enemy){
        float u=source_circle_entry(p,to,g->hero.body.pos,.95f);
        if(u>=0&&(wall<0||u<wall))consider(&hit,SHOT_HERO,0,u);
    }else{
        for(int i=0;i<g->creature_count;i++){
            const Creature *c=g->creatures+i;
            if(c->alive&&c->hostile&&c->gape<=0&&c->species!=KAKKO_BODY)
                consider(&foe,SHOT_CREATURE,i,source_circle_entry(p,to,c->body.pos,c->body.radius+.22f));
        }
        if(s->element!=NONE){
            for(int i=0;i<MAX_FIELDS;i++){const Field *f=g->fields+i;
                if(f->active&&f->atmospheric)consider(&carrier,SHOT_FIELD,i,source_circle_entry(p,to,f->pos,f->radius*.72f));}
            for(int i=0;i<MAX_FIELDS;i++){const Field *f=g->fields+i;
                if(f->active&&!f->atmospheric)consider(&carrier,SHOT_FIELD,i,source_field_entry(g,f,p,to));}
            for(int i=0;i<g->object_count;i++){const WorldObject *o=g->objects+i;
                if(o->active&&o->movable&&!o->shrine&&matter_shape(o->kind)&&o->body.pos.y-terrain_height(g->terrain,o->body.pos.x,o->body.pos.z)<1.4f)
                    consider(&carrier,SHOT_OBJECT,i,source_circle_entry(p,to,o->body.pos,o->body.radius+.15f));}
        }
        for(int i=0;i<g->building_count;i++){
            const Building *b=g->buildings+i;if(!b->built||b->hp<=0)continue;
            float radius=b->role==FARM?4.7f:hypotf(b->width,b->length)*.5f+(b->role==HALL?.15f:.10f*room_plan(b).sx);
            consider(&structure,SHOT_BUILDING,i,source_circle_entry(p,to,b->pos,radius+.15f));
        }
        for(int i=0;i<TOWN_COUNT;i++){const HistoryMonument *m=g->chronicle.monuments+i;
            if(m->placed&&m->hp>0)consider(&structure,SHOT_MONUMENT,i,source_circle_entry(p,to,m->pos,.85f));}
        for(int i=0;i<g->object_count;i++){const WorldObject *o=g->objects+i;
            if(o->active&&o->kind==OBJECT_INVENTION)consider(&structure,SHOT_OBJECT,i,source_circle_entry(p,to,o->body.pos,1.05f));}
        if(structure.kind!=SHOT_NONE&&(wall<0||structure.t<=wall+.001f)&&structure.t<foe.t&&structure.t<carrier.t)hit=structure;
        else if(carrier.kind!=SHOT_NONE&&(wall<0||carrier.t<wall)&&carrier.t<foe.t)hit=carrier;
        else if(foe.kind!=SHOT_NONE&&(wall<0||foe.t<wall))hit=foe;
    }
    if(hit.kind==SHOT_NONE&&wall>=0)hit=(ShotHit){SHOT_SCENERY,-1,wall,to};
    if(hit.kind==SHOT_NONE)hit.t=1;
    hit.point=vlerp(p,to,hit.t);return hit;
}
