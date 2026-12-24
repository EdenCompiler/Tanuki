#include "projectile_trace.h"
#include "room_plan.h"
#include "room_doors.h"
#include "room_contents.h"
#include "resources.h"
#include "hydrology.h"
#include "models.h"
#include "kinetics.h"
#include "matter_props.h"
#include "community.h"
#include "chronicle.h"
#include "roads.h"
#include "economy.h"
#include "ecology.h"
#include "military.h"
#include "village_plan.h"
#include "land_use.h"
#include <stdio.h>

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
    if(s->enemy&&s->element==NONE){
        /* Original blob-effects: endpoint wall test, then nearest point of
           the travelled segment to the player. Bolts are not ground doses. */
        Vec3 resolved=source_world_sweep(g,to,V3(0,0,0),.2f).pos;
        if(resolved.x!=to.x||resolved.z!=to.z)return (ShotHit){SHOT_SCENERY,-1,1,to};
        Vec3 d=vsub(to,p),v=vsub(g->hero.body.pos,p);d.y=v.y=0;
        float den=vdot(d,d),u=den>1e-8f?clampf(vdot(d,v)/den,0,1):0;
        Vec3 at=vlerp(p,to,u);return xzdist(at,g->hero.body.pos)<=.95f?(ShotHit){SHOT_HERO,0,u,at}:(ShotHit){SHOT_NONE,-1,1,to};
    }
    float wall=source_world_entry(g,p,to,s->enemy?.2f:.15f);
    if(terrain_height(g->terrain,to.x,to.z)<-1.2f&&(wall<0||wall>1))wall=1;
    if(s->enemy){
        float u=source_circle_entry(p,to,g->hero.body.pos,.95f);
        if(u>=0&&(wall<0||u<wall))consider(&hit,SHOT_HERO,0,u);
    }else{
        for(int i=0;i<g->creature_count;i++){
            const Creature *c=g->creatures+i;
            if(c->alive&&c->hostile&&!c->soldier&&c->gape<=0&&c->species!=KAKKO_BODY)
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
        structure=source_civic_trace(g,p,to);if(structure.kind==SHOT_NONE)structure.t=2;
        if(structure.kind!=SHOT_NONE&&(wall<0||structure.t<=wall+.001f)&&structure.t<foe.t&&structure.t<carrier.t)hit=structure;
        else if(carrier.kind!=SHOT_NONE&&(wall<0||carrier.t<wall)&&carrier.t<foe.t)hit=carrier;
        else if(foe.kind!=SHOT_NONE&&(wall<0||foe.t<wall))hit=foe;
    }
    if(hit.kind==SHOT_NONE&&wall>=0)hit=(ShotHit){SHOT_SCENERY,-1,wall,to};
    if(hit.kind==SHOT_NONE)hit.t=1;
    hit.point=vlerp(p,to,hit.t);return hit;
}

/* R39 civic target categories, with source health measured in integer hearts.
   Buildings retain native HP storage so old saves and other modes remain valid. */
