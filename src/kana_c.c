#include "kana_num.h"
#include <string.h>

static int cp_read(const char *s, uint32_t *cp) {
    const unsigned char *p = (const unsigned char *)s;
    uint32_t x = p[0];
    int n;
    if (x < 0x80) { *cp=x; return 1; }
    if (x >= 0xc2 && x <= 0xdf) { n=2; x &= 31u; }
    else if (x >= 0xe0 && x <= 0xef) { n=3; x &= 15u; }
    else if (x >= 0xf0 && x <= 0xf4) { n=4; x &= 7u; }
    else return -1;
    for (int i=1; i<n; i++) {
        if (!p[i] || (p[i]&0xc0)!=0x80) return -1;
        x=(x<<6)|(p[i]&63u);
    }
    if ((n==3 && x<0x800) || (n==4 && x<0x10000) ||
        (x>=0xd800 && x<=0xdfff) || x>0x10ffff) return -1;
    *cp=x; return n;
}
static int delimiter(uint32_t c) {
    if (c < 128) return c <= 32 || (c>=33 && c<=47) ||
        (c>=58 && c<=64) || (c>=91 && c<=96) || (c>=123 && c<=126);
    return c==0x3000 || c==0x3001 || c==0x3002 ||
        (c>=0x3008 && c<=0x3011) || (c>=0x3014 && c<=0x301f) ||
        c==0xff01 || c==0xff1f || c==0xff0c || c==0xff0e ||
        c==0xff1a || c==0xff1b || c==0x30fb || c==0x2026;
}
static int koyori_alnum(uint32_t c) {
    return (c>=48 && c<=57)||(c>=65 && c<=90)||(c>=97 && c<=122)||
           (c>=0xff10 && c<=0xff19)||(c>=0xff21&&c<=0xff3a)||(c>=0xff41&&c<=0xff5a);
}
static int koyori_digit(uint32_t c) {
    return (c>=48 && c<=57)||(c>=0xff10 && c<=0xff19);
}
static uint32_t hira(uint32_t c) {
    if ((c>=0x30a1 && c<=0x30f6) || c==0x30fd || c==0x30fe) return c-0x60;
    return c;
}
static int kana_only(uint32_t c) {
    return (c>=0x3041 && c<=0x3096) || c==0x3099 || c==0x309a ||
           c==0x309d || c==0x309e || c==0x30fc;
}
typedef struct {
    char *out;
    size_t cap, len;
    unsigned flags;
    int status;
} sink_t;
static int put_cp(sink_t *s, uint32_t c) {
    char b[4]; size_t n;
    if(c<128){b[0]=(char)c;n=1;}
    else if(c<2048){b[0]=(char)(0xc0|(c>>6));b[1]=(char)(0x80|(c&63));n=2;}
    else if(c<65536){b[0]=(char)(0xe0|(c>>12));b[1]=(char)(0x80|((c>>6)&63));b[2]=(char)(0x80|(c&63));n=3;}
    else{b[0]=(char)(0xf0|(c>>18));b[1]=(char)(0x80|((c>>12)&63));b[2]=(char)(0x80|((c>>6)&63));b[3]=(char)(0x80|(c&63));n=4;}
    if(n>=s->cap-s->len)return KANA_EOUTPUT;
    memcpy(s->out+s->len,b,n);s->len+=n;s->out[s->len]=0;
    return 0;
}
/* For an explicitly hiragana-only representation, derive the vowel
 * from the preceding hiragana (including small kana in digraphs). */
