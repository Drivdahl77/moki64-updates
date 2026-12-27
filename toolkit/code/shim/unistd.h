#pragma once
#include <stddef.h>
long read(int,void*,size_t);long write(int,const void*,size_t);long lseek(int,long,int);int close(int);int unlink(const char*);char* getcwd(char*,size_t);
