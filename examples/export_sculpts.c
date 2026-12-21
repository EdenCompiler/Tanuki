/* Usage: make sculpt-export && ./build/tanuki-sculpt-export <directory> [--high]
   Game sculpts are Leaf-generated geometry, not external source models. */
#include "../Tanuki/sculpts.h"
#include "../Leaf/deform.h"
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    if(argc<2||argc>3||strlen(argv[1])>900||(argc==3&&strcmp(argv[2],"--high"))){
        fprintf(stderr,"Usage: %s <existing-directory> [--high]\n",argv[0]);return 1;
    }
    bool lite=argc==2;int result=0;
    for(int i=0;i<SC_COUNT;i++){
        const Mesh *src=game_sculpt_mesh(i,lite);
        LeafIndexedMesh indexed={0};Bounds bounds;
        if(!src||!mesh_bounds(src,&bounds)||!indexed_from_mesh(&indexed,src,NULL,LEAF_UV_BOX,
           vmul(vadd(bounds.min,bounds.max),.5f),vsub(bounds.max,bounds.min))){result=2;break;}
        char path[1024];snprintf(path,sizeof path,"%s/%s.obj",argv[1],game_sculpt_name(i));
        FILE *f=fopen(path,"w");
        if(!f){indexed_free(&indexed);result=2;break;}
        bool ok=indexed_write_obj(&indexed,f,NULL);if(fclose(f)||!ok)result=2;
        printf("%s: %zu vertices, %zu triangles\n",game_sculpt_name(i),indexed.vertex_count,indexed.index_count/3);
        indexed_free(&indexed);if(result)break;
    }
    game_sculpt_destroy();return result;
}
