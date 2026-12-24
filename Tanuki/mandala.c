#include "mandala.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* The public notation is made of readable, newline-delimited statements.
   All execution and balance remain in magic.c. No string is ever evaluated
   as host C, Lisp, or interpreted outside the existing bounded VM. */
typedef struct {const char *p;size_t n,offset;} Word;
typedef struct {const char *source;MandalaLowered *out;SpellError *error;size_t at;bool loom;} Lower;
typedef enum {BLOCK_WHEN,BLOCK_OTHERWISE,BLOCK_BODY,BLOCK_FILTER} Block;
enum { MAX_WORDS = 256, MAX_DEPTH = 6 };
static bool eq(Word w,const char *s) {
    size_t n=strlen(s);if(w.n!=n)return false;
    for(size_t i=0;i<n;++i)if(tolower((unsigned char)w.p[i])!=tolower((unsigned char)s[i]))return false;
    return true;
}
static bool ident(Word w) {
    if(!w.n||!isalpha((unsigned char)w.p[0]))return false;
    for(size_t i=1;i<w.n;++i)if(!isalnum((unsigned char)w.p[i])&&w.p[i]!='-'&&w.p[i]!='_')return false;
    return true;
}
static void locate(const char *s,size_t offset,int *line,int *column) {
    *line=*column=1;
    for(size_t i=0;s[i]&&i<offset;++i)if(s[i]=='\n'){++*line;*column=1;}else ++*column;
}
static bool bad(Lower *l,size_t offset,const char *msg) {
    locate(l->source,offset,&l->error->line,&l->error->column);
    snprintf(l->error->message,sizeof l->error->message,"%s",msg);return false;
}
static bool put(Lower *l,const char *p,size_t n,size_t origin,bool copied) {
    MandalaLowered *out=l->out;
    if(out->length+n>=sizeof out->text)return bad(l,origin,"The expanded inscription is too long");
    for(size_t j=0;j<n;++j) {
        out->text[out->length]=p[j];
        out->origin[out->length++]=(uint16_t)(origin+(copied?j:0));
    }
    out->text[out->length]=0;out->origin[out->length]=(uint16_t)origin;return true;
}
static bool lit(Lower *l,const char *s,size_t at){return put(l,s,strlen(s),at,false);}
static bool token(Lower *l,Word w){return put(l,w.p,w.n,w.offset,true);}
static bool space(Lower *l,size_t at){return lit(l," ",at);}
static int lex_line(const char *source,size_t start,size_t end,Word *words) {
    int n=0;size_t i=start;
    while(i<end) {
        if(isspace((unsigned char)source[i])){++i;continue;}
        if(source[i]=='/'&&i+1<end&&source[i+1]=='/')break;
        if(n==MAX_WORDS)return -1;
        size_t a=i++;unsigned char c=(unsigned char)source[a];
        if(isalpha(c)||c=='_')while(i<end&&(isalnum((unsigned char)source[i])||source[i]=='-'||source[i]=='_'))++i;
        else if(isdigit(c)||(c=='-'&&i<end&&isdigit((unsigned char)source[i]))) {
            while(i<end&&(isdigit((unsigned char)source[i])||source[i]=='.'))++i;
        } else if(i<end&&((strchr("=<>!+-",c)&&source[i]=='=')||((c=='&'||c=='|')&&source[i]==c)))++i;
        words[n++]=(Word){source+a,i-a,a};
    }
    return n;
}
bool mandala_legacy(const char *s) {
    if(!s)return false;
    while(*s) {
        while(isspace((unsigned char)*s))++s;
        if(s[0]=='/'&&s[1]=='/'){while(*s&&*s!='\n')++s;continue;}
        break;
    }
    Word first={s,0,0};while(isalpha((unsigned char)s[first.n]))++first.n;
    return eq(first,"seal");
}
static bool property(Lower *l,Word prop,Word subject) {
    return token(l,subject)&&lit(l,".",prop.offset)&&token(l,prop);
}
static const char *comparison(Word w) {
    if(eq(w,"below"))return "<";if(eq(w,"above"))return ">";
    if(eq(w,"equals"))return "==";if(eq(w,"differs"))return "!=";
    if(eq(w,"at-most"))return "<=";if(eq(w,"at-least"))return ">=";
    if(eq(w,"and"))return "&&";if(eq(w,"or"))return "||";
    return NULL;
}
/* Expressions preserve real arithmetic and world queries, with readable
   property references. Aggregates keep the existing type checks. */
