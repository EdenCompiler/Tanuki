#include "conquest.h"
#include "community.h"
#include <stdio.h>
#include <string.h>

static bool valid_site(int site){return site>=0&&site<CONQUEST_SITES;}
static bool valid_faction(int f){return f>0&&f<=TOWN_COUNT;}
static bool active(const Game *g){return g->conquest.enabled&&(g->mode==STORY||g->mode==SANDBOX);}
static int cap(int v,int limit){return v<0?0:v>limit?limit:v;}
static bool standing(const Game *g,int f){return valid_faction(f)&&!g->towns[f-1].destroyed&&g->towns[f-1].population>0;}
static bool rivals(int a,int b){return valid_faction(a)&&valid_faction(b)&&town_defs[a-1].human!=town_defs[b-1].human;}
static bool contested(const FortressState *s){return s->phase>=FORT_MUSTER&&s->phase<=FORT_CLAIM;}
const char *conquest_faction(int f){return valid_faction(f)?town_defs[f-1].name:"Unclaimed";}
const char *conquest_name(int i){
    static const char *const name[]={"Petal Lantern Keep","Sunreed Citadel","Whitepine Bastion","Lotus Watch","Goldgrain Hold","Ironvale Rampart",
        "Orchard Wardfort","Reed Wardfort","Forge Wardfort"};
    return valid_site(i)?name[i]:"Unknown fortress";
}
const char *conquest_phase(const Game *g,int i){
    static const char *const names[]={"At peace","Challenge declared","Ward contest","Claim ritual","New administration"};
    if(!valid_site(i)||g->conquest.sites[i].phase>FORT_OCCUPIED)return "Unknown";
    return names[g->conquest.sites[i].phase];
}
Color conquest_color(int f){
    static const Color colors[]={{.57f,.57f,.54f,1},{.27f,.63f,.42f,1},{.84f,.54f,.25f,1},
        {.36f,.55f,.84f,1},{.32f,.73f,.72f,1},{.86f,.66f,.32f,1},{.68f,.43f,.75f,1}};
    return colors[valid_faction(f)?f:0];
}
static Vec3 planar_position(int i){
    static const float front_x[]={70,-20,110},front_z[]={150,-125,-255};
    if(!valid_site(i))return V3(0,0,0);
    Vec3 p=i<TOWN_COUNT?town_defs[i].pos:V3(front_x[i-TOWN_COUNT],0,front_z[i-TOWN_COUNT]);
    if(i<TOWN_COUNT){
        float norm=hypotf(p.x,p.z);if(norm>0){p.x+=42*p.x/norm;p.z+=42*p.z/norm;}
    }else p.z+=23;
    p.y=0;return p;
}
Vec3 conquest_position(const Game *g,int i){
    Vec3 p=planar_position(i);p.y=terrain_height(g->terrain,p.x,p.z);return p;
}
Vec3 conquest_marker(const Game *g,int i){
    Vec3 p=conquest_position(g,i);p.z+=8.7f;p.y=terrain_height(g->terrain,p.x,p.z);return p;
}
int conquest_near(const Game *g,float reach){
    if(!active(g))return -1;
    int best=-1;for(int i=0;i<CONQUEST_SITES;i++){
        Vec3 p=planar_position(i);p.z+=8.7f;float d=xzdist(g->hero.body.pos,p);
        if(d<reach){reach=d;best=i;}
    }return best;
}
int conquest_site_at(const Game *g,Vec3 point){
    if(!active(g))return -1;
    int nearest=-1;float best=1e20f;
    for(int i=0;i<CONQUEST_SITES;i++){
        /* Town domains reach farther than the little frontier wards. */
        Vec3 p=planar_position(i);float dx=point.x-p.x,dz=point.z-p.z,r=i<TOWN_COUNT?230.f:150.f;
        float d=(dx*dx+dz*dz)/(r*r);
        if(d<1&&d<best){best=d;nearest=i;}
    }return nearest;
}
int conquest_owner(const Game *g,Vec3 point){int i=conquest_site_at(g,point);return i<0?0:g->conquest.sites[i].owner;}
void conquest_enable(Game *g){
    if(g->conquest.enabled)return;
    memset(&g->conquest,0,sizeof g->conquest);g->conquest.enabled=1;
    for(int i=0;i<CONQUEST_SITES;i++){
        FortressState *s=&g->conquest.sites[i];
        if(i<TOWN_COUNT)s->owner=i+1;
        else {int a,h;community_front_towns(i-TOWN_COUNT,&a,&h);s->owner=(i%2?h:a)+1;}
        s->ward=100;
    }
    for(int i=0;i<TOWN_COUNT;i++)g->conquest.influence[i]=24;
}
bool conquest_valid(const Game *g){
    const ConquestState *c=&g->conquest;
    if(c->enabled>1||c->pledge>TOWN_COUNT||!isfinite(c->action_ready)||c->action_ready<0)return false;
    if(!c->enabled)return c->pledge==0;
    for(int i=0;i<TOWN_COUNT;i++)if(c->influence[i]>100)return false;
    for(int i=0;i<CONQUEST_SITES;i++){
        const FortressState *s=&c->sites[i];
        if(s->owner>TOWN_COUNT||s->challenger>TOWN_COUNT||s->phase>FORT_OCCUPIED||s->ward>100||s->claim>100||
           s->unrest>100||s->attune>30||s->restore>30||s->support>100||s->resistance>100||
           s->last_turn>c->turn|| (contested(s)&&(!s->challenger||s->challenger==s->owner))||
           (!contested(s)&&s->challenger))return false;
    }return true;
}
static void record(Game *g,int site,int faction,const char *event){
    char msg[128];snprintf(msg,sizeof msg,"%s: %s %s.",conquest_name(site),conquest_faction(faction),event);
    community_record(g,CIVIC_CONFLICT,valid_faction(faction)?faction-1:-1,msg);
    if(xzdist(g->hero.body.pos,conquest_position(g,site))<85)game_notice(g,msg);
}
static bool armistice(const Game *g,int a,int b){
    for(int i=0;i<BORDER_FRONT_COUNT;i++){
        int x,y;community_front_towns(i,&x,&y);
        if(((x+1==a&&y+1==b)||(y+1==a&&x+1==b))&&g->polity.fronts[i].truce)return true;
    }return false;
}
/* A bounded fictional territory graph, not a world pathfinder. */
static bool connected(const Game *g,int faction,int target){
    Vec3 p=planar_position(target);
    for(int j=0;j<CONQUEST_SITES;j++){
        if(j==target||g->conquest.sites[j].owner!=faction)continue;
        float dist=xzdist(p,planar_position(j));
        if(dist<620)return true;
    }
    /* A displaced faction can always contest its own historic keep. */
    return target==faction-1;
}
bool conquest_start(Game *g,int site,int faction){
    if(!active(g)||!valid_site(site)||!standing(g,faction))return false;
    FortressState *s=&g->conquest.sites[site];
    if(contested(s)||s->cooldown||s->owner==faction||
       (s->owner&&!rivals(s->owner,faction))||armistice(g,s->owner,faction)||
       !connected(g,faction,site)||g->conquest.influence[faction-1]<12)return false;
    for(int j=0;j<CONQUEST_SITES;j++)if(g->conquest.sites[j].challenger==faction)return false;
    g->conquest.influence[faction-1]-=12;s->challenger=faction;s->phase=FORT_MUSTER;
    s->age=0;s->claim=0;s->attune=s->restore=0;s->support=55;s->resistance=55;s->last_turn=g->conquest.turn;
    record(g,site,faction,"declared a ward challenge");return true;
}
static void settle(Game *g,int i,bool captured,bool treaty){
    FortressState *s=&g->conquest.sites[i];int old=s->owner,challenger=s->challenger;
    if(captured){
        s->owner=challenger;s->phase=FORT_OCCUPIED;s->ward=24;s->unrest=65;s->cooldown=10;
        if(s->captures<UINT16_MAX)s->captures++;
        g->conquest.captures++;record(g,i,challenger,"claimed the territory");
    }else{
        s->phase=FORT_PEACE;s->ward=cap(s->ward+24,100);s->cooldown=treaty?14:7;
        if(s->holds<UINT16_MAX)s->holds++;
        if(treaty){g->conquest.treaties++;record(g,i,old,"accepted an accord");}
        else {g->conquest.defended++;record(g,i,old,"held the ward");}
    }
    s->challenger=s->claim=s->age=s->attune=s->restore=s->support=s->resistance=0;
    s->last_turn=g->conquest.turn;
}
void conquest_turn(Game *g){
    if(!active(g)||(g->mode==SANDBOX&&g->creative.ai_paused))return;
    ConquestState *c=&g->conquest;c->turn++;
    for(int f=1;f<=TOWN_COUNT;f++)if(standing(g,f)){
        Town *v=&g->towns[f-1];int n=1+cap(v->army/6,4)+cap(v->food/20,2);
        if(v->hunger>4)n=1;
        c->influence[f-1]=cap(c->influence[f-1]+n,100);
    }
    for(int i=0;i<CONQUEST_SITES;i++){
        FortressState *s=&c->sites[i];int a=s->challenger,o=s->owner;
        if(s->cooldown)s->cooldown--;
        if(!contested(s)){
            if(s->owner&&!standing(g,s->owner)){s->owner=0;s->ward=0;s->unrest=0;s->phase=FORT_PEACE;}
            if(s->phase==FORT_OCCUPIED){s->unrest=cap(s->unrest-8,100);if(!s->unrest)s->phase=FORT_PEACE;}
            s->ward=cap(s->ward+(s->owner?6:0),100);
            /* Real civic reward: a stable ward generates bounded commerce. */
            if(s->owner&&!s->unrest&&c->turn%3==0){
                Town *v=&g->towns[s->owner-1];v->wealth=cap(v->wealth+2,200);
            }
            continue;
        }
        if(!standing(g,a)){settle(g,i,false,false);continue;}
        if(!standing(g,o)&&o){s->owner=0;o=0;s->ward=0;}
        if(armistice(g,a,o)){settle(g,i,false,true);continue;}
        s->age++;
        /* Discrete game balance resources; fixed-turn simulation works off screen. */
        int charge=c->influence[a-1]>=5?5:0;
        if(charge)c->influence[a-1]-=charge;
        int shield=standing(g,o)&&c->influence[o-1]>=3?3:0;
        if(shield)c->influence[o-1]-=shield;
        s->support=cap(s->support+(charge?5:-14),100);
        s->resistance=cap(s->resistance+(shield?3:-10),100);
        if(!s->support||s->age>28){settle(g,i,false,false);continue;}
        if(s->phase==FORT_MUSTER){if(s->age>=2)s->phase=FORT_WARD;continue;}
        if(s->phase==FORT_WARD){
            int balance=standing(g,o)?cap(g->towns[o-1].army/4,6):0;
            int fortune=(int)(leaf_hash(g->seed+(unsigned)i*141u+(unsigned)a*37u+s->last_turn)%7u)-2;
            int delta=(charge?14:3)+(s->support>=70?4:0)-(shield?6:0)-balance+fortune-(s->resistance>=78?2:0)+s->attune-s->restore;
            s->ward=cap((int)s->ward-delta,100);
            if(!s->ward){s->phase=FORT_CLAIM;record(g,i,a,"unbound the ward");}
        }else{
            int balance=standing(g,o)?cap(g->towns[o-1].army/5,5):0;
            int fortune=(int)(leaf_hash(g->seed+(unsigned)i*141u+(unsigned)a*37u+s->last_turn)%7u)-2;
            int delta=(charge?17:0)-(shield?7:0)-balance+fortune-(s->resistance>=78?2:0)+s->attune-s->restore;
            s->claim=cap((int)s->claim+delta,100);
            if(s->restore>s->attune+12&&s->claim==0){s->ward=30;s->phase=FORT_WARD;}
            if(s->claim>=100){settle(g,i,true,false);continue;}
        }
        s->attune=s->restore=0;
    }
    /* AI proposes at most one new challenge each third turn. Owners and
       competing claims are persistent independently of original border phase. */
    if(c->turn%3==0){
        int running=0;for(int i=0;i<CONQUEST_SITES;i++)running+=contested(&c->sites[i]);
        if(running<3){
            unsigned start=leaf_hash(g->seed+c->turn*71u)%CONQUEST_SITES;
            unsigned first=leaf_hash(g->seed+c->turn*193u)%TOWN_COUNT;
            for(int k=0;k<CONQUEST_SITES;k++){
                int i=(start+k)%CONQUEST_SITES;
                for(int j=0;j<TOWN_COUNT;j++){
                    int f=(first+j)%TOWN_COUNT+1;
                    if(conquest_start(g,i,f))return;
                }
            }
        }
    }
}
static int candidate(const Game *g,int site){
    const FortressState *s=&g->conquest.sites[site];
    if(s->challenger)return s->challenger;
    if(s->cooldown)return 0;
    for(int j=1;j<=TOWN_COUNT;j++)if(standing(g,j)&&j!=s->owner&&(!s->owner||rivals(j,s->owner))&&connected(g,j,site)&&
       !armistice(g,j,s->owner)&&g->conquest.influence[j-1]>=12){
        bool busy=false;for(int k=0;k<CONQUEST_SITES;k++)busy|=g->conquest.sites[k].challenger==j;
        if(!busy)return j;
    }return 0;
}
bool conquest_action(Game *g,int i,FortAction action){
    if(!active(g)||!valid_site(i)||xzdist(g->hero.body.pos,conquest_marker(g,i))>5.5f)return false;
    FortressState *s=&g->conquest.sites[i];ConquestState *c=&g->conquest;
    if(action==FORT_NEUTRAL){c->pledge=0;game_notice(g,"You remain an independent Wanderer.");return true;}
    if(action==FORT_PLEDGE_KEEPER){
        if(!standing(g,s->owner))return false;
        c->pledge=s->owner;game_notice(g,"You pledged to the keeper of this ward.");return true;
    }
    if(action==FORT_PLEDGE_CHALLENGER){
        int f=candidate(g,i);
        if(!f||(!contested(s)&&!conquest_start(g,i,f))){game_notice(g,"No eligible challenge at this fortress.");return false;}
        c->pledge=f;game_notice(g,"You pledged to the challenger.");return true;
    }
    if(action==FORT_MEDIATE){
        if(!contested(s)||g->hero.coins<5||!standing(g,s->owner)||
           g->towns[s->owner-1].trust<10||g->towns[s->challenger-1].trust<10){
            game_notice(g,"An accord requires a contested ward, 5 mon and both towns' trust +10.");return false;
        }
        g->hero.coins-=5;c->pledge=0;settle(g,i,false,true);return true;
    }
    if(!contested(s)||s->phase==FORT_MUSTER||g->time<c->action_ready||g->hero.ink<1){
        game_notice(g,"A live ward contest, 1 Ink and a refreshed ritual are required.");return false;
    }
    if(action==FORT_CHANNEL&&c->pledge==s->challenger&&s->attune<30){s->attune=cap(s->attune+15,30);}
    else if(action==FORT_RESTORE&&c->pledge&&c->pledge==s->owner&&s->restore<30){s->restore=cap(s->restore+15,30);}
    else {game_notice(g,"Pledge to the matching side before channeling.");return false;}
    g->hero.ink-=1;c->action_ready=g->time+5;game_notice(g,"Your glyph will influence the next civic turn.");return true;
}
/* Shared shape for the renderer and player collision. The southern gateway
   stays walkable except during a sealed magical contest. */
