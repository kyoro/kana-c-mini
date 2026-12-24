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
static uint32_t hira(uint32_t c) {
    if ((c>=0x30a1 && c<=0x30f6) || c==0x30fd || c==0x30fe) return c-0x60;
    return c;
}
static int kana_only(uint32_t c) {
    return (c>=0x3041 && c<=0x3096) || c==0x3099 || c==0x309a ||
           c==0x309d || c==0x309e || c==0x30fc;
}
static int append_bytes(char *o,size_t cap,size_t *len,const char *s,size_t n) {
    if (n >= cap-*len) return KANA_EOUTPUT;
    memcpy(o+*len,s,n); *len+=n; o[*len]=0; return 0;
}
static int append_cp(char *o,size_t cap,size_t *len,uint32_t c) {
    char b[4]; size_t n;
    if(c<128){b[0]=(char)c;n=1;}
    else if(c<2048){b[0]=(char)(0xc0|(c>>6));b[1]=(char)(0x80|(c&63));n=2;}
    else if(c<65536){b[0]=(char)(0xe0|(c>>12));b[1]=(char)(0x80|((c>>6)&63));b[2]=(char)(0x80|(c&63));n=3;}
    else{b[0]=(char)(0xf0|(c>>18));b[1]=(char)(0x80|((c>>12)&63));b[2]=(char)(0x80|((c>>6)&63));b[3]=(char)(0x80|(c&63));n=4;}
    return append_bytes(o,cap,len,b,n);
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
static int write_text(const char *s,size_t n,char *out,size_t cap,size_t *len,int *status,int from_dictionary,unsigned flags) {
    size_t i=0;
    while(i<n) {
        uint32_t c; int k=cp_read(s+i,&c);
        if(k<0 || (size_t)k>n-i) return KANA_EUTF8;
        if(from_dictionary && c==0x2019) { i+=(size_t)k; continue; } /* NAIST devoicing marker */
        c=hira(c);
        if(c==0x30fc && (flags&KANA_EXPAND_LONG)){
            uint32_t v=previous_vowel(out,*len);
            if(v)c=v;else *status|=KANA_UNCONVERTED;
        }
        if(!kana_only(c) && !delimiter(c)) *status |= KANA_UNCONVERTED;
        int rc=append_cp(out,cap,len,c);
        if(rc<0)return rc;
        i+=(size_t)k;
    }
    return 0;
}
static int all_kana(const char *s) {
    while(*s){uint32_t c;int k=cp_read(s,&c);if(k<0 || !kana_only(hira(c)))return 0;s+=k;}
    return 1;
}
/* Feature fields are surface, six POS fields, original, reading, pronunciation,
 * accent, chain. Comma input is split before dictionary analysis. */
static int feature_field(const char *s,unsigned index,const char **start,size_t *n) {
    while(index--) { s=strchr(s,','); if(!s)return -1; ++s; }
    const char *end=strchr(s,',');
    if(!end)return -1;
    *start=s; *n=(size_t)(end-s);
    if(!*n || (*n==1 && **start=='*'))return -1;
    return 0;
}
int kana_open(kana_reader_t *r,const void *blob,size_t bytes) {
    if(!r)return KANA_EARG;
    r->ready=0;
    if(!blob || bytes<8 || ((uintptr_t)blob&3u))return KANA_EARG;
    if(jdict_open(&r->dict,(const uint8_t *)blob,bytes)<0)return KANA_EDICT;
    r->ready=1;return 0;
}
static int segment(const kana_reader_t *r,kana_workspace_t *w,
                   const char *s,size_t n,char *o,size_t cap,size_t *len,unsigned flags,int *status) {
    if(n>KANA_MAX_SEGMENT)return KANA_ESEGMENT;
    size_t kn=sizeof w->key;
    if(jdict_encode_key(&r->dict,(const uint8_t *)s,n,w->key,&kn)!=0)return KANA_EANALYZE;
    int nt=jdict_analyze(&r->dict,w->key,kn,w->arena,sizeof w->arena,w->tokens,KANA_MAX_TOKENS);
    if(nt<=0)return KANA_EANALYZE;
    for(int i=0;i<nt;i++){
        const jdict_token_t *t=&w->tokens[i];
        int sn=jdict_key_to_utf8(&r->dict,w->key,t->begin,t->end,w->surface,sizeof w->surface);
        if(sn<0)return KANA_EANALYZE;
        int f=-1;
        if(t->entry & JDICT_UNKNOWN_FLAG){
            if(all_kana(w->surface)) {
                int rc=write_text(w->surface,(size_t)sn,o,cap,len,status,0,flags);
                if(rc<0)return rc;
                continue;
            }
            if(flags&KANA_GUESS_UNKNOWN){
                f=jdict_unk_guess(&r->dict,t->entry,w->surface,w->feature,sizeof w->feature);
                if(f>=0)*status|=KANA_GUESSED;
            }
        }else{
            f=jdict_entry_feature(&r->dict,t->entry,w->surface,w->feature,sizeof w->feature);
            if(f<0)return KANA_EANALYZE;
        }
        const char *read=NULL;size_t rn=0;
        if(f<0 || feature_field(w->feature,(flags&KANA_SPOKEN)?9u:8u,&read,&rn)<0){
            read=w->surface;rn=(size_t)sn;
        }
        int rc=write_text(read,rn,o,cap,len,status,read!=w->surface,flags);
        if(rc<0)return rc;
    }
    return 0;
}
int kana_convert(const kana_reader_t *r,kana_workspace_t *w,const char *s,char *out,size_t cap,unsigned flags){
    if(!out || !cap)return KANA_EARG;
    *out=0;
    if(!r || !r->ready || !w || !s || (flags&~7u))return KANA_EARG;
    const char *p=s,*start=s;size_t len=0;int status=0,rc=0;
    while(*p){
        uint32_t c;int k=cp_read(p,&c);
        if(k<0){rc=KANA_EUTF8;goto fail;}
        if(delimiter(c)){
            if(p>start && (rc=segment(r,w,start,(size_t)(p-start),out,cap,&len,flags,&status))<0)goto fail;
            if((rc=append_bytes(out,cap,&len,p,(size_t)k))<0)goto fail;
            start=p+k;
        }
        p+=k;
        if((size_t)(p-start)>KANA_MAX_SEGMENT){rc=KANA_ESEGMENT;goto fail;}
    }
    if(p>start && (rc=segment(r,w,start,(size_t)(p-start),out,cap,&len,flags,&status))<0)goto fail;
    return status;
fail:
    *out=0;return rc;
}