static bool expr(Lower *l,const Word *w,int n) {
    if(n<=0)return bad(l,l->at,"An inscription needs a value or expression");
    for(int i=0;i<n;) {
        const char *op=comparison(w[i]);
        if(i+3<n&&(eq(w[i],"read")||eq(w[i],"total")||eq(w[i],"lowest")||eq(w[i],"highest"))&&eq(w[i+2],"of")) {
            if(!token(l,w[i])||!space(l,w[i].offset)||!property(l,w[i+1],w[i+3]))return false;i+=4;
        } else if(i+2<n&&eq(w[i+1],"of")&&ident(w[i])&&ident(w[i+2])) {
            if(!lit(l,"read ",w[i].offset)||!property(l,w[i],w[i+2]))return false;i+=3;
        } else {
            if(op?!lit(l,op,w[i].offset):!token(l,w[i]))return false;++i;
        }
        if(i<n&&!space(l,w[i-1].offset))return false;
    }
    return true;
}
static int find_word(const Word *w,int n,const char *s,int start) {
    int depth=0;
    for(int i=start;i<n;++i) {
        if(eq(w[i],"("))++depth;else if(eq(w[i],")"))--depth;
        if(!depth&&eq(w[i],s))return i;
    }
    return -1;
}
static bool statement(Lower *l,Word *w,int n,Block *blocks,int *depth) {
    size_t at=w[0].offset; l->at=at;
    if(l->loom){
        const char *op=NULL;int on=find_word(w,n,"on",1),end=on<0?n:on;
        if(eq(w[0],"warp"))op="loom-warp";else if(eq(w[0],"thread"))op="loom-thread";
        else if(eq(w[0],"form"))op="loom-form";else if(eq(w[0],"flow"))op="loom-flow";
        else if(eq(w[0],"hold"))op="loom-hold";else if(eq(w[0],"slide"))op="loom-slide";
        else if(eq(w[0],"bind")&&n==1)op="loom-bind";else if(eq(w[0],"dye"))op="loom-dye";
        else if(eq(w[0],"shift"))op="loom-shift";else if(eq(w[0],"turn"))op="loom-turn";
        else if(eq(w[0],"cast-off"))op="loom-launch";else if(eq(w[0],"cut"))op="loom-cut";
        else if(eq(w[0],"seal")&&n==1)op="loom-seal";
        if(op){
            if(!lit(l,op,at))return false;
            /* Flat constant operands remain valid. Parenthesized expressions
               carry their own separators; lower them without changing the DSL. */
            if(end>1&&(!space(l,at)||!expr(l,w+1,end-1)))return false;
            if(on>=0&&(!lit(l," on (",w[on].offset)||!expr(l,w+on+1,n-on-1)||!lit(l,")",at)))return false;
            return lit(l,";",w[n-1].offset);
        }
    }

    if(eq(w[0],"end")) {
        if(n!=1||!*depth)return bad(l,at,"END closes one open clause");
        bool filter=blocks[*depth-1]==BLOCK_FILTER;--*depth;return lit(l,filter?"} }":"}",at);
    }
    if(eq(w[0],"otherwise")) {
        if(n!=1||!*depth||blocks[*depth-1]!=BLOCK_WHEN)return bad(l,at,"OTHERWISE follows an open WHEN");
        blocks[*depth-1]=BLOCK_OTHERWISE;return lit(l,"} else {",at);
    }
    if(eq(w[0],"when")||eq(w[0],"while")||eq(w[0],"repeat")||eq(w[0],"for")||eq(w[0],"word")||eq(w[0],"echo")) {
        if(*depth>=MAX_DEPTH)return bad(l,at,"Too many nested clauses");
        blocks[(*depth)++]=eq(w[0],"when")?BLOCK_WHEN:BLOCK_BODY;
        if(eq(w[0],"when")||eq(w[0],"while")) {
            if(!token(l,w[0])||!lit(l," (",at)||!expr(l,w+1,n-1)||!lit(l,") {",at))return false;
        } else if(eq(w[0],"repeat")) {
            int end=n;if(n>2&&eq(w[n-1],"times"))end--;
            if(end<2)return bad(l,at,"Write: repeat 3 times");
            if(!lit(l,"repeat (",at)||!expr(l,w+1,end-1)||!lit(l,") {",at))return false;
        } else if(eq(w[0],"for")) {
            if(n<3||!eq(w[1],"each"))return bad(l,at,"Write: for each target in all-foes");
            if(n==3){if(!lit(l,"each ",at)||!token(l,w[2])||!lit(l," {",at))return false;}
            else{
                if(n>=5&&ident(w[2])&&eq(w[3],"from")){
                    return lit(l,"values ",at)&&token(l,w[2])&&lit(l," = (",at)&&expr(l,w+4,n-4)&&lit(l,") {",at);
                }
                if(n<5||!ident(w[2])||!eq(w[3],"in"))return bad(l,at,"Write: for each target in all-foes");
                if(!lit(l,"each ",at)||!token(l,w[4])||!lit(l," as ",at)||!token(l,w[2]))return false;int k=5;
                if(k<n&&eq(w[k],"ordered")){
                    if(k+2>=n||!eq(w[k+1],"by")||!ident(w[k+2]))return bad(l,w[k].offset,"Write ordered by health ascending");
                    if(!lit(l," order by ",w[k].offset)||!property(l,w[k+2],w[4]))return false;k+=3;
                    if(k<n&&(eq(w[k],"ascending")||eq(w[k],"descending"))){if(!space(l,w[k].offset)||!token(l,w[k]))return false;k++;}
                }
                if(!lit(l," {",at))return false;
                if(k<n){if(!eq(w[k],"where")||k+1>=n)return bad(l,w[k].offset,"Use WHERE followed by a condition");
                    if(!lit(l," when (",w[k].offset)||!expr(l,w+k+1,n-k-1)||!lit(l,") {",at))return false;
                    blocks[*depth-1]=BLOCK_FILTER;}
            }
        } else if(eq(w[0],"word")) {
            if(n<2||!ident(w[1]))return bad(l,at,"Give the word a name");
            if(!lit(l,"word ",at)||!expr(l,w+1,n-1)||!lit(l," {",at))return false;
        } else {
            if(n!=1)return bad(l,at,"ECHO begins a clause on its own line");
            if(!lit(l,"echo {",at))return false;
        }
        return true;
    }
    if(n>=4&&eq(w[1],"of")&&ident(w[0])&&ident(w[2])) {
        const char *op=NULL;int value=4;
        if(eq(w[3],"becomes"))op=" = ";
        else if((eq(w[3],"rises")||eq(w[3],"falls"))&&n>=5&&eq(w[4],"by")){
            op=eq(w[3],"rises")?" += ":" -= ";value=5;
        }
        if(!op)return bad(l,w[3].offset,"Use becomes, rises by, or falls by");
        if(!lit(l,"rewrite ",at)||!property(l,w[0],w[2])||!lit(l,op,w[3].offset)||!expr(l,w+value,n-value))return false;
    } else if(eq(w[0],"choose")){
        if(n<4||!ident(w[1])||!eq(w[2],"from"))return bad(l,at,"Write: choose target from first(targets)");
        if(!lit(l,"choose ",at)||!token(l,w[1])||!lit(l," = ",at)||!expr(l,w+3,n-3))return false;
    } else if(eq(w[0],"bind")){
        if(n!=4||!ident(w[1])||!eq(w[2],"to")||!ident(w[3]))return bad(l,at,"Write: bind target to nearest-foe");
        if(!lit(l,"capture ",at)||!token(l,w[1])||!lit(l," = ",at)||!token(l,w[3]))return false;
    } else if(eq(w[0],"ask")) {
        if(n!=4||!eq(w[2],"of")||!ident(w[1])||!ident(w[3]))return bad(l,at,"Write: ask radiance of nearest-lantern");
        if(!lit(l,"inspect ",at)||!property(l,w[1],w[3]))return false;
    } else if(eq(w[0],"define")) {
        int as=find_word(w,n,"as",2);
        if(*depth||n<6||!ident(w[1])||as<4||as==n-1)return bad(l,at,"Write: define double(n) as n * 2");
        if(!lit(l,"function ",at)||!expr(l,w+1,as-1)||!lit(l," = ",w[as].offset)||!expr(l,w+as+1,n-as-1))return false;
    } else if(eq(w[0],"remember")||eq(w[0],"change")) {
        bool remember=eq(w[0],"remember");
        if(n<4||!ident(w[1])||!eq(w[2],remember?"as":"to"))return bad(l,at,remember?"Write: remember power as 3":"Write: change power to 3");
        if(!lit(l,remember?"let ":"set ",at)||!token(l,w[1])||!lit(l," = ",w[2].offset)||!expr(l,w+3,n-3))return false;
    } else if(eq(w[0],"send")||eq(w[0],"draw")) {
        int across=find_word(w,n,"across",3);
        if(n<6||!eq(w[2],"with")||across<4||across==n-1)return bad(l,at,"Write: send fire with 2 across 16");
        if(!lit(l,eq(w[0],"draw")?"draw ":"emit ",at)||!token(l,w[1])||!lit(l," (",w[2].offset)||!expr(l,w+3,across-3)||
           !lit(l,") (",w[across].offset)||!expr(l,w+across+1,n-across-1)||!lit(l,")",w[n-1].offset))return false;
    } else if(eq(w[0],"foresee")) {
        if(n<8||!ident(w[1])||!eq(w[2],"for")||!eq(w[4],"of")||!eq(w[6],"as"))
            return bad(l,at,"Write: foresee name for wind of air as 3");
        if(!lit(l,"draft ",at)||!token(l,w[1])||!lit(l," for ",w[2].offset)||
           !property(l,w[3],w[5])||!lit(l," = ",w[6].offset)||!expr(l,w+7,n-7))return false;
    } else {
        static const struct {const char *name,*op;} verbs[]={
            {"say","report"},{"restore","mend"},{"shelter","ward"},{"spread","lay"},
            {"summon","conjure"},{"walk","travel"},{"push","shove"},{"close","close"},
            {"calm","calm"},{"hum","hum"},{"lure","lure"},{"affirm","commit"},{"invoke","use"},{"perform","perform"}
        };
        const char *op=NULL;
        for(size_t i=0;i<sizeof verbs/sizeof *verbs;++i)if(eq(w[0],verbs[i].name)){op=verbs[i].op;break;}
        if(!op)return bad(l,at,"Unknown clause: choose a glyph from the Mandala palette");
        if(!lit(l,op,at)||!space(l,at)||!expr(l,w+1,n-1))return false;
    }
    return lit(l,";",w[n-1].offset);
}
static bool program_lower(const char *source,MandalaLowered *out,SpellError *error,bool loom) {
    memset(out,0,sizeof *out);*error=(SpellError){0};
    if(!source||strlen(source)>=SPELL_MAX_SOURCE){snprintf(error->message,sizeof error->message,"Inscription exceeds source limit");return false;}
    Lower l={source,out,error,0,loom};Block blocks[MAX_DEPTH];int depth=0;
    bool header=false,body=false;size_t start=0,n=strlen(source);
    while(start<n) {
        size_t end=start;while(end<n&&source[end]!='\n')++end;
        Word w[MAX_WORDS];int count=lex_line(source,start,end,w);
        if(count<0)return bad(&l,start,"Too many glyphs on one line");
        for(int k=0;k<count;++k)if(eq(w[k],"{")||eq(w[k],"}")||eq(w[k],";"))
            return bad(&l,w[k].offset,"Use a new line and END instead of braces or semicolons");
        if(count) {
            if(eq(w[0],loom?"weave":"inscribe")) {
                if(header||body||count!=2||!ident(w[1])||w[1].n>=48)return bad(&l,w[0].offset,"Begin with INSCRIBE and one name");
                if(!lit(&l,"seal ",w[0].offset)||!token(&l,w[1])||!lit(&l," {",w[1].offset))return false;
                header=true;
            } else {
                if(!header){if(!lit(&l,loom?"seal Loom { ":"seal Mandala { ",w[0].offset))return false;header=true;}
                if(!statement(&l,w,count,blocks,&depth))return false;
                body=true;
            }
        }
        if(!lit(&l,"\n",end))return false;
        start=end+(end<n);
    }
    if(depth)return bad(&l,n,"This clause is still open; finish it with END");
    if(!body)return bad(&l,n,"The inscription is empty");
    return lit(&l,"}",n);
}
bool mandala_lower(const char *source,MandalaLowered *out,SpellError *error){return program_lower(source,out,error,false);}
bool loom_program_lower(const char *source,MandalaLowered *out,SpellError *error){return program_lower(source,out,error,true);}
bool loom_program_source(const char *source){
    if(!source)return false;
    while(isspace((unsigned char)*source))source++;
    Word word={source,0,0};while(isalpha((unsigned char)source[word.n]))word.n++;
    return eq(word,"weave");
}
void mandala_remap_error(const char *source,const MandalaLowered *lowered,SpellError *error) {
    if(error->line<1||error->column<1)return;
    int line=1,col=1;size_t i=0;
    while(i<lowered->length&&(line<error->line||col<error->column)) {
        if(lowered->text[i++]=='\n'){++line;col=1;}else ++col;
    }
    locate(source,lowered->origin[i],&error->line,&error->column);
}
size_t mandala_lowered_caret(const MandalaLowered *lowered,size_t source_caret) {
    size_t result=0;for(size_t i=0;i<lowered->length;++i)if(lowered->origin[i]<=source_caret)result=i;
    return result;
}

