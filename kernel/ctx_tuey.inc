// MOKI 64 0.66.25: the right-click menu of Wordsmith. Shared: the kernel's own Wordsmith includes it through kernel/context_actions.inc,
// the Wordsmith program includes it itself (its menu travels to the kernel as a list, see apps/user/ws_shim.hpp).
// TUEY 64: a right-click outside the selection moves the caret there first.
bool tuey_context(const Window& w){
 if(tu.modal!=TuModal::None)return false;
 tu.menu=-1;tu.font_open=false;tu.size_open=false;
 const TuView v=tu_view_of(w);
 if(hit(v.paper_x,v.paper_y,v.paper_w-tu_sbw,v.paper_h)){
  const uint32_t at=tu_pos_at_pointer(v,false);
  if(!tdoc.has_selection()||at<tdoc.lo()||at>tdoc.hi())tdoc.set_cursor(at,false);
 }
 const bool sel=tdoc.has_selection();
 ctx_clear(CTX_TUEY);
#ifdef WS_PROGRAM
 sp_context_items();                                       // suggestions first, for a misspelled word
#endif
 ctx_add("Cut","Ctrl+X",TC_CUT,sel);ctx_add("Copy","Ctrl+C",TC_COPY,sel);ctx_add("Paste","Ctrl+V",TC_PASTE,tclip_len>0||clip_has());
 ctx_sep();ctx_add("Select All","Ctrl+A",TC_ALL);
 ctx_add("Find...","Ctrl+F",TC_FIND);ctx_add("Replace...","Ctrl+H",TC_REPLACE);
 ctx_sep();ctx_add("Bold","Ctrl+B",TC_BOLD);ctx_add("Italic","Ctrl+I",TC_ITALIC);ctx_add("Underline","Ctrl+U",TC_UNDER);
 ctx_add("Plain Text","",TC_PLAIN);
 ctx_sep();ctx_add("Undo","Ctrl+Z",TC_UNDO,tdoc.can_undo());ctx_add("Redo","Ctrl+Y",TC_REDO,tdoc.can_redo());
 ctx_show();return true;
}
