/* R39 TQ1 is data, never a host reader. Parse bounded ASCII tokens and lower
   the supported Covenant subset to the existing native bytecode compiler.
   Keeping the original editable tokens makes a round-trip lossless. */
enum {TQ_LIMIT=256,TQ_DEPTH=32,TQ_BYTES=8192};
typedef struct {char word[26];unsigned short end;bool ring,number;} TqToken;
typedef struct {TqToken token[TQ_LIMIT];unsigned count;bool loom;} TqPage;
static bool tq_space(char c){return c==' '||c=='\t'||c=='\r'||c=='\n';}
static const char *tq_skip(const char *s){while(tq_space(*s))s++;return s;}
static bool tq_header(const char *s){if(!s)return false;s=tq_skip(s);return tolower((unsigned char)s[0])=='t'&&tolower((unsigned char)s[1])=='q'&&s[2]=='1'&&tq_space(s[3]);}
static bool tq_number(const char *s){
    const char *p=s;if(*p=='-')p++;unsigned digits=0,fraction=0;bool dot=false;
    for(;*p;p++){if(*p=='.'&&!dot){dot=true;continue;}if(*p<'0'||*p>'9')return false;digits++;if(dot)fraction++;}
    if(!digits||digits>18||(dot&&!fraction))return false;
    double value=strtod(s,NULL);return isfinite(value)&&fabs(value)<=1000000000.0;
}
static bool tq_name(const char *s){
    size_t n=strlen(s);if(!n||n>24||isdigit((unsigned char)*s)||*s=='.'||*s=='%'||!strcmp(s,"open")||!strcmp(s,"close"))return false;
    for(;*s;s++)if(!((*s>='a'&&*s<='z')||(*s>='0'&&*s<='9')||strchr("-+*/<>=!?%_",*s)))return false;
    return true;
}
static bool tq_loom_head(const char *s){
    const char *ops[]={"warp","thread","form","flow","hold","slide","bind","dye","shift","turn","cast-off","cut"};
    for(unsigned i=0;i<sizeof ops/sizeof *ops;i++)if(!strcmp(s,ops[i]))return true;return false;
}
static bool tq_parse(const char *source,bool header,TqPage *p){
    if(!source)return false;size_t length=0;while(length<=TQ_BYTES&&source[length])length++;if(length>TQ_BYTES)return false;*p=(TqPage){0};
    const char *s=tq_skip(source);if(header){if(!tq_header(s))return false;s+=3;}
    unsigned stack[TQ_DEPTH],depth=0;bool rings=false;
    while(*(s=tq_skip(s))){
        if(p->count==TQ_LIMIT)return false;
        TqToken *t=p->token+p->count;unsigned k=p->count++;
        if(*s=='('){if(depth==TQ_DEPTH)return false;t->ring=true;strcpy(t->word,"(");stack[depth++]=k;rings=true;s++;continue;}
        if(*s==')'){if(!depth)return false;strcpy(t->word,")");t->end=k+1;p->token[stack[--depth]].end=k+1;s++;continue;}
        unsigned n=0;while(*s&&!tq_space(*s)&&*s!='('&&*s!=')'){unsigned char c=*s++;if(c<32||c>126||n>=24)return false;t->word[n++]=(char)tolower(c);}
        t->word[n]=0;t->end=k+1;t->number=tq_number(t->word);if(!t->number&&!tq_name(t->word))return false;
    }
    if(depth||!p->count)return false;p->loom=!rings&&tq_loom_head(p->token[0].word);return true;
}
bool spell_tq1_validate(const char *code){TqPage p;return tq_parse(code,true,&p);}
static bool tq_write_page(const TqPage *p,char *out,size_t cap,bool header){
    size_t n=0;if(header){if(cap<5)return false;memcpy(out,"TQ1 ",4);n=4;}
    for(unsigned i=0;i<p->count;i++){
        const char *s=p->token[i].word;size_t len=strlen(s);
        if(n+len+(i?1:0)>=cap)return false;if(i)out[n++]=' ';
        memcpy(out+n,s,len);n+=len;
    }out[n]=0;return true;
}
typedef struct {char name[26],mapped[26];bool subject;} TqBinding;
typedef struct {const TqPage *p;char *out;size_t cap,n;unsigned locals,bindings;TqBinding scope[32];int rank;bool failed;} TqLower;
static bool tq_emit(TqLower *b,const char *s){size_t n=strlen(s);if(b->failed||b->n+n>=b->cap){b->failed=true;return false;}memcpy(b->out+b->n,s,n+1);b->n+=n;return true;}
static bool tq_atom(const TqLower *b,unsigned i){return i<b->p->count&&!b->p->token[i].ring&&strcmp(b->p->token[i].word,")");}
static const char *tq_word(const TqLower *b,unsigned i){return tq_atom(b,i)?b->p->token[i].word:"";}
static unsigned tq_args(const TqLower *b,unsigned i,unsigned a[256]){
    if(i>=b->p->count||!b->p->token[i].ring)return 0;
    unsigned end=b->p->token[i].end-1,n=0;for(unsigned j=i+1;j<end;j=b->p->token[j].end)a[n++]=j;return n;
}
static void tq_rank(TqLower *b,int rank){if(rank>b->rank)b->rank=rank;}
static const TqBinding *tq_binding(const TqLower *b,const char *s){for(unsigned i=b->bindings;i;i--)if(!strcmp(b->scope[i-1].name,s))return b->scope+i-1;return NULL;}
static bool tq_subject(TqLower *b,unsigned i,bool group){
    const char *s=tq_word(b,i);const TqBinding *bind=tq_binding(b,s);
    if(bind)return !group&&bind->subject&&tq_emit(b,"current");
    const char *single[]={"self","nearest-lantern","nearest-sprout","nearest-foe","nearest-object","nearest-wisp","nearest-natural","weakest-foe","strongest-foe","nearest-wet","nearest-frozen","nearest-stunned","nearest-tree","nearest-moth"};
    const char *many[]={"all-foes","all-lanterns","all-sprouts","all-objects","all-wisps","all-natural","all-wet","all-frozen","all-trees","all-moths"};
    const char **v=group?many:single;size_t n=group?sizeof many/sizeof *many:sizeof single/sizeof *single;
    for(size_t j=0;j<n;j++)if(!strcmp(s,v[j]))return tq_emit(b,s);return false;
}
static bool tq_field(TqLower *b,unsigned i){
    const char *s=tq_word(b,i);static const struct {const char *name;int rank;} fields[]={
      {"radiance",1},{"growth",2},{"harmony",1},{"impulse",1},{"pulse",2},{"mending",2},{"vigor",1},{"protection",3},{"wetness",3},{"heat",3},{"rooting",3},{"signature",3},{"frost-state",4},{"fracture",4},{"conduction",4},{"reflection",5},{"gravity",2},{"mass",3},{"friction",3},{"momentum",4},{"lift",3},{"material-state",2},{"wind-material",4},{"height-above-ground",2},{"inertial-mass",2},{"pressure",4},{"humidity",4},{"temperature",4},{"wind-shear",4},{"vorticity",4},{"vortex-active",4},{"ambient-pressure",4},{"ambient-humidity",4},{"ambient-temperature",4},{"ambient-shear",4},{"guard-state",1},{"windup-state",1},{"ink-level",1},{"heart-limit",1},{"color-state",1},{"pigments",1},{"range-to",1}};
    for(size_t j=0;j<sizeof fields/sizeof *fields;j++)if(!strcmp(s,fields[j].name)){tq_rank(b,fields[j].rank);return tq_emit(b,s);}return false;
}
static bool tq_expr(TqLower *b,unsigned i){
    if(tq_atom(b,i)){
        const char *s=tq_word(b,i);const TqBinding *bind=tq_binding(b,s);
        if(b->p->token[i].number){if(*s=='.')return tq_emit(b,"0")&&tq_emit(b,s);if(s[0]=='-'&&s[1]=='.')return tq_emit(b,"-0")&&tq_emit(b,s+1);return tq_emit(b,s);}
        return bind&&!bind->subject&&tq_emit(b,bind->mapped);
    }
    unsigned a[256],n=tq_args(b,i,a);if(!n)return false;const char *h=tq_word(b,a[0]);
    if(!strcmp(h,"read")&&n==3)return tq_emit(b,"read ")&&tq_subject(b,a[1],false)&&tq_emit(b,".")&&tq_field(b,a[2]);
    if(!strcmp(h,"count")&&n==2){tq_rank(b,2);return tq_emit(b,"count ")&&tq_subject(b,a[1],true);}
    if(!strcmp(h,"not")&&n==2)return tq_emit(b,"(")&&tq_expr(b,a[1])&&tq_emit(b," == 0)");
    const char *funcs[]={"min","max","abs","sqrt","floor","round"};
    for(unsigned j=0;j<6;j++)if(!strcmp(h,funcs[j])&&n==(j<2?3:2)){
        tq_rank(b,j<2?1:j==2?3:4);
        return tq_emit(b,h)&&tq_emit(b,"(")&&tq_expr(b,a[1])&&(j>=2||(tq_emit(b,", ")&&tq_expr(b,a[2])))&&tq_emit(b,")");
    }
    static const struct {const char *head,*op;int rank;} ops[]={{"+","+",1},{"-","-",1},{"*","*",1},{"/","/",3},{"mod","%",3},{"=","==",1},{">",">",1},{"<","<",1},{">=",">=",2},{"<=","<=",2},{"!=","!=",2},{"and","&&",1},{"or","||",1}};
    for(unsigned j=0;j<sizeof ops/sizeof *ops;j++)if(!strcmp(h,ops[j].head)){
        if(n!=3)return false;tq_rank(b,ops[j].rank);
        return tq_emit(b,"(")&&tq_expr(b,a[1])&&tq_emit(b," ")&&tq_emit(b,ops[j].op)&&tq_emit(b," ")&&tq_expr(b,a[2])&&tq_emit(b,")");
    }return false;
}
static bool tq_statement(TqLower *b,unsigned i);
static bool tq_body(TqLower *b,const unsigned *a,unsigned start,unsigned n){for(unsigned j=start;j<n;j++)if(!tq_statement(b,a[j]))return false;return true;}
static bool tq_define(TqLower *b,unsigned name,unsigned value){
    const char *s=tq_word(b,name);if(!tq_name(s)||b->bindings>=32||b->locals>=SPELL_LOCALS)return false;
    TqBinding entry={0};snprintf(entry.name,sizeof entry.name,"%s",s);snprintf(entry.mapped,sizeof entry.mapped,"tqv%u",b->locals++);
    if(!tq_emit(b,"let ")||!tq_emit(b,entry.mapped)||!tq_emit(b," = ")||!tq_expr(b,value)||!tq_emit(b,"; "))return false;
    b->scope[b->bindings++]=entry;return true;
}
static bool tq_statement(TqLower *b,unsigned i){
    unsigned a[256],n=tq_args(b,i,a);if(!n)return false;const char *h=tq_word(b,a[0]);
    if(!strcmp(h,"seq"))return n>1&&tq_body(b,a,1,n);
    if(!strcmp(h,"rewrite")&&n==4){
        const char *field=tq_word(b,a[2]),*subject=tq_word(b,a[1]);
        if(!strcmp(field,"vigor")){if(!strcmp(subject,"self"))tq_rank(b,2);else if(!strcmp(subject,"nearest-foe"))tq_rank(b,3);}
        const char *readonly[]={"material-state","wind-material","height-above-ground","inertial-mass","vorticity","vortex-active","ambient-pressure","ambient-humidity","ambient-temperature","ambient-shear","guard-state","windup-state","ink-level","heart-limit","color-state","pigments","range-to"};
        for(unsigned j=0;j<sizeof readonly/sizeof *readonly;j++)if(!strcmp(field,readonly[j]))return false;
        if(tq_atom(b,a[3])&&b->p->token[a[3]].number){
            const char *v=tq_word(b,a[3]);double x=strtod(v,NULL);
            if(strchr(v,'.'))return false;
            const char *variable[]={"vigor","gravity","mass","friction","momentum","lift","pressure","humidity","temperature","wind-shear"};
            bool any=false;for(unsigned j=0;j<sizeof variable/sizeof *variable;j++)if(!strcmp(field,variable[j]))any=true;
            if(!any&&x!=1)return false;
        }
        return tq_emit(b,"rewrite ")&&tq_subject(b,a[1],false)&&tq_emit(b,".")&&tq_field(b,a[2])&&tq_emit(b," = ")&&tq_expr(b,a[3])&&tq_emit(b,"; ");
    }
    if(!strcmp(h,"say")&&n==2)return tq_emit(b,"report ")&&tq_expr(b,a[1])&&tq_emit(b,"; ");
    if(!strcmp(h,"if")&&(n==3||n==4))return tq_emit(b,"when (")&&tq_expr(b,a[1])&&tq_emit(b,") { ")&&tq_statement(b,a[2])&&tq_emit(b,"} ")&&(n==3||(tq_emit(b,"else { ")&&tq_statement(b,a[3])&&tq_emit(b,"} ")));
    if(!strcmp(h,"when")&&n>=3)return tq_emit(b,"when (")&&tq_expr(b,a[1])&&tq_emit(b,") { ")&&tq_body(b,a,2,n)&&tq_emit(b,"} ");
    if(!strcmp(h,"let")&&n>=3){
        unsigned save=b->bindings;bool ok=true;
        if(b->p->token[a[1]].ring){unsigned names[256],count=tq_args(b,a[1],names);for(unsigned j=0;j<count&&ok;j++){unsigned pair[256];ok=tq_args(b,names[j],pair)==2&&tq_define(b,pair[0],pair[1]);}if(ok)ok=tq_body(b,a,2,n);}
        else ok=n==4&&tq_define(b,a[1],a[2])&&tq_statement(b,a[3]);
        b->bindings=save;return ok;
    }
    if(!strcmp(h,"each")&&n>=4){
        const char *name=tq_word(b,a[1]);if(!tq_name(name)||b->bindings>=32)return false;
        for(unsigned k=0;k<b->bindings;k++)if(b->scope[k].subject)return false;
        tq_rank(b,2);if(!tq_emit(b,"each ")||!tq_subject(b,a[2],true)||!tq_emit(b," { "))return false;
        TqBinding entry={.subject=true};snprintf(entry.name,sizeof entry.name,"%s",name);b->scope[b->bindings++]=entry;
        bool ok=tq_body(b,a,3,n)&&tq_emit(b,"} ");b->bindings--;return ok;
    }
    /* The source public dialect offers READ as an expression, including a
       bare read on a page. Display the resulting scalar, never run host code. */
    if(!strcmp(h,"read"))return tq_emit(b,"report ")&&tq_expr(b,i)&&tq_emit(b,"; ");
    return false;
}
static bool tq_lower(const char *source,School school,char *out,size_t cap,int *rank,SpellError *err){
    TqPage p;if(!tq_parse(source,tq_header(source),&p)){snprintf(err->message,sizeof err->message,"Invalid TQ1 glyph tokens");return false;}
    if((school==LOOM)!=p.loom){snprintf(err->message,sizeof err->message,"TQ1 uses the other magical school");return false;}
    if(p.loom){*rank=1;return tq_write_page(&p,out,cap,false);}
    TqLower b={.p=&p,.out=out,.cap=cap,.rank=1};bool ok=tq_emit(&b,"seal Postcard { ");
    for(unsigned j=0;j<p.count&&ok;j=p.token[j].end)ok=tq_statement(&b,j);
    if(!ok||!tq_emit(&b,"}")){snprintf(err->message,sizeof err->message,"TQ1 includes a glyph or value not yet implemented by the native clause compiler");return false;}
    *rank=b.rank;return true;
}
