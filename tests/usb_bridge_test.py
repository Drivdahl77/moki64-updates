#!/usr/bin/env python3
"""Tests for the USB bridge (0.29.2): a pretend USB stick (a folder), a copy of the packaged B: disk.
Needs ffmpeg for the MP3/FLAC part (it is skipped, with a note, when ffmpeg is missing)."""
from pathlib import Path
import os,shutil,subprocess,sys,tempfile,wave,struct,math
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))
import usb_bridge as ub
checks=0
def check(c,what):
 global checks;checks+=1
 if not c:print('FAILED:',what);sys.exit(1)
def tone(path,seconds=1.0,rate=44100,channels=2,freq=440):
 with wave.open(str(path),'wb') as w:
  w.setnchannels(channels);w.setsampwidth(2);w.setframerate(rate)
  w.writeframes(b''.join(struct.pack('<h',int(8000*math.sin(2*math.pi*freq*i/rate)))*channels for i in range(int(rate*seconds))))
def sparse_copy(a,b):subprocess.run(['cp','--sparse=always',str(a),str(b)],check=True)   # a 15 GB B: is mostly holes
def b_files(img):return {p:v for p,v in ub.listing(img).items() if v[0]=='F'}
ffmpeg=shutil.which('ffmpeg')
with tempfile.TemporaryDirectory() as t:
 t=Path(t);data=t/'data';data.mkdir();img=data/'exchange.img'
 shutil.copyfile(ROOT/'release/exchange-template.img',img)
 stick=t/'SANDISK';(stick/'Album One').mkdir(parents=True);(stick/'MOKI 64').mkdir();(stick/'.Trash-1000').mkdir()
 tone(stick/'Plain Song.wav');tone(stick/'MOKI 64'/'Old Master.wav');tone(stick/'.Trash-1000'/'Gone.wav');(stick/'notes.txt').write_text('not music')
 if ffmpeg:
  tone(t/'src.wav',2.0,44100,2,330)
  subprocess.run([ffmpeg,'-v','error','-y','-i',str(t/'src.wav'),str(stick/'Album One'/'Song: "Two".mp3')],check=True)
  subprocess.run([ffmpeg,'-v','error','-y','-i',str(t/'src.wav'),str(stick/'Album One'/'Plain Song.flac')],check=True)
 os.environ['MOKIE64_USB']=str(stick);home_out=t/'home'/'MOKI 64';os.environ['MOKIE64_OUT']=str(home_out)
 check(ub.sticks()==[stick],'the stick is found')
 # ---- before: B: grows, the music comes in, nothing else changes --------------------------------------------------
 old=b_files(img)
 ctx=ub.before(img)
 check(img.stat().st_size==15360*1024*1024,'B: grew to 15 GB')
 check((data/'exchange-128MB-backup.img').stat().st_size==128*1024*1024,'the old B: is kept')
 now=b_files(img)
 for p,v in old.items():check(p in now and now[p][1]==v[1],'old file kept: '+p)
 songs=sorted(p for p in now if p.upper().startswith('B:\\USB\\'))
 # 0.29.4: in the same folders as on the stick
 want=['B:\\USB\\Plain Song.wav']+(['B:\\USB\\Album One\\Plain Song.wav','B:\\USB\\Album One\\Song_ _Two_.wav'] if ffmpeg else [])
 check(sorted(songs)==sorted(want),f'songs on B: {songs}')
 r=subprocess.run([sys.executable,str(ROOT/'tests/fat32_check.py'),str(img)],capture_output=True,text=True)
 check(r.returncode==0 and '0 problems' in r.stdout,'the new B: passes the FAT32 check: '+r.stdout[-200:])
 # what Moki Studio reads: a 48 kHz stereo 16-bit WAV of the right length
 ub.mx('get',img,'B:\\USB\\Plain Song.wav',t/'back.wav')
 with wave.open(str(t/'back.wav')) as w:
  if ffmpeg:check(w.getframerate()==48000 and w.getnchannels()==2 and w.getsampwidth()==2 and abs(w.getnframes()-48000)<200,'converted to 48 kHz stereo')
  else:check(w.getnframes()==44100,'copied as it was')
 # ---- MOKI 64 runs: a new master, a changed file -------------------------------------------------------------------
 tone(t/'master.wav',0.5);ub.mx('put',img,t/'master.wav','B:\\Songs\\My Master.wav')
 (t/'test.txt').write_text('changed in MOKI 64\n');ub.mx('put',img,t/'test.txt','B:\\TEST.TXT')
 tone(t/'x.wav',0.1);ub.mx('put',img,t/'x.wav','B:\\USB\\Made There.wav')        # inside B:\USB: stays
 ub.after(img,ctx)
 check((stick/'MOKI 64'/'Songs'/'My Master.wav').read_bytes()==(t/'master.wav').read_bytes(),'the master went to the stick')
 check((stick/'MOKI 64'/'TEST.TXT').read_text()=='changed in MOKI 64\n','the changed file went to the stick')
 check((stick/'MOKI 64'/'USB'/'Made There.wav').exists(),'0.29.4: a file saved in B:\\USB goes to the stick too')
 check((home_out/'Songs'/'My Master.wav').read_bytes()==(t/'master.wav').read_bytes() and (home_out/'USB'/'Made There.wav').exists(),'0.29.4: and to ~/MOKI 64 on the computer')
 check(not (home_out/'USB'/'Plain Song.wav').exists(),'songs that came from the stick are not sent back')
 check(not list((stick/'MOKI 64').rglob('*.moki-part')),'no half-copied files')
 # ---- a second start: nothing copied twice, and the old 'MOKI 64' folder on the stick is not music to bring in -----
 before_list=b_files(img)
 ctx=ub.before(img)
 check(b_files(img)==before_list,'nothing copied twice')
 check(not any('Old Master' in p or 'Gone' in p for p in b_files(img)),'MOKI 64 folder and hidden folders skipped')
 ub.after(img,ctx)
 # ---- no stick when MOKI 64 stops: the file waits, and goes next time ---------------------------------------------
 os.environ['MOKIE64_USB']=str(t/'not-plugged-in')
 ctx=ub.before(img);tone(t/'late.wav',0.2);ub.mx('put',img,t/'late.wav','B:\\Late.wav');ub.after(img,ctx)
 check(ub.load_state(img)['pending']==['B:\\Late.wav'],'waiting for a stick')
 check((home_out/'Late.wav').exists(),'on the computer straight away, stick or no stick')
 os.environ['MOKIE64_USB']=str(stick)
 ctx=ub.before(img);ub.after(img,ctx)
 check((stick/'MOKI 64'/'Late.wav').exists() and not ub.load_state(img)['pending'],'sent when the stick came back')
 # ---- 0.30.1: the MOKI 64 folder on the computer works both ways ------------------------------------------------------
 lst=b_files(img);ctx=ub.before(img);ub.after(img,ctx)
 check(b_files(img)==lst,'files MOKI 64 wrote out do not come back in')
 tone(home_out/'Brought In.wav',0.3);(home_out/'Drums').mkdir(exist_ok=True);tone(home_out/'Drums'/'Kick.wav',0.1);(home_out/'.hidden.wav').write_bytes(b'x')
 ctx=ub.before(img);now=b_files(img)
 check('B:\\Brought In.wav' in now and 'B:\\Drums\\Kick.wav' in now and not any('hidden' in p for p in now),f'files put in ~/MOKI 64 come onto B: {sorted(now)}')
 ub.mx('get',img,'B:\\Brought In.wav',t/'bi.wav');check((t/'bi.wav').read_bytes()==(home_out/'Brought In.wav').read_bytes(),'byte for byte')
 ub.after(img,ctx)
 check(not (stick/'MOKI 64'/'Brought In.wav').exists(),'and they are not sent out again')
 lst=b_files(img);ctx=ub.before(img);check(b_files(img)==lst,'a second start brings nothing in twice');ub.after(img,ctx)
 tone(home_out/'Brought In.wav',0.6);ub.mx('rm',img,'B:\\Drums\\Kick.wav')
 ctx=ub.before(img);now=b_files(img)
 check(now['B:\\Brought In.wav'][1]==(home_out/'Brought In.wav').stat().st_size,'changed on the computer: in again')
 check('B:\\Drums\\Kick.wav' not in now,'deleted on B: (and not changed since): stays deleted')
 ub.after(img,ctx)
 if ffmpeg:
  subprocess.run([ffmpeg,'-v','error','-y','-i',str(t/'src.wav'),str(home_out/'Tune.mp3')],check=True)
  ctx=ub.before(img);check('B:\\Tune.wav' in b_files(img) and 'B:\\Tune.mp3' not in b_files(img),'an MP3 there becomes a WAV on B:');ub.after(img,ctx)
 r=subprocess.run([sys.executable,str(ROOT/'tests/fat32_check.py'),str(img)],capture_output=True,text=True)
 check(r.returncode==0 and '0 problems' in r.stdout,'B: still passes the FAT32 check')
 home_out=t/'home2'/'MOKI 64';os.environ['MOKIE64_OUT']=str(home_out)          # the rest: an empty one
 # ---- without ffmpeg: WAV files still come in; the others are named --------------------------------------------------
 tone(stick/'New Song.wav');(stick/'Album One'/'Three.mp3').write_bytes(b'ID3 not really')
 saved=os.environ['PATH'];os.environ['PATH']=str(t/'empty-bin')
 try:ctx=ub.before(img)
 finally:os.environ['PATH']=saved
 check('B:\\USB\\New Song.wav' in b_files(img) and not any('Three' in p for p in b_files(img)),'without ffmpeg: WAVs only')
 # ---- 0.29.3: real names - from the songs' own tags, or their folders when the file name says nothing ------------------
 if ffmpeg:
  s2=t/'PLAYER';(s2/'Greatest Hits').mkdir(parents=True);(s2/'Live 1999').mkdir();(s2/'Tagged').mkdir()
  for d in ('Greatest Hits','Live 1999'):subprocess.run([ffmpeg,'-v','error','-y','-i',str(t/'src.wav'),str(s2/d/'ZZ000_1.mp3')],check=True)
  subprocess.run([ffmpeg,'-v','error','-y','-i',str(t/'src.wav'),'-metadata','title=Blue Sky Morning','-metadata','artist=The Moki Band',str(s2/'Tagged'/'ZZ000_2.mp3')],check=True)
  # how 0.29.2 left them: named after the files only, one after another
  img2=data/'exchange2.img';sparse_copy(img,img2)
  old={'Greatest Hits':'B:\\USB\\ZZ000_1.wav','Live 1999':'B:\\USB\\ZZ000_1 (2).wav','Tagged':'B:\\USB\\ZZ000_2.wav'}
  st2={'copied':{},'pending':[]}
  for d,bp in old.items():
   src=next((s2/d).iterdir());ss=src.stat();ub.mx('put',img2,t/'back.wav',bp)
   st2['copied'][f'PLAYER|{src.relative_to(s2)}|{ss.st_size}|{int(ss.st_mtime)}']=bp
  ub._state_path(img2).write_text(__import__('json').dumps(st2))
  os.environ['MOKIE64_USB']=str(s2)
  ctx=ub.before(img2);now=b_files(img2)
  for want in ('B:\\USB\\Greatest Hits\\ZZ000_1.wav','B:\\USB\\Live 1999\\ZZ000_1.wav','B:\\USB\\Tagged\\The Moki Band - Blue Sky Morning.wav'):check(want in now,'moved into its folder: '+want)
  check(not any(p in now for p in old.values()),'old names gone')
  before2=b_files(img2);ctx=ub.before(img2);check(b_files(img2)==before2,'nothing renamed or copied twice')
  # and a fresh copy names them that way from the start
  img3=data/'exchange3.img';shutil.copyfile(ROOT/'release/exchange-template.img',img3)
  ub.before(img3);now=b_files(img3)
  check('B:\\USB\\Greatest Hits\\ZZ000_1.wav' in now and 'B:\\USB\\Tagged\\The Moki Band - Blue Sky Morning.wav' in now,'fresh copies: folders and real names')
  # songs 0.29.3 had named "Greatest Hits - ZZ000_1" move into their folder too
  img4=data/'exchange4.img';sparse_copy(img3,img4);st4={'copied':{},'pending':[],'named':{}}
  for f in list(b_files(img4)):
   if f.upper().startswith('B:\\USB\\'):ub.mx('rm',img4,f)
  src=s2/'Greatest Hits'/'ZZ000_1.mp3';ss=src.stat();k=f'PLAYER|{src.relative_to(s2)}|{ss.st_size}|{int(ss.st_mtime)}'
  ub.mx('put',img4,t/'back.wav','B:\\USB\\Greatest Hits - ZZ000_1.wav');st4['copied'][k]='B:\\USB\\Greatest Hits - ZZ000_1.wav';st4['named'][k]=True
  ub._state_path(img4).write_text(__import__('json').dumps(st4));ub.before(img4);now=b_files(img4)
  check('B:\\USB\\Greatest Hits\\ZZ000_1.wav' in now and 'B:\\USB\\Greatest Hits - ZZ000_1.wav' not in now,'0.29.3 names moved into folders')
  check(ub.song_name(s2,s2/'Greatest Hits'/'Hey Jude.mp3')=='Hey Jude','an ordinary file name stays')
 # ---- 0.29.5: a nearly full 4 GB B: (from 0.29.2-0.29.4) grows, stick or no stick; 1 GB stays free ----------------
 import fat32_format
 img5=data/'exchange5.img';fat32_format.make(img5,4096);ub.mx('put',img5,t/'back.wav','B:\\USB\\Old.wav')
 real_free=ub.free;ub.free=lambda i:200*1024*1024 if Path(i).stat().st_size<5*1024**3 else real_free(i)
 os.environ['MOKIE64_USB']=str(t/'not-plugged-in')
 try:ub.before(img5)
 finally:ub.free=real_free
 check(img5.stat().st_size==15360*1024*1024 and 'B:\\USB\\Old.wav' in b_files(img5),'a full 4 GB B: grew to 15 GB, files kept')
 check((data/'exchange-4096MB-backup.img').exists(),'the 4 GB disk is kept')
 # the reserve: with room for only one more song, the one at the top of the stick goes first
 s3=t/'ORDER';(s3/'Session'/'Tracks').mkdir(parents=True);tone(s3/'Session'/'Tracks'/'A track.wav');tone(s3/'Session'/'B track.wav');tone(s3/'Zebra Song.wav')
 img6=data/'exchange6.img';sparse_copy(img3 if ffmpeg else img,img6)
 for f in list(b_files(img6)):
  if f.upper().startswith('B:\\USB\\'):ub.mx('rm',img6,f)
 ub._state_path(img6).write_text('{}')
 os.environ['MOKIE64_USB']=str(s3)
 song=48000*4+44 if ffmpeg else 44100*4+44
 saved=ub.RESERVE;ub.RESERVE=ub.free(img6)-song-1000
 try:ub.before(img6)
 finally:ub.RESERVE=saved
 got=sorted(p for p in b_files(img6) if p.upper().startswith('B:\\USB\\'))
 check(got==['B:\\USB\\Zebra Song.wav'],f'top of the stick first, then the reserve stops it: {got}')
 # ---- turned off ---------------------------------------------------------------------------------------------------
 os.environ['MOKIE64_USB']='off';check(ub.sticks()==[],'MOKIE64_USB=off')
 os.environ['MOKIE64_USB']='auto';ub.sticks()                                # reading /proc/mounts does not fail
 check(ub.fat_name('a:b*c?"d"<e>|f\\g/h.  ')=='a_b_c__d__e__f_g_h','FAT-safe names')
print(f'USB bridge tests passed: {checks} checks'+('' if ffmpeg else ' (ffmpeg missing: conversions not tested)'))
