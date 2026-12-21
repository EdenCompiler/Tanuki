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
#include <stdio.h>
#include <string.h>

const char *journal_tab_name(int t) {
    static const char *names[] = {"Quests", "Lore",       "Bestiary", "Ledger",
                                  "Map",    "Reputation", "Folk",     "Glyphcraft", "History"};
    return t >= 0 && t < JOURNAL_TAB_COUNT ? names[t] : "";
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
        return 1 + 3 + SHRINE_COUNT + (mods ? mods->quest_count : 0);
    case JOURNAL_LORE:
        count=landmarks_lore_count(g);
        for(int k=0;k<HERITAGE_COUNT;k++)count+=(g->heritage_seen&(1u<<k))!=0;
        return count;
    case JOURNAL_BESTIARY:
        for (int k = 0; k <= AMPERSAND; k++)
            count += is_foe(k);
        return count;
    case JOURNAL_DEEDS:
        return DEED_COUNT;
    case JOURNAL_MAP:
        return 1;
    case JOURNAL_REPUTATION:
        return TOWN_COUNT;
    case JOURNAL_FOLK:
        for (int k = 0; k < g->creature_count; k++)
            count += is_folk(&g->creatures[k]);
        return count;
    case JOURNAL_MAGIC:
        return 11;
    case JOURNAL_HISTORY:
        return journal_history_count(g,0);
    default:
        return 0;
    }
}
static int nth_lore(const Game *g, int n) {
    for (int k = 0; k < LORE_COUNT; k++)
        if (g->lore_found & (1u << k)) {
            if (!n--)
                return k;
        }
    return -1;
}
bool journal_entry(const Game *g, const ModRegistry *mods, int tab, int index, JournalEntry *out) {
    if (!out || index < 0 || index >= journal_count(g, mods, tab))
        return false;
    *out = (JournalEntry){0};
    if(tab==JOURNAL_HISTORY)return journal_history_entry(g,0,index,out);
    if (tab == JOURNAL_QUESTS) {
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
        int n = nth_lore(g,index);
        if(n<0) {
            index-=landmarks_lore_count(g);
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
        snprintf(out->title, sizeof out->title, "%s", lore_pages[n].title);
        snprintf(out->detail, sizeof out->detail, "%s", lore_pages[n].text);
        out->complete = true;
        return true;
    }
    if (tab == JOURNAL_BESTIARY) {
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
        snprintf(out->title, sizeof out->title, "%s", deed_defs[index].title);
        snprintf(out->detail, sizeof out->detail, "%s. Praise reward: %d.",
                 deed_defs[index].description, deed_defs[index].praise);
        out->complete = deeds_earned(g, (DeedId)index);
        return true;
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