static const ShotKind civic_kinds[]={SHOT_BUILDING,SHOT_CIVIC_PLOT,SHOT_WELL,SHOT_MONUMENT,SHOT_OBJECT,SHOT_SOLDIER};
static int civic_count(const Game *g,ShotKind kind){
    size_t n;switch(kind){case SHOT_BUILDING:return g->building_count;
    case SHOT_CIVIC_PLOT:civic_source_plots(&n);return (int)n;
    case SHOT_WELL:case SHOT_MONUMENT:return TOWN_COUNT;
    case SHOT_OBJECT:return g->object_count;case SHOT_SOLDIER:return g->creature_count;default:return 0;}
}
static uint32_t original_civic_id(const Game *g,ShotKind kind,int i){
    size_t n;const SourceCivicPlot *p=civic_source_plots(&n);
    switch(kind){
    case SHOT_BUILDING:return civic_source_building_id(g,i);
    case SHOT_CIVIC_PLOT:return p[i].id;
    case SHOT_WELL:
        for(size_t j=0;j<n;j++)if(p[j].town==i&&p[j].role==CIVIC_PLOT_GATE)return p[j].id-1;
        return 10000u+i;
    case SHOT_SOLDIER:{const Creature *c=g->creatures+i;return source_actor_identity(g,c);}
    case SHOT_OBJECT:return g->source_object_ids[i]?g->source_object_ids[i]:20000u+kind*1000u+i;
    case SHOT_MONUMENT:return g->source_monument_ids[i]?g->source_monument_ids[i]:20000u+kind*1000u+i;
    default:return 20000u+kind*1000u+i;
    }
}
static bool civic_target(const Game *g,ShotKind kind,int i,Vec3 *at,float *radius){
    if(i<0||i>=civic_count(g,kind))return false;
    switch(kind){
    case SHOT_BUILDING:{const Building *b=g->buildings+i;
        if(!b->built||b->hp<=0||b->role==SHRINE)return false;
        *at=b->pos;*radius=b->role==FARM?4.7f:.5f*hypotf(b->width,b->length)+(b->role==HALL?.15f:.10f*room_plan(b).sx);return true;}
    case SHOT_CIVIC_PLOT:{size_t n;const SourceCivicPlot *p=civic_source_plots(&n)+i;
        if(p->bit>=32||!civic_source_plot_intact(g,p))return false;
        *at=V3(p->x,terrain_height(g->terrain,p->x,p->z),p->z);
        switch(p->role){case CIVIC_PLOT_STALL:*radius=1.45f;break;case CIVIC_PLOT_GARDEN:*radius=2.8f;break;case CIVIC_PLOT_GATE:*radius=4.8f;break;case CIVIC_PLOT_BENCH:*radius=1;break;default:*radius=.65f;break;}return true;}
    case SHOT_WELL:
        if(g->source_well_damage[i]>=10)return false;*at=village_world(i,7,0);at->y=terrain_height(g->terrain,at->x,at->z);*radius=1.7f;return true;
    case SHOT_MONUMENT:{const HistoryMonument *m=g->chronicle.monuments+i;
        if(!m->placed||m->hp<=0)return false;*at=m->pos;*radius=.70f;return true;}
    case SHOT_OBJECT:{const WorldObject *o=g->objects+i;
        if(!o->active||o->kind!=OBJECT_INVENTION||o->integrity<=0)return false;*at=o->body.pos;*radius=.9f;return true;}
    case SHOT_SOLDIER:{const Creature *c=g->creatures+i;
        if(!source_soldier_active(g,c))return false;*at=c->body.pos;*radius=.5f;return true;}
    default:return false;
    }
}
ShotHit source_civic_trace(const Game *g,Vec3 p,Vec3 q){
    ShotHit best={SHOT_NONE,-1,2,q};uint32_t id=UINT32_MAX;
    for(size_t k=0;k<sizeof civic_kinds/sizeof*civic_kinds;k++){
        ShotKind kind=civic_kinds[k];int n=civic_count(g,kind);
        for(int i=0;i<n;i++){Vec3 at;float radius;if(!civic_target(g,kind,i,&at,&radius))continue;
            float u=source_circle_entry(p,q,at,radius+.15f);if(u<0||u>best.t)continue;
            uint32_t v=original_civic_id(g,kind,i);
            if(u<best.t||(u==best.t&&v<id)){best=(ShotHit){kind,i,u,vlerp(p,q,u)};id=v;}
        }
    }
    return best;
}
static float civic_health_after(float current,float capacity,int nominal,float amount){
    float hearts=roundf(current*nominal/capacity);
    return fmaxf(0,hearts-ceilf(amount))*capacity/nominal;
}
bool source_civic_damage(Game *g,ShotKind kind,int i,float amount){
    Vec3 at;float radius;if(!civic_target(g,kind,i,&at,&radius)||!isfinite(amount)||amount<=0)return false;
    int town=-1;bool dead=false,landmark=false,hall=false;const char *name="Structure";
    uint32_t id=original_civic_id(g,kind,i);
    switch(kind){
    case SHOT_SOLDIER:{
        Creature *c=g->creatures+i;Town *v=g->towns+c->town;
        int dealt=(int)fmaxf(1,ceilf(amount)-(c->role<v->armor?1:0));
        uint8_t *d=&g->source_soldier_damage[c->town][c->role];
        *d=(uint8_t)fminf(8,*d+dealt);c->hp=4*(8-*d);c->max_hp=32;
        v->alarm_until=g->time+50;
        if(*d==8){
            military_guard_capture(g,c);
            c->alive=false;c->hostile=false;c->attack=0;v->army=v->army>0?v->army-1:0;v->casualties++;if(v->weapons>0)v->weapons--;if(g->mode!=SANDBOX)v->trust=(int)clampf(v->trust-12,-100,100);
            for(int j=0;j<g->creature_count;j++){Creature *other=g->creatures+j;if(other->alive&&other->soldier&&other->town==c->town&&other->role>=v->army){military_guard_capture(g,other);other->alive=false;other->hostile=false;}}
        }
        game_burst(g,vadd(at,V3(0,1,0)),RGB(.75f,.66f,.48f),6);return true;}
    case SHOT_BUILDING:{Building *b=g->buildings+i;town=b->town;hall=b->role==HALL&&!g->city_lots[i].assigned;landmark=b->role==HALL;
        int nominal=b->role==HALL?22:b->role==FARM?6:12;float cap=b->max_hp>0?b->max_hp:nominal;
        b->hp=civic_health_after(b->hp,cap,nominal,amount);dead=b->hp<=0;
        name=b->role==HALL?"Village hall":b->role==FARM?"Civic farm":"Frontier house";
        if(dead){g->room_doors[i]=(RoomDoorState){0};land_use_sync(g);}break;}
    case SHOT_CIVIC_PLOT:{size_t n;const SourceCivicPlot *p=civic_source_plots(&n)+i;town=p->town;
        uint8_t *d=&g->source_plot_damage[town][p->bit];unsigned hp=civic_source_plot_health(p);
        *d=(uint8_t)fminf(hp,*d+ceilf(amount));dead=*d>=hp;
        switch(p->role){case CIVIC_PLOT_STALL:name="Frontier stall";break;case CIVIC_PLOT_GARDEN:name="Village garden";break;case CIVIC_PLOT_GATE:name="Village gate";break;case CIVIC_PLOT_BENCH:name="Artifact workbench";break;default:name="Frontier lantern";break;}
        if(dead){
            if(p->role==CIVIC_PLOT_STALL){g->civic_stalls[town]=0;const SourceCivicPlot *all=civic_source_plots(&n);for(size_t j=0;j<n;j++)if(all[j].town==town&&all[j].role==CIVIC_PLOT_STALL&&civic_source_plot_intact(g,all+j))g->civic_stalls[town]=1;}
            if(p->role==CIVIC_PLOT_BENCH)g->civic_workbenches[town]=0;
            g->terrain->land_revision++;
        }break;}
    case SHOT_WELL:town=i;g->source_well_damage[i]=(uint8_t)fminf(10,g->source_well_damage[i]+ceilf(amount));dead=g->source_well_damage[i]>=10;name="Village well";if(dead)g->terrain->land_revision++;break;
    case SHOT_MONUMENT:{HistoryMonument *m=g->chronicle.monuments+i;town=i;m->hp=civic_health_after(m->hp,20,15,amount);dead=m->hp<=0;landmark=true;name="History monument";break;}
    case SHOT_OBJECT:{WorldObject *o=g->objects+i;town=o->role>=224?(o->role-224)/2:-1;o->integrity=civic_health_after(o->integrity,24,14,amount);dead=o->integrity<=0;landmark=true;name="History invention";break;}
    default:return false;
    }
    game_burst(g,vadd(at,V3(0,.65f,0)),RGB(.68f,.59f,.46f),dead?18:6);
    if(town>=0&&town<TOWN_COUNT){
        Town *v=g->towns+town;v->alarm_until=g->time+50;
        if(dead){
            chronicle_destruction(g,town,id,name,landmark);
            if(g->mode!=SANDBOX)v->trust=(int)clampf(v->trust-9,-100,100);
            if(hall){v->destroyed=true;v->food=v->tools=0;g->civic_status[town]=CIVIC_RUINED;
                for(int j=0;j<g->creature_count;j++){Creature *c=g->creatures+j;if(c->alive&&c->soldier&&c->town==town){military_guard_capture(g,c);c->alive=false;c->hostile=false;}}
            }
            char line[96];snprintf(line,sizeof line,"%s: %s destroyed.",town_defs[town].name,name);game_history(g,line);game_notice(g,line);
        }
    }
    return true;
}
/* Source civic effects reduce over the original global entity registry. A
   guard casualty can deactivate a higher-index reserve; a hall collapse can
   deactivate its entire roster before a later damage event reaches them. */
