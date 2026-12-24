#include "kana_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static kana_reader_t r;
static kana_workspace_t w;
int main(int argc,char **argv){
    if(argc<3 || argc>4){fprintf(stderr,"usage: kana_cli dict.bin text [spoken|pure|koyori]\n");return 2;}
    FILE *f=fopen(argv[1],"rb"); if(!f){perror("dict");return 2;}
    if(fseek(f,0,SEEK_END)){fclose(f);return 2;}
    long n=ftell(f);if(n<=0 || fseek(f,0,SEEK_SET)){fclose(f);return 2;}
    void *b=malloc((size_t)n);
    if(!b || fread(b,1,(size_t)n,f)!=(size_t)n){fclose(f);free(b);return 2;}
    fclose(f);
    char out[4096];
    int rc=kana_open(&r,b,(size_t)n);
    if(rc>=0 && argc==4 && strcmp(argv[3],"koyori")==0)rc=kana_koyori_prepare(&r,&w,argv[2],out,sizeof out);
    else if(rc>=0)rc=kana_convert(&r,&w,argv[2],out,sizeof out,argc==4?(strcmp(argv[3],"pure")==0?(KANA_SPOKEN|KANA_EXPAND_LONG):KANA_SPOKEN):0);
    if(rc>=0)puts(out);
    fprintf(stderr,"status=%d\n",rc);free(b);
    return rc<0?2:(rc?1:0);
}
