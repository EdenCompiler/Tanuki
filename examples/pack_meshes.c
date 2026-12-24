#include "../Leaf/mesh_bank.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv){
    if(argc!=4){fprintf(stderr,"usage: leaf-pack INPUT OUTPUT 4|5|6\n");return 2;}
    LeafMeshBank *b=leaf_bank_open(argv[1]);
    if(!b){fprintf(stderr,"Invalid or unreadable mesh bank\n");return 1;}
    unsigned version=(unsigned)atoi(argv[3]);
    bool ok=leaf_bank_write(b,argv[2],version);
    if(ok)printf("%zu meshes: LMF%u -> LMF%u, exact data\n",leaf_bank_count(b),leaf_bank_version(b),version);
    leaf_bank_close(b);return ok?0:1;
}
