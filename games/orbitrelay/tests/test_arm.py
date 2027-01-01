"""Run the linked app with real key events, storage and firmware guards."""
import argparse,ctypes as C,io,json,shlex,struct,tempfile,types
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];REPO=ROOT.parents[1]
path=REPO/'tools/emu.py';emu=types.ModuleType('sh_emu');emu.__file__=str(path);emu.io=io
source=path.read_text().replace('ELFFile(open(elf, "rb"))','ELFFile(io.BytesIO(open(elf, "rb").read()))')
source=source.replace('cmd = [nwlink, "nwa-elf",','cmd = nwlink + ["nwa-elf",').replace('chunk = CPU_HZ // 1000','chunk = CPU_HZ // 10000').replace('self.now_ms += 1\n','self.now_ms += 0.1\n')
source=source.replace('        next_frame = self.now_ms if frame_ms else None','        self.checkpoint = until_ms\n        next_frame = self.now_ms if frame_ms else None').replace('            self.slept_ms += r0\n','            self.slept_ms += r0\n            if self.now_ms >= self.checkpoint: uc.emu_stop()\n')
exec(compile(source,str(path),'exec'),emu.__dict__)

U8=C.c_uint8;U16=C.c_uint16;U32=C.c_uint32;I16=C.c_int16;I32=C.c_int32
class Row(C.LittleEndianStructure):_fields_=[('radius',I32)]+[(n,U16)for n in ['thickness','angle','target']]+[(n,U8)for n in ['sides','mask']]
class Run(C.LittleEndianStructure):_fields_=[(n,U32)for n in ['seed','ticks','stage_ticks','fx_ticks']]+[('spawn_radius',I32),('rows',Row*96)]+[(n,U16)for n in ['angle','rotation','next_flip','transition','dead_ticks','notice','spawn_count','pattern_seen']]+[(n,I16)for n in ['rotation_speed','spin']]+[(n,U8)for n in ['phase','origin','mode','next_mode','sides','last_pattern','row_count','cleared','overflow']]+[('direction',C.c_int8)]
class Profile(C.LittleEndianStructure):_fields_=[(n,U32*6)for n in ['best','last','attempts']]+[('seed',U32)]+[(n,U8)for n in ['unlocked','cleared','selected','effects']]
class App(C.LittleEndianStructure):_fields_=[('profile',Profile),('run',Run),('ui_time',U32)]+[(n,C.c_int)for n in ['screen','selected','return_to','save_return','confirm']]+[(n,C.c_bool)for n in ['dirty','quit','exit_after_save']]+[('poly_count',U16)]
assert C.sizeof(Row)==12 and C.sizeof(Run)==1204 and C.sizeof(Profile)==80 and App.run.offset==80

def state(c):return App.from_buffer_copy(bytes(c.uc.mem_read(c.symbols['app'],C.sizeof(App))))
def write_run(c,r):c.uc.mem_write(c.symbols['app']+App.run.offset,bytes(r))
def write_profile(c,p):c.uc.mem_write(c.symbols['app'],bytes(p))
def storage(path,items):
 b=bytearray(emu.STORAGE_SIZE);at=0
 for name,value in items:
  record=name.encode()+b'\0'+value;n=2+len(record);struct.pack_into('<H',b,at,n);b[at+2:at+n]=record;at+=n
 assert at+2<=len(b);path.write_bytes(b)
def records(b):
 at=0;out={}
 while at+2<=len(b):
  n=struct.unpack_from('<H',b,at)[0]
  if not n:break
  assert n>=3 and at+n<=len(b);name,value=b[at+2:at+n].split(b'\0',1);out[name.decode()]=value;at+=n
 return out
