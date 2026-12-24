#include "elemental.h"
#include "chronicle.h"
#include "city.h"
#include "journal.h"
#include "story.h"
#include "community.h"
#include "dungeons.h"
#include "landmarks.h"
#include "bestiary.h"
#include "deeds.h"
#include "gear.h"
#include "magic.h"
#include <stdio.h>
#include <string.h>

const char *journal_tab_name(int t) {
    static const char *names[] = {"Objectives", "Lore", "Foes", "Ledger", "Map", "Reputation", "Residents", "Glyphs", "History"};
    return t >= 0 && t < JOURNAL_TAB_COUNT ? names[t] : "";
}
typedef struct {unsigned route,stage;const char *title,*detail;bool has_target;float x,z;} QuestPresentation;
#include "r39_quest_presentation.h"
static int campaign_route(const Game *g){
    if(!g->terrain->reference_grid||g->mode!=STORY||!g->pilgrimage.enabled)return -1;
    if(g->pilgrimage.accord)return 2;
    if(g->pilgrimage.witness)return pilgrimage_witness_demo(&g->pilgrimage)?3:-1;
    return g->pilgrimage.serpent?1:0;
}
static const QuestPresentation *campaign_quest(const Game *g,int index){
    int route=campaign_route(g);
    if(route<0||index<0)return NULL;
    for(size_t i=0;i<sizeof source_campaign_quests/sizeof *source_campaign_quests;i++)
        if(source_campaign_quests[i].route==(unsigned)route&&source_campaign_quests[i].stage==(unsigned)index)return source_campaign_quests+i;
    return NULL;
}
int journal_current_objective(const Game *g){
    if(campaign_route(g)<0||g->pilgrimage.finished)return -1;
    return campaign_quest(g,g->pilgrimage.stage)?g->pilgrimage.stage:-1;
}
void journal_objective_label(const Game *g,char *out,size_t size){
    int i=journal_current_objective(g);const QuestPresentation *q=campaign_quest(g,i);
    if(!q){snprintf(out,size,"%s",g->pilgrimage.finished?"Chapter complete. Explore freely.":"");return;}
    if(campaign_route(g)==2)snprintf(out,size,"%s",q->title);
    else snprintf(out,size,"%d/%u  %s",i+1,pilgrimage_route_length(&g->pilgrimage),q->title);
}
const char *journal_context_tip(const Game *g){
    const Pilgrimage *p=&g->pilgrimage;
    int route=campaign_route(g);
    if(route==3){
        static const char *const tips[]={"Enter to listen at the bell.","Follow the trail to the stone.","Follow the lakeside trail.",
            "Read the next standing stone.","Follow the trail to Bell Court.","Enter at the bell to choose."};
        return p->finished||p->stage>=6?"Chapter complete. Explore freely.":tips[p->stage];
    }
    if(route==0||route==1){
        const PilgrimageStage *s=pilgrimage_current(p);
        if(!s)return "All colors restored.";
        if(p->stage==1)return "Light the three lanterns (1)";
        switch(s->action){
            case PILGRIM_TALK:return "Follow path; Enter at witness";
            case PILGRIM_LIGHT:return "Light all lanterns (1)";
            case PILGRIM_BLOOM:return "Bloom all sleeping sprouts (2)";
            case PILGRIM_BATTLE:return "Follow trail to ink clearing";
            default:break;
        }
    }
    return pilgrimage_hint(p);
}
bool journal_objective_target(const Game *g,Vec3 *target){
    int i=journal_current_objective(g);
    const QuestPresentation *q=campaign_quest(g,i);
    if(!q||!q->has_target)return false;
    if(target)*target=pilgrimage_target(g,&g->pilgrimage);
    return true;
}
static bool is_folk(const Creature *c) {
    return c->alive && c->citizen && c->sapient;
}
static bool is_foe(int s) {
    return beast_spec((Species)s) != NULL;
}
int journal_count(const Game *g, const ModRegistry *mods, int tab) {
    int count = 0;
    switch (tab) {
    case JOURNAL_QUESTS:
        if(g->mode==SANDBOX&&g->terrain->reference_grid)return 3; /* Source optional ruin rows remain. */
        if(campaign_route(g)>=0)return pilgrimage_route_length(&g->pilgrimage);
        if(g->terrain->reference_grid&&g->mode==STORY&&(!g->pilgrimage.enabled||g->pilgrimage.witness)){
            size_t n;landmarks_source_quests(&n);return (int)n+3+(mods?mods->quest_count:0);
        }
        return 1 + 3 + SHRINE_COUNT + (mods ? mods->quest_count : 0);
    case JOURNAL_LORE:
        count=landmarks_lore_count(g);
        for(int k=0;k<HERITAGE_COUNT;k++)count+=(g->heritage_seen&(1u<<k))!=0;
        return count;
    case JOURNAL_BESTIARY:
        if(g->terrain->reference_grid&&g->mode==STORY){size_t n;deeds_source_guide(&n);return n;}
        for (int k = 0; k <= AMPERSAND; k++)
            count += is_foe(k);
        return count;
    case JOURNAL_DEEDS:
        return deeds_count(g)+(g->terrain->reference_grid&&g->mode==STORY?14:0);
    case JOURNAL_MAP:
        return 1;
    case JOURNAL_REPUTATION:
        return TOWN_COUNT;
    case JOURNAL_FOLK:
        for (int k = 0; k < g->creature_count; k++)
            count += is_folk(&g->creatures[k]);
        return count;
    case JOURNAL_MAGIC:
        return g->terrain->reference_grid&&g->mode==STORY?28:22;
    case JOURNAL_HISTORY:
        return journal_history_count(g,0);
    default:
        return 0;
    }
}
static bool source_quest_done(const Game *g,int k){
    switch(k){
    case 0:{int n=0;for(int j=0;j<g->object_count;j++)if(g->objects[j].kind==OBJECT_WITHERED){
        n++;if(!g->objects[j].active||g->objects[j].growth<1.f)return false;}return n>0;}
    case 1:return landmarks_lore_count(g)>=10;
    case 2:return (g->ring_cleared&(1u<<1))!=0;
    case 3:return (g->ring_cleared&(1u<<3))!=0;
    case 4:return (g->ring_cleared&(1u<<4))!=0;
    case 5:return (g->ring_cleared&(1u<<5))!=0;
    case 6:{uint32_t mask=0;for(int j=REGION_COMMA;j<=REGION_BARRENS;j++)mask|=1u<<j;return (g->exploration.visited&mask)==mask;}
    case 7:return (g->ring_cleared&0x7f80u)==0x7f80u;
    case 8:return (g->lore_found&0x0fffc000u)==0x0fffc000u;
    case 9:return (g->source_village_mask&63u)==63u;
    default:return g->pilgrimage.witness&&(g->pilgrimage.finished||g->pilgrimage.stage>k-10);
    }
}
static bool source_quest_entry(const Game *g,const ModRegistry *mods,int i,JournalEntry *out){
    size_t n;const SourceQuest *q=landmarks_source_quests(&n);
    if(i<(int)n){
        out->complete=source_quest_done(g,i);
        snprintf(out->title,sizeof out->title,"%s %s (optional)",out->complete?"x":" ",q[i].title);
        snprintf(out->detail,sizeof out->detail,"%s",q[i].text);
        return true;
    }
    i-=(int)n;
    if(i<3){
        bool done=dungeon_done(g,i),secret=dungeon_secret_found(g,i);
        snprintf(out->title,sizeof out->title,"%s: %s",done?"[x]":"[ ]",ruin_defs[i].name);
        snprintf(out->detail,sizeof out->detail,"Entrance: %.0f, %.0f. %s. %s\nRelic: %s. Hidden cache: %s.",
           ruin_defs[i].pos.x,ruin_defs[i].pos.z+22,dungeon_objective(g,i),
           done||secret?dungeon_lore(i):"Explore the ruins to uncover their history.",ruin_defs[i].relic,secret?"found":"undiscovered");
        out->complete=done;return true;
    }
    i-=3;if(!mods||i>=mods->quest_count)return false;
    snprintf(out->title,sizeof out->title,"%s",mods->quests[i].name);
    snprintf(out->detail,sizeof out->detail,"%s",mods->quests[i].description);
    out->complete=mod_quest_complete(g,mods->quests+i);return true;
}
bool journal_entry(const Game *g, const ModRegistry *mods, int tab, int index, JournalEntry *out) {
    if (!out || index < 0 || index >= journal_count(g, mods, tab))
        return false;
    *out = (JournalEntry){0};
    if(tab==JOURNAL_HISTORY)return journal_history_entry(g,0,index,out);
    if (tab == JOURNAL_QUESTS) {
        if(g->terrain->reference_grid&&g->mode==SANDBOX){
            if(index>=3)return false;
            out->complete=dungeon_done(g,index);
            snprintf(out->title,sizeof out->title,"%s: %s",out->complete?"[x]":"[ ]",ruin_defs[index].name);
            snprintf(out->detail,sizeof out->detail,"Entrance: %.0f, %.0f. %s. %s\nRelic: %s. Hidden cache: %s.",ruin_defs[index].pos.x,ruin_defs[index].pos.z+22,dungeon_objective(g,index),
                out->complete||dungeon_secret_found(g,index)?dungeon_lore(index):"Explore the ruins to uncover their history.",ruin_defs[index].relic,dungeon_secret_found(g,index)?"found":"undiscovered");return true;
        }
        const QuestPresentation *campaign=campaign_quest(g,index);
        if(campaign){
            out->complete=g->pilgrimage.finished||index<g->pilgrimage.stage;
            snprintf(out->title,sizeof out->title,"%s %s",out->complete?"x":" ",campaign->title);
            snprintf(out->detail,sizeof out->detail,"%s",campaign->detail);return true;
        }
        if(g->terrain->reference_grid&&g->mode==STORY&&(!g->pilgrimage.enabled||g->pilgrimage.witness))
            return source_quest_entry(g,mods,index,out);
        if (index == 0) {
            const PilgrimageStage *p = pilgrimage_current(&g->pilgrimage);
            snprintf(out->title, sizeof out->title, "%s", p ? p->title : "Write your own history");
            snprintf(out->detail, sizeof out->detail, "%s",
                     p ? pilgrimage_hint(&g->pilgrimage)
                       : "A failed summoning brought you to the valley. Explore, meet residents, "
                         "restore courts, develop spells and choose your own path.");
            out->complete = g->pilgrimage.finished;
            return true;
        }
        index--;
        if (index < 3) {
            snprintf(out->title, sizeof out->title, "%s", ruin_defs[index].name);
            snprintf(out->detail, sizeof out->detail, "%s. Reward: %s.",
                     dungeon_objective(g, index), ruin_defs[index].relic);
            return true;
        }
        index -= 3;
        if (index < SHRINE_COUNT) {
            snprintf(out->title, sizeof out->title, "%s", shrine_defs[index].title);
            snprintf(out->detail, sizeof out->detail, "%s", shrine_defs[index].hint);
            out->complete = (g->shrine_solved & (1u << index)) != 0;
            return true;
        }
        index -= SHRINE_COUNT;
        const ModQuest *q = &mods->quests[index];
        snprintf(out->title, sizeof out->title, "%s", q->name);
        snprintf(out->detail, sizeof out->detail, "%s", q->description);
        out->complete = mod_quest_complete(g, q);
        return true;
    }
    if (tab == JOURNAL_LORE) {
        bool source=g->terrain->reference_grid;
        int heritage_count=0;if(source)for(int k=0;k<HERITAGE_COUNT;k++)heritage_count+=(g->heritage_seen&(1u<<k))!=0;
        int n=source?(index<heritage_count?-1:landmarks_lore_nth(g,index-heritage_count)):landmarks_lore_nth(g,index);
        if(n<0) {
            if(!source)index-=landmarks_lore_count(g);
            for(int k=0;k<HERITAGE_COUNT;k++)if(g->heritage_seen&(1u<<k)) {
                if(index--)continue;
                snprintf(out->title,sizeof out->title,"%s",heritage_title(k));
                if(k%2)snprintf(out->detail,sizeof out->detail,"%s. %s. %d goods in the connected market. %s",
                    g->heritage_renewed&(1u<<k)?"Renewed":"Discovered",
                    heritage_attended(g,k)?"Worker attending":"Worker away",
                    heritage_stock(g,k),heritage_text(g,k));
                else snprintf(out->detail,sizeof out->detail,"%s. %s",
                    g->heritage_renewed&(1u<<k)?"Renewed":"Discovered",heritage_text(g,k));
                out->complete=(g->heritage_renewed&(1u<<k))!=0;
                return true;
            }
            return false;
        }
        LorePage p=landmarks_lore_page(g,n);
        snprintf(out->title, sizeof out->title, "%s", p.title);
        snprintf(out->detail, sizeof out->detail, "%s", p.text);
        out->complete = true;
        return true;
    }
    if (tab == JOURNAL_BESTIARY) {
        if(g->terrain->reference_grid&&g->mode==STORY){
            size_t n;const SourceGuide *guide=deeds_source_guide(&n);const SourceGuide *q=guide+index;
            unsigned count=g->source_defeated[q->species];
            if(count)snprintf(out->title,sizeof out->title,"%s (x%u)",q->title,count);
            else snprintf(out->title,sizeof out->title,"%s",q->title);
            char tail[80];if(count)snprintf(tail,sizeof tail,"Defeated %u time%s.",count,count==1?"":"s");else snprintf(tail,sizeof tail,"Not defeated yet.");
            snprintf(out->detail,sizeof out->detail,"%s  HP %.0f, hits for %.0f. %s",q->lore,q->hp,q->damage,tail);
            out->complete=true;return true;
        }
        for (int k = 0; k <= AMPERSAND; k++)
            if (is_foe(k) && !index--) {
                const BeastSpec *b = beast_spec((Species)k);
                snprintf(out->title, sizeof out->title, "%s", b->name);
                snprintf(out->detail, sizeof out->detail,
                         "Health %.0f. Damage %.0f. Movement speed %.1f. %s Watch its wind-up and "
                         "punish recovering enemies.",
                         b->hp, b->damage, b->speed,
                         b->boss ? "A powerful named foe of the valley."
                                 : "One of the valley's ink creatures.");
                return true;
            }
    }
    if (tab == JOURNAL_DEEDS) {
        if(g->terrain->reference_grid&&g->mode==STORY){
            if(index<14){
                static const char *title[]={"Time in the Hollow","Foes defeated","Spells cast","Spells in the spellbook","Cast from the spellbook","Claw swings","Belly drums","Times the moon turned back","Times fallen","Ink rings cleared","Shrines restored","Trees in bloom","Scraps of lore","Valley charted"};
                snprintf(out->title,sizeof out->title,"%s",title[index]);
                const DeedState *d=&g->deeds;
                switch(index){
                case 0:{unsigned s=(unsigned)g->time;if(s>=3600)snprintf(out->detail,sizeof out->detail,"%uh %02um",s/3600,(s%3600)/60);else snprintf(out->detail,sizeof out->detail,"%um %02us",s/60,s%60);break;}
                case 1:snprintf(out->detail,sizeof out->detail,"%u",d->foes);break;
                case 2:snprintf(out->detail,sizeof out->detail,"%u",d->casts);break;
                case 3:snprintf(out->detail,sizeof out->detail,"%d / 5",deeds_book_count(g));break;
                case 4:snprintf(out->detail,sizeof out->detail,"%u",d->book_casts);break;
                case 5:snprintf(out->detail,sizeof out->detail,"%u",d->claws);break;
                case 6:snprintf(out->detail,sizeof out->detail,"%u",d->drums);break;
                case 7:snprintf(out->detail,sizeof out->detail,"%u",d->rewinds);break;
                case 8:snprintf(out->detail,sizeof out->detail,"%u",d->falls);break;
                case 9:snprintf(out->detail,sizeof out->detail,"%d / %d",deeds_ring_count(g),deeds_ring_total(g));break;
                case 10:snprintf(out->detail,sizeof out->detail,"%d / 8",deeds_shrine_count(g));break;
                case 11:{int total,n=deeds_tree_count(g,&total);snprintf(out->detail,sizeof out->detail,"%d / %d",n,total);break;}
                case 12:snprintf(out->detail,sizeof out->detail,"%d / %d",landmarks_lore_count(g),landmarks_lore_total(g));break;
                case 13:snprintf(out->detail,sizeof out->detail,"%.0f%%",100*deeds_chart_fraction(g));break;
                }
                return true;
            }
            index-=14;
        }
        const DeedDef *def=deeds_definition(g,index);if(!def)return false;
        snprintf(out->title,sizeof out->title,"%s",def->title);
        snprintf(out->detail,sizeof out->detail,"%s. Praise reward: %d.",def->description,def->praise);
        out->complete=deeds_earned(g,(DeedId)index);return true;
    }
    if (tab == JOURNAL_MAP) {
        snprintf(out->title, sizeof out->title, "Kindred Atlas");
        snprintf(out->detail, sizeof out->detail,
                 "Open the atlas to study restored courts, roads and the inhabited regions.");
        return true;
    }
    if (tab == JOURNAL_REPUTATION) {
        const Town *v = &g->towns[index];
        snprintf(out->title, sizeof out->title, "%s", town_defs[index].name);
        snprintf(out->detail, sizeof out->detail,
                 "%s. Trust %d. Suspicion %d. Devotion %d. Population %d. %s",
                 town_defs[index].sector, v->trust, v->suspicion, v->devotion, v->population,
                 faith_tradition(index));
        return true;
    }
    if (tab == JOURNAL_FOLK) {
        for (int k = 0; k < g->creature_count; k++)
            if (is_folk(&g->creatures[k]) && !index--) {
                const Creature *c = &g->creatures[k];
                snprintf(out->title, sizeof out->title, "%s / %s", resident_name(c),
                         resident_job(c));
                snprintf(out->detail, sizeof out->detail, "%s. %s. %s. %s. Relationship %d. %s",
                         c->town >= 0 && c->town < TOWN_COUNT ? town_defs[c->town].name
                                                              : "Traveler",
                         resident_temperament(c), resident_rank(c),
                         c->handborn ? "Handborn" : "Firstborn", c->relation,
                         c->met ? "You have met." : "Talk to learn more.");
                out->complete = c->met;
                return true;
            }
    }
    if (tab == JOURNAL_MAGIC) {
        if(index>=22){
            int current=g->hero.rank;
            if(index==22){
                const GlyphRank *r=magic_rank_data(current);
                snprintf(out->title,sizeof out->title,"Glyphcraft R%d / 5",current);
                snprintf(out->detail,sizeof out->detail,"%s: %.0f ink; %d paid glyph%s per cast. Choose energy source, shape, mode, size, power and lifetime. READ/REWRITE manipulate existing matter. Hits interrupt casting.",r->name,g->hero.max_ink,r->paid_budget,r->paid_budget==1?"":"s");
                out->complete=true;return true;
            }
            static const char *lessons[]={
                "NOVICE: SEND-FIELD and BORROW-FIELD use small natural forces. Read lantern RADIANCE. Four ink.",
                "APPRENTICE: LAUNCH, TURN, MOVE, FEED fields; elemental reactions. GROWTH and MENDING remain available. Five ink.",
                "SCRIBE: RING and BEAM geometry; MANIFEST-FIELD and INK-FIELD, stronger but costly. Six ink.",
                "MOONWRIGHT: combine elements and controlled force, edit local atmosphere and momentum. Seven ink.",
                "COVENANT: strongest pure-ink constructs and full geometry. Eight ink; environmental manipulation remains cheaper."};
            int rank=index-22;
            snprintf(out->title,sizeof out->title,"Rank %d: %s",rank,magic_rank_data(rank)->name);
            snprintf(out->detail,sizeof out->detail,"%s",lessons[rank-1]);
            out->complete=rank<=current;return true;
        }
        if(index>=11){
            if(index==11){
                int n=0;for(int k=0;k<TRAVEL_CACHE_COUNT;k++)n+=(g->hero.travel_found>>k)&1u;
                snprintf(out->title,sizeof out->title,"Wayfarer %d / 7",n);
                snprintf(out->detail,sizeof out->detail,"Recover all seven treasure marks across the Hollow and four outer biomes to extend Tidewalk and Windstep by six seconds.");
                out->complete=magic_travel_master(g);return true;
            }
            if(index<=14){
                static const char *names[]={"Tidewalk","Windstep","Seekpath"};
                static const char *details[]={"Walk across water for 16 seconds. Return to your last bank if the ink fades. 2 ink; Rank 4. G casts.","Jump much higher and hold jump to sail on the leaf for 14 seconds. 2 ink; Rank 4. R casts.","Reveal nearby hidden treasure marks within 90 paces. 1 ink. T casts."};
                snprintf(out->title,sizeof out->title,"%s",names[index-12]);
                snprintf(out->detail,sizeof out->detail,"%s",details[index-12]);
                out->complete=index==14||g->hero.rank>=4||g->mode==SANDBOX;return true;
            }
            unsigned k=index-15,bit=1u<<k;
            const TravelCache *cache=magic_travel_caches+k;
            snprintf(out->title,sizeof out->title,"%s",g->hero.travel_known&bit?cache->name:"Undiscovered treasure");
            snprintf(out->detail,sizeof out->detail,"%s",g->hero.travel_found&bit?"Recovered. The reward is yours.":g->hero.travel_known&bit?cache->hint:"Explore the valley and cast SEEKPATH to reveal a nearby mark.");
            out->complete=(g->hero.travel_found&bit)!=0;return true;
        }
        if(index>=5){
            static const char *reaction_names[]={"Steam burst","Deep freeze","Conduction","Ice fracture"};
            static const char *hints[]={"Combine heat and wetness in either order. Steam splashes nearby foes.","Soak, then chill to consume water and freeze for 2.8 seconds.","Conduct electricity through soaked foes to chain up to three others.","Fracture frozen foes to break ice for increased damage."};
            if(index==5){snprintf(out->title,sizeof out->title,"Elemental mastery %d / 3",elemental_mastery(g));snprintf(out->detail,sizeof out->detail,"Discover three different reactions to learn Tempest and gain +1 maximum Ink in the adventure.");out->complete=elemental_mastery(g)>=3;return true;}
            if(index==10){snprintf(out->title,sizeof out->title,"Tempest");snprintf(out->detail,sizeof out->detail,"%s. Write tempest of nearest-wet becomes 1; 8 Ink and up to four soaked links.",elemental_tempest_available(g)?"Learned":"Locked until three reactions");out->complete=elemental_tempest_available(g);return true;}
            unsigned k=(unsigned)(index-6);if(k<4){snprintf(out->title,sizeof out->title,"%s",reaction_names[k]);snprintf(out->detail,sizeof out->detail,"%s",hints[k]);out->complete=(g->reactions&(1u<<k))!=0;return true;}
            return false;
        }
        static const char *names[] = {"Covenant Scribes", "Margin Weavers", "Natural forces",
                                      "Pure Ink", "Wayfarer"};
        static const char *notes[] = {
            "Mandala seals edit lawful properties. The Arcane DSL supports local words, bounded "
            "loops and queries.",
            "The travelling loom stretches threads through space. Weavers construct and combine "
            "fields with a separate language.",
            "Borrow elemental forces from the world. Natural effects are cheaper and depend on "
            "local conditions.",
            "Manifest effects from pure Ink when the environment cannot provide them. It is "
            "stronger but costs more.",
            "Read the valley, learn travel words and discover the waystones."};
        snprintf(out->title, sizeof out->title, "%s", names[index]);
        snprintf(out->detail, sizeof out->detail, "%s", notes[index]);
        return true;
    }
    return false;
}

