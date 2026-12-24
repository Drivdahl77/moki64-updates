#!/usr/bin/env python3
"""USB sticks for MOKI 64 (0.29.2), through drive B:.

MOKI 64 has no USB driver of its own, so run.sh does the carrying, on the computer, while MOKI 64
is NOT running (two systems must never write one disk at once):

  before MOKI 64 starts  music on any USB stick Linux has mounted (/media/..., /run/media/...)
                         is copied onto B: in B:\\USB, in the same folders it has on the stick,
                         as WAV files Moki Studio can open (MP3, FLAC, OGG, M4A... are converted
                         with ffmpeg when it is installed); a song already copied is not copied again.
  after MOKI 64 stops    every file MOKI 64 made or changed on B: - a mastered song, a letter -
                         is copied to the folder "MOKI 64" in your home folder on Linux, and to
                         the stick, in a folder also called "MOKI 64". With no stick plugged in,
                         the stick's copies wait for the next time.

0.30.1: the "MOKI 64" folder in your home folder works both ways: a file you put there yourself
(a WAV, an MP3, a letter) is copied onto B: at the same place the next time MOKI 64 starts
(~/MOKI 64/Song.wav is B:\\Song.wav; MP3 and the like become WAV).

B: grows to 15 GB the first time music comes in, or when it is nearly full (0.29.5; 4 GB in
0.29.2-0.29.4); the old disk is kept beside it as exchange-<size>MB-backup.img. Copying music
always leaves 1 GB free on B: for the songs you make, and songs at the top of the stick go
before the ones in folders. MOKIE64_USB=off turns all of this off; MOKIE64_USB=/some/folder uses
that folder as if it were a stick (several: separate them with ':').
"""
from pathlib import Path
import json,os,re,shutil,subprocess,sys,tempfile

ROOT=Path(__file__).resolve().parents[1]
AUDIO={'.wav','.mp3','.flac','.ogg','.oga','.opus','.m4a','.aac','.wma','.aif','.aiff','.mp2','.ac3'}
SKIP_DIRS={'MOKI 64','System Volume Information','$RECYCLE.BIN','LOST.DIR','lost+found'}
OUT_FOLDER='MOKI 64'
BIG_MB=15360                         # 0.29.5: 15 GB (the most MOKI 64's FAT32 takes is about 16 GB)
RESERVE=1024*1024*1024               # 0.29.5: copying music always leaves 1 GB on B: for your own songs

def say(text):print('USB: '+text,flush=True)

# ---- drive B: through moki-exchange (the kernel's own FAT32 code, built for the computer) --------------
def tool():
 exe=ROOT/'build/moki-exchange'
 sources=[ROOT/'tools/moki_exchange.cpp',ROOT/'include/fat32.hpp',ROOT/'include/fat32_write.inc']
 if not exe.exists() or exe.stat().st_mtime<max(s.stat().st_mtime for s in sources):
  exe.parent.mkdir(exist_ok=True)
  subprocess.run(['g++','-std=c++20','-O2','-I',str(ROOT/'include'),str(sources[0]),'-o',str(exe)],check=True,capture_output=True)
 return exe
def mx(*args):
 r=subprocess.run([str(tool()),*map(str,args)],capture_output=True,text=True)
 if r.returncode:raise RuntimeError((r.stderr or r.stdout).strip() or 'moki-exchange failed')
 return r.stdout
def listing(img):
 out={}
 for line in mx('list',img).splitlines():
  kind,size,cluster,date,time,path=line.split('\t',5)
  out[path]=(kind,int(size),int(cluster),int(date),int(time))
 return out
def free(img):return int(mx('free',img).strip())

# ---- USB sticks -------------------------------------------------------------------------------------------
def _on_usb(device):
 name=Path(device).name
 for base in (Path('/sys/class/block')/name,):
  try:return '/usb' in os.path.realpath(base)
  except OSError:pass
 return None
def sticks():
 want=os.environ.get('MOKIE64_USB','auto')
 if want=='off':return []
 if want!='auto':return [Path(p) for p in want.split(':') if p and Path(p).is_dir()]
 found=[]
 try:lines=Path('/proc/mounts').read_text().splitlines()
 except OSError:return []
 for line in lines:
  parts=line.split()
  if len(parts)<3:continue
  dev,mnt=parts[0],parts[1].replace('\\040',' ').replace('\\011','\t').replace('\\134','\\')
  if not (mnt.startswith('/media/') or mnt.startswith('/run/media/')):continue
  usb=_on_usb(dev) if dev.startswith('/dev/') else None
  if usb is False:continue                                     # a second internal disk, a DVD...
  p=Path(mnt)
  if p.is_dir() and p not in found:found.append(p)
 return sorted(found)

