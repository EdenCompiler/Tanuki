#include "../Tanuki/chronicle.h"
#include "../Tanuki/journal.h"
#include "../Tanuki/life.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(void){
 Game*g=calloc(1,sizeof*g);Terrain*t=calloc(1,sizeof*t);assert(g&&t);
 game_init(g,t,7104,TANUKI,SANDBOX);
 assert(g->chronicle.initialized&&g->chronicle.landmark_count==6&&g->chronicle.town[0].founder);
 for(int n=0;n<220;n++){g->time+=20;game_economy(g);}
 int town=-1,inventions=0;for(int i=0;i<TOWN_COUNT;i++)if(g->chronicle.monuments[i].placed){town=i;break;}
 assert(town>=0);for(int i=0;i<g->chronicle.landmark_count;i++)inventions+=g->chronicle.landmarks[i].kind==CH_INVENTION;
 assert(inventions>=6&&g->chronicle.legend_count>0);
 unsigned permanent=g->chronicle.landmark_count;
 for(int i=0;i<300;i++){char note[80];snprintf(note,sizeof note,"Ordinary report %d",i);game_history(g,note);}
 assert(g->chronicle.recent_count==CHRONICLE_RECENT&&g->chronicle.landmark_count==permanent);
 uint32_t serial=UINT32_MAX;for(int i=0;i<chronicle_count(g,0);i++){const ChronicleEvent *e=chronicle_event(g,0,i);assert(e&&e->serial<serial);serial=e->serial;}
 HistoryMonument *m=&g->chronicle.monuments[town];g->hero.body.pos=m->pos;
 assert(chronicle_near(g,3)==town);assert(chronicle_occupied(g,m->pos,.2f));
 Mesh mesh={0};chronicle_models(&mesh,g,m->pos,30);assert(mesh.count>100&&!mesh.failed);
 Projectile shot={.pos=m->pos,.power=30};assert(chronicle_shot(g,&shot)&&m->hp==0);
 assert(chronicle_near(g,3)<0&&chronicle_count(g,town+2)>0&&g->chronicle.landmark_count>permanent);
 JournalEntry e;assert(journal_history_entry(g,town+2,0,&e)&&strstr(e.detail,"destroyed"));
 assert(game_save(g,"build/history-save.bin")&&game_load(g,t,"build/history-save.bin"));
 assert(g->chronicle.monuments[town].placed&&!g->chronicle.monuments[town].hp&&g->chronicle.landmark_count>permanent);
 remove("build/history-save.bin");mesh_free(&mesh);
 printf("Chronicle: 6 founding records, %d attributed inventions, %u legends and %u permanent landmarks; recent ring, ordering, monument damage and saved archive passed.\n",inventions,g->chronicle.legend_count,g->chronicle.landmark_count);
 free(g);free(t);
}
