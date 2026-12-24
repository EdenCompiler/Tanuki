/* cc -std=c11 tests/score_io_test.c Leaf/{score_io,audio,math}.c -lm -o /tmp/test-score-io */
#include "../Leaf/score_io.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static uint32_t value(const unsigned char *p,int count,bool be) {
    uint32_t x=0;
    for(int i=0;i<count;i++) x=(x<<8)|p[be?i:count-i-1];
    return x;
}
static bool has(const unsigned char *bytes,size_t size,const unsigned char *pattern,size_t n) {
    for(size_t i=0;i+n<=size;i++) if (!memcmp(bytes+i,pattern,n)) return true;
    return false;
}
int main(void) {
    LeafScore s={0};
    leaf_score_init(&s,120,2);
    assert(leaf_score_note(&s,LEAF_PIANO,.1f,.6f,60,.8f,-.3f));
    assert(leaf_score_note(&s,LEAF_HARP,1,.7f,65,.8f,.15f));
    LeafTempoPoint pts[]={{1,60}};
    LeafScoreTiming t={pts,1,3,8};
    FILE *wav=tmpfile(),*rep=tmpfile(),*stem=tmpfile(),*midi=tmpfile();
    assert(wav&&rep&&stem&&midi);
    assert(leaf_score_write_wav(wav,&s,&t,8000,24,.25f,-1));
    assert(leaf_score_write_wav(rep,&s,&t,8000,24,.25f,-1));
    assert(leaf_score_write_wav(stem,&s,&t,8000,16,.25f,LEAF_HARP));
    assert(leaf_score_write_midi(midi,&s,&t,480));
    assert(!leaf_score_write_wav(wav,&s,&t,8000,32,0,-1));
    rewind(wav); rewind(rep); rewind(stem); rewind(midi);
    unsigned char a[128],b[128],head[44];
    assert(fread(head,1,44,wav)==44);
    assert(!memcmp(head,"RIFF",4) && !memcmp(head+8,"WAVEfmt ",8));
    assert(value(head+20,2,false)==1 && value(head+22,2,false)==2);
    assert(value(head+24,4,false)==8000 && value(head+34,2,false)==24);
    assert(value(head+40,4,false)==14000*6);
    rewind(wav);
    size_t n;
    while ((n=fread(a,1,sizeof a,wav))) {
        assert(n==fread(b,1,n,rep));
        assert(!memcmp(a,b,n));
    }
    assert(fread(head,1,44,stem)==44);
    assert(value(head+40,4,false)==14000*4 && value(head+34,2,false)==16);
    assert(!strcmp(leaf_score_stem_name(LEAF_HARP),"harp"));
    n=fread(a,1,sizeof a,midi);
    assert(n>=70 && !memcmp(a,"MThd",4));
    assert(value(a+8,2,true)==1 && value(a+10,2,true)==3 && value(a+12,2,true)==480);
    const unsigned char tempo[]={0xff,0x51,3,0x0f,0x42,0x40}, meter[]={0xff,0x58,4,3,3,24,8};
    const unsigned char piano[]={0x98,60,102};
    assert(has(a,n,tempo,sizeof tempo) && has(a,n,meter,sizeof meter) && has(a,n,piano,sizeof piano));
    fclose(wav);fclose(rep);fclose(stem);fclose(midi);
    puts("LeafScore: PCM16/24, aligned instrumental stem, deterministic dither, and Type-1 MIDI passed");
    return 0;
}
