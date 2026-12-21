#include "../Leaf/frame_plan.h"
#include "../Tanuki/models.h"
#include "../Leaf/deform.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    LeafFrameView v={V3(0,1,0),V3(0,0,1),V3(1,0,0),V3(0,1,0),1.f,.56f,720};
    LeafFrameSubject subjects[]={
        {.id=5,.key=33,.center=V3(0,1,18),.radius=1},
        {.id=8,.key=29,.center=V3(0,1,5),.radius=1},
        {.id=2,.key=1,.center=V3(0,1,-10),.radius=1,.urgent=true},
        {.id=9,.key=99,.center=V3(0,1,20),.radius=1,.important=true}
    };
    for(int i=0;i<4;i++)leaf_frame_subject(&subjects[i],v);
    assert(!subjects[2].visible&&subjects[1].pixels>subjects[0].pixels);
    leaf_frame_sort(subjects,4);
    assert(subjects[0].id==9&&subjects[1].id==8&&subjects[3].id==2);
    LeafFrameLod h={0};LeafFrameSubject s={.key=1,.visible=true,.pixels=112};
    assert(leaf_frame_detail(&s,&h,true,0)==2);
    s.pixels=99;assert(leaf_frame_detail(&s,&h,true,0)==2);
    s.key=2;assert(leaf_frame_detail(&s,&h,true,0)==1);
    s.pixels=500;assert(leaf_frame_detail(&s,&h,true,170000)==1);
    assert(leaf_frame_detail(&s,&h,true,310000)==0);
    s.important=true;assert(leaf_frame_detail(&s,&h,true,310000)==2);
    Mesh ink={0},plain={0};
    LeafFrameStats stat=leaf_frame_budget(true);stat.ink_budget=6;
    Vertex p[3]={{.position={1,0,0}},{.position={2,0,0}},{.position={3,0,0}}};
    assert(mesh_append_vertices(&ink,p,3));
    assert(leaf_frame_commit(&stat,&ink,&plain,&ink,0,2,&s));
    assert(mesh_append_vertices(&ink,p,3)&&mesh_append_vertices(&ink,p,3));
    assert(leaf_frame_commit(&stat,&ink,&plain,&ink,3,1,&s));
    assert(ink.count==3&&plain.count==6&&stat.ink_vertices==3&&stat.plain_vertices==6);
    mesh_free(&ink);mesh_free(&plain);
    Creature c={.species=FOX,.habitat=1,.age=300};size_t counts[3];Bounds bounds[3];
    for(int i=0;i<3;i++){
        assert(model_wildlife_detail(&ink,&c,(ModelRoot){V3(0,0,0),0,1},.7f,.6f,i,NULL));
        counts[i]=ink.count;assert(mesh_bounds(&ink,&bounds[i]));mesh_clear(&ink);
    }
    assert(counts[0]<counts[1]&&counts[1]<counts[2]&&counts[0]<counts[2]*.5f);
    for(int i=0;i<2;i++)assert(vlen(vsub(bounds[i].max,bounds[2].max))<.12f&&vlen(vsub(bounds[i].min,bounds[2].min))<.12f);
    printf("Frame plan: conversation and on-screen subjects first, stable LOD, whole-actor budget. Fox %zu/%zu/%zu vertices.\n",counts[0],counts[1],counts[2]);
    mesh_free(&ink);
}