def metric(c,n):return struct.unpack('<I',bytes(c.uc.mem_read(c.symbols[n],4)))[0]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--nwlink',default='nwlink');ap.add_argument('--quick',action='store_true');a=ap.parse_args()
 nw=['node',a.nwlink]if Path(a.nwlink).is_file()and not a.nwlink.endswith(('.exe','.cmd'))else [a.nwlink] if Path(a.nwlink).is_file() else shlex.split(a.nwlink)
 out=ROOT/'output/arm';out.mkdir(parents=True,exist_ok=True);tempfile.tempdir=str(out);app=str(ROOT/'output/orbitrelay-debug.nwa');report=[]
 def key(c,k,duration=65):
  t=int(c.now_ms)+5;c.keys.append((t,t+duration,emu.KEYS[k]));c.run(t+duration+90)
 def check(c):assert not c.violations,sorted(set(c.violations));assert not c.firmware_ram_changes()
 def exit_check(c,ups=False):assert c.exited;check(c);assert c.app_ram_clean();assert c.locks==0 and c.max_locks==(0 if ups else 1)
 sentinel=b'print(42)\n';saved=None
 profiles=[('n0120','n0120','epsilon',153676),('n0110','n0110','epsilon',148928),('n0115','n0110','epsilon',133652),('upsilon','n0110','upsilon',107674)]
 for profile,model,system,ram in profiles[:1]if a.quick else profiles:
  emu.configure(model,system,ram);emu.CPU_HZ=216_000_000 if model=='n0120'else 86_400_000
  path=out/(profile+'.storage');storage(path,[('keep.py',sentinel)]);c=emu.Calculator(app,storage_file=str(path),nwlink=nw);c.enable_checks();c.run(170);assert state(c).screen==0;c.save_png(str(out/(profile+'-menu.png')))
  u=state(c).ui_time;c.run(c.now_ms+150);assert state(c).ui_time>u
  key(c,'down');key(c,'ok');assert state(c).screen==4;key(c,'back');key(c,'down');key(c,'ok');assert state(c).screen==5;key(c,'back');key(c,'down');key(c,'ok');assert state(c).profile.effects==0;key(c,'down');key(c,'ok');assert state(c).screen==6;key(c,'back');key(c,'down');key(c,'ok');assert state(c).screen==1
  for _ in range(3):key(c,'right')
  assert state(c).selected==3;key(c,'ok');assert state(c).screen==1 # locked
  for _ in range(3):key(c,'left')
  key(c,'ok');assert state(c).screen==2;c.run(c.now_ms+700);assert state(c).run.phase==1
  angle=state(c).run.angle;key(c,'right',150);assert state(c).run.angle!=angle
  key(c,'back');assert state(c).screen==3;r=bytes(state(c).run);c.run(c.now_ms+400);assert bytes(state(c).run)==r
  key(c,'down');key(c,'down');key(c,'ok');assert state(c).screen==5;key(c,'back');assert state(c).screen==3
  key(c,'up');key(c,'up');key(c,'ok');assert state(c).screen==2
  # Advance just the timer: native collision/generator and transition logic remain live.
  r=state(c).run;r.stage_ticks=3595;r.ticks=3595;r.row_count=0;r.spawn_radius=2000000;write_run(c,r);c.run(c.now_ms+200)
  assert state(c).run.phase==3 and state(c).profile.unlocked&8 and state(c).profile.cleared&1
  c.run(c.now_ms+950);assert state(c).run.mode==3 and state(c).run.phase==1
  # Each selectable mode runs real rendering and native level generation.
  for mode in range(6):
   key(c,'back');assert state(c).screen==3
   for _ in range(3):key(c,'down')
   key(c,'ok');assert state(c).screen==1
   p=state(c).profile;p.unlocked=63;p.selected=mode;p.effects=1;write_profile(c,p)
   c.uc.mem_write(c.symbols['app']+App.selected.offset,struct.pack('<i',mode));key(c,'ok');assert state(c).screen==2 and state(c).run.origin==mode
   c.run(c.now_ms+1300);c.save_png(str(out/(profile+f'-mode-{mode}.png')));check(c)
   # Actual frontal hit through the linked engine, followed by quick retry.
   r=state(c).run;r.phase=1;r.row_count=1;r.spawn_radius=2000000;r.rows[0]=Row(35*256,8*256,0,0,6,63);write_run(c,r);c.run(c.now_ms+220);assert state(c).run.phase==2
   key(c,'ok');assert state(c).run.phase==0
   c.run(c.now_ms+650)
  # Dense but valid near-orbit scene exercises all visible strips and SAT.
  r=state(c).run;r.phase=1;r.spawn_radius=2000000;r.angle=5400;r.row_count=12;r.mode=5;r.sides=6
  for i in range(12):r.rows[i]=Row((60+i*16)*256,8*256,0,5400,6,62)
  write_run(c,r);c.run(c.now_ms+110);c.save_png(str(out/(profile+'-dense.png')));check(c)
  max_live=metric(c,'perf_play_max');max_all=metric(c,'perf_max');key(c,'home');c.run(c.now_ms+60);exit_check(c,system=='upsilon');saved=records(path.read_bytes());assert saved['keep.py']==sentinel and len(saved['orl.sav'])==96
  # Reinstall preserves scripts: backup restores records and unlocks, not a half-run.
  restored=out/(profile+'-restore.storage');storage(restored,[(k,v)for k,v in saved.items()if k.endswith('.py')]);d=emu.Calculator(app,storage_file=str(restored),nwlink=nw);d.enable_checks();d.run(170);assert state(d).profile.unlocked==63 and state(d).profile.best[0]>=3600
  key(d,'onoff');d.run(d.now_ms+60);exit_check(d,system=='upsilon')
  report.append(dict(profile=profile,max_play_render_ms=max_live,max_render_ms=max_all,peak_stack=max(c.stack_used(),d.stack_used()),six_modes=True,controls=True,pause_freezes=True,locked_modes=True,completion_and_route_transition=True,real_collision=True,retry=True,script_backup_restore=True,firmware_preserved=True,clean_exit=True));print(json.dumps(report[-1]),flush=True)
 emu.configure();emu.CPU_HZ=216_000_000
 path=out/'full.storage';filler=b'x'*(emu.STORAGE_SIZE-24);storage(path,[('full.py',filler)]);c=emu.Calculator(app,storage_file=str(path),nwlink=nw);c.enable_checks();c.run(170);key(c,'ok');key(c,'ok');key(c,'home');assert state(c).screen==8;key(c,'ok');assert state(c).screen==8;key(c,'down');key(c,'down');key(c,'ok');c.run(c.now_ms+60);exit_check(c);assert records(path.read_bytes())=={'full.py':filler}
 path=out/'corrupt.storage';bad=bytearray(saved['orl.sav']);bad[30]^=128;storage(path,[('orl.sav',bytes(bad)),('keep.py',sentinel)]);c=emu.Calculator(app,storage_file=str(path),nwlink=nw);c.enable_checks();c.run(170);assert state(c).profile.unlocked==7 and not state(c).profile.best[0];key(c,'home');c.run(c.now_ms+60);exit_check(c)
 c=emu.Calculator(app,nwlink=nw);c.enable_checks();c.keys=[(0,350,emu.KEYS['ok'])];c.run(450);assert state(c).screen==0;key(c,'home');c.run(c.now_ms+60);exit_check(c)
 report.append(dict(full_storage=True,corrupt_save=True,held_launch_key=True));(out/'report.json').write_text(json.dumps(report,indent=2)+'\n');print('ARM tests passed',flush=True)
if __name__=='__main__':main()
