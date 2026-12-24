#include "mesh_bank.h"
#include <stdlib.h>
#include <string.h>
#include <limits.h>

_Static_assert(sizeof(float)==4,"LMF requires binary32");
typedef struct {uint32_t count;size_t offset,length;unsigned width;uint32_t *data;} Buffer;
typedef struct {char *key;uint32_t v,i;} Entry;
struct LeafMeshBank {
    unsigned version;
    unsigned char *raw;
    size_t bytes,meta_at,meta_len,nv,ni,nm;
    Buffer *v,*i;
    Entry *mesh;
};
typedef struct {const unsigned char *p,*end;bool ok;} Reader;
static size_t left(Reader *r){return (size_t)(r->end-r->p);}
static const unsigned char *take(Reader *r,size_t n){
    if(!r->ok||n>left(r)){r->ok=false;return NULL;}
    const unsigned char *p=r->p;r->p+=n;return p;
}
static uint32_t word(const unsigned char *p){
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static uint32_t u32(Reader *r){const unsigned char *p=take(r,4);return p?word(p):0;}
static unsigned byte(Reader *r){const unsigned char *p=take(r,1);return p?*p:0;}
static bool skip(Reader *r,size_t n){return take(r,n)!=NULL;}
static bool count_ok(size_t n,size_t max){return n<=max;}
void leaf_bank_close(LeafMeshBank *b){
    if(!b)return;
    if(b->v)for(size_t n=0;n<b->nv;n++)free(b->v[n].data);
    if(b->i)for(size_t n=0;n<b->ni;n++)free(b->i[n].data);
    if(b->mesh)for(size_t n=0;n<b->nm;n++)free(b->mesh[n].key);
    free(b->v);free(b->i);free(b->mesh);free(b->raw);free(b);
}
static bool vertex_layout(LeafMeshBank *b,Reader *r,Buffer *v){
    v->count=u32(r);
    if(v->count%12||!count_ok(v->count,12000000))return false;
    v->offset=(size_t)(r->p-b->raw);
    if(b->version==4){if(!skip(r,4ull*v->count))return false;}
    else{
        uint32_t mask=u32(r);if(mask>=4096)return false;
        for(unsigned lane=0;lane<12;lane++){
            if(mask&(1u<<lane)){if(!skip(r,4))return false;}
            else{
                if(b->version==6&&byte(r)>2)return false;
                if(!skip(r,4ull*(v->count/12)))return false;
            }
        }
    }
    v->length=(size_t)(r->p-b->raw)-v->offset;return r->ok;
}
static bool index_layout(LeafMeshBank *b,Reader *r,Buffer *i){
    i->count=u32(r);i->width=byte(r);
    if(!count_ok(i->count,18000000)||i->count%3)return false;
    if(b->version==6&&i->width==0)i->length=u32(r);
    else if(i->width==2||i->width==4)i->length=(size_t)i->count*i->width;
    else return false;
    i->offset=(size_t)(r->p-b->raw);
    return skip(r,i->length);
}
LeafMeshBank *leaf_bank_read_memory(const void *bytes,size_t size){
    if(!bytes||size<20||size>268435456)return NULL;
    LeafMeshBank *b=calloc(1,sizeof *b);if(!b)return NULL;
    b->raw=malloc(size);if(!b->raw){leaf_bank_close(b);return NULL;}
    b->bytes=size;memcpy(b->raw,bytes,size);
    Reader r={b->raw,b->raw+size,true};
    uint32_t magic=u32(&r);if((magic&0x00ffffff)!=0x004d464c||(magic>>24)<0x34||(magic>>24)>0x36)goto fail;
    b->version=(magic>>24)-0x30;
    b->meta_len=u32(&r);b->meta_at=(size_t)(r.p-b->raw);if(!skip(&r,b->meta_len))goto fail;
    b->nv=u32(&r);if(!r.ok||b->nv>65536||b->nv>left(&r)/4)goto fail;
    b->v=calloc(b->nv?b->nv:1,sizeof *b->v);if(!b->v)goto fail;
    size_t total_words=0;
    for(size_t n=0;n<b->nv;n++){if(!vertex_layout(b,&r,b->v+n))goto fail;total_words+=b->v[n].count;if(total_words>32000000)goto fail;}
    b->ni=u32(&r);if(!r.ok||b->ni>65536||b->ni>left(&r)/5)goto fail;
    b->i=calloc(b->ni?b->ni:1,sizeof *b->i);if(!b->i)goto fail;
    for(size_t n=0;n<b->ni;n++){if(!index_layout(b,&r,b->i+n))goto fail;total_words+=b->i[n].count;if(total_words>32000000)goto fail;}
    b->nm=u32(&r);if(!r.ok||b->nm>65536||b->nm>left(&r)/12)goto fail;
    b->mesh=calloc(b->nm?b->nm:1,sizeof *b->mesh);if(!b->mesh)goto fail;
    for(size_t n=0;n<b->nm;n++){
        uint32_t len=u32(&r);if(!len||len>4096||len>left(&r))goto fail;
        const unsigned char *p=take(&r,len);if(!p||memchr(p,0,len))goto fail;
        Entry *e=b->mesh+n;e->key=malloc((size_t)len+1);if(!e->key)goto fail;
        memcpy(e->key,p,len);e->key[len]=0;e->v=u32(&r);e->i=u32(&r);
        if(e->v>=b->nv||e->i>=b->ni||!r.ok)goto fail;
    }
    if(!r.ok||left(&r))goto fail;
    return b;
fail:leaf_bank_close(b);return NULL;
}
LeafMeshBank *leaf_bank_open(const char *path){
    if(!path)return NULL;FILE *f=fopen(path,"rb");if(!f)return NULL;
    if(fseek(f,0,SEEK_END)){fclose(f);return NULL;}
    long n=ftell(f);if(n<20||n>268435456||fseek(f,0,SEEK_SET)){fclose(f);return NULL;}
    unsigned char *p=malloc((size_t)n);if(!p){fclose(f);return NULL;}
    LeafMeshBank *b=NULL;
    if(fread(p,1,(size_t)n,f)==(size_t)n)b=leaf_bank_read_memory(p,(size_t)n);
    fclose(f);free(p);return b;
}
unsigned leaf_bank_version(const LeafMeshBank *b){return b?b->version:0;}
size_t leaf_bank_count(const LeafMeshBank *b){return b?b->nm:0;}
const char *leaf_bank_key(const LeafMeshBank *b,size_t n){return b&&n<b->nm?b->mesh[n].key:NULL;}
static bool decode_vertices(LeafMeshBank *b,Buffer *v){
    if(v->data)return true;
    uint32_t *out=malloc((v->count?v->count:1)*sizeof *out);if(!out)return false;
    Reader r={b->raw+v->offset,b->raw+v->offset+v->length,true};
    size_t n=v->count/12;
    if(b->version==4){for(size_t j=0;j<v->count;j++)out[j]=u32(&r);}
    else{
        unsigned mask=u32(&r);
        for(unsigned lane=0;lane<12;lane++){
            if(mask&(1u<<lane)){uint32_t val=u32(&r);for(size_t j=0;j<n;j++)out[12*j+lane]=val;}
            else{
                unsigned mode=b->version==6?byte(&r):0;const unsigned char *p=take(&r,n*4);
                if(!p||mode>2){free(out);return false;}
                uint32_t prev=0;
                for(size_t j=0;j<n;j++){
                    uint32_t code=(uint32_t)p[j]|(uint32_t)p[n+j]<<8|(uint32_t)p[2*n+j]<<16|(uint32_t)p[3*n+j]<<24;
                    uint32_t value=mode==1?prev^code:mode==2?prev+code:code;
                    out[12*j+lane]=value;prev=value;
                }
            }
        }
    }
    if(!r.ok||left(&r)){free(out);return false;}v->data=out;return true;
}
static bool decode_indices(LeafMeshBank *b,Buffer *i){
    if(i->data)return true;
    uint32_t *out=malloc((i->count?i->count:1)*sizeof *out);if(!out)return false;
    Reader r={b->raw+i->offset,b->raw+i->offset+i->length,true};
    if(!i->width){
        int64_t prev=0;
        for(size_t j=0;j<i->count;j++){
            uint64_t z=0;bool done=false;
            for(unsigned k=0;k<5;k++){if(!left(&r))goto fail;unsigned x=byte(&r);z|=(uint64_t)(x&127)<<(7*k);if(x<128){done=true;break;}}
            if(!done||z>UINT64_C(8589934590))goto fail;
            int64_t delta=(z&1)?-(int64_t)((z>>1)+1):(int64_t)(z>>1);
            int64_t val=prev+delta;if(val<0||val>UINT32_MAX)goto fail;
            out[j]=(uint32_t)val;prev=val;
        }
        if(left(&r))goto fail;
    }else{
        const unsigned char *p=take(&r,i->length);if(!p)goto fail;
        for(size_t j=0;j<i->count;j++){
            uint32_t val=0;
            for(unsigned k=0;k<i->width;k++)val|=(uint32_t)p[b->version>=5?k*(size_t)i->count+j:j*i->width+k]<<(8*k);
            out[j]=val;
        }
    }
    if(!r.ok||left(&r))goto fail;
    i->data=out;return true;
fail:free(out);return false;
}
bool leaf_bank_view(LeafMeshBank *b,size_t n,LeafBankView *out){
    if(!b||!out||n>=b->nm)return false;
    Entry *e=b->mesh+n;Buffer *v=b->v+e->v,*i=b->i+e->i;
    if(!decode_vertices(b,v)||!decode_indices(b,i))return false;
    size_t vertices=v->count/12;
    for(size_t j=0;j<i->count;j++)if(i->data[j]>=vertices)return false;
    *out=(LeafBankView){v->data,i->data,vertices,i->count};return true;
}
static unsigned key_char(unsigned c){return c>='a'&&c<='z'?c-'a'+'A':c;}
static bool keyeq(const char *a,const char *b){
    if(*a==':')a++;if(*b==':')b++;
    for(;*a&&*b;a++,b++)if(key_char((unsigned char)*a)!=key_char((unsigned char)*b))return false;
    return *a==*b;
}
bool leaf_bank_find(LeafMeshBank *b,const char *key,LeafBankView *out){
    if(!b||!key)return false;
    for(size_t n=0;n<b->nm;n++)if(keyeq(key,b->mesh[n].key))return leaf_bank_view(b,n,out);
    return false;
}
static float f32(uint32_t u){float f;memcpy(&f,&u,4);return f;}
static Vertex to_vertex(const uint32_t *p){
    return (Vertex){.position=V3(f32(p[0]),f32(p[1]),f32(p[2])),.normal=V3(f32(p[3]),f32(p[4]),f32(p[5])),
                    .color=RGBA(f32(p[8]),f32(p[9]),f32(p[10]),f32(p[11]))};
}
bool leaf_bank_mesh(LeafMeshBank *b,const char *key,Mesh *out){
    LeafBankView v;if(!out||!leaf_bank_find(b,key,&v)||!v.index_count||v.index_count>SIZE_MAX/sizeof(Vertex))return false;
    Mesh m={0};m.v=malloc(v.index_count*sizeof *m.v);if(!m.v)return false;
    for(size_t j=0;j<v.index_count;j++){
        const uint32_t *p=v.vertex_words+12ull*v.indices[j];
        for(unsigned k=0;k<12;k++)if(!isfinite(f32(p[k]))){mesh_free(&m);return false;}
        m.v[j]=to_vertex(p);
    }
    m.count=m.capacity=v.index_count;mesh_free(out);*out=m;return true;
}
bool leaf_bank_indexed(LeafMeshBank *b,const char *key,LeafIndexedMesh *out){
    LeafBankView v;if(!out||!leaf_bank_find(b,key,&v)||!v.vertex_count||!v.index_count)return false;
    LeafIndexedMesh m={0};m.vertex_count=v.vertex_count;m.index_count=v.index_count;
    m.vertices=calloc(m.vertex_count,sizeof *m.vertices);m.indices=malloc(m.index_count*sizeof *m.indices);
    if(!m.vertices||!m.indices){indexed_free(&m);return false;}
    for(size_t j=0;j<m.vertex_count;j++){
        const uint32_t *p=v.vertex_words+12*j;m.vertices[j].vertex=to_vertex(p);
        m.vertices[j].uv=(LeafUV){f32(p[6]),f32(p[7])};
    }
    memcpy(m.indices,v.indices,m.index_count*sizeof *m.indices);
    if(!indexed_tangents(&m)){indexed_free(&m);return false;}
    indexed_free(out);*out=m;return true;
}
/* Encode exact byte planes, selecting the lowest estimated byte entropy per
   column. The cost model only affects size, never decoded geometry. */
static bool put(FILE *f,const void *p,size_t n){return fwrite(p,1,n,f)==n;}
static bool put8(FILE *f,unsigned n){unsigned char x=(unsigned char)n;return put(f,&x,1);}
static bool put32(FILE *f,uint32_t n){unsigned char p[]={n,n>>8,n>>16,n>>24};return put(f,p,4);}
static uint32_t predict(uint32_t value,uint32_t prev,unsigned mode){return mode==1?value^prev:mode==2?value-prev:value;}
static unsigned mode_for(const uint32_t *p,size_t n,unsigned lane){
    double best=HUGE_VAL;unsigned chosen=0;
    for(unsigned mode=0;mode<3;mode++){
        size_t hist[4][256]={{0}};uint32_t prev=0;
        for(size_t j=0;j<n;j++){
            uint32_t v=p[12*j+lane],c=predict(v,prev,mode);prev=v;
            for(unsigned k=0;k<4;k++)hist[k][(c>>(8*k))&255]++;
        }
        double cost=0;
        for(unsigned k=0;k<4;k++)for(unsigned m=0;m<256;m++)if(hist[k][m])cost-=hist[k][m]*log2((double)hist[k][m]/(double)n);
        if(cost<best){best=cost;chosen=mode;}
    }
    return chosen;
}
static bool write_vertices(FILE *f,Buffer *v,unsigned version){
    if(!put32(f,v->count))return false;
    if(version==4){for(size_t j=0;j<v->count;j++)if(!put32(f,v->data[j]))return false;return true;}
    size_t n=v->count/12;unsigned mask=0;
    for(unsigned lane=0;lane<12;lane++)if(n){
        bool constant=true;for(size_t j=1;j<n;j++)if(v->data[j*12+lane]!=v->data[lane]){constant=false;break;}
        if(constant)mask|=1u<<lane;
    }
    if(!put32(f,mask))return false;
    unsigned char *buf=malloc(n?4*n:1);if(!buf)return false;
    bool ok=true;
    for(unsigned lane=0;lane<12&&ok;lane++){
        if(mask&(1u<<lane)){ok=put32(f,v->data[lane]);continue;}
        unsigned mode=version==6&&n?mode_for(v->data,n,lane):0;
        if(version==6&&!put8(f,mode)){ok=false;break;}
        uint32_t prev=0;
        for(size_t j=0;j<n;j++){
            uint32_t val=v->data[12*j+lane],code=predict(val,prev,mode);prev=val;
            for(unsigned k=0;k<4;k++)buf[k*n+j]=(unsigned char)(code>>(8*k));
        }
        ok=put(f,buf,n*4);
    }
    free(buf);return ok;
}
static bool write_indices(FILE *f,Buffer *i,unsigned version){
    if(!put32(f,i->count))return false;
    unsigned width=2;for(size_t j=0;j<i->count;j++)if(i->data[j]>65535){width=4;break;}
    size_t bytes=(size_t)i->count*width;
    unsigned char *buf=malloc(i->count?(size_t)i->count*5:1);if(!buf)return false;
    size_t n=0;
    if(version==6){
        int64_t prev=0;
        for(size_t j=0;j<i->count;j++){
            int64_t val=i->data[j],d=val-prev;prev=val;
            uint64_t z=d<0?(uint64_t)(-d)*2-1:(uint64_t)d*2;
            while(z>=128){buf[n++]=(unsigned char)(128|(z&127));z>>=7;}
            buf[n++]=(unsigned char)z;
        }
        if(n+4<bytes){bool ok=put8(f,0)&&put32(f,(uint32_t)n)&&put(f,buf,n);free(buf);return ok;}
    }
    for(size_t j=0;j<i->count;j++)for(unsigned k=0;k<width;k++)
        buf[version>=5?k*(size_t)i->count+j:j*width+k]=(unsigned char)(i->data[j]>>(8*k));
    bool ok=put8(f,width)&&put(f,buf,bytes);free(buf);return ok;
}
bool leaf_bank_write(LeafMeshBank *b,const char *path,unsigned version){
    if(!b||!path||version<4||version>6)return false;
    LeafBankView view;
    for(size_t n=0;n<b->nm;n++)if(!leaf_bank_view(b,n,&view))return false;
    FILE *f=fopen(path,"wb");if(!f)return false;
    bool ok=put32(f,0x004d464c|((0x30+version)<<24))&&put32(f,(uint32_t)b->meta_len)&&put(f,b->raw+b->meta_at,b->meta_len)&&put32(f,(uint32_t)b->nv);
    for(size_t n=0;n<b->nv&&ok;n++)ok=decode_vertices(b,b->v+n)&&write_vertices(f,b->v+n,version);
    if(ok)ok=put32(f,(uint32_t)b->ni);
    for(size_t n=0;n<b->ni&&ok;n++)ok=decode_indices(b,b->i+n)&&write_indices(f,b->i+n,version);
    if(ok)ok=put32(f,(uint32_t)b->nm);
    for(size_t n=0;n<b->nm&&ok;n++){
        Entry *e=b->mesh+n;uint32_t len=(uint32_t)strlen(e->key);
        ok=put32(f,len)&&put(f,e->key,len)&&put32(f,e->v)&&put32(f,e->i);
    }
    if(fclose(f))ok=false;if(!ok)remove(path);return ok;
}
static LeafMeshBank *stock;
bool leaf_reference_open(const char *path){LeafMeshBank *b=leaf_bank_open(path);if(!b)return false;leaf_reference_close();stock=b;return true;}
bool leaf_reference_open_memory(const void *bytes,size_t size){LeafMeshBank *b=leaf_bank_read_memory(bytes,size);if(!b)return false;leaf_reference_close();stock=b;return true;}
void leaf_reference_close(void){leaf_bank_close(stock);stock=NULL;}
bool leaf_reference_mesh(const char *key,Mesh *out){return leaf_bank_mesh(stock,key,out);}
size_t leaf_reference_count(void){return leaf_bank_count(stock);}
