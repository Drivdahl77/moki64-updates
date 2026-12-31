// Reads the titles MOKI makes for music CDs with GNU libcdio's reader, which knows nothing of MOKI (0.111.0). libcdio is not in this repository:
//   git clone https://github.com/libcdio/libcdio FOLDER; then LIBCDIO=FOLDER in front of ./test-desktop.sh, or the three lines there.
#include <cdio/cdtext.h>
#include <cdio/logging.h>
#include <cdio/utf8.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
static int warned=0;
void cdio_warn(const char*f,...){va_list a;va_start(a,f);vprintf(f,a);va_end(a);++warned;}
void cdio_debug(const char*f,...){(void)f;}void cdio_info(const char*f,...){(void)f;}void cdio_error(const char*f,...){(void)f;++warned;}
bool cdio_charset_to_utf8(const char*s,size_t n,cdio_utf8_t**d,const char*c){(void)c;*d=malloc(n+1);memcpy(*d,s,n);(*d)[n]=0;return true;}
bool cdio_charset_from_utf8(cdio_utf8_t*s,char**d,int*n,const char*c){(void)c;*d=strdup(s);*n=(int)strlen(s);return true;}
int main(int c,char**v){
 long texts=0,discs=0;const cdtext_field_t kind[4]={CDTEXT_FIELD_TITLE,CDTEXT_FIELD_PERFORMER,CDTEXT_FIELD_SONGWRITER,CDTEXT_FIELD_MESSAGE};
 for(int i=1;i<c;++i){
  static unsigned char b[70000];FILE*f=fopen(v[i],"rb");size_t n=fread(b,1,sizeof b,f);fclose(f);cdtext_t*t=cdtext_init();
  if(cdtext_data_init(t,b,n)||warned){printf("FAILED: %s is not read\n",v[i]);return 1;}
  char p[500];snprintf(p,sizeof p,"%s",v[i]);strcpy(p+strlen(p)-3,"txt");f=fopen(p,"rb");char l[300];long want=0,got=0;
  while(fgets(l,300,f)){l[strcspn(l,"\n")]=0;int a=0,k=0,at=0;sscanf(l,"%d %d%n",&a,&k,&at);const char*g=cdtext_get_const(t,kind[k],(track_t)a);if(!g||strcmp(g,l+at+1)){printf("FAILED: %s, song %d: \"%s\" instead of \"%s\"\n",v[i],a,g?g:"nothing",l+at+1);return 1;}++want;}
  fclose(f);for(int a=0;a<100;++a)for(int k=0;k<MAX_CDTEXT_FIELDS;++k)if(cdtext_get_const(t,(cdtext_field_t)k,(track_t)a))++got;
  if(got!=want){printf("FAILED: %s has %ld texts instead of %ld\n",v[i],got,want);return 1;}
  texts+=want;++discs;cdtext_destroy(t);}
 printf("PASS titles read by GNU libcdio: %ld discs, %ld texts\n",discs,texts);return 0;}
