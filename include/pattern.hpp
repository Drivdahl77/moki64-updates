#pragma once
namespace mokie {
inline bool has_pattern(const char* s){for(;*s;++s)if(*s=='*'||*s=='?')return true;return false;}
inline char pattern_fold(char c){return c>='a'&&c<='z'?char(c-'a'+'A'):c;}
// Advance one UTF-8 character (stored names are validated by the filesystems).
inline const char* pattern_next(const char* n){
 unsigned c=static_cast<unsigned char>(*n);unsigned extra=c>=0xf0?3:c>=0xe0?2:c>=0xc0?1:0;
 ++n;while(extra&&*n&&(static_cast<unsigned char>(*n)&0xc0)==0x80){++n;--extra;}return n;
}
// DOS convention: *.* includes extensionless names; ? consumes one character.
inline bool filename_match(const char* p,const char* n){
 if(p[0]=='*'&&p[1]=='.'&&p[2]=='*'&&!p[3])p="*";
 const char* star=nullptr;const char* retry=nullptr;
 while(*n){if(*p=='?'){++p;n=pattern_next(n);}
 else if(*p&&pattern_fold(*p)==pattern_fold(*n)){++p;++n;}
 else if(*p=='*'){star=p++;retry=n;}else if(star){p=star+1;retry=pattern_next(retry);n=retry;}else return false;}
 while(*p=='*')++p;
 return !*p;
}
}
