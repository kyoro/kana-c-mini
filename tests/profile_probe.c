#include "kana_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static kana_reader_t r;
static kana_workspace_t w;
int main(int argc,char **argv){
 if(argc!=2)return 2;
 FILE *f=fopen(argv[1],"rb"); if(!f)return 2;
 fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
 void *p=malloc(n);if(!p||fread(p,1,n,f)!=(size_t)n)return 2;
 fclose(f); if(kana_open(&r,p,n))return 2;
 printf("ws=%zu reader=%zu\n",sizeof(w),sizeof(r));
 char in[4096],out[8192];
 while(fgets(in,sizeof in,stdin)){
  in[strcspn(in,"\n")]=0;
  int rc=kana_convert(&r,&w,in,out,sizeof out,KANA_SPOKEN|KANA_EXPAND_LONG);
  printf("%d\t%s\n",rc,out);
 }
 free(p);
}
