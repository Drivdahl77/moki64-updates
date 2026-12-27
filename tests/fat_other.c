// fx IMAGE tree | put HOST PATH | mkdir P | rm P       with FatFs (elm-chan.org), a separate program for FAT
#include "ff.h"
#include "diskio.h"
#include <stdio.h>
#include <string.h>
static FILE*im;static long n;
DSTATUS disk_initialize(BYTE d){return 0;}DSTATUS disk_status(BYTE d){return 0;}
DRESULT disk_read(BYTE d,BYTE*b,LBA_t s,UINT c){fseeko(im,(off_t)s*512,0);return fread(b,512,c,im)==c?RES_OK:RES_ERROR;}
DRESULT disk_write(BYTE d,const BYTE*b,LBA_t s,UINT c){fseeko(im,(off_t)s*512,0);return fwrite(b,512,c,im)==c?RES_OK:RES_ERROR;}
DRESULT disk_ioctl(BYTE d,BYTE c,void*b){if(c==GET_SECTOR_COUNT)*(LBA_t*)b=n;return RES_OK;}
static int tree(const char*p){DIR d;FILINFO f;FRESULT r=f_opendir(&d,*p?p:"/");if(r){printf("OPENDIR %s %d\n",p,r);return 1;}while(!(r=f_readdir(&d,&f))&&f.fname[0]){char q[4096];snprintf(q,sizeof q,"%s/%s",p,f.fname);if(f.fattrib&AM_DIR){printf("D %s\n",q);if(tree(q))return 1;}else{FIL x;unsigned long h=1469598103934665603ul,k=0;static BYTE b[65536];UINT g;if(f_open(&x,q,FA_READ)){printf("OPEN %s\n",q);return 1;}do{if(f_read(&x,b,sizeof b,&g)){printf("READ %s\n",q);return 1;}for(UINT i=0;i<g;++i)h=(h^b[i])*1099511628211ul;k+=g;}while(g);f_close(&x);printf("F %s %lu %016lx\n",q,k,h);}}return r!=0;}
int main(int c,char**a){static FATFS fs;im=fopen(a[1],"r+b");fseeko(im,0,2);n=ftello(im)/512;int r=f_mount(&fs,"",1);if(r){printf("MOUNT %d\n",r);return 2;}
 if(!strcmp(a[2],"tree")){r=tree("");if(!strcmp(c>3?a[3]:"","type"))printf("TYPE %d\n",fs.fs_type);}
 else if(!strcmp(a[2],"mkdir"))r=f_mkdir(a[3]);else if(!strcmp(a[2],"rm"))r=f_unlink(a[3]);
 else{FIL x;FILE*h=fopen(a[3],"rb");static BYTE b[65536];UINT g,w;r=f_open(&x,a[4],FA_WRITE|FA_CREATE_ALWAYS);while(!r&&(g=fread(b,1,sizeof b,h)))r=f_write(&x,b,g,&w)||w!=g;if(!r)r=f_close(&x);}
 f_unmount("");fclose(im);if(r)printf("ERROR %d\n",r);return r!=0;}
