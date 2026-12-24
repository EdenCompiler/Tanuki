#include "../Tanuki/poses.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
typedef struct{
    PokoPoseInput input;bool grounded;PokoPose pose;PokoLegSolution legs[4];SerpentJoints serpent;
    int bank,index;Vec3 tail_points[5];
} HeroRigFixture;
#include "r39_hero_rigs_fixture.h"
typedef struct {SourcePokoBody old,next;float time,dt;bool water,walk;SourcePokoContacts expected;} SourceContactFixture;
#include "r39_poko_contacts_fixture.h"
static float max_error;
static void near(float actual,float want,unsigned fixture,const char *channel){
    float e=fabsf(actual-want);if(e>max_error)max_error=e;
    if(e>3e-4f){fprintf(stderr,"fixture %u channel %s got %.7f expected %.7f\n",fixture,channel,actual,want);exit(2);}
}
static void vec(Vec3 a,Vec3 b,unsigned i,const char *name){near(a.x,b.x,i,name);near(a.y,b.y,i,name);near(a.z,b.z,i,name);}
static float oracle_floor(const void *context,float x,float z){(void)context;return -1.5f+.12f*x-.04f*z;}
static void test_contacts(void){
    SourcePokoContacts state={0};
    for(unsigned i=0;i<sizeof r39_contacts/sizeof *r39_contacts;i++){
        const SourceContactFixture *f=&r39_contacts[i];const SourcePokoContacts *expected=&f->expected;
        poko_source_contact_update(&state,f->old,f->next,oracle_floor,NULL,f->time,f->dt,f->water,f->walk);
        near(state.phase,expected->phase,i,"contact phase");near(state.turn,expected->turn,i,"contact turn");near(state.lean,expected->lean,i,"contact lean");near(state.last_step,expected->last_step,i,"contact beat time");
        assert(state.serial==expected->serial);
        for(unsigned j=0;j<4;j++){assert(state.feet[j].stance==expected->feet[j].stance);vec(state.feet[j].point,expected->feet[j].point,i,"contact point");vec(state.feet[j].origin,expected->feet[j].origin,i,"contact origin");}
    }
    printf("R39 contact replay: %zu frames, four feet each, including turn, takeoff, reset and waterwalk.\n",sizeof r39_contacts/sizeof *r39_contacts);
}
int main(void){
    test_contacts();
    for(unsigned i=0;i<sizeof r39_hero_fixtures/sizeof *r39_hero_fixtures;i++){
        const HeroRigFixture *f=&r39_hero_fixtures[i];PokoPose p=poko_pose(f->input);
#define CHECK_CHANNEL(NAME,DEFAULT) near(p.NAME,f->pose.NAME,i,#NAME);
        POKO_CHANNELS(CHECK_CHANNEL)
#undef CHECK_CHANNEL
        PokoLegSolution legs[4];poko_source_leg_solutions(p,NULL,NULL,legs);
        for(unsigned k=0;k<4;k++){
            vec(legs[k].hip,f->legs[k].hip,i,"poko hip");vec(legs[k].knee,f->legs[k].knee,i,"poko knee");vec(legs[k].ankle,f->legs[k].ankle,i,"poko ankle");
            near(legs[k].pitch,f->legs[k].pitch,i,"paw pitch");near(legs[k].yaw,f->legs[k].yaw,i,"paw yaw");near(legs[k].roll,f->legs[k].roll,i,"paw roll");
            near(vlen(vsub(legs[k].hip,legs[k].knee)),k<2?.20f:.25f,i,"thigh");near(vlen(vsub(legs[k].knee,legs[k].ankle)),k<2?.12f:.14f,i,"shin");
        }
        SerpentJoints j=serpent_pose_joints(p,f->input,true);
        vec(j.pelvis,f->serpent.pelvis,i,"pelvis");vec(j.chest,f->serpent.chest,i,"chest");vec(j.neck,f->serpent.neck,i,"neck");vec(j.tail,f->serpent.tail,i,"tail root");
        for(unsigned k=0;k<2;k++){
            vec(j.arms[k].shoulder,f->serpent.arms[k].shoulder,i,"shoulder");vec(j.arms[k].elbow,f->serpent.arms[k].elbow,i,"elbow");vec(j.arms[k].wrist,f->serpent.arms[k].wrist,i,"wrist");
        }
        SerpentFrame sf=serpent_pose_frame(p,f->input,true,f->grounded);
        assert(sf.bank==(SerpentBank)f->bank&&sf.index==(unsigned)f->index);
        for(unsigned k=0;k<5;k++)vec(serpent_pose_tail_point(sf.bank,sf.phase,k/4.f),f->tail_points[k],i,"tail point");
    }
    printf("R39 hero rig fixtures: %zu poses, 41 channels, 4 paws, 2 arms, 5 tail knots, max deviation %.8f\n",sizeof r39_hero_fixtures/sizeof *r39_hero_fixtures,max_error);
}
