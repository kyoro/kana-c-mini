#include "kana_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static kana_reader_t r;
static kana_workspace_t w;
int main(int argc,char **argv){
    if(argc<3 || argc>5){fprintf(stderr,"usage: kana_cli dict.krd text [read|spoken|pure|koyori] [numbers]\n");return 2;}
    FILE *f=fopen(argv[1],"rb"); if(!f){perror("dict");return 2;}
    if(fseek(f,0,SEEK_END)){fclose(f);return 2;}
    long n=ftell(f);if(n<=0 || fseek(f,0,SEEK_SET)){fclose(f);return 2;}
    void *b=malloc((size_t)n);
    if(!b || fread(b,1,(size_t)n,f)!=(size_t)n){fclose(f);free(b);return 2;}
    fclose(f);
    char out[4096];
    int rc=kana_open(&r,b,(size_t)n);
    unsigned flags=0;
    if(argc>3 && strcmp(argv[3],"read")){
        flags=KANA_SPOKEN;
        if(!strcmp(argv[3],"pure"))flags|=KANA_EXPAND_LONG;
        if(!strcmp(argv[3],"koyori"))flags|=KANA_KEEP_ASCII;
    }
    if(argc>4)flags|=KANA_NUMBERS;
    if(rc>=0)rc=kana_convert(&r,&w,argv[2],out,sizeof out,flags);
    if(rc>=0)puts(out);
    fprintf(stderr,"status=%d\n",rc);free(b);
    return rc<0?2:(rc?1:0);
}
