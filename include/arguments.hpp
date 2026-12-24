#pragma once
// Decode doubled quotes inside a quoted token; backslashes remain path bytes.
// cap: how many tokens fit in args (DIR takes up to 8; everything else 4).
int arguments(char* input,char** args,unsigned cap=4){unsigned count=0;char* p=input;
 while(*p){while(*p==' ')++p;if(!*p)break;if(count==cap)return -1;
 if(*p=='"'){char* out=++p;args[count++]=out;bool closed=false;
 while(*p){if(*p=='"'){if(p[1]=='"'){*out++='"';p+=2;continue;}++p;closed=true;break;}*out++=*p++;}
 if(!closed||(*p&&*p!=' '))return -1;
 *out=0;
 }else {args[count++]=p;while(*p&&*p!=' ')++p;if(*p)*p++=0;}}
 return int(count);
}
// The console command line. The command word is uppercased; DIR takes up to 8 tokens (its
// switches), SMB 6, everything else 4. "DIR/W" is read as "DIR /W" (spill holds the "/W", 64 bytes).
// args needs room for 9. Returns -1 for an unmatched quote or too many tokens.
inline int command_arguments(char* line,char** args,char* spill){
 int argc=arguments(line,args,8);if(argc<=0)return argc;
 for(char* p=args[0];*p;++p)if(*p>='a'&&*p<='z')*p-=32;
 char* c=args[0];
 if(c[0]=='D'&&c[1]=='I'&&c[2]=='R'&&c[3]=='/'&&argc<8){
  unsigned n=0;
  while(c[3+n]&&n<63){spill[n]=c[3+n];++n;}
  if(c[3+n])return -1;
  spill[n]=0;c[3]=0;
  for(int i=argc;i>1;--i)args[i]=args[i-1];
  args[1]=spill;++argc;
 }
 const bool dir=c[0]=='D'&&c[1]=='I'&&c[2]=='R'&&!c[3];
 const bool smb=c[0]=='S'&&c[1]=='M'&&c[2]=='B'&&!c[3];   // SMB MOUNT Z: host share user is six words
 if(argc>(smb?6:4)&&!dir)return -1;
 return argc;
}