typedef struct {uint32_t id;int index;ShotKind kind;} CivicImpact;
enum { CIVIC_IMPACT_CAP=MAX_BUILDINGS+MAX_OBJECTS+MAX_CREATURES+TOWN_COUNT*34 };
static void impact_order(CivicImpact *list,unsigned *count,CivicImpact item){
    if(*count>=CIVIC_IMPACT_CAP)return;
    unsigned i=(*count)++;
    while(i&&list[i-1].id>item.id){list[i]=list[i-1];i--;}
    list[i]=item;
}
static bool impact_inside(const Game *g,const Field *field,Vec3 at,float radius,bool cone,Vec3 forward,Vec3 p,float r){
    if(field)return field_contains_world(g,field,p);
    Vec3 d=vsub(p,at);d.y=0;float l2=vdot(d,d),reach=radius+r;
    if(l2>=reach*reach)return false;
    return !cone||l2<1e-10f||vdot(d,forward)>sqrtf(l2)*cosf(1.3f);
}
static bool source_civic_impacts(Game *g,const Field *field,Vec3 at,float radius,float amount,bool cone,float yaw){
    if(!isfinite(amount)||amount<=0)return false;
    CivicImpact list[CIVIC_IMPACT_CAP];unsigned count=0;Vec3 forward=V3(sinf(yaw),0,cosf(yaw));
    for(size_t k=0;k<sizeof civic_kinds/sizeof*civic_kinds;k++){
        ShotKind kind=civic_kinds[k];int n=civic_count(g,kind);
        for(int i=0;i<n;i++){
            Vec3 p;float r;if(!civic_target(g,kind,i,&p,&r)||!impact_inside(g,field,at,radius,cone,forward,p,r))continue;
            impact_order(list,&count,(CivicImpact){original_civic_id(g,kind,i),i,kind});
        }
    }
    for(int i=0;i<g->creature_count;i++){
        Creature *c=g->creatures+i;
        if(!c->alive||!c->habitat||c->sapient||c->hostile||!impact_inside(g,field,at,radius,cone,forward,c->body.pos,.5f))continue;
        impact_order(list,&count,(CivicImpact){ecology_source_identity(g,c),i,SHOT_CREATURE});
    }
    bool hit=false;
    for(unsigned j=0;j<count;j++){
        CivicImpact q=list[j];
        if(q.kind==SHOT_CREATURE){Creature*c=g->creatures+q.index;if(c->alive&&c->habitat)
            hit|=ecology_reference_hit(g,c,amount,field?c->body.pos:at)>0;}
        else hit|=source_civic_damage(g,q.kind,q.index,amount);
    }
    return hit;
}
bool source_civic_area(Game *g,Vec3 at,float radius,float amount,bool cone,float yaw){
    return source_civic_impacts(g,NULL,at,radius,amount,cone,yaw);
}
void source_civic_field(Game *g,const Field *f,float amount){
    if(f&&f->active)source_civic_impacts(g,f,V3(0,0,0),0,amount,false,0);
}
