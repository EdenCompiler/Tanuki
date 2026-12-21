#ifndef TANUKI_JOURNAL_H
#define TANUKI_JOURNAL_H
#include "mod_api.h"
typedef enum {
    JOURNAL_QUESTS,
    JOURNAL_LORE,
    JOURNAL_BESTIARY,
    JOURNAL_DEEDS,
    JOURNAL_MAP,
    JOURNAL_REPUTATION,
    JOURNAL_FOLK,
    JOURNAL_MAGIC,
    JOURNAL_HISTORY,
    JOURNAL_TAB_COUNT
} JournalTab;
typedef struct {
    char title[96], detail[512];
    bool complete;
} JournalEntry;
const char *journal_tab_name(int tab);
int journal_history_count(const Game *g,int filter);
bool journal_history_entry(const Game *g,int filter,int index,JournalEntry *out);
int journal_count(const Game *g, const ModRegistry *mods, int tab);
bool journal_entry(const Game *g, const ModRegistry *mods, int tab, int index, JournalEntry *out);
#endif
