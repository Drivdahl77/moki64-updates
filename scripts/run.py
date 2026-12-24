#!/usr/bin/env python3
from pathlib import Path
import json,os,subprocess,sys
from vm import ROOT,command
from datadisk import locked,ensure,backup,digest
os.chdir(ROOT)
try:
 command(ROOT/'release/joe64.iso') # Check dependencies before touching user data.
 # Phase 8 must never silently fall back to the bundled Phase 7 ISO.
 stage=ROOT/'build/current'
 if not (stage/'manifest.json').is_file() or not (stage/'joe64.iso').is_file() or json.loads((stage/'manifest.json').read_text())['version']!=(ROOT/'VERSION').read_text().strip():
  from build import build
  stage=build()
 manifest=json.loads((stage/'manifest.json').read_text())
 if digest(stage/'joe64.iso')!=manifest['sha256']['joe64.iso']:raise RuntimeError('Boot image checksum mismatch. Rebuild with ./build.sh')
 if '--console' in sys.argv:
  from build import build
  stage=build(publish=False,console=True)
 # GUI trial uses its own verified disk copy; the established data disk stays untouched.
 from datadisk import home,copy_verified
 original=home();trial=Path(os.environ.get('MOKIE64_GUI_DATA_DIR',str(Path.home()/'MOKIE64-GUI-Phase1-data'))).expanduser().resolve()
 if trial==original:raise RuntimeError('GUI trial data directory must differ from the established data directory.')
 trial.mkdir(parents=True,exist_ok=True)
 if not (trial/'disk.img').exists() and (original/'disk.img').exists():
  with locked():
   temporary=trial/('copy-'+str(os.getpid())+'.tmp')
   copy_verified(original/'disk.img',temporary)
   temporary.replace(trial/'disk.img')
  print('Created verified GUI trial disk copy. Existing MOKIE64 disk preserved.',flush=True)
 os.environ['MOKIE64_DATA_DIR']=str(trial)
 (ROOT/'build').mkdir(exist_ok=True)
 with locked() as folder:
  disk=ensure(folder);backup(folder)
  from exchange import ensure_exchange
  user_exchange=ensure_exchange() # Preserve any existing exchange image without modifying it.
  # 0.27.0: B: is your own exchange disk (MOKIE64-data/exchange.img) and MOKI 64 writes to it.
  # --exchange-template starts with the packaged test disk instead, and throws changes away.
  template_run='--exchange-template' in sys.argv
  exchange=ROOT/'release/exchange-template.img' if template_run else user_exchange
  exchange_mode='snapshot=on' if template_run else 'snapshot=off'
  # SDL's 2D display uses a logical guest size and letterboxes widescreen hosts.
  # 0.25.0: the secure-page helper (scripts/https_helper.py) on this computer only; MOKI 64
  # learns its port through fw_cfg and reaches it at 10.0.2.2.
  helper_args=[]
  if os.environ.get('MOKIE64_NET','user')=='user':
   try:
    import https_helper
    helper=https_helper.start()
    helper_args=['-fw_cfg',f'name=opt/moki/https,string={helper.server_address[1]}']
   except OSError as e:
    print(f'Secure pages (https://) will not work this time: {e}',flush=True)
   # 0.27.0: Ruth's voice helper (scripts/ruth_helper.py): listens, speaks, on this computer only.
   if os.environ.get('MOKIE64_RUTH','on')!='off':
    try:
     import ruth_helper
     ruth=ruth_helper.start()
     helper_args+=['-fw_cfg',f'name=opt/moki/ruth,string={ruth.server_address[1]}']
    except OSError as e:
     print(f'Ruth will not hear or speak this time (typing still works): {e}',flush=True)
  args=command(stage/'joe64.iso',disk)+helper_args+['-drive',f'if=none,id=mokie-exchange,format=raw,{exchange_mode},file={str(exchange).replace(chr(44),chr(44)*2)}','-device','ide-hd,drive=mokie-exchange,bus=mokie-ide.0,unit=1']+['-display','sdl,gl=off','-serial',f'file:{ROOT}/build/serial.log','-monitor','none']
  print(f"Starting MOKI64 {manifest['version']}. Use Exit to Console for the full-screen shell.",flush=True)
  # Preserve thin console strokes when SDL scales the guest to a smaller display.
  # MOKIE64_SDL_SCALE=0 selects nearest-neighbour scaling (crisp but uneven) instead of smooth.
  qemu_env = dict(os.environ, SDL_RENDER_SCALE_QUALITY=os.environ.get('MOKIE64_SDL_SCALE','1'))
  # 0.29.0: a sound card for Moki Studio (scripts/studio_audio.py). If QEMU will not start with
  # sound, start it again without: sound must never keep MOKI 64 from starting.
  import studio_audio,time
  sound=studio_audio.args(args[0])
  # 0.29.2: USB sticks, through B: (scripts/usb_bridge.py): music onto B:\USB before MOKI 64
  # starts, and what MOKI 64 made on B: back to the stick after it stops. Never while it runs.
  # Nothing here may keep MOKI 64 from starting.
  bridge=None
  if not template_run:
   try:
    import usb_bridge
    bridge=usb_bridge.before(exchange)
   except Exception as e:
    print(f'USB: the USB stick could not be read this time ({e}). MOKI 64 starts anyway.',flush=True)
  began=time.monotonic()
  code=subprocess.call(args+sound, env=qemu_env)
  if code!=0 and sound and time.monotonic()-began<10:
   print('QEMU did not start with sound; starting MOKI 64 again without it (set MOKIE64_AUDIO, see STUDIO.md).',flush=True)
   code=subprocess.call(args, env=qemu_env)
  if bridge is not None:
   try:usb_bridge.after(exchange,bridge)
   except Exception as e:print(f'USB: files could not be copied to the USB stick ({e}). They are still on B:.',flush=True)
  sys.exit(code)
except (RuntimeError,subprocess.CalledProcessError,OSError,ValueError,KeyError) as e:
 print(f'MOKIE 64: {e}',file=sys.stderr);sys.exit(1)