GENERIC=re.compile(r'^(?:[a-z]{0,6}[ _-]?)?\d+(?:[ _-]+\d+)*$|^(?:track|audio|song|untitled|unknown|new recording|recording|aud|rec|voice)(?:[ _-]*[a-z]{0,3}\d+)*[ _-]*\d*$',re.I)
def tags(src):
 """Title and artist stored in the music file, when ffprobe can read them."""
 probe=shutil.which('ffprobe')
 if not probe:return '',''
 try:
  r=subprocess.run([probe,'-v','error','-show_entries','format_tags=title,artist,album_artist:stream_tags=title,artist','-of','json',str(src)],capture_output=True,text=True,timeout=30)
  data=json.loads(r.stdout or '{}')
 except (OSError,ValueError,subprocess.TimeoutExpired):return '',''
 found={}
 for part in [data.get('format',{})]+data.get('streams',[]):
  for k,v in (part.get('tags') or {}).items():
   k=k.lower()
   if k in ('title','artist','album_artist') and isinstance(v,str) and v.strip() and k not in found:found[k]=v.strip()
 return found.get('title',''),found.get('artist') or found.get('album_artist','')
def song_name(stick,src,flat=False):
 """What a song is called on B:: "Artist - Title" from the file's own tags; otherwise its file
 name (0.29.3 put the folder in front of a name that says nothing, like ZZ000_1; since 0.29.4
 songs keep their folders, so flat=True is only for the names 0.29.3 gave)."""
 title,artist=tags(src)
 if title and not GENERIC.match(title):return fat_name(f'{artist} - {title}' if artist and artist.lower() not in title.lower() else title)
 stem=src.stem
 folder=src.parent.name if src.parent!=stick else ''
 if flat and GENERIC.match(stem.strip()) and folder:return fat_name(f'{folder} - {stem}')
 return fat_name(stem)
def b_folder(stick,src):
 """0.29.4: the folder on B: a song goes in - the same folders it is in on the stick, under B:\\USB
 (one stick's song in its top folder lands right in B:\\USB)."""
 parts=[fat_name(p,48) for p in src.relative_to(stick).parent.parts]
 path='B:\\USB'+''.join('\\'+p for p in parts)
 while len(path)>110 and len(parts)>1:parts=parts[1:];path='B:\\USB\\'+'\\'.join(parts)   # Moki Studio takes paths to 159 characters
 return path
def b_path(stick,src,used,keep=None):
 folder=b_folder(stick,src);base=song_name(stick,src)
 if len(folder)+len(base)>150:base=base[:max(8,150-len(folder))].rstrip(' .')
 want=f'{folder}\\{base}.wav';n=2
 while want.upper() in used and (keep is None or want.upper()!=keep.upper()):want=f'{folder}\\{base} ({n}).wav';n+=1
 return want

def fat_name(text,limit=80):
 bad='"*/:<>?\\|'
 s=''.join('_' if (c in bad or ord(c)<32 or ord(c)>126) else c for c in text).strip(' .')
 return (s[:limit].rstrip(' .') or 'Song')

# ---- remembering what was carried ----------------------------------------------------------------------------
def _state_path(img):return Path(img).with_name('usb-bridge.json')
def load_state(img):
 try:
  s=json.loads(_state_path(img).read_text())
  if isinstance(s,dict):return {'copied':s.get('copied',{}),'pending':s.get('pending',[]),'placed':s.get('placed',{}),'home':s.get('home',{})}
 except (OSError,ValueError):pass
 return {'copied':{},'pending':[],'placed':{},'home':{}}
def save_state(img,state):
 p=_state_path(img);t=p.with_suffix('.tmp');t.write_text(json.dumps(state,indent=1));t.replace(p)

