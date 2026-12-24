#include "score_io.h"
#include <stdlib.h>
#include <string.h>

enum { TIMING_LIMIT=256, MIDI_EVENT_LIMIT=LEAF_SCORE_NOTES*3+4 };
static const char *const names[]={"flute","strings","harp","bell","drum","oboe","marimba","bass","piano"};
const char *leaf_score_stem_name(LeafInstrument i) {
    return (unsigned)i<LEAF_INSTRUMENT_COUNT ? names[i] : NULL;
}
static bool valid(const LeafScore *s, const LeafScoreTiming *t) {
    if (!s || !isfinite(s->bpm) || s->bpm<4 || s->bpm>1500 ||
        !isfinite(s->length) || s->length<=0 || s->count<0 || s->count>LEAF_SCORE_NOTES)
        return false;
    if (t && t->tempo_count>TIMING_LIMIT) return false;
    if (t && t->tempo_count>0) {
        if (!t->tempo) return false;
        float previous=-1;
        for (size_t i=0;i<t->tempo_count;i++) {
            LeafTempoPoint p=t->tempo[i];
            if (!isfinite(p.beat) || p.beat<0 || p.beat<=previous || p.beat>s->length ||
                !isfinite(p.bpm) || p.bpm<4 || p.bpm>1500) return false;
            previous=p.beat;
        }
    }
    for (int i=0;i<s->count;i++) {
        LeafNote n=s->notes[i];
        if (!isfinite(n.beat) || n.beat<0 || n.beat>=s->length ||
            !isfinite(n.duration) || n.duration<=0 || !isfinite(n.beat+n.duration) ||
            !isfinite(n.pitch) || !isfinite(n.pan) || !isfinite(n.velocity) ||
            !isfinite(n.frequency) || n.frequency<=0 || !isfinite(n.left) || !isfinite(n.right) ||
            (unsigned)n.instrument>=LEAF_INSTRUMENT_COUNT) return false;
    }
    return true;
}
static double seconds(float beat, float bpm, const LeafScoreTiming *t) {
    double elapsed=0, from=0;
    for (size_t i=0;t && i<t->tempo_count && t->tempo[i].beat<beat;i++) {
        elapsed+=(t->tempo[i].beat-from)*60/bpm;
        from=t->tempo[i].beat;
        bpm=t->tempo[i].bpm;
    }
    return elapsed+(beat-from)*60/bpm;
}
static bool put(FILE *f, const void *b, size_t n) { return fwrite(b,1,n,f)==n; }
static bool integer(FILE *f, uint32_t x, int n, bool be) {
    unsigned char bytes[4];
    for (int i=0;i<n;i++) bytes[i]=(unsigned char)(x>>(8*(be?n-i-1:i)));
    return put(f,bytes,(size_t)n);
}
static uint32_t random_u32(uint32_t *rng) {
    uint32_t x=*rng;
    x^=x<<13; x^=x>>17; x^=x<<5;
    return *rng=x;
}
static int quantize(float v, int bits, uint32_t *rng) {
    int top=(1<<(bits-1))-1;
    double a=(random_u32(rng)>>8)*(1./16777216.);
    double b=(random_u32(rng)>>8)*(1./16777216.);
    double x=isfinite(v) ? fmin(1,fmax(-1,v))*top : 0;
    return (int)fmin(top,fmax(-top-1,round(x+a-b)));
}
bool leaf_score_write_wav(FILE *out, const LeafScore *s, const LeafScoreTiming *t,
                          int rate, int bits, float tail, int stem) {
    if (!out || !valid(s,t) || (bits!=16 && bits!=24) || rate<8000 || rate>192000 ||
        !isfinite(tail) || tail<0 || tail>60 || stem<-1 || stem>=LEAF_INSTRUMENT_COUNT)
        return false;
    double length=seconds(s->length,s->bpm,t);
    for (int i=0;i<s->count;i++) {
        LeafNote n=s->notes[i];
        double end=seconds(n.beat+n.duration,s->bpm,t);
        if (end>length) length=end;
    }
    length+=tail;
    int bytes=bits/8;
    double frames_exact=ceil(length*rate);
    if (frames_exact<1 || frames_exact>(UINT32_MAX-36)/(2*bytes)) return false;
    uint32_t frames=(uint32_t)frames_exact, size=frames*2*bytes;
    LeafAudio *a=calloc(1,sizeof *a);
    if (!a) return false;
    /* The realtime mixer needs only constant tempo: preintegrate the
       tempo map into seconds, then use one beat per second while rendering. */
    a->score.bpm=60;
    a->score.length=(float)length+1.f; /* preserve full level right through the rendered tail */
    a->score.one_shot=true;
    for (int i=0;i<s->count;i++) {
        LeafNote n=s->notes[i];
        if (stem>=0 && n.instrument!=(LeafInstrument)stem) continue;
        double start=seconds(n.beat,s->bpm,t);
        n.duration=(float)(seconds(n.beat+n.duration,s->bpm,t)-start);
        n.beat=(float)start;
        a->score.notes[a->score.count++]=n;
    }
    bool ok=put(out,"RIFF",4)&&integer(out,36+size,4,false)&&put(out,"WAVEfmt ",8)&&
        integer(out,16,4,false)&&integer(out,1,2,false)&&integer(out,2,2,false)&&
        integer(out,(uint32_t)rate,4,false)&&integer(out,(uint32_t)(rate*2*bytes),4,false)&&
        integer(out,(uint32_t)(2*bytes),2,false)&&integer(out,(uint32_t)bits,2,false)&&
        put(out,"data",4)&&integer(out,size,4,false);
    uint32_t rng=991;
    while (ok && frames) {
        float block[512*2];
        unsigned char pcm[512*6];
        int n=frames>512?512:(int)frames;
        leaf_audio_render(a,block,n,rate);
        for(int i=0;i<n*2;i++) {
            uint32_t x=(uint32_t)quantize(block[i],bits,&rng);
            for(int j=0;j<bytes;j++) pcm[i*bytes+j]=(unsigned char)(x>>(8*j));
        }
        ok=put(out,pcm,(size_t)n*2*bytes);
        frames-=(uint32_t)n;
    }
    free(a);
    return ok;
}

