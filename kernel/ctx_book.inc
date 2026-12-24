// MOKI 64 0.66.25: the right-click menus of Bookkeeper. Shared in the same way as kernel/ctx_tuey.inc.
// Bookkeeper: cells, headers, charts and the page tabs each have their own menu.
bool book_context(const Window& w){
 if(bk.modal!=BkModal::None)return false;
 bk.menu=-1;bk.palette=0;bk.font_open=bk.size_open=false;
 const BkView v=bk_view(w);
 // page tabs
 const BkTabs t=bk_tabs_geometry(w);
 if(hit(t.x,t.y,t.end_x-t.x,t.h)){
  const int p=bk_tab_at(t,pointer_x);
  if(p>=0&&p!=int(bsheet.cur)){if(bk.editing&&!bk_commit())return false;bk_show_page(p);}
  ctx_clear(CTX_BOOK);
  ctx_add("New Page","F11",BC_PAGE_NEW,bk_enabled(BC_PAGE_NEW));ctx_add("Rename Page...","",BC_PAGE_RENAME);
  ctx_add("Delete Page...","",BC_PAGE_DELETE,bk_enabled(BC_PAGE_DELETE));
  ctx_sep();ctx_add("Move Page Left","",BC_PAGE_LEFT,bk_enabled(BC_PAGE_LEFT));ctx_add("Move Page Right","",BC_PAGE_RIGHT,bk_enabled(BC_PAGE_RIGHT));
  ctx_show();return true;
 }
 if(!hit(v.gx,v.gy,v.gw,v.gh))return false;
 if(bk.editing&&!bk_commit())return false;
 // a chart
 const int ci=bk_chart_at(v);
 if(ci>=0){
  bk.chart_sel=ci;
  ctx_clear(CTX_BOOK);
  ctx_add("Bar Chart","",BC_BAR);ctx_add("Line Chart","",BC_LINE);ctx_sep();ctx_add("Delete Chart","Del",BC_DELCHART);
  ctx_show();return true;
 }
 bk.chart_sel=-1;
 // cells or headers: right-clicking outside the selection selects what is under the pointer
 const int r=bk_row_at(v,pointer_y),c=bk_col_at(v,pointer_x);
 const bool in_rows=pointer_x<v.cx&&pointer_y>=v.cy,in_cols=pointer_y<v.cy&&pointer_x>=v.cx;
 if(pointer_x>=v.cx||pointer_y>=v.cy){
  const bool inside=r>=bk_r1()&&r<=bk_r2()&&c>=bk_c1()&&c<=bk_c2();
  if(in_cols&&!(c>=bk_c1()&&c<=bk_c2()&&bk_r1()==0&&bk_r2()==int(book::max_rows)-1)){bk.ar=0;bk.ac=c;bk.er=int(book::max_rows)-1;bk.ec=c;}
  else if(in_rows&&!(r>=bk_r1()&&r<=bk_r2()&&bk_c1()==0&&bk_c2()==int(book::max_cols)-1)){bk.ar=r;bk.ac=0;bk.er=r;bk.ec=int(book::max_cols)-1;}
  else if(!in_rows&&!in_cols&&!inside){bk.ar=bk.er=r;bk.ac=bk.ec=c;}
 }
 ctx_clear(CTX_BOOK);
 ctx_add("Cut","Ctrl+X",BC_CUT);ctx_add("Copy","Ctrl+C",BC_COPY);ctx_add("Paste","Ctrl+V",BC_PASTE,bk_enabled(BC_PASTE));
 ctx_add("Clear Contents","Del",BC_DELETE);
 ctx_sep();ctx_add("Insert Function...","F3",BC_INSERTFN);ctx_add("AutoSum","",BC_SUM,!bk_multi());
 ctx_sep();ctx_add("Bold","Ctrl+B",BC_BOLD);ctx_add("Currency","",BC_CURRENCY);ctx_add("Percent","",BC_PERCENT);ctx_add("Clear Formats","",BC_CLEARFMT);
 ctx_sep();ctx_add("Copy Format","Ctrl+Shift+C",BC_COPYFMT);ctx_add("Paste Format","Ctrl+Shift+V",BC_PASTEFMT,bk_enabled(BC_PASTEFMT));
 ctx_sep();ctx_add("Column Width...","Ctrl+W",BC_COLWIDTH);ctx_add("AutoFit Column Width","",BC_AUTOFIT);   // 0.28.0
 // 0.28.5: rows, columns and sorting
 ctx_sep();ctx_add("Insert Row","",BC_INSROW,bk_enabled(BC_INSROW));ctx_add("Insert Column","",BC_INSCOL,bk_enabled(BC_INSCOL));
 ctx_add("Delete Row","",BC_DELROW,bk_enabled(BC_DELROW));ctx_add("Delete Column","",BC_DELCOL,bk_enabled(BC_DELCOL));
 ctx_add("Sort A to Z","",BC_SORTUP);ctx_add("Sort Z to A","",BC_SORTDOWN);
 ctx_sep();ctx_add("Bar Chart of Selection","",BC_BAR,bk_multi());
 ctx_show();return true;
}
