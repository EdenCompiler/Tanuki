#include "source_vfx.h"
#include "kinetics.h"
#include "magic.h"
#include "chronicle.h"
#include "landmarks.h"
#include "deeds.h"
#include "bestiary.h"
#include "story.h"
#include "r39_discovery.h"
typedef struct {uint16_t shrines;uint8_t flags;} SourceRingGate;
typedef struct {uint8_t ring,wave;Species species;float x,z;} SourceRingSpawn;
typedef struct {uint16_t requires,fuel;float reach;} SourceShrineMeta;
#include "r39_shrines.h"
#include "hud_state.h"
typedef struct {uint8_t npc,variant,shop,count;SourceTalkLine lines[8];} FolkVariant;
#include "r39_merchants.h"

#include "../Leaf/fxgeo.h"
#include "../Leaf/surface.h"
#include <stdio.h>
#include <string.h>
/* Authored fragments and court coordinates from the supplied World History r2 source. */
const LorePage lore_pages[LORE_COUNT]={
    {"Year 1 AS — The First Speaking","Moon rain washed through the first sentence. Some beasts woke into language, memory and Glyphcraft while retaining their birth shapes. Their descendants are called Firstborn. Ordinary wildlife did not awaken.",6.00f,10.20f},
    {"Year 216 AS — The Winter of Hands","After three failed harvests, animal Scribes and Firstborn volunteers wrote the Shape Accord. Some kin grew upright bodies and grasping hands, so they could build shelters and record spells. Serpent kin grew arms but kept their long lower bodies. Their children inherited the new forms: the Handborn.",-304.00f,-91.00f},
    {"Year 299 AS — The Concord of Kin","Firstborn and Handborn signed the same citizenship charter. Each body could speak, own property, learn Glyphcraft and hold office. Shared buildings used low thresholds, broad ramps and tables at several heights. Humans joined trade but could not cast the awakening script. Their engineers learned to operate imported sealed artifacts.",181.00f,-306.00f},
    {"Year 412 AS — The Blankstorm","The Redactor's predecessors tried to change unwilling bodies with unbound fields. The catastrophe erased names and land. The Covenant prohibited new body rewriting and independent fields, but the inherited shapes of both peoples remained lawful. The ruling Firstborn clans also feared a two-handed loom they could not use. Humans reject independent casting but trade for sealed artifacts.",316.00f,96.00f},
    {"Margin Note","Day one: the hills. They came out too round, so I made them rounder and called it a style. - the Moon Scribe",12.00f,10.00f},
    {"A Burnt Page","Parentheses come in pairs, like tanuki and mischief. Never leave one of them alone.",-18.00f,8.00f},
    {"Bunbuku's Receipt","RECEIVED: one closing parenthesis, for safekeeping. I shall hide it where nobody checks: inside a teapot. Signed, B.",-14.00f,22.00f},
    {"The Serpent's Grammar","Yamata-no-Kakko has no verbs, only openings. Each head asks a question it can never finish.",48.00f,-18.00f},
    {"A Child's Drawing","A tanuki with an enormous belly and an enormous smile. On the back, in crayon: when in doubt, drum.",22.00f,38.00f},
    {"Imps: a Field Guide","They lunge where you WERE, not where you are. Be somewhere else. Ink pools where they fall.",28.00f,-8.00f},
    {"Shellback Notes","A closed bracket is armour. A belly drum rattles it open, and moonlight goes straight through.",68.00f,-20.00f},
    {"A Field Note on Dashes","It runs at where you were standing when it began. Stand somewhere else, ideally behind a tree. They are much softer afterwards.",-30.00f,46.00f},
    {"The Ampersand's Complaint","I only wanted to add one more thing. - the Ampersand, on being asked to stop",20.00f,52.00f},
    {"The Last Line","...and the Hollow slept, and the moon kept the quote open until someone came to answer it.",-38.00f,-34.00f},
    {"A Wet Page","The ink here never dries. I have written the same sentence nine times and it is still wet. - the Moon Scribe",-132.00f,-6.00f},
    {"Comma: a Field Guide","A comma is only a breath with a tail. It hops, because it cannot decide whether to stop. Do not let it decide for you.",-170.00f,-72.00f},
    {"The Reed Song","Reeds are the sentence's long vowels. Cut one, and the fen forgets how to hum.",-188.00f,-30.00f},
    {"Ellipsis","...is what the Scribe wrote when he could not think how to end the paragraph. It went on for forty miles.",140.00f,58.00f},
    {"Kon's Ledger","Sold: one mirage, slightly used. Refunded: one mirage, still shimmering. Net loss: nothing. Net gain: nothing. Net thirst: considerable.",174.00f,34.00f},
    {"On Tildes","A tilde means about. About a snake, about a wave, about a mood. It can never be pinned down, which is why it bites.",150.00f,18.00f},
    {"Footnote One","[1] See above. [2] See below. [3] See [1].",-8.00f,174.00f},
    {"A Wish, Half Painted","One eye is painted when the wish is made, the other when it comes true. Daruma has waited a long time with one eye.",-36.00f,148.00f},
    {"A Warning","The dagger is the mark that means: this line has been corrected. Nobody asked it to do the correcting.",-10.00f,190.00f},
    {"On Quotation","To quote is to say it again, but gently, from the outside. The moon has always known this. Learn from the moon.",-98.00f,96.00f},
    {"Fukuro's Lecture Notes","A leaf is a spell with its coat on. ECHO takes the coat to the next pool. Pools talk to pools; I have not asked what they say.",-128.00f,96.00f},
    {"The Unclosed Quote","He said, and then he did not say what he said. We have been waiting in the wood ever since for the closing mark.",-124.00f,132.00f},
    {"The Great Asterisk","The Scribe put a star beside his best sentence, meaning: see the note. Nobody ever wrote the note. The star grew to fill the page.",96.00f,-124.00f},
    {"The Last Footnote","Here the note was meant to go. If you are reading this, you are standing in it.",134.00f,-98.00f},
};
const ShrineDef shrine_defs[SHRINE_COUNT]={
    {"Lantern Court","Restore three lanterns' radiance.",-30,18,38,0},
    {"Stone Garden","Move the stones onto their plinths.",30,20,38,1u<<0},
    {"Moon Pool","Restore the far-side lanterns and sprouts.",-8,-38,48,1u<<1},
    {"The Open Parenthesis","Restore lanterns, sprouts and calm wisps.",36,-40,120,1u<<2},
    {"Reed Court","Four stones, four plinths, four directions.",-152,-38,62,1u<<1},
    {"Mirage Garden","Restore three separated oases.",156,40,62,1u<<2},
    {"Quiet Bell","Restore the terrace's stones, lanterns, sprouts and wisps.",-22,164,62,(1u<<2)|(1u<<4)},
    {"Quote Grove","Restore the lanterns and sprouts beyond the pools.",-112,108,70,(1u<<5)|(1u<<6)}
};
#define W1(A,a) {{A},{a}}
#define W2(A,a,B,b) {{A,B},{a,b}}
#define W3(A,a,B,b,C,c) {{A,B,C},{a,b,c}}
const InkRingDef ink_rings[INK_RING_COUNT]={
 {"The Imp Ring",16,-20,9,{W1(IMP,2),W1(IMP,3)},2,14,1,3},
 {"The Lantern Ring",-40,-8,10,{W2(IMP,2,SPITTER,1),W2(IMP,3,SPITTER,1)},2,20,1,3},
 {"The Shell Field",58,-6,10,{W2(SHELL,1,IMP,2),W2(SHELL,2,SPITTER,1)},2,26,2,4},
 {"The Moon Ring",-34,-56,11,{W2(IMP,3,SPITTER,1),W2(SHELL,1,SPITTER,2),W2(SHELL,2,IMP,3)},3,34,2,5},
 {"The Long Stroke",-52,44,10,{W2(DASH,1,IMP,2),W1(DASH,2)},2,30,2,4},
 {"The Margin Ring",38,56,11,{W1(AMPERSAND,1),W2(AMPERSAND,1,DASH,1),W2(AMPERSAND,2,SHELL,1)},3,40,2,5},
 {"Yamata-no-Kakko",64,-60,15,{W1(OPEN_PARENTHESIS,3),W1(OPEN_PARENTHESIS,3),W1(OPEN_PARENTHESIS,2)},3,100,3,8},
 {"The Comma Ring",-128,-62,10,{W1(COMMA,3),W1(COMMA,4),W2(COMMA,3,SPITTER,1)},3,24,1,3},
 {"The Reed Ring",-176,-14,10,{W2(TILDE,1,COMMA,2),W2(TILDE,2,COMMA,2)},2,34,2,4},
 {"The Dust Ring",130,60,10,{W1(TILDE,2),W2(TILDE,2,IMP,2),W1(TILDE,3)},3,32,2,4},
 {"The Mirage Ring",182,20,11,{W2(TILDE,2,DASH,1),W2(TILDE,2,AMPERSAND,1)},2,40,2,5},
 {"The Footnote Ring",-6,144,10,{W1(DAGGER,2),W2(DAGGER,2,SHELL,1)},2,36,2,4},
 {"The Sharp Ring",-44,184,10,{W2(DAGGER,2,SPITTER,1),W1(DAGGER,3),W2(DAGGER,2,SHELL,2)},3,46,2,5},
 {"The Quotation Ring",-90,130,11,{W2(AMPERSAND,1,COMMA,2),W2(AMPERSAND,1,TILDE,2),W2(AMPERSAND,2,DAGGER,1)},3,50,2,6},
 {"The Star Ring",92,-96,11,{W2(COMMA,3,DAGGER,2),W2(TILDE,2,SHELL,2),W3(DAGGER,2,AMPERSAND,1,TILDE,1)},3,56,3,6},
 {"The Great Asterisk",124,-128,15,{W2(COMMA,4,TILDE,2),W2(DAGGER,3,TILDE,2),W1(GREAT_ASTERISK,1)},3,160,5,10}
};
#undef W1
#undef W2
#undef W3
typedef struct {uint8_t shrine,kind,role;float x,z;} Placement;
#define L(S,X,Z) {S,OBJECT_LANTERN,0,X,Z}
#define B(S,X,Z) {S,OBJECT_SPROUT,0,X,Z}
#define S(SH,X,Z) {SH,OBJECT_STONE,0,X,Z}
#define P(SH,X,Z) {SH,OBJECT_STONE,SHRINE_PLINTH,X,Z}
#define W(SH,X,Z) {SH,OBJECT_WATER,0,X,Z}
#define C(SH,X,Z) {SH,255,0,X,Z}
static const Placement placements[]={
    L(1,-5,-3),L(1,4,-5),L(1,6,3),
    S(2,-6,-4),P(2,-4,-4),S(2,-6,0),P(2,-2,0),S(2,-6,4),P(2,0,4),
    W(3,0,-13),L(3,-5,-23),L(3,0,-25),L(3,5,-23),B(3,-3,-21),B(3,3,-20),
    W(4,-13,0),L(4,-4,-4),L(4,4,-3),B(4,0,5),B(4,-5,3),C(4,5,4),C(4,-2,-6),
    L(4,-25,-4),L(4,-24,4),B(4,-26,0),B(4,-22,-2),C(4,-23,5),C(4,-26,-5),
    S(5,-8,2),P(5,-8,-2),S(5,8,-2),P(5,8,2),S(5,0,8),P(5,-4,8),S(5,0,-8),P(5,4,-8),
    L(6,-26,4),B(6,-28,8),C(6,-23,8),L(6,12,26),B(6,16,28),C(6,14,22),L(6,12,-28),B(6,16,-26),C(6,9,-26),
    S(7,6,4),P(7,-2,4),S(7,6,-4),P(7,-2,-4),S(7,-8,0),P(7,0,0),
    L(7,-5,-10),L(7,5,-10),L(7,0,10),B(7,-9,7),B(7,9,-7),C(7,8,9),C(7,-9,-8),
    W(8,0,-12),W(8,9,-21),L(8,14,-30),L(8,6,-32),L(8,16,-22),B(8,4,-28),B(8,13,-27)
};
#undef L
#undef B
#undef S
#undef P
#undef W
#undef C
void landmarks_init(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    for(size_t i=0;i<sizeof placements/sizeof *placements;i++){
        Placement p=placements[i];const ShrineDef *s=&shrine_defs[p.shrine-1];
        float x=s->x+p.x,z=s->z+p.z;Vec3 at=V3(x,terrain_height(g->terrain,x,z),z);
        if(p.kind==255){Creature *c=game_spawn(g,WISP,at,g->seed!=0&&!g->terrain->reference_grid,false,-1);if(c){c->shrine=p.shrine;if(!g->seed||g->terrain->reference_grid)c->body.pos=at;}continue;}
        if(g->object_count>=MAX_OBJECTS)break;
        bool mobile=p.kind==OBJECT_STONE&&p.role==0;
        WorldObject *o=&g->objects[g->object_count++];
        *o=(WorldObject){.body={.pos=at,.mass=mobile?2:10,.friction=mobile?2.5f:9,.radius=.3f,.gravity_scale=1},
             .kind=p.kind,.active=true,.movable=mobile,.integrity=30,.shrine=p.shrine,.role=p.role};
        if(p.kind==OBJECT_WATER){if(!g->seed||g->terrain->reference_grid)o->body.pos.y=WATER_LEVEL;o->element=WATER;o->element_time=1e6f;}
    }
}
const SourceQuest *landmarks_source_quests(size_t *count){
    if(count)*count=sizeof source_quests/sizeof *source_quests;
    return source_quests;
}
int landmarks_lore_total(const Game *g){return g->terrain->reference_grid?SOURCE_LORE_COUNT:LORE_COUNT;}
bool landmarks_lore_found(const Game *g,int index){
    if(index<0||index>=landmarks_lore_total(g))return false;
    return index<LORE_COUNT?(g->lore_found&(1u<<index))!=0:(g->source_lore_extra&(1u<<(index-LORE_COUNT)))!=0;
}
LorePage landmarks_lore_page(const Game *g,int i){
    if(i<0||i>=landmarks_lore_total(g))return (LorePage){0};
    if(!g->terrain->reference_grid)return lore_pages[i];
    const SourceLore *p=source_lore+i;
    return (LorePage){p->title,p->text,p->x,p->z};
}
int landmarks_lore_count(const Game *g){
    int count=0;for(int i=0;i<landmarks_lore_total(g);i++)count+=landmarks_lore_found(g,i);return count;
}
int landmarks_lore_nth(const Game *g,int n){
    if(n<0)return -1;
    uint64_t seen=0;
    if(g->terrain->reference_grid)for(int j=0;j<g->source_lore_length&&j<SOURCE_LORE_COUNT;j++){
        int k=g->source_lore_order[j];
        if(k>=SOURCE_LORE_COUNT||!landmarks_lore_found(g,k)||(seen&(UINT64_C(1)<<k)))continue;
        seen|=UINT64_C(1)<<k;if(n--==0)return k;
    }
    for(int k=0;k<landmarks_lore_total(g);k++)if(landmarks_lore_found(g,k)&&!(seen&(UINT64_C(1)<<k))&&n--==0)return k;
    return -1;
}
int landmarks_collect(Game *g,float reach){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return -1;
    bool source=g->terrain->reference_grid;int best=-1;
    for(int i=0;i<landmarks_lore_total(g);i++)if(!landmarks_lore_found(g,i)){
        LorePage p=landmarks_lore_page(g,i);
        float x=g->hero.body.pos.x-p.x,z=g->hero.body.pos.z-p.z;
        float d=source?sqrtf(x*x+z*z):hypotf(x,z);
        if(d<reach||(source&&best<0&&d<=reach)){reach=d;best=i;}
    }
    if(best>=0) landmarks_record_lore(g,best);
    return best;
}
bool landmarks_record_lore(Game *g,int best){
    if(best<0||best>=landmarks_lore_total(g)||landmarks_lore_found(g,best))return false;
    bool source=g->terrain->reference_grid;
    {
        if(best<LORE_COUNT)g->lore_found|=1u<<best;else g->source_lore_extra|=1u<<(best-LORE_COUNT);
        LorePage p=landmarks_lore_page(g,best);
        if(source&&g->source_lore_length<SOURCE_LORE_COUNT)g->source_lore_order[g->source_lore_length++]=(uint8_t)best;
        deeds_note(g,DEED_EVENT_LORE,best);
        if(!source)g->hero.xp+=2;
        char message[256];snprintf(message,sizeof message,"The Wanderer discovered the record %s.",p.title);
        chronicle_player(g,-1,100+best,source?message:p.title);game_history(g,p.title);
        if(source){snprintf(message,sizeof message,"%s: %s (+1 praise)",p.title,p.text);game_notice_for(g,message,10);}
        else game_notice(g,"A page has been added to the chronicle.");
    }
    return true;
}
void landmarks_discovery_step(Game *g){
    if(!g->terrain->reference_grid||g->mode!=STORY)return;
    /* R39 gather-fragment automatically collects within 1.7m, without
       interrupting movement or opening a blocking desktop-style modal. */
    landmarks_collect(g,1.7f);
    for(int i=0;i<TOWN_COUNT;i++)if(!(g->source_village_mask&(1u<<i))&&
        xzdist(town_defs[i].pos,g->hero.body.pos)<86.f){
        g->source_village_mask|=1u<<i;
        char text[96];snprintf(text,sizeof text,"%s discovered! Waystone unlocked.",town_defs[i].name);
        game_notice(g,text);
        snprintf(text,sizeof text,"The Wanderer discovered %s.",town_defs[i].name);
        chronicle_player(g,i,400+i,text);game_history(g,text);
    }
}
int landmarks_waystones(const Game *g,Waystone *out){
    bool source=g->terrain->reference_grid;int n=0;
    out[n++]=(Waystone){"The Stone Circle",V3(0,0,source?8:-3)};
    for(int k=0;k<SHRINE_COUNT;k++)if(g->shrine_solved&(1u<<k))
        out[n++]=(Waystone){shrine_defs[k].title,V3(shrine_defs[k].x,0,shrine_defs[k].z)};
    for(int k=0;k<TOWN_COUNT;k++){
        Vec3 p=town_defs[k].pos;
        bool invited=g->pilgrimage.enabled&&g->pilgrimage.accord&&((k==0&&g->pilgrimage.stage>=2)||(k==1&&g->pilgrimage.stage>=4));
        if(source?((g->source_village_mask&(1u<<k))!=0||invited):!g->towns[k].destroyed&&deeds_chart_seen(g,p.x,p.z))
            out[n++]=(Waystone){town_defs[k].name,p};
    }
    return n;
}
bool landmarks_waystone_travel(Game *g,int index){
    Waystone stops[1+SHRINE_COUNT+TOWN_COUNT];int n=landmarks_waystones(g,stops);
    if(index<0||index>=n||!g->terrain->reference_grid||(g->mode!=STORY&&g->mode!=SANDBOX))return false;
    if((g->ring_started&~g->ring_cleared)||g->pilgrimage.count){game_notice_for(g,"The ink ring holds you here.",3);return false;}
    Vec3 p=stops[index].pos;if(index)p.z+=3;
    p.y=terrain_height(g->terrain,p.x,p.z);
    g->hero.body.pos=p;g->hero.body.velocity=V3(0,0,0);g->hero.body.grounded=true;
    g->hero_drive=(BodyDrive){0};if(source_physics_active(g))source_hero_clear_physics(g);
    char message[96];snprintf(message,sizeof message,"You glide to %s.",stops[index].name);game_notice_for(g,message,3);
    return true;
}
static void append_folk(SourceFolkTalk *t,int npc,int variant){
    for(size_t j=0;j<sizeof folk_variants/sizeof *folk_variants;j++){
        const FolkVariant *v=folk_variants+j;
        if(v->npc!=npc||v->variant!=variant)continue;
        for(int i=0;i<v->count&&t->count<SOURCE_FOLK_LINES;i++)t->lines[t->count++]=v->lines[i];
        t->shop|=v->shop!=0;break;
    }
}
bool source_folk_begin(const Game *g,int npc,SourceFolkTalk *t){
    if(!g->terrain->reference_grid||g->mode!=STORY||npc<0||npc>5||!t)return false;
    *t=(SourceFolkTalk){.npc=npc};int variant=0;
    if(npc==0){
        AccordTalk accord=accord_npc_talk(g,ACCORD_BUNBUKU);
        if(accord){const PilgrimageStage *scene=accord_talk_stage(accord);t->accord_variant=accord;t->shop=accord==ACCORD_TALK_SHOP;
            for(unsigned i=0;i<6&&scene->lines[i];i++)t->lines[t->count++]=(SourceTalkLine){accord_talk_speaker(accord,i+1),scene->lines[i]};
            return t->count>0;}
        t->first=!(g->source_story_flags&1);
        if(!t->first)variant=g->deeds.won?6:g->source_story_flags&2?5:g->shrine_solved&4?4:g->shrine_solved&2?3:g->shrine_solved&1?2:1;
        append_folk(t,0,variant);
        t->gift=(g->shrine_solved&4)&&!(g->source_folk_flags&SOURCE_LEAF);
        t->call=g->deeds.won&&!(g->source_folk_flags&SOURCE_MARGINS);
        if(t->gift)append_folk(t,0,7);
        if(t->call)append_folk(t,0,8);
        if(g->ring_cleared&(1u<<15)){
            t->lines[t->count++]=(SourceTalkLine){"Bunbuku","The star is closed and the note is written. I think I shall keep it on the shelf, next to the teapot-shaped hole in my day."};
        }else if(g->source_folk_flags&SOURCE_MARGINS){
            int n=0;for(int j=4;j<8;j++)n+=(g->shrine_solved>>j)&1;
            snprintf(t->dynamic,sizeof t->dynamic,"%d of the Margins' four courts are restored. %s",n,n==4?"The Great Asterisk is all that is left.":"The Barrens wait for the rest.");
            t->lines[t->count++]=(SourceTalkLine){"Bunbuku",t->dynamic};
        }
    }else if(npc==1){
        int count=0,awake=0;for(int j=0;j<g->object_count;j++)if(g->objects[j].kind==OBJECT_WITHERED){
            count++;awake+=g->objects[j].growth>=1.f;
        }
        variant=!count?2:awake==count?1:0;append_folk(t,npc,variant);
        if(!variant){snprintf(t->dynamic,sizeof t->dynamic,"%d of %d trees are awake. You are holding %u praise.",awake,count,g->deeds.praise);
            t->lines[t->count++]=(SourceTalkLine){"Ume",t->dynamic};}
    }else{
        unsigned bit=1u<<(npc-2);t->first=!(g->source_folk_flags&bit);
        variant=t->first?0:(g->shrine_solved&(1u<<(npc+2)))?2:1;
        append_folk(t,npc,variant);
    }
    return t->count>0;
}
bool source_folk_finish(Game *g,const SourceFolkTalk *t){
    if(!t||!t->count||!g->terrain->reference_grid||g->mode!=STORY)return false;
    if(t->accord_variant)return accord_talk_finish(g,(AccordTalk)t->accord_variant);
    if(t->npc==0){
        if(t->first)g->source_story_flags|=1;
        if(t->gift&&!(g->source_folk_flags&SOURCE_LEAF)){
            g->source_folk_flags|=SOURCE_LEAF;game_notice(g,"The leaf is yours: jump, then hold SPACE in the air to glide.");
        }
        if(t->call&&!(g->source_folk_flags&SOURCE_MARGINS)){
            g->source_folk_flags|=SOURCE_MARGINS;game_history(g,"The Margins Call");game_notice(g,"The Margins are open.");
        }
    }else if(t->npc>=2&&t->npc<=5&&t->first){
        unsigned bit=1u<<(t->npc-2);if(!(g->source_folk_flags&bit)){g->source_folk_flags|=bit;g->deeds.praise++;}
    }
    return t->shop;
}
const SourceShopOffer *source_shop_offer(int i){return i>=0&&i<SOURCE_SHOP_COUNT?source_shop_offers+i:NULL;}
int source_shop_price(const Game *g,int i){
    const SourceShopOffer *o=source_shop_offer(i);if(!o)return 0;
    unsigned b=g->source_shop_bought[i];return o->prices[b>2?2:b];
}
const char *source_shop_blocker(const Game *g,int i){
    const SourceShopOffer *o=source_shop_offer(i);if(!o)return "Unknown offer.";
    if(i==1&&g->hero.rank<5&&!g->pilgrimage.accord)return "Deep Inkwell requires Glyphcraft rank 5.";
    if(i==2&&g->hero.rank<3&&!g->pilgrimage.accord)return "Sharpened Claws requires Glyphcraft rank 3.";
    if(g->source_shop_bought[i]>=o->limit)return "Sold out.";
    if((i==3&&g->hero.rice>=9)||(i==4&&g->hero.pots>=9))return "Your bag is full.";
    if((o->praise?(int)g->deeds.praise:g->hero.coins)<source_shop_price(g,i))return o->praise?"Not enough praise.":"Not enough mon.";
    return NULL;
}
int source_hero_hearts(const Game *g){return 8+(int)clampf(g->hero.rank-1,0,4)+(g->terrain&&g->terrain->reference_grid?2*g->source_shop_bought[0]:0);}
float source_might_bonus(const Game *g){return g->terrain&&g->terrain->reference_grid?4.f*g->source_shop_bought[2]:0;}
bool source_shop_buy(Game *g,int i){
    if(!g->terrain||!g->terrain->reference_grid||g->mode!=STORY)return false;
    const SourceShopOffer *o=source_shop_offer(i);const char *block=source_shop_blocker(g,i);
    if(block){game_notice_for(g,block,3);return false;}
    int price=source_shop_price(g,i),hearts=source_hero_hearts(g);
    if(o->praise)g->deeds.praise-=price;else g->hero.coins-=price;
    g->source_shop_bought[i]++;
    switch(i){
    case 0:g->hero.hp=fminf(100,(g->hero.hp*hearts/100.f+2.f)*100.f/(hearts+2));deeds_note(g,DEED_EVENT_HEARTS,source_hero_hearts(g));break;
    case 1:g->hero.max_ink+=2;g->hero.ink=g->hero.max_ink;break;
    case 2:break;
    case 3:g->hero.rice++;break;
    case 4:g->hero.pots++;break;
    }
    deeds_note(g,DEED_EVENT_PURCHASE,0);
    char msg[96];snprintf(msg,sizeof msg,"Bought %s.",o->name);game_notice_for(g,msg,3);return true;
}
static bool source_shrine_goal(const Game *g,int idx){
    /* Lamp=1, sprout=2, stone=4, wisp=8. Each original all-have
       predicate requires a nonempty group, not vacuous truth. */
    static const unsigned need[]={1,4,3,11,4,11,15,3};
    unsigned present=0;
    for(int i=0;i<g->object_count;i++){
        const WorldObject *o=g->objects+i;
        if(o->shrine!=idx+1||o->role==SHRINE_PLINTH||o->kind==OBJECT_WATER)continue;
        if(!o->active)return false;
        if(o->kind==OBJECT_LANTERN){present|=1;if(o->radiance<1.f)return false;}
        if(o->kind==OBJECT_SPROUT){present|=2;if(o->growth<1.f)return false;}
        if(o->kind==OBJECT_STONE){present|=4;
            bool home=false;for(int j=0;j<g->object_count;j++){
                const WorldObject *p=g->objects+j;
                if(p->active&&p->role==SHRINE_PLINTH&&xzdist(p->body.pos,o->body.pos)<.3f){home=true;break;}
            }if(!home)return false;
        }
    }
    for(int i=0;i<g->creature_count;i++){
        const Creature *c=g->creatures+i;
        if(c->shrine==idx+1&&c->species==WISP){
            present|=8;if(!c->alive||c->harmony<1.f)return false;
        }
    }
    return (present&need[idx])==need[idx];
}
void landmarks_source_shrine_step(Game *g){
    if(g->mode!=STORY)return;
    /* Original CHECK-SHRINES computes every eligible goal from the same
       snapshot, so a prerequisite completed now unlocks the next tick. */
    uint32_t previous=g->shrine_solved,done=0;
    for(int k=0;k<SHRINE_COUNT;k++)if(!(previous&(1u<<k))&&
        (previous&source_shrine_meta[k].requires)==source_shrine_meta[k].requires&&source_shrine_goal(g,k))done|=1u<<k;
    for(int k=0;k<SHRINE_COUNT;k++)if(done&(1u<<k)){
        g->shrine_solved|=1u<<k;g->deeds.praise+=2;g->colours++;
        const ShrineDef *s=shrine_defs+k;
        Vec3 p=V3(s->x,terrain_height(g->terrain,s->x,s->z),s->z);
        Vec3 pillar=vadd(p,V3(0,1,0)),shock=vadd(p,V3(0,.3f,0));source_vfx_emit(g,SV_PILLAR,SV_GOLD,pillar,pillar,3,1.6f,0);source_vfx_emit(g,SV_SHOCK,SV_GOLD,shock,shock,18,1.4f,0);source_vfx_emit(g,SV_FLASH,SV_GOLD,pillar,pillar,.5f,.9f,0);
        game_burst(g,p,RGB(1,.76f,.35f),24);
        char event[96];snprintf(event,sizeof event,"%s is restored!",s->title);
        chronicle_player(g,-1,200+k,event);game_history(g,event);game_notice_for(g,event,7);
    }
    if(done&&(!g->pilgrimage.enabled||g->pilgrimage.witness)){unsigned n=0;for(uint32_t m=g->shrine_solved;m;m&=m-1)n++;
        magic_promote(g,n>=4?5:1+n);}
}
bool landmarks_bunbuku_interact(Game *g){
    if(!g->terrain->reference_grid||g->mode!=STORY||xzdist(g->hero.body.pos,V3(5,0,3))>=3.4f)return false;
    g->source_story_flags|=1;
    return true;
}
bool landmarks_bunbuku_drum(Game *g){
    if(!g->terrain->reference_grid||g->mode!=STORY||!(g->shrine_solved&4u)||
        (g->source_story_flags&2)||xzdist(g->hero.body.pos,V3(5,0,3))>=6.5f)return false;
    g->source_story_flags|=2;g->deeds.praise+=3;
    game_history(g,"The closing parenthesis is free.");game_notice_for(g,"BONG! The closing parenthesis is free.",7);return true;
}
bool landmarks_source_ring_open(const Game *g,int k){
    if(k<0||k>=INK_RING_COUNT||(g->ring_cleared&(1u<<k)))return false;
    const SourceRingGate *r=source_ring_gates+k;
    unsigned flags=g->source_story_flags|(g->deeds.won?4:0);
    return (g->shrine_solved&r->shrines)==r->shrines&&(flags&r->flags)==r->flags;
}
static int source_active_ring(const Game *g){
    uint32_t active=g->ring_started&~g->ring_cleared;
    for(int k=0;k<INK_RING_COUNT;k++)if(active&(1u<<k))return k;
    return -1;
}
void landmarks_ring_clamp(Game *g){
    if(!g->terrain->reference_grid||g->mode!=STORY)return;
    int k=source_active_ring(g);if(k<0)return;
    const InkRingDef *r=ink_rings+k;Body *b=&g->hero.body;
    float dx=b->pos.x-r->x,dz=b->pos.z-r->z,dist=sqrtf(dx*dx+dz*dz),rad=r->radius-.8f;
    if(dist>rad){float ux=dx/dist,uz=dz/dist;
        b->pos.x=r->x+ux*rad;b->pos.z=r->z+uz*rad;
        float out=b->velocity.x*ux+b->velocity.z*uz;
        if(out>0){b->velocity.x-=out*ux;b->velocity.z-=out*uz;}
    }
}
void landmarks_ring_reset(Game *g){
    if(!g->terrain->reference_grid)return;
    uint32_t active=g->ring_started&~g->ring_cleared;
    if(!active)return;
    for(int i=0;i<g->creature_count;i++){Creature *c=g->creatures+i;
        if(c->shrine>=32&&c->shrine<32+INK_RING_COUNT&&(active&(1u<<(c->shrine-32))))c->alive=false;
    }
    for(int k=0;k<INK_RING_COUNT;k++)if(active&(1u<<k)){g->ring_wave[k]=0;g->source_ring_lull[k]=0;}
    g->ring_started&=~active;g->source_ring_lull_mask&=~active;
    for(int i=0;i<MAX_PROJECTILES;i++)g->shots[i].active=false;
}
static bool source_spawn_wave(Game *g,int k,int wave){
    int need=(k==6&&wave==1),free=MAX_CREATURES-g->creature_count;
    const size_t n=sizeof source_ring_spawns/sizeof *source_ring_spawns;
    for(size_t j=0;j<n;j++)need+=source_ring_spawns[j].ring==k&&source_ring_spawns[j].wave==wave;
    for(int j=0;j<g->creature_count;j++)free+=!g->creatures[j].alive&&!g->life_journey[j]&&source_foe_dying_age(g,g->creatures+j)<0;
    if(free<need)return false;
    Vec3 p=V3(ink_rings[k].x,0,ink_rings[k].z);
    if(k==6&&wave==1){Creature *body=game_spawn(g,KAKKO_BODY,p,false,false,-1);if(body)body->shrine=32+k;}
    unsigned head_index=0;
    for(size_t j=0;j<n;j++){
        const SourceRingSpawn *s=source_ring_spawns+j;if(s->ring!=k||s->wave!=wave)continue;
        Creature *c=game_spawn(g,s->species,V3(s->x,0,s->z),true,false,-1);
        if(c){c->shrine=32+k;if(s->species==OPEN_PARENTHESIS){c->role=head_index++;beast_anchor_head(c,p);}}
    }
    g->ring_started|=1u<<k;g->ring_wave[k]=wave;g->source_ring_lull_mask&=~(1u<<k);
    char text[96];snprintf(text,sizeof text,"%s: wave %d of %d",ink_rings[k].title,wave,ink_rings[k].wave_count);game_notice(g,text);
    return true;
}
static void source_ring_step(Game *g){
    int k=source_active_ring(g);
    if(k<0){
        for(k=0;k<INK_RING_COUNT;k++){
            const InkRingDef *r=ink_rings+k;
            if(landmarks_source_ring_open(g,k)&&xzdist(g->hero.body.pos,V3(r->x,0,r->z))<.78f*r->radius){
                source_spawn_wave(g,k,1);return;
            }
        }
        return;
    }
    const InkRingDef *r=ink_rings+k;
    for(int j=0;j<g->creature_count;j++){
        const Creature *c=g->creatures+j;
        if(c->shrine==32+k&&c->alive&&c->hostile){g->source_ring_lull_mask&=~(1u<<k);return;}
    }
    if(!(g->source_ring_lull_mask&(1u<<k))){g->source_ring_lull_mask|=1u<<k;g->source_ring_lull[k]=g->time;return;}
    if(g->time-g->source_ring_lull[k]<1.4f)return;
    if(g->ring_wave[k]<r->wave_count){source_spawn_wave(g,k,g->ring_wave[k]+1);return;}
    g->ring_cleared|=1u<<k;g->source_ring_lull_mask&=~(1u<<k);
    g->hero.coins+=r->coins;g->deeds.praise+=r->praise;
    int cap;hud_health(g,NULL,&cap);g->hero.hp=fminf(100,g->hero.hp+100.f*r->heal/cap);
    if(k==6){for(int i=0;i<g->creature_count;i++)if(g->creatures[i].species==KAKKO_BODY&&g->creatures[i].shrine==32+k&&g->creatures[i].alive)
        g->source_boss[i]=(SourceBossRuntime){.seed=g->creatures[i].seed,.id=source_actor_identity(g,&g->creatures[i])?source_actor_identity(g,&g->creatures[i]):++g->source_boss_serial,.phase=BOSS_DYING,.at=g->time,.duration=2.5f};
        deeds_note(g,DEED_EVENT_WIN,1);}
    char text[96];snprintf(text,sizeof text,"%s cleared! +%d mon, +%d praise.",r->title,r->coins,r->praise);game_history(g,text);game_notice(g,text);
    deeds_refresh(g);
}
static bool shrine_done(Game const *g,int idx){
    int n=0;
    for(int i=0;i<g->object_count;i++){
        WorldObject const *o=&g->objects[i];if(o->shrine!=idx+1||o->role==SHRINE_PLINTH||o->kind==OBJECT_WATER)continue;n++;
        if(!o->active)return false;
        if(o->kind==OBJECT_LANTERN&&o->radiance<.5f)return false;
        if(o->kind==OBJECT_SPROUT&&o->growth<.5f)return false;
        if(o->kind==OBJECT_STONE){bool on=false;for(int k=0;k<g->object_count;k++){WorldObject const *p=&g->objects[k];
            if(p->role==SHRINE_PLINTH&&p->shrine==o->shrine&&xzdist(p->body.pos,o->body.pos)<.8f)on=true;}
            if(!on)return false;
        }
    }
    for(int i=0;i<g->creature_count;i++){const Creature *c=&g->creatures[i];if(c->shrine==idx+1&&c->alive&&((g->seed&&!g->terrain->reference_grid)?c->hostile:c->harmony<1))return false;}
    return n>0;
}
void landmarks_tick(Game *g){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    if(g->terrain->reference_grid){
        if(g->mode==STORY){
            landmarks_source_shrine_step(g);magic_progression_step(g);
            const Pilgrimage *p=&g->pilgrimage;
            bool campaign=p->enabled&&!p->finished&&!p->accord&&!p->witness;
            bool witness_battle=p->enabled&&p->witness&&p->started&&!p->accomplished&&!p->finished;
            if(!campaign&&!witness_battle)source_ring_step(g);
        }
        return;
    }
    for(int k=0;k<SHRINE_COUNT;k++)if(!(g->shrine_solved&(1u<<k))&&(g->shrine_solved&shrine_defs[k].prerequisite)==shrine_defs[k].prerequisite&&shrine_done(g,k)){
        g->shrine_solved|=1u<<k;g->hero.xp+=8;g->hero.coins+=8;g->colours+=1;
        char event[96];snprintf(event,sizeof event,"%s restored.",shrine_defs[k].title);chronicle_player(g,-1,200+k,event);game_history(g,event);game_notice(g,event);
    }
    magic_progression_step(g);
    for(int k=0;g->mode!=SANDBOX&&k<INK_RING_COUNT;k++){
        const InkRingDef *r=&ink_rings[k];Vec3 p=V3(r->x,terrain_height(g->terrain,r->x,r->z),r->z);
        if(g->ring_cleared&(1u<<k))continue;
        if(g->ring_started&(1u<<k)){
            bool remain=false;for(int i=0;i<g->creature_count;i++)
                if(g->creatures[i].shrine==32+k&&g->creatures[i].alive&&g->creatures[i].hostile)remain=true;
            if(remain)continue;
            if(g->ring_wave[k]>=r->wave_count){
                g->ring_cleared|=1u<<k;g->hero.coins+=r->coins;g->hero.xp+=6;
                g->deeds.praise+=r->praise;g->hero.hp=fminf(100,g->hero.hp+r->heal*8);
                if(k==6){for(int i=0;i<g->creature_count;i++)if(g->creatures[i].species==KAKKO_BODY&&g->creatures[i].shrine==32+k)g->creatures[i].alive=false;deeds_note(g,DEED_EVENT_WIN,1);}
                game_history(g,r->title);game_notice(g,"Ink Ring cleared.");deeds_refresh(g);
                continue;
            }
        }else if(xzdist(g->hero.body.pos,p)>r->radius)continue;
        if(xzdist(g->hero.body.pos,p)>r->radius+5)continue;
        InkWave w=r->waves[g->ring_wave[k]];
        int total=w.count[0]+w.count[1]+w.count[2],made=0;
        if(k==6&&g->ring_wave[k]==0){Creature *body=game_spawn(g,KAKKO_BODY,p,false,false,-1);if(body)body->shrine=32+k;}
        for(int group=0;group<3;group++)for(int j=0;j<w.count[group];j++){
            float angle=made*LEAF_TAU/fmaxf(1,total)+g->ring_wave[k]*.31f;
            Vec3 q=vadd(p,V3(sinf(angle)*6,0,cosf(angle)*6));
            Creature *c=game_spawn(g,w.species[group],q,true,false,-1);
            if(c){c->shrine=32+k;if(w.species[group]==OPEN_PARENTHESIS)beast_anchor_head(c,p);made++;}
        }
        if(made){g->ring_started|=1u<<k;g->ring_wave[k]++;char text[96];snprintf(text,sizeof text,"%s: wave %d of %d",r->title,g->ring_wave[k],r->wave_count);game_notice(g,text);}
    }

}
/* Source fragment-model: portable scroll turns above the ground, with a
   spherical additive halo. The same discovery bit controls body, halo
   and light, so collection cannot leave a ghost light behind. */
