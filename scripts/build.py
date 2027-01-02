#!/usr/bin/env python3
"""Transactional build: a failed build never changes build/current."""
from pathlib import Path
import hashlib,json,os,platform,shutil,subprocess,sys,tempfile
ROOT=Path(__file__).resolve().parents[1]
def run(argv,**kw):return subprocess.run(argv,check=True,**kw)
# lwIP 2.2.1 (third_party/lwip, BSD licence) is compiled as C with kernel-safe flags.
LWIP_INCLUDES=['-Ithird_party/lwip-port/freestanding','-Ithird_party/lwip-port/include','-Ithird_party/lwip/src/include']
LWIP_CFLAGS=['-std=c11','-O2','-Wall','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-pic','-fno-pie','-fno-asynchronous-unwind-tables','-fno-unwind-tables','-m64','-mno-red-zone','-mcmodel=kernel','-mgeneral-regs-only']
def lwip_sources():
 core=ROOT/'third_party/lwip/src/core'
 return sorted(core.glob('*.c'))+sorted((core/'ipv4').glob('*.c'))+[ROOT/'third_party/lwip/src/netif/ethernet.c',ROOT/'third_party/lwip-port/moki_libc.c']
# BearSSL (third_party/bearssl): compiled once, then kept in build/bearssl until a source file or these flags change.
BEARSSL_CFLAGS=['-std=c99','-O2','-w','-ffreestanding','-fno-builtin','-fno-stack-protector','-fno-pic','-fno-pie','-fno-asynchronous-unwind-tables','-m64','-mno-red-zone','-mcmodel=kernel','-mgeneral-regs-only','-DBR_AES_X86NI=0','-DBR_SSE2=0','-DBR_RDRAND=0','-DBR_USE_URANDOM=0','-DBR_USE_GETENTROPY=0','-DBR_USE_UNIX_TIME=0','-DBR_USE_WIN32_TIME=0','-DBR_USE_WIN32_RAND=0','-DBR_INT128=1','-DBR_64=1','-DBR_LOMUL=0','-DBR_LE_UNALIGNED=1']
def bearssl(flags=BEARSSL_CFLAGS,name='bearssl'):       # 0.108.0: once for the kernel, once for the Dell Browser's program
 src=ROOT/'third_party/bearssl';files=sorted(src.glob('src/**/*.c'))
 h=hashlib.sha256(' '.join(flags).encode())
 for f in files+sorted(src.glob('**/*.h')):h.update(f.read_bytes())
 out=ROOT/'build'/name;lib=out/'bearssl.a';mark=out/'made-from'
 if lib.exists() and mark.exists() and mark.read_text()==h.hexdigest():return lib
 from concurrent.futures import ThreadPoolExecutor
 shutil.rmtree(out,ignore_errors=True);out.mkdir(parents=True)
 def one(f):
  o=out/(f.relative_to(src/'src').as_posix().replace('/','_')[:-2]+'.o')
  run(['gcc',*flags,*LWIP_INCLUDES[:1],'-Ithird_party/bearssl/inc','-Ithird_party/bearssl/src','-c',str(f),'-o',str(o)]);return str(o)
 with ThreadPoolExecutor(os.cpu_count() or 2) as pool:objs=list(pool.map(one,files))
 run(['ar','rcs',str(lib),*objs]);mark.write_text(h.hexdigest());return lib
