/* Build: cc -std=c11 examples/export_score.c Leaf/{score_io,audio,math}.c -lm -o leaf-score-export
   Use:   ./leaf-score-export OUTPUT_PREFIX [BIOME_NUMBER] */
#include "../Leaf/score_io.h"
#include <errno.h>
#include <stdlib.h>

static bool export_file(const char *path,const LeafScore *score,
                        const LeafScoreTiming *timing,int stem,bool midi) {
    FILE *out=fopen(path,"wb");
    if (!out) {
        perror(path);
        return false;
    }
    bool ok=midi ? leaf_score_write_midi(out,score,timing,480)
                 : leaf_score_write_wav(out,score,timing,48000,24,1.f,stem);
    if (fclose(out)!=0) ok=false;
    if (!ok) fprintf(stderr,"Incomplete score export: %s\n",path);
    return ok;
}
int main(int argc,char **argv) {
    if (argc<2 || argc>3) {
        fprintf(stderr,"Usage: %s OUTPUT_PREFIX [BIOME_NUMBER]\n",argv[0]);
        return 2;
    }
    int biome=0;
    if (argc==3) {
        char *end;
        errno=0;
        long v=strtol(argv[2],&end,10);
        if (errno || end==argv[2] || *end || v<0 || v>LEAF_REGION_WILDS) {
            fputs("Unknown biome number.\n",stderr);
            return 2;
        }
        biome=(int)v;
    }
    LeafScore score={0};
    leaf_score_valley(&score,biome,false);
    LeafScoreTiming timing={0};
    char path[1024];
    int n=snprintf(path,sizeof path,"%s.mid",argv[1]);
    if (n<0 || (size_t)n>=sizeof path || !export_file(path,&score,&timing,-1,true)) return 1;
    n=snprintf(path,sizeof path,"%s-mix.wav",argv[1]);
    if (n<0 || (size_t)n>=sizeof path || !export_file(path,&score,&timing,-1,false)) return 1;
    bool used[LEAF_INSTRUMENT_COUNT]={0};
    for (int i=0;i<score.count;i++) used[score.notes[i].instrument]=true;
    for (int i=0;i<LEAF_INSTRUMENT_COUNT;i++) {
        if (!used[i]) continue;
        n=snprintf(path,sizeof path,"%s-%s.wav",argv[1],leaf_score_stem_name((LeafInstrument)i));
        if (n<0 || (size_t)n>=sizeof path || !export_file(path,&score,&timing,i,false)) return 1;
    }
    return 0;
}