static uint32_t previous_vowel(const char *out,size_t len) {
    static const char *const groups[]={
        "ぁあかがさざただなはばぱまゃやらゎわ",
        "ぃいきぎしじちぢにひびぴみりゐ",
        "ぅうくぐすずつづぬふぶぷむゅゆるゔ",
        "ぇえけげせぜてでねへべぺめれゑ",
        "ぉおこごそぞとどのほぼぽもょよろを"
    };
    static const uint32_t vowels[]={0x3042,0x3044,0x3046,0x3048,0x304a};
    if(len<3)return 0;
    uint32_t prev;
    if(cp_read(out+len-3,&prev)!=3)return 0;
    for(unsigned i=0;i<5;i++) {
        for(const char *p=groups[i];*p;p+=3) {
            uint32_t cp;
            if(cp_read(p,&cp)==3 && cp==prev)return vowels[i];
        }
    }
    return 0;
}
/* One character of a reading, or of text without one. */
static int put_text(sink_t *s, uint32_t c) {
    c=hira(c);
    if(c==0x30fc && (s->flags&KANA_EXPAND_LONG)){
        uint32_t v=previous_vowel(s->out,s->len);
        if(v)c=v;else s->status|=KANA_UNCONVERTED;
    }
    if(!kana_only(c) && !delimiter(c)) {
        if(!(s->flags&KANA_KEEP_ASCII) || !koyori_alnum(c))s->status|=KANA_UNCONVERTED;
        else if(c>127)c-=0xfee0u;
    }
    return put_cp(s,c);
}
static int put_reading(sink_t *s, const char *p) {
    while(*p) {
        uint32_t c; int k=cp_read(p,&c), rc;
        if(k<0)return KANA_EUTF8;
        p+=k;
        if(c==0x2019)continue; /* NAIST devoicing marker */
        if((rc=put_text(s,c))<0)return rc;
    }
    return 0;
}
/* Read an unknown word character by character, if every one has an entry
 * and it is not plain kana. Returns 1 if written, 0 if not applicable. */
static int put_guess(sink_t *s,const jdict_t *d,kana_workspace_t *w,size_t from,size_t to) {
    for(int pass=0;pass<2;pass++){
        int kana=1;
        uint32_t n;
        for(size_t p=from;p<to;p+=n){
            uint32_t c=jdict_key_char(d,w->key,to,p,&n);
            int32_t e=jdict_guess_entry(d,w->key+p,n);
            int rc;
            kana&=kana_only(hira(c));
            if(e<0 || jdict_entry_read(d,(uint32_t)e,1,w->reading,sizeof w->reading)<0)return 0;
            if(pass && (rc=put_reading(s,w->reading))<0)return rc;
        }
        if(kana)return 0;
    }
    s->status|=KANA_GUESSED;
    return 1;
}
int kana_open(kana_reader_t *r,const void *blob,size_t bytes) {
    if(!r)return KANA_EARG;
    r->ready=0;
    if(!blob || bytes<8 || ((uintptr_t)blob&3u))return KANA_EARG;
    if(jdict_open(&r->dict,(const uint8_t *)blob,bytes)<0)return KANA_EDICT;
    r->ready=1;return 0;
}
static int put_token(sink_t *s,const jdict_t *d,kana_workspace_t *w,const jdict_token_t *t) {
    int rc;
    uint32_t n;
    if(!(t->entry&JDICT_UNKNOWN_FLAG)){
        rc=jdict_entry_read(d,t->entry,(s->flags&KANA_SPOKEN)!=0,w->reading,sizeof w->reading);
        if(rc<0)return KANA_EANALYZE;
        if(rc>0 && strcmp(w->reading,"*"))return put_reading(s,w->reading);
    }else if(s->flags&KANA_GUESS_UNKNOWN){
        rc=put_guess(s,d,w,t->begin,t->end);
        if(rc)return rc<0?rc:0;
    }
    for(size_t p=t->begin;p<t->end;p+=n){
        uint32_t c=jdict_key_char(d,w->key,t->end,p,&n);
        if(!c)return KANA_EANALYZE;
        if((rc=put_text(s,c))<0)return rc;
    }
    return 0;
}
/* A number inside a segment. The analyzer sees a plain numeral and counter in
 * its place, so that the words around it keep their context. */