# ---- a bigger B: -----------------------------------------------------------------------------------------------
def grow(img):
 """Copy B: onto a new 15 GB disk; the old one stays as exchange-<size>MB-backup.img."""
 import fat32_format
 img=Path(img);new=img.with_name('exchange.img.growing')
 old_size=img.stat().st_size//(1024*1024);backup=img.with_name(f'exchange-{old_size}MB-backup.img')
 fat32_format.make(new,BIG_MB)
 try:
  mx('copyall',img,new)
  a={p:v[:2] for p,v in listing(img).items()};b={p:v[:2] for p,v in listing(new).items()}
  if a!=b:raise RuntimeError('the copy of B: did not match, so B: was left as it was')
  if backup.exists():backup=img.with_name(f'exchange-{old_size}MB-backup-{os.getpid()}.img')
  os.replace(img,backup);os.replace(new,img)
 finally:
  if new.exists():new.unlink()
 say(f'drive B: is now {BIG_MB//1024} GB (was {old_size} MB). The old B: is kept as {backup.name}.')

# ---- before MOKI 64 starts: music in ------------------------------------------------------------------------------
def convert(src,dest,ffmpeg):
 if ffmpeg:
  r=subprocess.run([ffmpeg,'-v','error','-nostdin','-y','-i',str(src),'-vn','-ac','2','-ar','48000','-c:a','pcm_s16le','-f','wav',str(dest)],capture_output=True,text=True,timeout=900)
  return r.returncode==0 and dest.exists() and dest.stat().st_size>44
 if src.suffix.lower()=='.wav':shutil.copyfile(src,dest);return True
 return False
def music_on(stick):
 """Every music file on the stick: the ones at the top first, then folder by folder (0.29.5)."""
 out=[]
 for top,dirs,files in os.walk(stick):
  rel=Path(top).relative_to(stick)
  dirs[:]=sorted(d for d in dirs if not d.startswith('.') and not (rel==Path('.') and d in SKIP_DIRS))
  for f in sorted(files):
   if not f.startswith('.') and Path(f).suffix.lower() in AUDIO:out.append(Path(top)/f)
 return sorted(out,key=lambda p:(len(p.relative_to(stick).parts),str(p.relative_to(stick)).lower()))

def grow_if_needed(img):
 """0.29.5: a B: under 15 GB grows when it is small (the 128 MB one) or has under 1.5 GB free."""
 size=Path(img).stat().st_size
 if size>=BIG_MB*1024*1024-(1<<20):return
 if size<1024*1024*1024 or free(img)<RESERVE+512*1024*1024:
  say(f'making drive B: bigger ({size//(1024*1024)} MB to {BIG_MB//1024} GB); this takes a moment, once...')
  grow(img)
# ---- 0.30.1: the "MOKI 64" folder in your home folder works both ways ----------------------------------------------
# What MOKI 64 saves on B: lands there when it stops (after()); and a file you put there yourself - a WAV
# to work on, a letter - goes onto B: the next time MOKI 64 starts, at the same place (~/MOKI 64/Song.wav
# is B:\Song.wav). Music in other formats becomes a WAV, as from a stick. A file is carried in only when
# it is new or changed on the computer since the last time it went either way, so files MOKI 64 wrote
# out do not bounce back, and a file you deleted on B: does not come back unless you change it again.
def _stamp(path):st=path.stat();return [st.st_size,int(st.st_mtime)]
def _home_files(home):
 out=[]
 for top,dirs,files in os.walk(home):
  dirs[:]=sorted(d for d in dirs if not d.startswith('.'))
  for f in sorted(files):
   if f.startswith('.') or f.endswith('.moki-part'):continue
   out.append(Path(top)/f)
 return out