def build(mode=0,publish=True,console=False,task_demo=False,legacy_terminal=False):
 os.chdir(ROOT)
 if platform.machine() not in ("x86_64","AMD64"):raise RuntimeError("This build requires an x86-64 host.")
 for tool in ('g++','gcc','ld','xorriso'):
  if not shutil.which(tool):raise RuntimeError(f'Missing {tool}. See README.md dependencies.')
 lock=json.loads((ROOT/'third_party/lock.json').read_text())
 for name,digest in lock['sha256'].items():
  if hashlib.sha256((ROOT/'third_party/limine'/name).read_bytes()).hexdigest()!=digest:raise RuntimeError(f'Bootloader checksum mismatch: {name}')
 import re
 if not re.match(r'\d+\.\d+\.\d+',(ROOT/'VERSION').read_text().strip()):raise RuntimeError('VERSION does not hold a version number')   # a blank one would make UPDATE think everything is newer
 (ROOT/'include/version.hpp').write_text('// The version people see (Console VER, About, Settings). scripts/build.py rewrites this from the VERSION file at every build.\n#pragma once\n#define MOKI_VERSION "'+(ROOT/'VERSION').read_text().strip()+'"\n')
 base=ROOT/'build';base.mkdir(exist_ok=True)
 stage=Path(tempfile.mkdtemp(prefix=f'release-{mode}-',dir=base))
 try:
  flags=['-std=c++20','-O2','-Wall','-Wextra','-Werror','-ffreestanding','-fno-exceptions','-fno-rtti','-fno-stack-protector','-fno-pic','-fno-pie','-fno-asynchronous-unwind-tables','-fno-unwind-tables','-m64','-mno-red-zone','-mcmodel=kernel','-mgeneral-regs-only','-fno-use-cxa-atexit','-fno-threadsafe-statics','-nostdinc++']
  if task_demo:flags.append('-DMOKI_TASK_DEMO')
  if legacy_terminal:flags.append('-DMOKI_LEGACY_TERMINAL')
  run([sys.executable,'scripts/convert_logo.py'])
  run([sys.executable,'scripts/make_wifi_fw.py'])
  run([sys.executable,'scripts/make_bt_fw.py'])
  run(['g++',*flags,f'-DJOE_TEST={mode}','-Ibuild/wifi','-Ibuild/bt','-Iinclude','-Ithird_party/limine','-Ithird_party/bearssl/inc',*LWIP_INCLUDES,'-c','kernel/main.cpp','-o',str(stage/'main.o')])
  lwip_objects=[]
  for i,source in enumerate(lwip_sources()):
   obj=stage/f'lwip{i:02d}.o';run(['gcc',*LWIP_CFLAGS,*LWIP_INCLUDES,'-c',str(source),'-o',str(obj)]);lwip_objects.append(str(obj))
  # 0.64.0: programs that run outside the kernel (apps/user), then the files that carry them into the kernel
  ua=ROOT/'build/userapps';ua.mkdir(parents=True,exist_ok=True)
  run(['gcc','-m64','-ffreestanding','-fPIE','-fno-stack-protector','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-c','apps/user/test.c','-o',str(ua/'test.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user.ld',str(ua/'test.o'),'-o',str(ua/'test.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-c','apps/user/calc_app.cpp','-o',str(ua/'calc.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user.ld',str(ua/'calc.o'),'-o',str(ua/'calc.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-DMAIL_ADDR=0x10010000000ul','-c','apps/user/solitaire_app.cpp','-o',str(ua/'solitaire.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_game.ld',str(ua/'solitaire.o'),'-o',str(ua/'solitaire.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-Iinclude','-DMAIL_ADDR=0x10010000000ul','-c','apps/user/blackjack_app.cpp','-o',str(ua/'blackjack.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_game.ld',str(ua/'blackjack.o'),'-o',str(ua/'blackjack.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-Iinclude','-DMAIL_ADDR=0x10010000000ul','-c','apps/user/bowling_app.cpp','-o',str(ua/'bowling.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_game.ld',str(ua/'bowling.o'),'-o',str(ua/'bowling.elf')])
  run(['gcc','-m64','-ffreestanding','-fPIE','-fno-stack-protector','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-DMAIL_ADDR=0x18010000000ul','-c','apps/user/bg.c','-o',str(ua/'bg.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_bg.ld',str(ua/'bg.o'),'-o',str(ua/'bg.elf')])
  run(['gcc','-m64','-ffreestanding','-fPIE','-fno-stack-protector','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-DMAIL_ADDR=0x68010000000ul','-c','apps/user/bg.c','-o',str(ua/'bg2.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_bg2.ld',str(ua/'bg2.o'),'-o',str(ua/'bg2.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-DMAIL_ADDR=0x20010000000ul','-c','apps/user/edit_app.cpp','-o',str(ua/'edit.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_edit.ld',str(ua/'edit.o'),'-o',str(ua/'edit.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x28010000000ul','-c','apps/user/wordsmith_app.cpp','-o',str(ua/'ws.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_ws.ld',str(ua/'ws.o'),'-o',str(ua/'ws.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x30010000000ul','-c','apps/user/bookkeeper_app.cpp','-o',str(ua/'bk.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_bk.ld',str(ua/'bk.o'),'-o',str(ua/'bk.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Iinclude','-DMAIL_ADDR=0x38010000000ul','-c','apps/user/player_app.cpp','-o',str(ua/'player.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_player.ld',str(ua/'player.o'),'-o',str(ua/'player.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x40010000000ul','-c','apps/user/studio_app.cpp','-o',str(ua/'studio.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_studio.ld',str(ua/'studio.o'),'-o',str(ua/'studio.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x48010000000ul','-c','apps/user/web_app.cpp','-o',str(ua/'web.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_web.ld',str(ua/'web.o'),'-o',str(ua/'web.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x50010000000ul','-c','apps/user/files_app.cpp','-o',str(ua/'files.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_files.ld',str(ua/'files.o'),'-o',str(ua/'files.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x58010000000ul','-c','apps/user/lan_app.cpp','-o',str(ua/'lan.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_lan.ld',str(ua/'lan.o'),'-o',str(ua/'lan.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x60010000000ul','-c','apps/user/settings_app.cpp','-o',str(ua/'settings.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_settings.ld',str(ua/'settings.o'),'-o',str(ua/'settings.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x70010000000ul','-c','apps/user/console_app.cpp','-o',str(ua/'console.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_console.ld',str(ua/'console.o'),'-o',str(ua/'console.elf')])
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-DMAIL_ADDR=0x78010000000ul','-c','apps/user/saver_app.cpp','-o',str(ua/'saver.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_saver.ld',str(ua/'saver.o'),'-o',str(ua/'saver.elf')])
  # 0.108.0: the Dell Browser's program, with its own copy of the encryption (made for a program: any address, no kernel memory model)
  app_ssl=bearssl([f for f in BEARSSL_CFLAGS if f not in('-fno-pic','-fno-pie','-mcmodel=kernel')]+['-fPIE','-fvisibility=hidden'],'bearssl-app')
  run(['g++','-std=c++20','-m64','-ffreestanding','-fPIE','-fvisibility=hidden','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-fno-asynchronous-unwind-tables','-mno-red-zone','-mno-sse','-mno-mmx','-O2','-fno-tree-loop-distribute-patterns','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-misleading-indentation','-Wno-unused-variable','-Iinclude','-Ithird_party/bearssl/inc',*LWIP_INCLUDES[:1],'-DMAIL_ADDR=0x98010000000ul','-c','apps/user/dell_app.cpp','-o',str(ua/'dell.o')])
  run(['gcc','-m64','-c','apps/user/dell_web.S','-o',str(ua/'dell_web.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','apps/user/user_dell.ld',str(ua/'dell.o'),str(ua/'dell_web.o'),str(app_ssl),'-o',str(ua/'dell.elf')])
  # 0.95.0: Moki Code with the C compiler in it, and the two programs that are in My Programs from the start
  run(['toolkit/code/build.sh'])
  for name,src in(('HELLO','hello.c'),('SETLIST','setlist.c')):run(['toolkit/build-app.sh',name,'toolkit/examples/'+src])
  run(['gcc','-m64','-c','arch/x86_64/userapps.S','-o',str(stage/'userapps.o')])
  run(['gcc','-m64','-ffreestanding','-fno-pie','-c','arch/x86_64/user.S','-o',str(stage/'user.o')])
  run(['gcc','-m64','-ffreestanding','-fno-pie','-c','arch/x86_64/cores.S','-o',str(stage/'cores.o')])
  run(['gcc','-m64','-c','arch/x86_64/logo.S','-o',str(stage/'logo.o')])
  run(['gcc','-m64','-ffreestanding','-fno-pie','-c','arch/x86_64/start.S','-o',str(stage/'start.o')])
  run(['ld','-nostdlib','-static','-z','max-page-size=0x1000','-T','kernel/linker.ld',str(stage/'start.o'),str(stage/'user.o'),str(stage/'cores.o'),str(stage/'main.o'),str(stage/'logo.o'),str(stage/'userapps.o'),*lwip_objects,str(bearssl()),'-o',str(stage/'kernel.elf')])
  iso=stage/'iso';(iso/'boot').mkdir(parents=True);(iso/'EFI/BOOT').mkdir(parents=True)
  shutil.copy(stage/'kernel.elf',iso/'boot/kernel.elf');shutil.copy(ROOT/'boot/limine.conf',iso/'limine.conf')
  if console:
   (iso/'limine.conf').write_text('timeout: 0\n/MOKIE64 Console Recovery\n    protocol: limine\n    path: boot():/boot/kernel.elf\n    cmdline: console\n    resolution: 1024x768x32\n')
  shutil.copy(ROOT/'third_party/limine/BOOTX64.EFI',iso/'EFI/BOOT/BOOTX64.EFI')
  shutil.copy(ROOT/'third_party/limine/limine-uefi-cd.bin',iso/'boot/limine-uefi-cd.bin')
  with (stage/'image.log').open('w') as log:
   run(['xorriso','-as','mkisofs','-R','-J','--efi-boot','boot/limine-uefi-cd.bin','-efi-boot-part','--efi-boot-image','--protective-msdos-label',str(iso),'-o',str(stage/'joe64.iso')],stdout=log,stderr=log)
  manifest={'version':(ROOT/'VERSION').read_text().strip(),'mode':mode,'task_demo':task_demo,'kernel_flags':flags+[f'-DJOE_TEST={mode}'],'lwip_flags':LWIP_CFLAGS,'bootloader':lock['revision'],'compiler':subprocess.check_output(['g++','--version'],text=True).splitlines()[0],'linker':subprocess.check_output(['ld','--version'],text=True).splitlines()[0],'sha256':{n:hashlib.sha256((stage/n).read_bytes()).hexdigest() for n in ('kernel.elf','joe64.iso')}}
  try:manifest['source_revision']=subprocess.check_output(['git','rev-parse','HEAD'],stderr=subprocess.DEVNULL,text=True).strip()
  except subprocess.CalledProcessError:manifest['source_revision']='uncommitted'
  (stage/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
  shutil.rmtree(iso)
  if publish:
   current=base/'current';previous=base/'previous'
   if current.is_dir() and not current.is_symlink():
    retained=base/('packaged-'+next(tempfile._get_candidate_names()));current.rename(retained)
   if current.is_symlink():
    temp=base/'previous.new';temp.unlink(missing_ok=True);temp.symlink_to(os.readlink(current));temp.replace(previous)
   temp=base/'current.new';temp.unlink(missing_ok=True);temp.symlink_to(stage.name);temp.replace(current)
  return stage
 except Exception:
  print(f'Build failed; last bootable artifact preserved. Details: {stage}',file=sys.stderr);raise
if __name__=='__main__':
 import argparse
 parser=argparse.ArgumentParser()
 parser.add_argument('--task-demo',action='store_true')
 parser.add_argument('--legacy-terminal',action='store_true')
 args=parser.parse_args()
 try:
  stage=build(publish=not args.task_demo,task_demo=args.task_demo,legacy_terminal=args.legacy_terminal)
  print(f'Task demo test build: {stage}' if args.task_demo else 'Build ready. Launch with ./run.sh')
 except (RuntimeError,subprocess.CalledProcessError) as e:print(f'MOKIE 64: {e}',file=sys.stderr);sys.exit(1)
