// What the right-click menus hold, and what their items do (0.19.0). Included by desktop.inc
// after every program, since it reaches into each of them.
enum DesktopCmd{DC_CONTROL,DC_BACKGROUND,DC_FILES,DC_ABOUT,DC_CONSOLE_PASTE,DC_TASKS};void tm_launch();
void studio_right_click();                 // apps/studio/studio.inc (0.32.0), included after this
#ifndef MOKI_USERLAND
#include "ctx_tuey.inc"
#include "ctx_book.inc"
#endif
// 0.66.25: Wordsmith and Bookkeeper run as programs. Their right-click menu is asked of the program (event 13): it answers with a
// list of items in its mail page (64 bytes each, from +0x400), and the chosen item goes back to it as a command (event 14).
#ifdef MOKI_USERLAND
struct CtxWire{int32_t cmd;uint32_t flags;char label[40];char keys[16];};   // flags: 1 enabled, 2 separator
char pctx_label[32][40],pctx_keys[32][16];
bool program_context(int owner,bool (*call)(uint64_t,uint64_t,uint64_t,uint64_t),bool running,const Window& w){
 if(!running)return false;
 userland::Whole now;                                             // 0.72.0: the menu needs its answer at once
 if(!call(13,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),0)||userland::busy())return false;
 const uint64_t n=userland::mail()->ret;if(n==0||n>32)return false;
 const CtxWire* it=reinterpret_cast<const CtxWire*>(userland::cur->mail_addr+0x400);
 ctx_clear(owner);
 for(uint64_t i=0;i<n;++i){
  const CtxWire x=it[i];
  if(x.flags&2){ctx_sep();continue;}
  unsigned k=0;for(;k<sizeof pctx_label[i]-1&&x.label[k];++k)pctx_label[i][k]=x.label[k];pctx_label[i][k]=0;
  k=0;for(;k<sizeof pctx_keys[i]-1&&x.keys[k];++k)pctx_keys[i][k]=x.keys[k];pctx_keys[i][k]=0;
  ctx_add(pctx_label[i],pctx_keys[i],x.cmd,(x.flags&1)!=0);
 }
 ctx_show();return true;
}
bool ws_context(const Window& w){return program_context(CTX_WS,[](uint64_t t,uint64_t a,uint64_t b,uint64_t c){return ws_prog_call(t,a,b,c);},wsh.program,w);}
bool bkp_context(const Window& w){return program_context(CTX_BKP,[](uint64_t t,uint64_t a,uint64_t b,uint64_t c){return bkp_prog_call(t,a,b,c);},bph.program,w);}
#else
bool ws_context(const Window&){return false;}
bool bkp_context(const Window&){return false;}
#endif
bool web_context(const Window& w);void web_context_run(int cmd);   // kernel/web_menu.inc
bool lan_context(const Window& w);void lan_context_run(int cmd);
bool desktop_context(){
 ctx_clear(CTX_DESKTOP);
 ctx_add("Control Panel","",DC_CONTROL);ctx_add("Desktop Background...","",DC_BACKGROUND);
 ctx_sep();ctx_add("Files","",DC_FILES);ctx_add("About MOKI 64","",DC_ABOUT);
 ctx_show();return true;
}
bool drive_context(char letter){
 if(letter=='D'){ctx_clear(CTX_DRIVE);ctx_add("Open","",4);ctx_add("Eject","",5);ctx_show();dirty=true;return true;}      // the disc drive
 if(!drive_can_eject())return false;
 ctx_clear(CTX_DRIVE);
 ctx_add("Open","",1);ctx_add("Eject","",2);ctx_sep();ctx_add("Format...","",3);
 ctx_show();dirty=true;return true;
}
bool console_context(){
 ctx_clear(CTX_CONSOLE);
 ctx_add("Paste","",DC_CONSOLE_PASTE,clip_has());
 ctx_show();return true;
}
// A right-click on the desktop. Returns true if a menu opened.
bool remote_context();                                                  // remote.inc
bool open_context_menu(){
 ctx_close();
 if(pointer_y>=height-panel){ctx_clear(CTX_DESKTOP);ctx_add("Task Manager","Ctrl+Shift+Esc",DC_TASKS);ctx_add("Control Panel","",DC_CONTROL);ctx_show();return true;}   // 0.101.0: the taskbar
 const int id=window_at_pointer();
 if(id<0){menu=false;return desktop_context();}
 const Window& w=windows[id];
 if(pointer_y<w.y+30)return false;                       // title bars have no menu
 focus_window(id);
#ifdef MOKI_USERLAND
 if(id==ws_window)return ws_context(w);
 if(id==bkp_window)return bkp_context(w);
#endif
#ifndef MOKI_USERLAND
 if(id==tuey_window)return tuey_context(w);
 if(id==book_window)return book_context(w);
#endif
 if(id==console_window)return console_context();
 if(id==web_window||id==web2_window)return web_context(w);
 if(id==remote_window)return remote_context();
 if(id==lan_window)return lan_context(w);
 if(id==studio_window){studio_right_click();return true;}  // 0.32.0: Moki Studio draws its own menus
 return false;
}
void ctx_run(int i){
 if(i<0||i>=ctx.count)return;
 const CtxItem it=ctx.items[i];const int owner=ctx.owner;
 ctx_close();
 if(!it.label[0]||!it.enabled)return;
 switch(owner){
#ifndef MOKI_USERLAND
  case CTX_TUEY:tu_command(it.cmd);break;
#endif
#ifdef MOKI_USERLAND
  case CTX_WS:ws_prog_call(WE_COMMAND,uint64_t(it.cmd));break;
  case CTX_BKP:bkp_prog_call(BE_COMMAND,uint64_t(it.cmd));break;
#endif
#ifndef MOKI_USERLAND
  case CTX_BOOK:bk_command(it.cmd);break;
#endif
  case CTX_DESKTOP:
   if(it.cmd==DC_CONTROL)cp_launch(-1);else if(it.cmd==DC_BACKGROUND)cp_launch(CP_DESKTOP);
   else if(it.cmd==DC_FILES)launch(0);else if(it.cmd==DC_ABOUT)launch(3);else if(it.cmd==DC_TASKS)tm_launch();
   break;
  case CTX_DRIVE:if(it.cmd==1)navigate("B:\\");else if(it.cmd==4)navigate("D:\\");else if(it.cmd==5)optical::eject();else if(it.cmd==2)eject_drive();else format_ask();break;
  case CTX_WEB:web_context_run(it.cmd);break;
  case CTX_LAN:lan_context_run(it.cmd);break;
  case CTX_CONSOLE:
   // the first line of the clipboard, typed into the command line
   for(uint32_t k=0;k<clip_text_len&&clip_text[k]!='\n'&&clip_text[k]!='\r';++k){const char c=clip_text[k]=='\t'?' ':clip_text[k];if(uint8_t(c)>=32&&uint8_t(c)<127)conp_key(c);}
   break;
 }
 dirty=true;
}
// Keys while a menu is open. Returns true if the key was the menu's.
bool ctx_key(char c){
 if(!ctx_open())return false;
 if(c==27)ctx_close();else if(c==1)ctx_step(-1);else if(c==2)ctx_step(1);else if(c=='\n'){if(ctx.hot>=0)ctx_run(ctx.hot);}
 dirty=true;return true;
}