typedef struct {float x,z,hx,hz;} FortWall;
static const FortWall walls[]={{0,-6.5f,6.5f,.35f},{-6.5f,0,.35f,6.5f},{6.5f,0,.35f,6.5f},
    {-4.25f,6.5f,2.25f,.35f},{4.25f,6.5f,2.25f,.35f},{0,6.5f,2,.35f}};
static bool gate_closed(const FortressState *s){return contested(s)&&s->ward>0;}
void conquest_resolve(Game *g,Body *body,Vec3 previous){
    if(!active(g))return;
    for(int i=0;i<CONQUEST_SITES;i++){
        Vec3 p=planar_position(i);if(xzdist(body->pos,p)>11)continue;
        if(body->pos.y>terrain_height(g->terrain,body->pos.x,body->pos.z)+2.5f)continue;
        int n=gate_closed(&g->conquest.sites[i])?6:5;
        for(int k=0;k<n;k++){
            FortWall w=walls[k];Vec3 center=vadd(p,V3(w.x,0,w.z));
            if(circle_box(body->pos,body->radius,center,V3(w.hx,0,w.hz))&&
               !circle_box(previous,body->radius,center,V3(w.hx,0,w.hz))){
                body->pos.x=previous.x;body->pos.z=previous.z;body->velocity.x=body->velocity.z=0;return;
            }
        }
    }
}
void conquest_models(Mesh *m,const Game *g,Vec3 focus,float range){
    if(!active(g))return;
    for(int i=0;i<CONQUEST_SITES;i++){
        const FortressState *s=&g->conquest.sites[i];Vec3 p=planar_position(i);
        float d=xzdist(p,focus);if(d>range+12)continue;
        p.y=terrain_height(g->terrain,p.x,p.z);
        Color stone=RGB(.48f,.43f,.50f),roof=conquest_color(s->owner),magic=conquest_color(s->challenger);
        int n=gate_closed(s)?6:5;
        for(int k=0;k<n;k++){
            FortWall w=walls[k];Vec3 q=vadd(p,V3(w.x,0,w.z));q.y=terrain_height(g->terrain,q.x,q.z)+1.2f;
            mesh_box(m,q,V3(w.hx,1.45f,w.hz),0,k==5?magic:stone);
            if(d<55&&k!=5)mesh_box(m,vadd(q,V3(0,1.5f,0)),V3(w.hx+.09f,.14f,w.hz+.09f),0,roof);
        }
        for(int x=-1;x<=1;x+=2)for(int z=-1;z<=1;z+=2){
            Vec3 q=vadd(p,V3(x*6.4f,0,z*6.4f));q.y=terrain_height(g->terrain,q.x,q.z);
            mesh_box(m,vadd(q,V3(0,1.7f,0)),V3(.75f,1.8f,.75f),0,stone);
            mesh_roof(m,vadd(q,V3(0,3.45f,0)),1,1,.95f,0,roof);
        }
        mesh_box(m,vadd(p,V3(0,1.05f,0)),V3(1.25f,1.1f,1.25f),0,stone);
        mesh_roof(m,vadd(p,V3(0,2.15f,0)),1.55f,1.55f,1.3f,0,roof);
        Vec3 q=conquest_marker(g,i);
        mesh_tube(m,q,vadd(q,V3(0,1.2f,0)),.45f,.3f,8,stone);
        mesh_ellipsoid(m,vadd(q,V3(0,1.4f,0)),V3(.36f,.48f,.36f),0,8,4,roof);
        if(d<70){
            for(int j=0;j<3;j++){
                float x=p.x-2.4f+2.4f*j;
                Vec3 b=V3(x,0,p.z-3.5f);b.y=terrain_height(g->terrain,b.x,b.z);
                mesh_tube(m,b,vadd(b,V3(0,2.45f,0)),.065f,.05f,6,stone);
                mesh_box(m,vadd(b,V3(.31f,2.02f,0)),V3(.38f,.47f,.045f),0,roof);
                if(contested(s)){
                    Vec3 k=V3(x,0,p.z+11.4f);k.y=terrain_height(g->terrain,k.x,k.z);
                    mesh_tube(m,k,vadd(k,V3(0,2.2f,0)),.05f,.05f,6,stone);
                    mesh_box(m,vadd(k,V3(.31f,1.83f,0)),V3(.37f,.44f,.04f),0,magic);
                    mesh_ring(m,vadd(k,V3(0,.07f,0)),.53f,.04f,10,magic);
                }
            }
            mesh_ring(m,vadd(q,V3(0,.08f,0)),1.35f,.04f,16,roof);
            if(contested(s)){
                float value=s->phase==FORT_CLAIM?s->claim:s->ward;
                mesh_ring(m,vadd(p,V3(0,2.9f,0)),2.1f+.015f*value,.09f,20,magic);
                mesh_ellipsoid(m,vadd(p,V3(0,4.0f,0)),V3(.28f,.48f,.28f),0,8,4,magic);
            }
        }
    }
}
