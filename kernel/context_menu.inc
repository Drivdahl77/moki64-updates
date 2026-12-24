// Right-click menus (0.19.0). A program fills the menu (ctx_clear, ctx_add, ctx_sep), then
// ctx_show puts it at the pointer. A left click or Enter runs the chosen item through
// ctx_run (kernel/context_actions.inc); a click elsewhere, Esc or another right-click closes it.
enum CtxOwner{CTX_NONE,CTX_TUEY,CTX_BOOK,CTX_DESKTOP,CTX_CONSOLE,CTX_WEB,CTX_LAN,CTX_WS,CTX_BKP,CTX_DRIVE};
struct CtxItem{const char* label;const char* keys;int cmd;bool enabled;};   // label "": a separator line
struct CtxMenu{int owner;int x,y,w,h,count,hot;CtxItem items[32];};
CtxMenu ctx{};
constexpr int ctx_row=28,ctx_sep_h=10;
bool ctx_open(){return ctx.owner!=CTX_NONE;}
void ctx_close(){if(ctx.owner!=CTX_NONE){ctx.owner=CTX_NONE;dirty=true;}}
void ctx_clear(int owner){ctx.owner=owner;ctx.count=0;ctx.hot=-1;}
void ctx_add(const char* label,const char* keys,int cmd,bool enabled=true){if(ctx.count<32)ctx.items[ctx.count++]={label,keys,cmd,enabled};}
void ctx_sep(){if(ctx.count&&ctx.items[ctx.count-1].label[0])ctx_add("","",-1,false);}
int ctx_item_y(int i){int y=4;for(int k=0;k<i;++k)y+=ctx.items[k].label[0]?ctx_row:ctx_sep_h;return y;}
void ctx_show(){
 while(ctx.count&&!ctx.items[ctx.count-1].label[0])--ctx.count;           // no separator at the end
 int widest=0,keys=0;
 for(int i=0;i<ctx.count;++i){const int l=int(jfs::length(ctx.items[i].label)),k=int(jfs::length(ctx.items[i].keys));if(l>widest)widest=l;if(k>keys)keys=k;}
 ctx.w=widest*10+(keys?keys*10+40:0)+36;if(ctx.w<180)ctx.w=180;
 ctx.h=ctx_item_y(ctx.count)+4;
 // at the pointer, kept on the screen above the taskbar
 ctx.x=pointer_x;ctx.y=pointer_y;
 if(ctx.x+ctx.w>width-2)ctx.x=width-2-ctx.w;if(ctx.x<0)ctx.x=0;
 if(ctx.y+ctx.h>height-panel-2)ctx.y=pointer_y-ctx.h;if(ctx.y<0)ctx.y=0;
 dirty=true;
}
int ctx_item_at(){
 if(!ctx_open()||!hit(ctx.x,ctx.y,ctx.w,ctx.h))return -1;
 for(int i=0;i<ctx.count;++i){if(!ctx.items[i].label[0])continue;const int y=ctx.y+ctx_item_y(i);if(pointer_y>=y&&pointer_y<y+ctx_row)return i;}
 return -1;
}
void paint_ctx(){
 if(!ctx_open())return;
 box(ctx.x+4,ctx.y+4,ctx.w,ctx.h,0x101820);box(ctx.x,ctx.y,ctx.w,ctx.h,0x2d3d49);
 box(ctx.x,ctx.y,ctx.w,1,0x4b606d);
 for(int i=0;i<ctx.count;++i){
  const CtxItem& it=ctx.items[i];const int y=ctx.y+ctx_item_y(i);
  if(!it.label[0]){box(ctx.x+10,y+ctx_sep_h/2,ctx.w-20,1,0x4b606d);continue;}
  if(i==ctx.hot&&it.enabled)box(ctx.x+3,y,ctx.w-6,ctx_row-2,0x426f87);
  const uint32_t ink=it.enabled?0xffffff:0x7d8b96;
  tu_label(ctx.x+14,y+3,it.label,ink,(ctx.w-28)/10);
  if(it.keys[0])tu_label(ctx.x+ctx.w-12-int(jfs::length(it.keys))*10,y+3,it.keys,it.enabled?0xb7c7d1:0x5d6d7e);
 }
}
// Hover: returns true when the highlight moved.
bool ctx_hover(){const int i=ctx_item_at();if(i==ctx.hot)return false;ctx.hot=i;return true;}
void ctx_step(int dir){
 int i=ctx.hot;
 for(int k=0;k<ctx.count;++k){i=(i+dir+ctx.count)%ctx.count;if(ctx.items[i].label[0]&&ctx.items[i].enabled){ctx.hot=i;dirty=true;return;}}
}
