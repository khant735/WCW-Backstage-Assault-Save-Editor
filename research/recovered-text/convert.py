import csv,pathlib,tempfile,subprocess,json,concurrent.futures,hashlib
J='/tmp/jpsx/jpsxdec-readme/jpsxdec/_ant/release/jpsxdec.jar'; root=pathlib.Path('/mnt/data/WCW_FMV_Lossless')
rows=list(csv.DictReader(open('/mnt/data/WCW15B45/inventory.csv')))
def hashes(p):
 return [subprocess.check_output(['ffmpeg','-v','error','-i',str(p),'-map',m,*opts,'-f','hash','-hash','sha256','-'],text=True).strip() for m,opts in [('0:v:0',['-pix_fmt','rgb24']),('0:a:0',['-c:a','pcm_s16le'])]]
def run(r):
 try:
  with tempfile.TemporaryDirectory() as t:
   p=pathlib.Path('/tmp/jraw')/r['path']; assert hashlib.sha256(p.read_bytes()).hexdigest()==r['sha256']; dest=root/pathlib.Path(r['path']).with_suffix('.mkv');dest.parent.mkdir(exist_ok=True)
   a=subprocess.run(['java','-Xmx256m','-jar',J,'-f',str(p),'-all','video','-vf','avi:rgb'],cwd=t,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True,check=True)
   avis=list(pathlib.Path(t).rglob('*.avi'));assert len(avis)==1
   temp=dest.with_suffix('.partial.mkv');subprocess.run(['ffmpeg','-v','error','-y','-i',str(avis[0]),'-c:v','libx264rgb','-threads','2','-preset','veryslow','-crf','0','-c:a','flac','-compression_level','12',str(temp)],check=True)
   h=hashes(avis[0]);assert h==hashes(temp);temp.replace(dest)
   return dict(path=r['path'],status='PASS',bytes=dest.stat().st_size,video_hash=h[0],audio_hash=h[1],decoder_warnings=sum('WARNING' in l or 'SEVERE' in l for l in a.stdout.splitlines()))
 except Exception as e:return dict(path=r['path'],status=repr(e))
if __name__=='__main__':
 import sys
 limit=int(sys.argv[1]) if len(sys.argv)>1 else len(rows)
 with concurrent.futures.ThreadPoolExecutor(max_workers=3) as ex, (root/'validation.jsonl').open('a') as f:
  for r in ex.map(run,[r for r in rows if not (root/pathlib.Path(r['path']).with_suffix('.mkv')).exists()][:limit]):print(json.dumps(r),file=f,flush=True)