bool landmark_fragment_light(const Game *g,int index,Vec3 *position){
    if(index<0||index>=landmarks_lore_total(g)||landmarks_lore_found(g,index)||
       (g->mode!=STORY&&g->mode!=SANDBOX))return false;
    LorePage l=landmarks_lore_page(g,index);
    *position=V3(l.x,terrain_height(g->terrain,l.x,l.z)+1.f,l.z);
    return true;
}
void landmark_fragment_glow(Mesh *mesh,const Game *g,Vec3 focus,float reach){
    for(int i=0;i<landmarks_lore_total(g);i++){
        Vec3 p;if(!landmark_fragment_light(g,i,&p)||xzdist(focus,p)>reach)continue;
        p.y-=.2f-.12f*sinf(g->time*2);
        size_t first=mesh->count;
        mesh_ellipsoid(mesh,p,V3(.65f,.65f,.65f),0,16,8,RGB(1,.9f,.5f));
        leaf_glow_style_range(mesh,first,.8f);
        p.y=terrain_height(g->terrain,p.x,p.z)+.06f;
        leaf_glow_annulus(mesh,p,.67f,.73f,NULL,NULL,RGB(1,.9f,.5f),.9f,true);
    }
}
void landmarks_draw(Mesh *m,const Game *g,Vec3 focus,float reach){
    if(g->mode!=STORY&&g->mode!=SANDBOX)return;
    for(int i=0;i<landmarks_lore_total(g);i++){
        Vec3 p;if(!landmark_fragment_light(g,i,&p)||xzdist(focus,p)>reach)continue;
        p.y-=.2f-.12f*sinf(g->time*2);
        float turn=g->time*1.1f;Vec3 side=vmul(V3(sinf(turn),0,cosf(turn)),.34f);
        size_t first=m->count;
        mesh_tube(m,vsub(p,side),vadd(p,side),.10f,.10f,12,RGB(.95f,.84f,.63f));
        mesh_ellipsoid(m,vadd(p,side),V3(.13f,.13f,.13f),0,12,6,RGB(.76f,.23f,.25f));
        mesh_ellipsoid(m,vsub(p,side),V3(.13f,.13f,.13f),0,12,6,RGB(.76f,.23f,.25f));
        mesh_surface_range(m,first,leaf_surface_preset("paper"),false);mesh_retain_color(m,first,1);
    }
    for(int k=0;k<g->object_count;k++){
        WorldObject const *o=&g->objects[k];if(o->role!=SHRINE_PLINTH||xzdist(focus,o->body.pos)>reach)continue;
        mesh_tube(m,o->body.pos,vadd(o->body.pos,V3(0,.1f,0)),.58f,.58f,24,RGB(.43f,.42f,.48f));
        mesh_ring(m,vadd(o->body.pos,V3(0,.105f,0)),.51f,.034f,24,RGB(.92f,.73f,.35f));
    }
    for(int k=0;g->mode!=SANDBOX&&k<INK_RING_COUNT;k++){
        const InkRingDef *r=&ink_rings[k];if(g->ring_cleared&(1u<<k)||xzdist(focus,V3(r->x,0,r->z))>reach)continue;
        for(int j=0;j<40;j++){float a=j*LEAF_TAU/40,b=(j+.82f)*LEAF_TAU/40;float x=r->x+sinf(a)*r->radius,z=r->z+cosf(a)*r->radius,x2=r->x+sinf(b)*r->radius,z2=r->z+cosf(b)*r->radius;
            mesh_tube(m,V3(x,terrain_height(g->terrain,x,z)+.05f,z),V3(x2,terrain_height(g->terrain,x2,z2)+.05f,z2),.025f,.025f,5,RGB(.45f,.30f,.66f));}
    }
}