/* Semantic drawing, independent of runtime mutation. The original Lisp
   geometry draws the meaningful operands of each form around its circle;
   the natural sentence's connective words map to the same visual nodes. */
static int art_node(MandalaArt *a,int parent,int kind,size_t at) {
    if(a->count>=MANDALA_ART_CAP)return -1;
    int i=a->count++;a->nodes[i]=(MandalaArtNode){parent,kind,at};return i;
}
static int art_atom(MandalaArt *a,int parent,Word w,int kind) {
    return art_node(a,parent,kind,w.offset);
}
static bool number_word(Word w) {
    return w.n&&(isdigit((unsigned char)w.p[0])||(w.p[0]=='-'&&w.n>1&&isdigit((unsigned char)w.p[1])));
}
static void art_expression(MandalaArt *a,int parent,const Word *w,int n,int depth) {
    if(parent<0||n<=0||a->count>=MANDALA_ART_CAP)return;
    if(n==1){art_atom(a,parent,w[0],number_word(w[0])?ART_NUMBER:ART_NAME);return;}
    if(depth>5) {
        for(int i=0;i<n&&a->count<MANDALA_ART_CAP;++i)
            if(!eq(w[i],"(")&&!eq(w[i],")"))art_atom(a,parent,w[i],number_word(w[i])?ART_NUMBER:ART_NAME);
        return;
    }
    if(eq(w[0],"(")&&eq(w[n-1],")")) {
        int balance=0;bool enclosed=true;
        for(int i=0;i<n-1;++i){if(eq(w[i],"("))++balance;else if(eq(w[i],")"))--balance;if(!balance){enclosed=false;break;}}
        if(enclosed){art_expression(a,parent,w+1,n-2,depth+1);return;}
    }
    /* Locate the least-binding top-level operator, matching infix grouping.
       The diagram is permissive while the compiler is still checking text. */
    int split=-1,precedence=100,balance=0;
    for(int i=0;i<n;++i) {
        if(eq(w[i],"(")){++balance;continue;}if(eq(w[i],")")){--balance;continue;}
        if(balance||i==0||i==n-1)continue;
        int rank=100;
        if(eq(w[i],"or")||eq(w[i],"||"))rank=0;
        else if(eq(w[i],"and")||eq(w[i],"&&"))rank=1;
        else if(comparison(w[i])||eq(w[i],"<")||eq(w[i],">")||eq(w[i],"==")||eq(w[i],"<=")||eq(w[i],">=")||eq(w[i],"!="))rank=2;
        else if(eq(w[i],"+")||eq(w[i],"-"))rank=3;
        else if(eq(w[i],"*")||eq(w[i],"/")||eq(w[i],"%"))rank=4;
        if(rank<100&&rank<=precedence){precedence=rank;split=i;}
    }
    if(split>=0) {
        int ring=art_node(a,parent,ART_RING,w[split].offset);
        if(ring<0)return;
        art_atom(a,ring,w[split],ART_FORM);
        art_expression(a,ring,w,split,depth+1);
        art_expression(a,ring,w+split+1,n-split-1,depth+1);
        return;
    }
    if(n==3&&eq(w[1],"of")) {
        int ring=art_node(a,parent,ART_RING,w[0].offset);
        if(ring<0)return;
        art_atom(a,ring,w[1],ART_VERB);art_atom(a,ring,w[2],ART_NOUN);art_atom(a,ring,w[0],ART_NOUN);
        return;
    }
    int ring=art_node(a,parent,ART_RING,w[0].offset);
    if(ring<0)return;
    for(int i=0;i<n&&a->count<MANDALA_ART_CAP;++i)
        if(!eq(w[i],"(")&&!eq(w[i],")")&&!eq(w[i],",")&&!eq(w[i],"of"))
            art_atom(a,ring,w[i],number_word(w[i])?ART_NUMBER:i==0?ART_FORM:ART_NAME);
}
void mandala_art(const char *source,size_t caret,MandalaArt *a) {
    memset(a,0,sizeof *a);a->hot=-1;
    art_node(a,-1,ART_RING,0);
    if(!source||!*source)return;
    /* Reserve a semantic SEQ orb: activated only for multiple root forms. */
    int seq=art_node(a,-1,ART_FORM,0),first=-1,top=0,block=0;
    bool alternate[MANDALA_ART_CAP]={0};
    size_t n=strlen(source),start=0;if(n>=SPELL_MAX_SOURCE)n=SPELL_MAX_SOURCE-1;
    while(start<n&&a->count<MANDALA_ART_CAP) {
        size_t end=start;while(end<n&&source[end]!='\n')++end;
        Word w[MAX_WORDS];int count=lex_line(source,start,end,w);
        start=end+(end<n);
        if(count<=0)continue;
        if(eq(w[0],"inscribe"))continue;
        if(eq(w[0],"end")){if(block>0){bool alt=alternate[block];block=a->nodes[block].parent;if(alt&&block>0)block=a->nodes[block].parent;}continue;}
        if(eq(w[0],"otherwise")&&block>0) {
            /* Keep the alternate nested in its original WHEN ring. */
            int other=art_node(a,block,ART_RING,w[0].offset);if(other<0)break;
            art_atom(a,other,w[0],ART_FORM);alternate[other]=true;
            block=other;continue;
        }
        int ring=art_node(a,block,ART_RING,w[0].offset);if(ring<0)break;
        if(block==0){if(first<0)first=ring;++top;}
        if(count>=3&&eq(w[1],"of")) {
            /* (rewrite subject field value): the same four vertices as Lisp. */
            art_atom(a,ring,count>=4?w[3]:w[1],ART_VERB);
            art_atom(a,ring,w[2],ART_NOUN);art_atom(a,ring,w[0],ART_NOUN);
            int val=count>=5&&(eq(w[3],"rises")||eq(w[3],"falls"))?5:4;
            art_expression(a,ring,w+val,count-val,0);
        } else if(eq(w[0],"when")||eq(w[0],"while")||eq(w[0],"repeat")||eq(w[0],"for")||eq(w[0],"word")||eq(w[0],"echo")) {
            art_atom(a,ring,w[0],ART_FORM);
            if(eq(w[0],"repeat")){if(count>=2)art_atom(a,ring,w[1],ART_NUMBER);}
            else if(eq(w[0],"for")){if(count>=3)art_atom(a,ring,w[2],ART_NOUN);}
            else art_expression(a,ring,w+1,count-1,0);
            block=ring;
        } else if(eq(w[0],"send")) {
            art_atom(a,ring,w[0],ART_VERB);if(count>1)art_atom(a,ring,w[1],ART_NOUN);
            int across=find_word(w,count,"across",3);
            if(count>3)art_expression(a,ring,w+3,across>=0?across-3:count-3,0);
            if(across>=0)art_expression(a,ring,w+across+1,count-across-1,0);
        } else if(eq(w[0],"ask")&&count>=4&&eq(w[2],"of")) {
            art_atom(a,ring,w[0],ART_VERB);art_atom(a,ring,w[3],ART_NOUN);art_atom(a,ring,w[1],ART_NOUN);
        } else if(eq(w[0],"define")) {
            art_atom(a,ring,w[0],ART_FORM);if(count>1)art_atom(a,ring,w[1],ART_NAME);
            int as=find_word(w,count,"as",2);if(as>0)art_expression(a,ring,w+as+1,count-as-1,0);
        } else if(eq(w[0],"remember")||eq(w[0],"change")) {
            art_atom(a,ring,w[0],ART_FORM);if(count>1)art_atom(a,ring,w[1],ART_NAME);
            if(count>3)art_expression(a,ring,w+3,count-3,0);
        } else {
            art_atom(a,ring,w[0],ART_VERB);
            if(count>1)art_expression(a,ring,w+1,count-1,0);
        }
    }
    if(top==1)a->root=first;
    else if(top>1&&seq>=0)a->nodes[seq].parent=0;
    /* Map the actual caret to a semantic atom. Do not highlight structural
       filler words; a caret at the end of a clause picks its last operand. */
    size_t best=(size_t)-1;
    for(int i=1;i<a->count;++i)if(a->nodes[i].kind>=0&&a->nodes[i].parent>=0) {
        size_t at=a->nodes[i].offset,d=at>caret?at-caret:caret-at;
        if(d<best){best=d;a->hot=i;}
    }
}