int journal_history_count(const Game *g,int filter){return chronicle_count(g,filter)+(filter>=2&&filter<8?1:0);}
bool journal_history_entry(const Game *g,int filter,int index,JournalEntry *out){
    if(!out||index<0||index>=journal_history_count(g,filter))return false;
    *out=(JournalEntry){0};
    if(filter>=2&&filter<8){
        int town=filter-2;
        if(index==0){const Town *v=&g->towns[town];const ChronicleProfile *p=&g->chronicle.town[town];
            const HistoryMonument *m=&g->chronicle.monuments[town];char research[96];community_research_status(g,town,research,sizeof research);
            snprintf(out->title,sizeof out->title,"%s / Local archive",town_defs[town].name);
            snprintf(out->detail,sizeof out->detail,"%s. %d inhabitants. Founder: %s. %d inventions. %s. Memorial: %s. Births %u; settlers %u; deaths %u. The record survives even if the monument is lost.",
                city_tier(v->population),v->population,p->founder_name[0]?p->founder_name:"unrecorded",v->inventions,research,
                !m->placed?"not yet built":m->hp>0?"standing":"destroyed",p->births,p->settlers,p->deaths);
            out->complete=true;return true;}
        index--;
    }
    const ChronicleEvent *e=chronicle_event(g,filter,index);if(!e)return false;
    snprintf(out->title,sizeof out->title,"Day %u / %s / %s",e->day,chronicle_kind_name(e->kind),
        e->town>=0&&e->town<TOWN_COUNT?town_defs[e->town].name:"Valley");
    snprintf(out->detail,sizeof out->detail,"%s\n\nRecord #%u. %s.",e->text,e->serial,e->landmark?"Preserved landmark record":"Recent chronicle");
    out->complete=e->landmark;return true;
}
