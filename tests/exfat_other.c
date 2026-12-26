// rx IMAGE COMMAND...: put HOSTFILE PATH | get PATH HOSTFILE | mkdir P | rm P | rmdir P | mv A B | tree (path, kind, size, checksum)
#include "exfat.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
static struct exfat ef;
static unsigned long sum(struct exfat_node*n){char b[65536];uint64_t at=0;unsigned long h=1469598103934665603ul;while(at<n->size){ssize_t k=exfat_generic_pread(&ef,n,b,sizeof b,at);if(k<=0){printf("READ ERROR\n");exit(3);}for(ssize_t i=0;i<k;++i)h=(h^(unsigned char)b[i])*1099511628211ul;at+=k;}return h;}
static void tree(struct exfat_node*d,const char*p){struct exfat_iterator it;if(exfat_opendir(&ef,d,&it)){printf("OPENDIR FAILED %s\n",p);exit(3);}struct exfat_node*n;while((n=exfat_readdir(&it))){char nm[1024],q[4096];exfat_get_name(n,nm);snprintf(q,sizeof q,"%s/%s",p,nm);if(n->attrib&0x10){printf("D %s\n",q);tree(n,q);}else printf("F %s %llu %016lx\n",q,(unsigned long long)n->size,sum(n));exfat_put_node(&ef,n);}exfat_closedir(&ef,&it);}
int main(int c,char**a){
 if(exfat_mount(&ef,a[1],"")){printf("MOUNT FAILED\n");return 2;}int r=0;const char*k=a[2];struct exfat_node*n;
 if(!strcmp(k,"tree"))tree(ef.root,"");
 else if(!strcmp(k,"mkdir"))r=exfat_mkdir(&ef,a[3]);
 else if(!strcmp(k,"mv"))r=exfat_rename(&ef,a[3],a[4]);
 else if(!(r=(!strcmp(k,"put")?exfat_mknod(&ef,a[4]):0))&&!(r=exfat_lookup(&ef,&n,!strcmp(k,"put")?a[4]:a[3]))){
  if(!strcmp(k,"rm")){r=exfat_unlink(&ef,n);exfat_put_node(&ef,n);if(!r)r=exfat_cleanup_node(&ef,n);}
  else if(!strcmp(k,"rmdir")){r=exfat_rmdir(&ef,n);exfat_put_node(&ef,n);if(!r)r=exfat_cleanup_node(&ef,n);}
  else if(!strcmp(k,"put")){FILE*f=fopen(a[3],"rb");static char b[1<<20];off_t at=0;size_t m;while((m=fread(b,1,sizeof b,f)))if(exfat_generic_pwrite(&ef,n,b,m,at)!=(ssize_t)m){r=-EIO;break;}else at+=m;fclose(f);exfat_flush_node(&ef,n);exfat_put_node(&ef,n);}
  else if(!strcmp(k,"get")){FILE*f=fopen(a[4],"wb");static char b[1<<20];off_t at=0;ssize_t m;while(at<(off_t)n->size&&(m=exfat_generic_pread(&ef,n,b,sizeof b,at))>0){fwrite(b,1,m,f);at+=m;}fclose(f);exfat_put_node(&ef,n);}
 }
 if(r)printf("ERROR %d %s\n",r,strerror(-r));
 exfat_flush_nodes(&ef);exfat_flush(&ef);exfat_unmount(&ef);return r?1:0;}
