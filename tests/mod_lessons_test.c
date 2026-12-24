#include "../Tanuki/mod_api.h"
#include "../Tanuki/mod_lessons.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct {float time;int view;float x,z;int step,finished;} LessonOracle;
#include "r39_mod_lessons_fixture.h"
static const char *mod_source=
"mod schoolhouse { api = 8; subsystem training {"
"lesson path { title = \"Custom course\"; description = \"Native coach callback oracle\";"
"step near { text = \"Approach the marker.\"; mode = play; marker = (2,3); done near (2,3,.75); }"
"step draw { text = \"Open the page.\"; mode = draw; done elapsed .1; } }"
"lesson lamps { title = \"Light practice lamps\"; prop lantern (-1,0); prop lantern (1,0);"
"step light { text = \"Cast a spell to light both lamps.\"; keys = \"Cast\";"
"recipe = \"inscribe Light\\nradiance of all-lanterns becomes 1\"; school = mandala; mode = play;"
"begin darken; begin refill; done event cast; done all-lit; } }"
"} }";
int main(void){
    ModRegistry*r=calloc(1,sizeof *r);Game*g=calloc(1,sizeof *g);Terrain*t=calloc(1,sizeof *t);assert(r&&g&&t);
    char error[160];
    if(!mod_compile(r,mod_source,error)){fprintf(stderr,"ModC lesson parse: %s\n",error);return 2;}
    assert(r->lessons.count==2);
    assert(mod_lesson_count(&r->lessons,mod_active_mask(r))==2);
    const char *bad="mod refused { api = 7; subsystem training { lesson bad { title = \"Bad\"; step fail { text = \"Send\"; done elapsed 1; } } } }";
    assert(!mod_compile(r,bad,error)&&r->lessons.count==2&&r->count==1);
    const char *bad_pred="mod invalid { api = 8; subsystem training { lesson bad { title = \"Bad\"; step fail { text = \"Send\"; done mutate-save; } } } }";
    assert(!mod_compile(r,bad_pred,error)&&r->lessons.count==2);
    game_init(g,t,12345,TANUKI,TRAINING);Training coach={0};
    const ModLesson *lesson=mod_lesson_at(&r->lessons,mod_active_mask(r),0);
    assert(lesson&&strcmp(lesson->id,"schoolhouse.path")==0);
    training_start_custom(&coach,g,lesson);assert(!coach.finished&&training_step(&coach));
    Vec3 marker;assert(training_marker(&coach,g,&marker)&&fabsf(marker.x-2)<.001f&&fabsf(marker.z-3)<.001f);
    float time=0;
    for(unsigned k=0;k<sizeof r39_lesson_oracle/sizeof *r39_lesson_oracle;k++){
        const LessonOracle*q=r39_lesson_oracle+k;
        g->hero.body.pos=V3(q->x,0,q->z);TrainingFrame f={.view=(TrainingView)q->view};
        training_update(&coach,g,&f,q->time-time);time=q->time;
        if(coach.index!=q->step||coach.finished!=(bool)q->finished){fprintf(stderr,"Coach divergence at row %u: %d %d expected %d %d\n",k,coach.index,coach.finished,q->step,q->finished);return 2;}
    }
    assert(mod_lesson_completed(&coach.custom_done,lesson->id)&&mod_lesson_progress_valid(&coach.custom_done));
    ModLessonProgress copy={0};mod_lesson_progress_merge(&copy,&coach.custom_done);
    assert(mod_lesson_completed(&copy,lesson->id));
    lesson=mod_lesson_at(&r->lessons,mod_active_mask(r),1);training_start_custom(&coach,g,lesson);
    assert(g->object_count==2&&g->objects[0].kind==OBJECT_LANTERN&&g->objects[0].radiance==0);
    assert(coach.custom_clear_page&&training_recipe_school(&coach)==MANDALA);
    TrainingFrame f={.view=TRAIN_PLAY,.source=training_step(&coach)->recipe};
    assert(!training_update(&coach,g,&f,.7f));
    g->hero.body.pos=V3(0,0,-1);Spell spell;SpellError e;assert(spell_compile(MANDALA,f.source,&spell,&e));
    if(!spell_cast(g,&spell,&e)){fprintf(stderr,"Practice spell: %s\n",e.message);return 2;}
    f.events=TRAIN_CAST;f.cast_source=f.source;
    assert(training_update(&coach,g,&f,.1f)&&coach.finished);
    assert(mod_lesson_completed(&coach.custom_done,lesson->id));
    r->mods[0].enabled=false;assert(!mod_lesson_count(&r->lessons,mod_active_mask(r)));
    printf("API8 custom lesson: source-coach oracle (%zu ticks), real practice props, native cast, mode/dwell predicates, recipe, marker, persistent stable completion and activation.\n",sizeof r39_lesson_oracle/sizeof *r39_lesson_oracle);
    free(r);free(g);free(t);return 0;
}
