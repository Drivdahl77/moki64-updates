/* String functions for the kernel build of lwIP. memset/memcpy/memmove/memcmp are in
 * kernel/main.cpp; these are the rest. */
#include <string.h>
#include <stdlib.h>
size_t strlen(const char* s){size_t n=0;while(s[n])++n;return n;}
int strcmp(const char* a,const char* b){while(*a&&*a==*b){++a;++b;}return (unsigned char)*a-(unsigned char)*b;}
int strncmp(const char* a,const char* b,size_t n){for(size_t i=0;i<n;++i){if(a[i]!=b[i])return (unsigned char)a[i]-(unsigned char)b[i];if(!a[i])return 0;}return 0;}
char* strncpy(char* d,const char* s,size_t n){size_t i=0;for(;i<n&&s[i];++i)d[i]=s[i];for(;i<n;++i)d[i]=0;return d;}
int atoi(const char* s){int sign=1,v=0;while(*s==' ')++s;if(*s=='-'||*s=='+'){if(*s=='-')sign=-1;++s;}while(*s>='0'&&*s<='9'){v=v*10+(*s-'0');++s;}return sign*v;}
