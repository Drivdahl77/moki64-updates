// 0.63.6: copy, move and delete whole folders on C:, B: and Z: (included by file_manager.inc).
// ---- 0.63.6: whole folders (copy, move) on C:, B: and Z: -----------------------------------------------
bool fm_is_dir(const char* p){
 if(is_b_path(p))return b_kind(p)==2;
 if(!filesystem.mounted)return false;const int id=filesystem.resolve(p);return id>=0&&filesystem.entries()[id].kind==2;
}
const char* fm_make_dir(const char* p){
 if(is_z_path(p))return hooks(p).make_dir?hooks(p).make_dir(p):"Z: cannot make folders.";
 if(is_b_path(p))return exchange.make_dir(p)?nullptr:exchange.error;
 return filesystem.create(p,true)?nullptr:filesystem.error;
}
void fm_join(char* out,unsigned cap,const char* folder,const char* name){
 copystr(out,folder,cap);const unsigned n=unsigned(jfs::length(out));if(n&&out[n-1]!='\\')append(out,cap,"\\");append(out,cap,name);
}
// Calls fn(name,is_dir) for what is inside a folder on any drive.
template<class F> void fm_each(const char* folder,F fn){
 if(is_b_path(folder)){b_list(folder,[&](const char* n,bool d,uint32_t){if(n[0]=='.'&&(!n[1]||(n[1]=='.'&&!n[2])))return true;fn(n,d);return true;});return;}
 if(!filesystem.mounted)return;const int id=filesystem.resolve(folder);if(id<0)return;
 const auto* e=filesystem.entries();for(unsigned i=1;i<jfs::capacity;++i)if(e[i].kind&&e[i].parent==unsigned(id))fn(e[i].name,e[i].kind==2);
}
constexpr unsigned fm_tree_names=96,fm_tree_depth=6;
char fm_names[fm_tree_depth][fm_tree_names][96];bool fm_isdir[fm_tree_depth][fm_tree_names];
const char* fm_delete_tree(const char* src,unsigned depth,bool forever=false){
 if(depth>=fm_tree_depth)return "Folders are nested too deeply.";
 unsigned n=0;fm_each(src,[&](const char* name,bool d){if(n<fm_tree_names&&jfs::length(name)<95){copystr(fm_names[depth][n],name,96);fm_isdir[depth][n]=d;++n;}});
 for(unsigned i=0;i<n;++i){
  char child[1280];fm_join(child,sizeof child,src,fm_names[depth][i]);
  if(fm_isdir[depth][i]){const char* e=fm_delete_tree(child,depth+1,forever);if(e)return e;}
  else if(is_z_path(child)){const char* e=hooks(child).remove?hooks(child).remove(child,false):hook_off(child);if(e)return e;}
  else if(is_b_path(child)){if(!exchange.remove(child))return exchange.error;}
  else if(forever){if(!filesystem.remove(child,false))return filesystem.error;}
  else{const uint64_t now=clock_now();if(!(filesystem.cleanup(now)&&filesystem.protected_delete(child,now)))return filesystem.error;}
 }
 if(n==fm_tree_names)return fm_delete_tree(src,depth,forever);   // 0.90.0: there may be more than one time could hold
 if(is_z_path(src))return hooks(src).remove?hooks(src).remove(src,true):hook_off(src);
 if(is_b_path(src))return exchange.remove(src)?nullptr:exchange.error;
 return filesystem.remove(src,true)?nullptr:filesystem.error;
}
// 0.89.0: copying and moving are in copier.inc.