def home_in(img,state):
 home=home_folder()
 if not home.is_dir():return
 seen=state['home'];have=listing(img);sizes={p.upper():v[1] for p,v in have.items() if v[0]=='F'}
 ffmpeg=shutil.which('ffmpeg');room=free(img)
 brought=[];problems=[];no_ffmpeg=[];full=False
 with tempfile.TemporaryDirectory(prefix='moki-home-') as tmp:
  for src in _home_files(home):
   rel=src.relative_to(home).as_posix()
   try:stamp=_stamp(src)
   except OSError:continue
   if seen.get(rel)==stamp:continue                                   # nothing new since it last went either way
   parts=[fat_name(x) for x in Path(rel).parts]
   audio=src.suffix.lower() in AUDIO and src.suffix.lower()!='.wav'
   if audio:parts[-1]=fat_name(Path(parts[-1]).stem)+'.wav'
   bpath='B:\\'+'\\'.join(parts)
   if rel not in seen and sizes.get(bpath.upper())==stamp[0]:seen[rel]=stamp;continue   # the same file is on B: already
   if stamp[0]>=4*1024*1024*1024:problems.append(f'{rel} (over 4 GB, too big for B:)');continue
   send=src
   if audio:
    if not ffmpeg:no_ffmpeg.append(src.name);continue
    out=Path(tmp)/'in.wav'
    try:ok=convert(src,out,ffmpeg)
    except (OSError,subprocess.TimeoutExpired):ok=False
    if not ok:problems.append(rel);continue
    send=out
   size=send.stat().st_size
   if size+64*1024*1024>room:full=True;break
   try:mx('put',img,send,bpath)
   except RuntimeError as e:problems.append(f'{rel} ({e})');continue
   seen[rel]=stamp;room-=size;brought.append(bpath)
   if send!=src:send.unlink()
 where=str(home).replace(str(Path.home()),'~',1)
 if brought:say(f'{len(brought)} file(s) from {where} copied onto B: '+'('+', '.join(brought[:3])+(' ...' if len(brought)>3 else '')+'). In Moki Studio: Import (Ctrl+I), then B:\\.')
 if no_ffmpeg:say(f'{len(no_ffmpeg)} song(s) in {where} need ffmpeg to become WAV: sudo apt install ffmpeg')
 if full:say(f'B: is too full for the rest of the files in {where}.')
 for p in problems[:5]:say(f'could not copy {p} onto B:')
 save_state(img,state)

def before(img):
 """Returns what after() needs, or None when there is nothing to do."""
 img=Path(img)
 try:grow_if_needed(img)                       # 0.29.5: a full B: grows even with no stick plugged in
 except Exception as e:say(f'drive B: could not be made bigger ({e}).')
 found=sticks()
 state=load_state(img)
 try:home_in(img,state)                        # 0.30.1: files you put in ~/MOKI 64 come onto B:
 except Exception as e:say(f'files from the MOKI 64 folder could not be brought onto B: ({e}).')
 if not found:
  if state['pending']:say(f"{len(state['pending'])} file(s) from MOKI 64 are waiting for a USB stick.")
  snap=listing(img)
  return {'snapshot':snap,'state':state}
 ffmpeg=shutil.which('ffmpeg')
 songs={s:music_on(s) for s in found}
 if any(songs.values()):grow_if_needed(img)
 have=listing(img);room=free(img)
 used={p.upper() for p in have}
 copied=skipped=renamed=0;no_ffmpeg=[];full=False;problems=[]
 # 0.29.4: songs copied by 0.29.2 and 0.29.3 all went straight into B:\\USB; put each in the
 # same folder it has on the stick, with its real name (moved on B:, not copied again).
 for stick in found:
  for src in songs[stick]:
   try:st=src.stat()
   except OSError:continue
   key=f'{stick.name}|{src.relative_to(stick)}|{st.st_size}|{int(st.st_mtime)}'
   old=state['copied'].get(key)
   if not old or old not in have or key in state['placed']:continue
   want=b_path(stick,src,used,keep=old)
   if want.upper()!=old.upper():
    try:mx('mv',img,old,want)
    except RuntimeError as e:problems.append(f'{old} ({e})');continue
    used.discard(old.upper());used.add(want.upper());have[want]=have.pop(old);state['copied'][key]=want;renamed+=1
   state['placed'][key]=True
 with tempfile.TemporaryDirectory(prefix='moki-usb-') as tmp:
  for stick in found:
   for src in songs[stick]:
    try:st=src.stat()
    except OSError:continue
    key=f'{stick.name}|{src.relative_to(stick)}|{st.st_size}|{int(st.st_mtime)}'
    done=state['copied'].get(key)
    if done and done in have:skipped+=1;continue
    if not ffmpeg and src.suffix.lower()!='.wav':no_ffmpeg.append(src.name);continue
    bpath=b_path(stick,src,used)
    out=Path(tmp)/'song.wav'
    try:ok=convert(src,out,ffmpeg)
    except (OSError,subprocess.TimeoutExpired):ok=False
    if not ok:problems.append(src.name);continue
    size=out.stat().st_size
    if size+RESERVE>room:full=True;break
    try:mx('put',img,out,bpath)
    except RuntimeError as e:problems.append(f'{src.name} ({e})');continue
    used.add(bpath.upper());state['copied'][key]=bpath;state['placed'][key]=True;room-=size;copied+=1
    out.unlink()
   if full:break
 save_state(img,state)
 names=', '.join(s.name for s in found)
 if renamed:say(f'{renamed} song(s) on B:\\USB moved into the same folders they have on the stick.')
 if copied:say(f'{copied} song(s) from {names} copied to B:\\USB. In Moki Studio: Import (Ctrl+I) or Open WAV to master, then B:\\USB\\.')
 elif skipped:say(f'the music on {names} is already on B:\\USB ({skipped} song(s)).')
 elif not no_ffmpeg and not problems:say(f'{names}: no music files found (MP3, WAV, FLAC, OGG, M4A...).')
 if skipped and copied:say(f'{skipped} song(s) were already there.')
 if no_ffmpeg:say(f'{len(no_ffmpeg)} song(s) need ffmpeg to be turned into WAV: sudo apt install ffmpeg (then start MOKI 64 again). WAV files were copied.')
 if full:say('B: keeps 1 GB free for the songs you make, so the rest of the music stayed on the stick. Delete songs you are done with from B:\\USB in MOKI 64 (Files) to make room.')
 for p in problems[:5]:say(f'could not copy {p}')
 if len(problems)>5:say(f'... and {len(problems)-5} more could not be copied.')
 snap=listing(img)
 total=sum(1 for p,v in snap.items() if v[0]=='F' and p.upper().startswith('B:\\USB\\'))
 if total:say(f'B:\\USB now has {total} song(s); B: has {free(img)//(1024*1024)} MB free.')
 return {'snapshot':snap,'state':state}

