/* Standalone exporter: make unit-export && ./build/leaf-unit-export <dir> */
#include "../Leaf/shapes.h"
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    if(argc!=2||strlen(argv[1])>900){fprintf(stderr,"Usage: %s <existing-directory>\n",argv[0]);return 1;}
    LeafModelCatalogue db={0};
    if(!leaf_unit_catalogue(&db))return 2;
    int result=0;
    for(unsigned i=0;i<LEAF_UNIT_COUNT;i++){
        char key[64],path[1024];leaf_unit_name(i,key);
        const LeafIndexedMesh *mesh=catalogue_mesh(&db,key);
        if(!mesh){result=2;break;}
        snprintf(path,sizeof path,"%s/%s.obj",argv[1],key);
        FILE *f=fopen(path,"w");if(!f){result=2;break;}
        bool ok=indexed_write_obj(mesh,f,NULL);if(fclose(f)||!ok){result=2;break;}
        printf("%s: %zu vertices, %zu triangles\n",key,mesh->vertex_count,mesh->index_count/3);
    }
    catalogue_destroy(&db);return result;
}