typedef struct {
    const char *src;
    uint32_t prev;
    uint16_t begin, end;
} span_t;
#ifndef KANA_MAX_NUMBERS
#define KANA_MAX_NUMBERS 6      /* per segment; more just start a new one */
#endif
typedef struct {
    sink_t out;
    const jdict_t *d;
    kana_workspace_t *w;
    size_t bytes, key_n;
    unsigned spans;
    span_t span[KANA_MAX_NUMBERS];
} conv_t;

static int put_number(void *ctx, uint32_t c) { return put_text((sink_t *)ctx, c); }

static int analyze(conv_t *c, size_t from, size_t to) {
    int node=jdict_search(c->d,c->w->key+from,to-from,c->w->arena,sizeof c->w->arena);
    return node>=0?node:node==-2?KANA_EWORK:KANA_EANALYZE;
}
/* Write key[from..to) along the path that starts at node. */
static int put_path(conv_t *c,int node,size_t from) {
    unsigned k=0;
    while(node>=0){
        jdict_token_t t;
        int rc=0;
        node=jdict_next(c->w->arena,node,&t);
        t.begin=(uint16_t)(t.begin+from);t.end=(uint16_t)(t.end+from);
        while(k<c->spans && c->span[k].end<=t.begin)k++;
        if(k==c->spans || t.end<=c->span[k].begin)rc=put_token(&c->out,c->d,c->w,&t);
        else if(t.begin==c->span[k].begin){
            int counted,error;
            kana_number(c->span[k].src,c->span[k].prev,c->out.flags,&counted,put_number,&c->out,&error);
            rc=error;
        }
        if(rc<0)return rc;
    }
    return 0;
}
/* Analyze and write what has been collected. */
static int flush(conv_t *c) {
    int rc=0,node,crossing=0;
    if(!c->key_n)return 0;
    if((node=analyze(c,0,c->key_n))<0)return node;
    if(c->spans){
        /* A word may have swallowed part of a number (三+角 -> 三角). */
        unsigned k=0;
        for(int i=node;i>=0;){
            jdict_token_t t;
            i=jdict_next(c->w->arena,i,&t);
            while(k<c->spans && c->span[k].end<=t.begin)k++;
            if(k<c->spans && t.end>c->span[k].begin &&
               (t.begin<c->span[k].begin || t.end>c->span[k].end))crossing=1;
        }
    }
    if(!crossing)rc=put_path(c,node,0);
    else {
        /* Then analyze the text between the numbers on its own. */
        size_t at=0;
        for(unsigned k=0;k<=2*c->spans && rc>=0;k++){
            size_t to=k==2*c->spans?c->key_n:k%2?c->span[k/2].end:c->span[k/2].begin;
            if(to>at && (rc=node=analyze(c,at,to))>=0)rc=put_path(c,node,at);
            at=to;
        }
    }
    c->bytes=c->key_n=0;c->spans=0;
    return rc;
}
static int collect(conv_t *c,const char *s,size_t n) {
    size_t kn=sizeof c->w->key-c->key_n;
    int rc;
    if(!n)return 0;
    if((c->bytes+=n)>KANA_MAX_SEGMENT)return KANA_ESEGMENT;
    rc=jdict_encode_key(c->d,(const uint8_t *)s,n,c->w->key+c->key_n,&kn);
    if(rc)return rc==-2?KANA_ESEGMENT:KANA_EANALYZE;
    c->key_n+=kn;
    return 0;
}
/* If a number starts at p, add it to the segment and set its length.
 * Otherwise returns how many bytes to pass on as text. */
