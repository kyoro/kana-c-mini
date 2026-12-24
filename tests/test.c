#include "kana_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static kana_reader_t r;
static kana_workspace_t w;
static int check(const char *input,unsigned flags,int status,const char *expected) {
    char out[2048];
    int got=kana_convert(&r,&w,input,out,sizeof out,flags);
    if(got!=status || strcmp(out,expected)){
        fprintf(stderr,"FAIL %s: (%d) %s expected (%d) %s\n",input,got,out,status,expected);return 1;
    }
    return 0;
}
int main(int argc,char **argv){
    if(argc!=2)return 2;
    FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
    if(n<8)return 2;
    void *p=malloc((size_t)n);if(!p || fread(p,1,(size_t)n,f)!=(size_t)n)return 2;
    fclose(f);
    if(kana_open(&r,p,(size_t)n))return 2;
    int fails=0;
    fails+=check("今日は良い天気です。",0,0,"きょうはよいてんきです。");
    fails+=check("今日は良い天気です。",KANA_SPOKEN,0,"きょーわよいてんきです。");
    fails+=check("今日は良い天気です。",KANA_SPOKEN|KANA_EXPAND_LONG,0,"きょおわよいてんきです。");
    fails+=check("東京へ出張します。",0,0,"とうきょうへしゅっちょうします。");
    fails+=check("漢字を読む",0,0,"かんじをよむ");
    fails+=check("日本語 テスト！",0,0,"にほんご てすと！");
    fails+=check("あいうえおカキクケコ",0,0,"あいうえおかきくけこ");
    fails+=check("未知",0,KANA_UNCONVERTED,"未知");
    fails+=check("123",0,KANA_UNCONVERTED,"123");
    fails+=check("123",KANA_NUMBERS,0,"ひゃくにじゅうさん");
    fails+=check("",0,0,"");
    fails+=check("\xff",0,KANA_EUTF8,"");
    fails+=check("\xe3\x81",0,KANA_EUTF8,"");
    char tiny[2]="x",longs[400];memset(longs,'x',399);longs[399]=0;
    fails+=kana_convert(&r,&w,"漢字",tiny,sizeof tiny,0)!=KANA_EOUTPUT || tiny[0]!=0;
    fails+=check(longs,0,KANA_ESEGMENT,"");
    fails+=kana_open(&r,"bad!",4)!=KANA_EARG;
    const char *k="きょうわ、よいてんきです。ほんをよむ";
    fails+=kana_chunk(k,200)!=strlen("きょうわ、よいてんきです。");
    fails+=kana_chunk(k,30)!=strlen("きょうわ、");
    fails+=kana_chunk("ほんをよみました",18)!=strlen("ほんを");
    fails+=kana_chunk("かしゅ",8)!=strlen("か");
    fails+=kana_chunk("「はい。」と",200)!=strlen("「はい。」と");
    fails+=kana_chunk("3.14です",200)!=strlen("3.14です");
    fails+=kana_chunk("",200)!=0;
    printf("workspace=%zu bytes; failures=%d\n",sizeof w,fails);
    free(p);return fails?1:0;
}
