/* Native procedural Leaf examples. Run make model-export and then
   ./build/leaf-model-export <existing-output-directory>. */
#include "../Leaf/showcase.h"
#include "../Leaf/topology.h"
#include <stdio.h>
#include <string.h>
static bool tga(const char *path,const uint8_t *rgba,unsigned width,unsigned height){
    FILE *f=fopen(path,"wb");if(!f)return false;
    uint8_t header[18]={0};header[2]=2;header[12]=width&255;header[13]=width>>8;
    header[14]=height&255;header[15]=height>>8;header[16]=32;header[17]=8;
    bool ok=fwrite(header,1,sizeof header,f)==sizeof header;
    for(size_t i=0;ok&&i<(size_t)width*height;i++){
        const uint8_t *p=rgba+4*i;uint8_t bgra[]={p[2],p[1],p[0],p[3]};ok=fwrite(bgra,1,4,f)==4;
    }
    return fclose(f)==0&&ok;
}
static bool export_textured(const char *dir,int index){
    LeafIndexedMesh m={0};LeafMaterialMaps maps={0};char path[1024],name[64];
    bool ok=leaf_showcase_indexed(&m,index)&&leaf_showcase_maps(&maps,index);
    if(!ok)goto done;
    snprintf(name,sizeof name,"leaf-%02d.mtl",index);
    snprintf(path,sizeof path,"%s/leaf-%02d.obj",dir,index);
    FILE *f=fopen(path,"w");if(!f){ok=false;goto done;}
    ok=indexed_write_obj(&m,f,name);if(fclose(f))ok=false;
    snprintf(path,sizeof path,"%s/%s",dir,name);
    f=fopen(path,"w");if(!f){ok=false;goto done;}
    fprintf(f,"newmtl leaf\nKd 1 1 1\nmap_Kd leaf-%02d-albedo.tga\n# Tangent normal / packed ORM supplied separately.\n",index);
    if(fclose(f))ok=false;
    const char *suffix[]={"albedo","normal","orm"};
    const uint8_t *data[]={maps.albedo,maps.normal,maps.orm};
    for(int i=0;ok&&i<3;i++){
        snprintf(path,sizeof path,"%s/leaf-%02d-%s.tga",dir,index,suffix[i]);
        ok=tga(path,data[i],maps.width,maps.height);
    }
    printf("%s: %zu indexed vertices, %zu triangles, three material maps\n",
        leaf_showcase_name(index),m.vertex_count,m.index_count/3);
done:
    indexed_free(&m);leaf_material_free(&maps);return ok;
}
int main(int argc,char **argv){
    if(argc!=2||strlen(argv[1])>900){fprintf(stderr,"Usage: %s <existing-output-directory>\n",argv[0]);return 1;}
    for(int i=0;i<leaf_showcase_count();i++){
        if(i==8||i==9){if(!export_textured(argv[1],i))return 2;continue;}
        if(i>=10){
            LeafIndexedMesh m={0};char path[1024];snprintf(path,sizeof path,"%s/leaf-%02d.obj",argv[1],i);
            if(!leaf_showcase_indexed(&m,i))return 2;
            FILE *f=fopen(path,"w");bool ok=f&&indexed_write_obj(&m,f,NULL);
            if(f&&fclose(f))ok=false;
            printf("%s: %zu indexed vertices, %zu triangles\n",leaf_showcase_name(i),m.vertex_count,m.index_count/3);
            indexed_free(&m);if(!ok)return 2;continue;
        }
        Mesh m={0};char path[1024];
        int length=snprintf(path,sizeof path,"%s/leaf-%02d.obj",argv[1],i);
        if(length<0||length>=(int)sizeof path||!leaf_showcase(&m,i))return 2;
        FILE *f=fopen(path,"w");
        if(!f){mesh_free(&m);return 2;}
        bool ok=mesh_write_obj(&m,f);
        if(fclose(f)||!ok){mesh_free(&m);return 2;}
        printf("%s: %zu triangles (%s)\n",leaf_showcase_name(i),m.count/3,path);
        mesh_free(&m);
    }
}