typedef struct {
    uint32_t tick;
    unsigned order, length;
    unsigned char bytes[7];
} MidiEvent;
static int order_events(const void *x, const void *y) {
    const MidiEvent *a=x,*b=y;
    if (a->tick!=b->tick) return a->tick<b->tick?-1:1;
    return (a->order>b->order)-(a->order<b->order);
}
static unsigned vlq(unsigned char *p,uint32_t n) {
    unsigned char reversed[4];
    unsigned count=0;
    do { reversed[count++]=(unsigned char)(n&127); n>>=7; } while (n && count<4);
    for(unsigned i=0;i<count;i++) p[i]=reversed[count-i-1]|(i+1<count?128:0);
    return count;
}
static bool midi_track(FILE *out,MidiEvent *ev,unsigned count) {
    unsigned char bytes[MIDI_EVENT_LIMIT*11+4];
    size_t at=0;
    uint32_t previous=0;
    qsort(ev,count,sizeof *ev,order_events);
    for (unsigned i=0;i<count;i++) {
        at+=vlq(bytes+at,ev[i].tick-previous);
        memcpy(bytes+at,ev[i].bytes,ev[i].length);
        at+=ev[i].length;
        previous=ev[i].tick;
    }
    memcpy(bytes+at,"\0\xff\x2f\0",4);
    return put(out,"MTrk",4)&&integer(out,(uint32_t)at+4,4,true)&&put(out,bytes,at+4);
}
static unsigned char midi_value(float value) {
    return (unsigned char)roundf(clampf(value,0.f,127.f));
}
static MidiEvent midi_tempo(uint32_t tick,float bpm) {
    uint32_t us=(uint32_t)round(60000000./bpm);
    return (MidiEvent){tick,0,6,{0xff,0x51,3,(unsigned char)(us>>16),
                                (unsigned char)(us>>8),(unsigned char)us}};
}
bool leaf_score_write_midi(FILE *out, const LeafScore *s, const LeafScoreTiming *t, unsigned ppq) {
    if (!out || !valid(s,t) || !ppq || ppq>32767 || (double)s->length*ppq>0x0ffffffe) return false;
    unsigned meter=t && t->meter_top ? t->meter_top : 4;
    unsigned denom=t && t->meter_bottom ? t->meter_bottom : 4, power=0;
    if (meter>255 || denom>128 || (denom&(denom-1))) return false;
    while ((1u<<power)<denom) power++;
    bool used[LEAF_INSTRUMENT_COUNT]={0};
    unsigned tracks=1;
    for(int i=0;i<s->count;i++) {
        LeafNote n=s->notes[i];
        if (((double)n.beat+n.duration)*ppq>0x0ffffffd) return false;
        if(!used[n.instrument]) { used[n.instrument]=true; tracks++; }
    }
    if (!put(out,"MThd",4)||!integer(out,6,4,true)||!integer(out,1,2,true)||
        !integer(out,tracks,2,true)||!integer(out,ppq,2,true)) return false;
    MidiEvent ev[MIDI_EVENT_LIMIT];
    unsigned count=0;
    ev[count++]=(MidiEvent){0,1,7,{0xff,0x58,4,(unsigned char)meter,(unsigned char)power,24,8}};
    if (!t || !t->tempo_count || t->tempo[0].beat>0) ev[count++]=midi_tempo(0,s->bpm);
    for(size_t i=0;t && i<t->tempo_count;i++)
        ev[count++]=midi_tempo((uint32_t)llround((double)t->tempo[i].beat*ppq),t->tempo[i].bpm);
    if (!midi_track(out,ev,count)) return false;
    static const unsigned char gm[]={73,48,46,14,0,68,12,33,0};
    for (unsigned inst=0;inst<LEAF_INSTRUMENT_COUNT;inst++) {
        if (!used[inst]) continue;
        unsigned ch=inst==LEAF_DRUM?9:inst;
        count=0;
        if (ch!=9) ev[count++]=(MidiEvent){0,0,2,{(unsigned char)(0xc0|ch),gm[inst]}};
        for(int i=0;i<s->count;i++) {
            LeafNote note=s->notes[i];
            if ((unsigned)note.instrument!=inst) continue;
            uint32_t tick=(uint32_t)llround((double)note.beat*ppq);
            float gate=note.articulation==LEAF_STACCATO?.64f:
                       (note.articulation==LEAF_NORMAL?.9f:1.f);
            uint32_t dur=(uint32_t)llround((double)note.duration*ppq*gate);
            unsigned char pitch=ch==9?(unsigned char)(note.pitch<45?36:note.pitch<58?38:42):
                                midi_value(note.pitch);
            ev[count++]=(MidiEvent){tick,2,3,{0xb0u|ch,10,midi_value((note.pan+1)*63.5f)}};
            ev[count++]=(MidiEvent){tick,3,3,{0x90u|ch,pitch,midi_value(fmaxf(1,note.velocity*127))}};
            ev[count++]=(MidiEvent){tick+(dur?dur:1),1,3,{0x80u|ch,pitch,0}};
        }
        if (!midi_track(out,ev,count)) return false;
    }
    return true;
}
