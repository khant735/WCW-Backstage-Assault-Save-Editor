import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import subprocess as sp, threading, queue, tempfile, pathlib, json, shutil, os, math
from fractions import Fraction

class App:
 def __init__(self):
  self.root=tk.Tk(); self.root.title('WCW FMV AI Remaster Studio'); self.root.geometry('850x690')
  self.q=queue.Queue(); self.stop=threading.Event(); self.proc=None; self.files=[]
  self.v={k:tk.StringVar(value=v) for k,v in {'Input':'','Output':'','FFmpeg':'ffmpeg','FFprobe':'ffprobe','Real-ESRGAN':'','RIFE':'','RIFE model':'','Resolution':'3840x2160','FPS':'60','GPU':'0','Tile':'128','CRF':'18'}.items()}
  f=ttk.Frame(self.root,padding=12); f.pack(fill='both',expand=True); f.columnconfigure(1,weight=1)
  for i,(k,v) in enumerate(self.v.items()):
   ttk.Label(f,text=k).grid(row=i,column=0,sticky='w',pady=3)
   opts={'Resolution':['1280x720','1920x1080','2560x1440','3840x2160','7680x4320'],'FPS':['Original','30','60','120']}.get(k)
   w=ttk.Combobox(f,textvariable=v,values=opts,state='readonly') if opts else ttk.Entry(f,textvariable=v); w.grid(row=i,column=1,sticky='ew',padx=6)
   if i<7: ttk.Button(f,text='Browse',command=lambda k=k:self.browse(k)).grid(row=i,column=2)
  r=len(self.v); ttk.Button(f,text='Select MP4 files',command=self.pick).grid(row=r,column=0); self.start=ttk.Button(f,text='Start remaster',command=self.launch); self.start.grid(row=r,column=1); ttk.Button(f,text='Cancel',command=self.cancel).grid(row=r,column=2)
  self.bar=ttk.Progressbar(f,maximum=100); self.bar.grid(row=r+1,column=0,columnspan=3,sticky='ew',pady=8)
  self.log=tk.Text(f,height=12,wrap='word'); self.log.grid(row=r+2,column=0,columnspan=3,sticky='nsew'); f.rowconfigure(r+2,weight=1); self.root.after(100,self.poll)
 def browse(self,k):
  p=filedialog.askdirectory() if k in ('Input','Output','RIFE model') else filedialog.askopenfilename()
  if p:
   self.v[k].set(p)
   if k=='Input': self.files=[]
 def pick(self):
  self.files=list(filedialog.askopenfilenames(filetypes=[('MP4','*.mp4')])); self.v['Input'].set(f'{len(self.files)} selected files')
 def poll(self):
  while not self.q.empty():
   k,v=self.q.get()
   if k=='log': self.log.insert('end',v+'\n'); self.log.see('end')
   elif k=='progress': self.bar['value']=v
   elif k=='done': self.start.config(state='normal'); messagebox.showinfo('Remaster',v)
  self.root.after(100,self.poll)
 def cancel(self):
  self.stop.set()
  if self.proc and self.proc.poll() is None: self.proc.terminate()
 def run(self,args,cwd=None):
  if self.stop.is_set(): raise RuntimeError('Cancelled')
  self.q.put(('log',sp.list2cmdline([str(x) for x in args])))
  self.proc=sp.Popen([str(x) for x in args],cwd=cwd,stdout=sp.PIPE,stderr=sp.STDOUT,text=True,errors='replace',creationflags=getattr(sp,'CREATE_NO_WINDOW',0))
  tail=[]
  for line in self.proc.stdout:
   tail.append(line.strip()); tail=tail[-12:]
   if self.stop.is_set(): self.proc.terminate()
  rc=self.proc.wait(); self.proc=None
  if rc or self.stop.is_set(): raise RuntimeError('Cancelled' if self.stop.is_set() else '\n'.join(tail))
 def launch(self):
  s={k:v.get() for k,v in self.v.items()}; self.stop.clear(); self.start.config(state='disabled'); self.bar['value']=0
  threading.Thread(target=self.batch,args=(s,list(self.files)),daemon=True).start()
 def batch(self,s,files):
  try:
   def exe(k):
    p=shutil.which(s[k]) or (str(pathlib.Path(s[k]).resolve()) if s[k] and pathlib.Path(s[k]).is_file() else None)
    if not p: raise ValueError('Select executable: '+k)
    return p
   ff=exe('FFmpeg'); fp=exe('FFprobe'); es=exe('Real-ESRGAN'); rife=exe('RIFE') if s['FPS']!='Original' else None
   model=pathlib.Path(s['RIFE model']).resolve() if s['RIFE model'] else pathlib.Path(rife).parent/'rife-v4.6' if rife else None
   if rife and not model.is_dir(): raise ValueError('Select a RIFE v4 model directory (e.g. rife-v4.6).')
   base=pathlib.Path(s['Input']); src=[pathlib.Path(x).resolve() for x in files] if files else sorted(base.resolve().rglob('*.mp4')) if base.is_dir() else []
   if not src or not s['Output']: raise ValueError('Select input videos and output folder.')
   out=pathlib.Path(s['Output']).resolve(); out.mkdir(parents=True,exist_ok=True)
   if not files and out.is_relative_to(base.resolve()): raise ValueError('Output must be outside input folder.')
   W,H=map(int,s['Resolution'].split('x')); gpu=int(s['GPU']); tile=int(s['Tile']); crf=int(s['CRF']); assert 0<=crf<=51 and tile>=0
   failures=[]; completed=0
   for i,p in enumerate(src):
    if self.stop.is_set(): break
    dest=out/(p.name if files else p.relative_to(base.resolve())); dest.parent.mkdir(parents=True,exist_ok=True)
    if dest.exists() or dest.resolve()==p: failures.append(f'{p.name}: destination exists; skipped'); continue
    partial=dest.with_name(dest.stem+'.partial.mp4')
    try:
     meta=json.loads(sp.check_output([fp,'-v','error','-show_streams','-show_format','-of','json',str(p)])); v=next(x for x in meta['streams'] if x['codec_type']=='video'); rate=Fraction(v['avg_frame_rate']); duration=float(v.get('duration') or meta['format']['duration']); target=rate if s['FPS']=='Original' else Fraction(s['FPS'])
     with tempfile.TemporaryDirectory(prefix='wcw_ai_',dir=out) as tmp:
      t=pathlib.Path(tmp); raw=t/'raw'; interp=t/'interp'; up=t/'up'; raw.mkdir(); interp.mkdir(); up.mkdir()
      self.q.put(('log',f'[{i+1}/{len(src)}] {p.name}'))
      self.run([ff,'-y','-i',p,'-map','0:v:0','-fps_mode','passthrough','-start_number','0',raw/'%08d.png'])
      frames=sorted(raw.glob('*.png')); n=len(frames)
      if not n: raise RuntimeError('No decoded frames')
      # Interpolate at source resolution to reduce GPU memory. RIFE v4 supports arbitrary output count.
      if rife and target>rate and n>1:
       count=max(2,round(n*float(target/rate)))
       self.run([rife,'-i',raw,'-o',interp,'-m',model,'-n',str(count),'-g',str(gpu),'-f','%08d.png'],cwd=str(pathlib.Path(rife).parent))
       frames=sorted(interp.glob('*.png'))
       if len(frames)!=count: raise RuntimeError(f'RIFE output count {len(frames)} != {count}')
       actual=Fraction(len(frames),1)/Fraction(str(duration))
      else: actual=rate
      # Normalize filenames before the upscaler; output sequence starts at zero.
      seq=t/'seq'; seq.mkdir()
      for j,frame in enumerate(frames):
       dst=seq/f'{j:08d}.png'
       try: os.link(frame,dst)
       except OSError: shutil.copyfile(frame,dst)
      self.run([es,'-i',seq,'-o',up,'-n','realesrgan-x4plus','-s','4','-t',str(tile),'-g',str(gpu),'-f','png'],cwd=str(pathlib.Path(es).parent))
      if len(list(up.glob('*.png')))!=len(frames): raise RuntimeError('Upscaler frame count mismatch')
      # AI 4x followed by Lanczos to exact canvas; preserve source display aspect ratio.
      sar=v.get('sample_aspect_ratio','1:1'); a,b=map(int,sar.split(':')) if ':' in sar else (1,1); a,b=(a,b) if a and b else (1,1)
      dar=v['width']*a/(v['height']*b); w=min(W,int(H*dar)//2*2); h=min(H,int(W/dar)//2*2)
      vf=f'scale={w}:{h}:flags=lanczos,setsar=1,pad={W}:{H}:(ow-iw)/2:(oh-ih)/2,fps={target}'
      self.run([ff,'-y','-framerate',str(actual),'-start_number','0','-i',up/'%08d.png','-i',p,'-map','0:v:0','-map','1:a?','-vf',vf,'-c:v','libx264','-preset','fast','-crf',str(crf),'-pix_fmt','yuv420p','-c:a','copy','-t',str(duration),'-movflags','+faststart',partial])
      if not partial.stat().st_size: raise RuntimeError('Empty output')
      partial.rename(dest); completed+=1
    except Exception as e:
     partial.unlink(missing_ok=True); failures.append(f'{p.name}: {e}'); self.q.put(('log',failures[-1]))
    self.q.put(('progress',100*(i+1)/len(src)))
   self.q.put(('done',f'Completed {completed}/{len(src)}. Failed/skipped: {len(failures)}. See log.'))
  except Exception as e: self.q.put(('done',str(e)))
if __name__=='__main__': App().root.mainloop()