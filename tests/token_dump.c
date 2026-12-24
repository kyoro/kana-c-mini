#include "kana_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static kana_reader_t r;
static kana_workspace_t w;
static jdict_token_t tokens[4096];
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb");if(!f)return 2;
 if(fseek(f,0,SEEK_END))return 2;
 long n=ftell(f);if(n<=0 || fseek(f,0,SEEK_SET))return 2;
 void *p=malloc((size_t)n);
 if(!p || fread(p,1,(size_t)n,f)!=(size_t)n)return 2;
 fclose(f);
 if(kana_open(&r,p,(size_t)n))return 2;
 char in[4096],out[8192];
 while(fgets(in,sizeof in,stdin)){
   in[strcspn(in,"\n")]=0;
   size_t kn=sizeof w.key;
   if(jdict_encode_key(&r.dict,(const uint8_t*)in,strlen(in),w.key,&kn)!=0){puts("key-error");continue;}
   int nt=jdict_analyze(&r.dict,w.key,kn,w.arena,sizeof w.arena,tokens,4096);
   printf("%d:",nt);
   for(int i=0;i<nt;i++)printf(" %u,%u,%u",(unsigned)tokens[i].begin,(unsigned)tokens[i].end,(unsigned)tokens[i].entry);
   puts("");
   (void)out;
 }
 free(p);return 0;
}
