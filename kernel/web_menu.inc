// The right-click menus of the Browser (0.21.0) and My Network (0.22.0). Included by desktop.inc after context_actions.inc,
// since it needs the menu functions of context_menu.inc and the Browser of web.inc.
// The Browser: page commands, and the link under the pointer.
bool web_context(const Window& w){
 if(wbp_on())return wbp_context(w);
#ifdef MOKI_USERLAND
 (void)w;return false;
#else
 const WebView v=web_view(w);
 if(!hit(v.px,v.py,v.pw,v.ph))return false;
 web_blur();
 web_menu_link=web_link_under_pointer(v);
 ctx_clear(CTX_WEB);
 if(web_menu_link){ctx_add("Open Link","",-2);ctx_add("Copy Link Address","",WC_COPY_LINK);ctx_sep();}
 ctx_add("Back","Alt+Left",WC_BACK,web.nback>0);ctx_add("Forward","Alt+Right",WC_FORWARD,web.nfwd>0);
 if(web_loading())ctx_add("Stop","Esc",WC_STOP);else ctx_add("Reload","F5",WC_RELOAD,web.address[0]!=0);
 ctx_add("Home","",WC_HOME);
 ctx_sep();ctx_add("Copy Page Address","",WC_COPY_ADDRESS,web.address[0]!=0);ctx_add("Copy Page Text","",WC_COPY_TEXT,web_layout.nline>0);
 ctx_show();return true;
#endif
}
void web_context_run(int cmd){if(wbp_on()){wbp_command(cmd);return;}
#ifndef MOKI_USERLAND
 if(cmd==-2)web_follow(web_menu_link);else web_command(cmd);
#endif
}
// My Network: right-clicking a device selects it.
bool lan_context(const Window& w){
 if(lanp_on())return lanp_context(w);
#ifdef MOKI_USERLAND
 (void)w;return false;
#else
 const LanView v=lan_view(w);
 if(!hit(v.lx,v.ly,v.lw,v.lh))return false;
 lan_blur();
 const int k=lan.top+(pointer_y-v.ly)/lan_row;
 if(k>=0&&k<lan.n)lan.sel=k;
 const scan::Host* h=lan_selected();
 ctx_clear(CTX_LAN);
 if(h){ctx_add("Open Web Page","Enter",LC_OPEN,lan_has_web(*h));ctx_add("Copy Address","",LC_COPY_ADDRESS);ctx_sep();}
 if(::netscan.running())ctx_add("Stop Scanning","Esc",LC_STOP);else ctx_add("Scan Again","F5",LC_SCAN);
 ctx_add("Copy List","",LC_COPY_LIST,lan.n>0);
 ctx_show();return true;
#endif
}
void lan_context_run(int cmd){if(lanp_on()){lanp_command(cmd);return;}
#ifndef MOKI_USERLAND
 lan_command(cmd);
#endif
}