static int collect_number(conv_t *c,const char *p,uint32_t prev,size_t *len) {
    int counted,rc;
    *len=kana_number(p,prev,c->out.flags,&counted,NULL,NULL,&rc);
    if(!*len)return rc;
    if(c->spans==KANA_MAX_NUMBERS && (rc=flush(c))<0)return rc;
    span_t *v=&c->span[c->spans];
    v->src=p;v->prev=prev;v->begin=(uint16_t)c->key_n;
    if((rc=collect(c,counted?"三個":"三",counted?6:3))<0)return rc;
    v->end=(uint16_t)c->key_n;
    c->spans++;
    return 0;
}
static int convert(conv_t *v,const char *s) {
    const char *p=s,*start=s,*text=s;   /* no number before `text` */
    uint32_t prev=0;
    const unsigned flags=v->out.flags;
    int rc;
    while(*p){
        uint32_t c;
        int k=cp_read(p,&c);
        if(k<0)return KANA_EUTF8;
        if((flags&KANA_NUMBERS) && p>=text && (koyori_digit(c) || c=='-' || c==0x2212 || c==0xff0d)){
            size_t n;
            /* Text before the number first; harmless if it is not one. */
            if((rc=collect(v,start,(size_t)(p-start)))<0)return rc;
            start=p;
            if((rc=collect_number(v,p,prev,&n))<0)return rc;
            if(n){
                p+=n;start=p;
                prev=n>=3 && !memcmp(p-3,"月",3)?0x6708u:KANA_AFTER_NUMBER;
                continue;
            }
            text=p+rc;
        }
        int ascii=(flags&KANA_KEEP_ASCII) && koyori_alnum(c);
        if(ascii || delimiter(c) || ((flags&KANA_KEEP_ASCII) && c==0x5e74 && koyori_digit(prev))){
            if((rc=collect(v,start,(size_t)(p-start)))<0 || (rc=flush(v))<0)return rc;
            if((rc=put_cp(&v->out,ascii && c>127?c-0xfee0u:c))<0)return rc;
            start=p+k;
        }
        prev=c;p+=k;
        if((size_t)(p-start)>KANA_MAX_SEGMENT)return KANA_ESEGMENT;
    }
    if((rc=collect(v,start,(size_t)(p-start)))<0 || (rc=flush(v))<0)return rc;
    return v->out.status;
}
int kana_convert(const kana_reader_t *r,kana_workspace_t *w,const char *s,char *out,size_t cap,unsigned flags){
    conv_t c;
    int rc;
    if(!out || !cap)return KANA_EARG;
    *out=0;
    if(!r || !r->ready || !w || !s || (flags&~(unsigned)KANA_ALL_FLAGS))return KANA_EARG;
    c.out.out=out;c.out.cap=cap;c.out.len=0;c.out.flags=flags;c.out.status=0;
    c.d=&r->dict;c.w=w;c.bytes=c.key_n=0;c.spans=0;
    rc=convert(&c,s);
    if(rc<0)*out=0;
    return rc;
}

int kana_koyori_prepare(const kana_reader_t *r,kana_workspace_t *w,const char *s,char *out,size_t cap){
    return kana_convert(r,w,s,out,cap,KANA_SPOKEN|KANA_KEEP_ASCII);
}

size_t kana_chunk(const char *kana,size_t max_bytes){
    size_t i=0,pause=0,particle=0,mora=0;
    while(kana[i]){
        uint32_t c,next;
        int k=cp_read(kana+i,&c);
        if(k<0)k=1;
        if(i+(size_t)k>max_bytes)return pause?pause:particle?particle:mora?mora:i;
        i+=(size_t)k;
        if(cp_read(kana+i,&next)<0)next=0;
        if(c==0x3002 || c==0xff01 || c==0xff1f || c=='!' || c=='?' || c=='\n' ||
           (c=='.' && next<=32)){
            /* Closing marks belong to the sentence. */
            if(next!=0x3002 && next!=0xff01 && next!=0xff1f && next!='!' && next!='?' &&
               next!=0x300d && next!=0x300f && next!=0xff09 && next!=')')return i;
        }
        if(c==0x3001 || c==0x3000 || c==' ' || (c==',' && next<=32))pause=i;
        if(c==0x3092)particle=i;
        /* Not before a small kana, ー, ん or っ, and not after っ. */
        if(c!=0x3063 && next!=0x3093 && next!=0x30fc && next!=0x3063 &&
           !(next>=0x3041 && next<=0x3049 && next%2) && next!=0x3083 && next!=0x3085 &&
           next!=0x3087 && next!=0x308e)mora=i;
    }
    return i;
}
