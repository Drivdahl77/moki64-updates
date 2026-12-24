// 0.63.6: copy, move and delete whole folders on C:, B: and Z: (included by file_manager.inc).
// ---- 0.63.6: whole folders (copy, move) on C:, B: and Z: -----------------------------------------------
const char* fm_transfer(const char* src,const char* dst_in,bool move);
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
 if(is_z_path(src))return hooks(src).remove?hooks(src).remove(src,true):hook_off(src);
 if(is_b_path(src))return exchange.remove(src)?nullptr:exchange.error;
 return filesystem.remove(src,true)?nullptr:filesystem.error;
}
const char* fm_copy_tree(const char* src,const char* dst,unsigned depth){
 if(depth>=fm_tree_depth)return "Folders are nested too deeply.";
 const char* e=fm_make_dir(dst);if(e)return e;
 unsigned n=0;fm_each(src,[&](const char* name,bool d){if(n<fm_tree_names&&jfs::length(name)<95){copystr(fm_names[depth][n],name,96);fm_isdir[depth][n]=d;++n;}});
 for(unsigned i=0;i<n;++i){
  char from[1280],to[1280];fm_join(from,sizeof from,src,fm_names[depth][i]);fm_join(to,sizeof to,dst,fm_names[depth][i]);
  e=fm_isdir[depth][i]?fm_copy_tree(from,to,depth+1):fm_transfer(from,to,false);
  if(e)return e;
 }
 return nullptr;
}
const char* fm_folder_transfer(const char* src,const char* dst,bool move){
 const unsigned sl=unsigned(jfs::length(src));
 {bool inside=true;for(unsigned i=0;i<sl;++i){char a=src[i],b=dst[i];if(a>='a'&&a<='z')a-=32;if(b>='a'&&b<='z')b-=32;if(a!=b){inside=false;break;}}
  if(inside&&(dst[sl]==0||dst[sl]=='\\'))return "A folder cannot go inside itself.";}
 if(fm_exists(dst))return "Something with that name is already there.";
 if(move&&!is_b_path(src)&&!is_b_path(dst)&&filesystem.mounted)return filesystem.rename(src,dst,false,true)?nullptr:filesystem.error;
 const char* e=fm_copy_tree(src,dst,0);if(e)return e;
 if(move)return fm_delete_tree(src,0);
 return nullptr;
}
