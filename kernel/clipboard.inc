// The desktop clipboard (0.19.0): plain text that every program can read.
// TUEY 64 and Bookkeeper also keep their own richer copy (styles; formulas and formats).
// A program pastes its own rich copy when the desktop clipboard still holds what it put
// there (same serial number); otherwise it pastes the plain text, whoever copied it.
constexpr uint32_t clip_text_max=131072;
char clip_text[clip_text_max];uint32_t clip_text_len=0,clip_serial=0;int clip_owner=-1;
void clip_put(int owner,const char* s,uint32_t n){
 if(n>clip_text_max)n=clip_text_max;
 for(uint32_t i=0;i<n;++i)clip_text[i]=s[i];
 clip_text_len=n;++clip_serial;clip_owner=owner;
}
bool clip_has(){return clip_text_len>0;}
