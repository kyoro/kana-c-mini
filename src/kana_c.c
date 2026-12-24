#include "kana_c.h"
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
static int segment(sink_t *o,const jdict_t *d,kana_workspace_t *w,const char *s,size_t n) {
    size_t kn=sizeof w->key;
    int rc,node;
    if(n>KANA_MAX_SEGMENT)return KANA_ESEGMENT;
    rc=jdict_encode_key(d,(const uint8_t *)s,n,w->key,&kn);
    if(rc)return rc==-2?KANA_ESEGMENT:KANA_EANALYZE;
    node=jdict_search(d,w->key,kn,w->arena,sizeof w->arena);
    if(node<0)return node==-2?KANA_EWORK:KANA_EANALYZE;
    while(node>=0){
        jdict_token_t t;
        node=jdict_next(w->arena,node,&t);
        if((rc=put_token(o,d,w,&t))<0)return rc;
    }
    return 0;
}
int kana_convert(const kana_reader_t *r,kana_workspace_t *w,const char *s,char *out,size_t cap,unsigned flags){
    if(!out || !cap)return KANA_EARG;
    *out=0;
    if(!r || !r->ready || !w || !s || (flags&~(unsigned)KANA_ALL_FLAGS))return KANA_EARG;
    sink_t o={out,cap,0,flags,0};
    const char *p=s,*start=s;int rc=0;uint32_t prev=0;
    while(*p){
        uint32_t c;int k=cp_read(p,&c);
        if(k<0){rc=KANA_EUTF8;goto fail;}
        int ascii=(flags&KANA_KEEP_ASCII) && koyori_alnum(c);
        if(ascii || delimiter(c) || ((flags&KANA_KEEP_ASCII) && c==0x5e74 && koyori_digit(prev))){
            if(p>start && (rc=segment(&o,&r->dict,w,start,(size_t)(p-start)))<0)goto fail;
            if((rc=put_cp(&o,ascii && c>127?c-0xfee0u:c))<0)goto fail;
            start=p+k;
        }
        prev=c;p+=k;
        if((size_t)(p-start)>KANA_MAX_SEGMENT){rc=KANA_ESEGMENT;goto fail;}
    }
    if(p>start && (rc=segment(&o,&r->dict,w,start,(size_t)(p-start)))<0)goto fail;
    return o.status;
fail:
    *out=0;return rc;
}

int kana_koyori_prepare(const kana_reader_t *r,kana_workspace_t *w,const char *s,char *out,size_t cap){
    return kana_convert(r,w,s,out,cap,KANA_SPOKEN|KANA_KEEP_ASCII);
}