# ---- after MOKI 64 stops: new files out ---------------------------------------------------------------------------
def home_folder():
 """0.29.4: where MOKI 64's files land on Linux, stick or no stick."""
 return Path(os.environ.get('MOKIE64_OUT') or (Path.home()/OUT_FOLDER))
def fetch(img,p,root):
 dest=root/p[3:].replace('\\','/')                             # B:\\Songs\\x.wav -> Songs/x.wav
 dest.parent.mkdir(parents=True,exist_ok=True)
 tmp=dest.with_name('.'+dest.name+'.moki-part')
 mx('get',img,p,tmp);os.replace(tmp,dest)
 return dest
def after(img,ctx):
 if ctx is None:return
 img=Path(img);state=ctx['state'];before_files=ctx['snapshot']
 now=listing(img)
 made=[p for p,v in now.items() if v[0]=='F' and (p not in before_files or before_files[p][1:3]!=v[1:3])]
 waiting=[p for p in state['pending'] if p in now and p not in made]
 problems=[]
 # 1. on this computer, always
 if made:
  home=home_folder();kept=[]
  for p in made:
   try:dest=fetch(img,p,home);kept.append(p);state['home'][Path(p[3:].replace(chr(92),'/')).as_posix()]=_stamp(dest)   # 0.30.1: so it does not come straight back in
   except (OSError,RuntimeError) as e:problems.append(f'{p} ({e})')
  save_state(img,state)
  if kept:
   where=str(home).replace(str(Path.home()),'~',1)
   say(f'{len(kept)} file(s) from MOKI 64 copied to {where} on this computer'+(': '+', '.join(Path(p.replace(chr(92),'/')).name for p in kept[:3])+(' ...' if len(kept)>3 else '') if kept else '')+'.')
 # 2. on the USB stick, when there is one
 todo=waiting+made
 if not todo:
  for p in problems[:5]:say(f'could not copy {p}')
  return
 found=sticks()
 if not found:
  state['pending']=todo;save_state(img,state)
  say(f'{len(todo)} file(s) will also go to a USB stick the next time one is plugged in when MOKI 64 starts or stops.')
  for p in problems[:5]:say(f'could not copy {p}')
  return
 stick=found[0];sent=[]
 for p in todo:
  try:fetch(img,p,stick/OUT_FOLDER);sent.append(p)
  except (OSError,RuntimeError) as e:problems.append(f'{p} ({e})')
 state['pending']=[p for p in todo if p not in sent];save_state(img,state)
 if sent:say(f'{len(sent)} file(s) from MOKI 64 copied to {stick.name}, in the folder "{OUT_FOLDER}". Wait for your computer to finish before unplugging it.')
 for p in problems[:5]:say(f'could not copy {p}')
 if len(found)>1:say(f'(several sticks are plugged in; they went to {stick.name})')

if __name__=='__main__':
 # python3 scripts/usb_bridge.py IMAGE: what MOKI 64 would see, without starting it
 ctx=before(sys.argv[1]);input('Press Enter to do the "after" step... ');after(sys.argv[1],ctx)
