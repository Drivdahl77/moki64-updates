// Windowed Console (C2). Runs the existing MOKI64 command parser inside the Console window.
// Included inside namespace gui. Output of say()/console_char() is captured into a private
// scrolling text buffer while a command runs (::wc_capture); the full-screen console grid is
// not touched. Lines are stored unwrapped and wrapped when painted, so resizing just works.
void paint();
constexpr unsigned wc_lines=400,wc_width=240,wc_input_max=1023;
char wc_text[wc_lines][wc_width];
unsigned short wc_len[wc_lines];
uint8_t wc_tint[wc_lines][wc_width];   // 0.49.0: colour of each character (LS)
unsigned wc_last=0,wc_count=1,wc_prompt_cols=0;
bool wc_started=false,wc_busy=false,wc_dirty=false;
uint64_t wc_painted=0;

void wc_newline(){
 wc_last=(wc_last+1)%wc_lines;wc_len[wc_last]=0;if(wc_count<wc_lines)++wc_count;
 wc_dirty=true;
}
// Bold file names are stored with the high bit set.
void wc_put(char c,bool bold,uint8_t tint){
 if(c=='\n'){wc_newline();return;}
 if(c=='\t'){unsigned n=8-wc_len[wc_last]%8;while(n--)wc_put(' ',false,0);return;}
 if(c<32||c>126)c='?';
 if(wc_len[wc_last]>=wc_width)wc_newline();
 wc_tint[wc_last][wc_len[wc_last]]=tint;
 wc_text[wc_last][wc_len[wc_last]++]=bold?char(uint8_t(c)|0x80):c;
 wc_dirty=true;
}
// Removes what is on the last line (the -- MORE -- prompt).
void wc_back(){if(wc_len[wc_last]){--wc_len[wc_last];wc_dirty=true;}}   // one place back (SSH)
void wc_erase_line(){wc_len[wc_last]=0;wc_dirty=true;}
void wc_clear(){
 for(unsigned i=0;i<wc_lines;++i)wc_len[i]=0;
 wc_last=0;wc_count=1;wc_dirty=true;
}
// Called from key() while a command waits for input, so prompts and output become visible.
void wc_idle(){
 if(!wc_dirty||!windows[console_window].open)return;
 const uint64_t now=perf::ticks();
 if(now-wc_painted<60000000ull)return;
 wc_painted=now;wc_dirty=false;dirty=true;paint();
}
// Columns and rows of text the window shows now (DIR /W and /P use them).
void wc_size(unsigned& c,unsigned& r){const auto& w=windows[console_window];const int cc=(w.w-16)/10,rr=(w.h-46)/20;c=cc<8?8u:unsigned(cc);r=rr<2?2u:unsigned(rr);}
void wc_begin(){::wc_capture=true;wc_busy=true;}
void wc_end(){::wc_capture=false;wc_busy=false;wc_dirty=true;dirty=true;}
[[maybe_unused]] void wc_start(){
 if(wc_started)return;
 wc_started=true;wc_len[0]=0;
 wc_begin();::say("MOKI 64 CONSOLE. TYPE HELP FOR COMMANDS. TYPE SHUTDOWN TO EXIT.\n");prompt();wc_end();
 wc_prompt_cols=wc_len[wc_last];
}
// 0.66.51: after a log out the Console window starts fresh for the next person
void wc_reset(){wc_started=false;wc_count=1;wc_last=0;wc_len[0]=0;wc_dirty=true;}
bool wc_is_desktop_command(const char* s){
 while(*s==' ')++s;
 const char* word="DESKTOP";
 while(*word&&(*s==*word||*s==*word+32)){++s;++word;}
 if(*word)return false;
 while(*s==' ')++s;
 return !*s;
}
// 0.66.48: the Console program (apps/user/console_app.cpp) does the typing, remembers the place in the history and draws the
// window; kernel/conp.inc is its host. What stays here is the scrolling text the commands write into, and running a line.
void conp_key(char c);void conp_wheel(int ticks);void conp_paint(const Window& w);bool conp_use();
void wc_run_line(char* line,bool overflow){
 wc_begin();
 for(const char* p=line;*p;++p)wc_put(*p,false);
 wc_put('\n',false);
 if(overflow)::say("COMMAND TOO LONG. LIMIT IS 1023 CHARACTERS.\n");
 else{
  history_add(line);
  if(wc_is_desktop_command(line))::say("ALREADY ON THE DESKTOP. USE EXIT TO CONSOLE FOR THE FULL-SCREEN CONSOLE.\n");
  else command(line);
 }
 history_index=history_count;
 prompt();
 wc_end();
 wc_prompt_cols=wc_len[wc_last];
 if(windows[0].open)refresh();
}
void wc_wheel(int ticks){
 auto& w=windows[console_window];
 if(focus!=console_window||!w.open||w.hidden||menu||file_menu||file_dialog!=FileDialog::None)return;
 if(window_at_pointer()!=console_window)return;
 conp_wheel(ticks);
}
void paint_wc(const Window& w){conp_paint(w);}
