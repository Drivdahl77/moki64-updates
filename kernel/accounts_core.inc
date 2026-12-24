#pragma once
#include "accounts.hpp"
// 0.55.0 accounts, the part every other file needs: who is logged in, and where their own files live.
// The login screen and the ACCOUNT / MOKI commands are in login.inc.
accounts::Store users{};
accounts::Session session{};
bool accounts_active=false;   // true once someone is logged in on this boot
// Each person has a copy of these. With nobody logged in they point at C:\SYSTEM, as before 0.55.0.
char settings_file[64]="C:\\SYSTEM\\SETTINGS.TXT",desk_file[64]="C:\\SYSTEM\\DESKTOP.TXT",recent_file[64]="C:\\SYSTEM\\RECENT.TXT";
char ruth_file[64]="C:\\SYSTEM\\RUTH.TXT",ruth_lex_file[64]="C:\\SYSTEM\\LEXICON.TXT",search_path_file[64]="C:\\SYSTEM\\PATH.TXT",history_file[64]="C:\\SYSTEM\\HISTORY.TXT";
void accounts_set_paths(){
 const accounts::Session* s=session.in?&session:nullptr;
 accounts::personal_file(s,"SETTINGS.TXT",settings_file,sizeof settings_file);
 accounts::personal_file(s,"DESKTOP.TXT",desk_file,sizeof desk_file);
 accounts::personal_file(s,"RECENT.TXT",recent_file,sizeof recent_file);
 accounts::personal_file(s,"RUTH.TXT",ruth_file,sizeof ruth_file);
 accounts::personal_file(s,"LEXICON.TXT",ruth_lex_file,sizeof ruth_lex_file);
 accounts::personal_file(s,"PATH.TXT",search_path_file,sizeof search_path_file);
 accounts::personal_file(s,"HISTORY.TXT",history_file,sizeof history_file);
}
// True when the person at the keyboard may use things that need `l` (nobody logged in = everything).
bool accounts_can(accounts::Level l){return !session.in||session.boosted||session.level>=l;}
bool accounts_policy(const char* path,bool write){return accounts::allowed(&session,path,write);}
// 0.77.0: where Moki Studio keeps the songs of someone who is not an administrator (C:\STUDIO is not theirs to write): STUDIO in their own folder.
// Empty for everyone else. The folder need not be there yet: Studio makes it when it saves.
bool user_studio_folder(char* out,unsigned cap){
 out[0]=0;if(!session.in||session.boosted||session.level!=accounts::Level::User||!cap)return false;
 char p[200];size_t at=accounts::home_path(session.name,p,sizeof p);at=accounts::put(p,at,sizeof p,"\\STUDIO");p[at<sizeof p?at:sizeof p-1]=0;
 unsigned n=0;for(;p[n]&&n+1<cap;++n)out[n]=p[n];out[n]=0;return true;
}
// 0.66.33: where a logged-in person's documents go by default: their own DOCUMENTS folder (false when nobody is logged in or it is missing).
bool user_docs_folder(char* out,unsigned cap){
 out[0]=0;if(!session.in||!filesystem.mounted||!cap)return false;
 char p[200];size_t at=accounts::home_path(session.name,p,sizeof p);at=accounts::put(p,at,sizeof p,"\\DOCUMENTS");p[at<sizeof p?at:sizeof p-1]=0;
 const int id=filesystem.resolve(p);if(id<0||filesystem.entries()[id].kind!=2)return false;
 unsigned n=0;for(;p[n]&&n+1<cap;++n)out[n]=p[n];out[n]=0;return true;
}
