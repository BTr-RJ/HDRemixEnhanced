import ctypes as c, os, json, sys, collections, shutil, struct, time, gzip
from pathlib import Path
D=Path.cwd()/'desenvolvimento/out-v063'
R=D.parents[1]
if not __debug__: raise SystemExit('Use Python without -O')
assert R==Path('C:/Users/Marcio/Downloads/SSF2THDREVIVAL-MIX') and R==Path.cwd().resolve()
R=Path('C:/')
k=c.WinDLL('kernel32',use_last_error=True)
op=k.CreateFileW
op.argtypes=[c.c_wchar_p,c.c_uint,c.c_uint,c.c_void_p,c.c_uint,c.c_uint,c.c_void_p]
op.restype=c.c_void_p
info=k.GetFileInformationByHandleEx
info.argtypes=[c.c_void_p,c.c_int,c.c_void_p,c.c_uint]
k.CloseHandle.argtypes=[c.c_void_p]
alloc=k.GetCompressedFileSizeW
alloc.argtypes=[c.c_wchar_p,c.POINTER(c.c_uint)]
alloc.restype=c.c_uint
def physical(p):
 h=c.c_uint()
 c.set_last_error(0)
 l=alloc('\\\\?\\'+str(p),c.byref(h))
 if l==4294967295 and c.get_last_error(): raise c.WinError(c.get_last_error())
 return h.value*4294967296+l
def scan(name):
 start=shutil.disk_usage(R).free
 st=time.time()
 stack=[str(p.relative_to(R).as_posix())+'/' for p in dirs if p.is_dir() and not p.is_junction() and not p.is_symlink()]
 buf=c.create_string_buffer(65536)
 seen=set()
 stats=collections.Counter()
 folders=collections.Counter()
 repos=[];links=[];errors=[]
 listing=[]
 while stack:
  pre=stack.pop()
  h=op('\\\\?\\'+str(R/pre),1,7,None,3,0x02200000,None)
  if h==c.c_void_p(-1).value:
   errors.append((pre,c.get_last_error()));continue
  try:
   while info(h,10,buf,len(buf)):
    i=0
    while True:
     step,mt,size,al,att,nlen,ino=struct.unpack_from('<I20xQ8xQQII32xQ',buf,i)
     n=c.wstring_at(c.addressof(buf)+i+104,nlen//2)
     if n not in ('.','..'):
      path=pre+n
      if att&1024:
       links.append(path)
      elif att&16:
       if n=='.git': repos.append(pre.rstrip('/'))
       stack.append(path+'/')
      else:
       if n=='.git':repos.append(pre.rstrip('/'))
       if n=='HEAD' and (R/pre/'objects').is_dir() and (R/pre/'refs').is_dir() and not pre.endswith('.git/'):repos.append(pre.rstrip('/'))
       if att&(2048|512) or (size>=4096 and al==0):
        try:al=physical(R/path)
        except OSError as e:errors.append((path,e.winerror))
       stats['logico']+=size;stats['arquivos']+=1
       if ino not in seen:
        seen.add(ino);stats['alocado']+=al
        for level in range(min(7,path.count("/")+1)):folders["/".join(path.split("/")[:level+1])]+=al
       else:stats['links']+=1
       listing.append([path,size,al,ino,att,mt])
     if not step:break
     i+=step
    c.set_last_error(0)
   if c.get_last_error()!=18: errors.append((pre,c.get_last_error()))
  finally:k.CloseHandle(h)
 result=dict(stats,livre_inicio=start,livre_fim=shutil.disk_usage(R).free,segundos=round(time.time()-st,1),repos=len(repos),erros=len(errors),juncoes=len(links),pastas={n:v for n,v in folders.items() if v>=500000000})
 (D/(name+'.json')).write_text(json.dumps(result,indent=1))
 print(stats,len(repos),len(errors),len(links),result['segundos'],flush=True)
 with gzip.open(D/(name+'.tsv.gz'),'wt',encoding='utf8',compresslevel=1) as f:
  for a in listing:f.write('\t'.join(map(str,a))+'\n')
def files(name='antes'):
 with gzip.open(D/(name+'.tsv.gz'),'rt',encoding='utf8') as f:
  for line in f:
   n,*nums=line.rstrip('\n').split('\t')
   yield (n,*map(int,nums))

import hashlib,re
H='Users/Marcio/'
root=H+'Downloads/SSF2THDREVIVAL-MIX/'
L=H+'AppData/Local/'
temp=L+'Temp/'
own=L+'BTr-RJ/HDRemixEnhanced/'
lab=L+'BTr-RJ/lab061/'
build=H+'ssf2t-build/'
old=[build+'Bootstrap Enhanced validation/',temp+'hdremix-live-beta1-20261217/windows/',lab+'w53/BTr-RJ/HDRemixEnhanced/']
def group(n):
 if n.startswith(root):return 'principal'
 if n.startswith(build):return 'ssf2t-build'
 if n.startswith((L+'BTr-RJ/',L+'HDRemixEnhanced-release/')):return 'local'
 if n.startswith(temp) and re.match(r'(hdremix|ssf2t)[-_]',n[len(temp):],re.I):return 'temp'
 if n.startswith(H+'Downloads/HDRemixEnhanced-'):return 'launcher'
 if n.startswith(H+'.hdremixenhanced/'):return 'perfil'
def totals(stage):
 u=set();tab=collections.defaultdict(collections.Counter)
 for n,s,al,i,att,mt in files(stage):
  q=group(n)
  if not q:continue
  tab[q]['files']+=1;tab[q]['logical']+=s
  if i not in u:tab[q]['physical']+=al;u.add(i)
  else:tab[q]['links']+=1
 print(tab,sum(x['physical'] for x in tab.values()),flush=True)
 (D/(stage+'-totais.json')).write_text(json.dumps(tab,indent=1))
def digest(p):
 with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def valid(n,r):
 p=R/n
 assert p.is_absolute() and p.resolve(strict=True)==p and '..' not in p.parts and p.is_file()
 st=p.lstat()
 assert (st.st_size,st.st_ino,st.st_mtime_ns//100+116444736000000000)==(r[0],r[2],r[4]) and not st.st_file_attributes&1024
 return p

dirs=[R/q for q in [root,build,L+'BTr-RJ',L+'HDRemixEnhanced-release',H+'.hdremixenhanced']]+[p for p in (R/temp).iterdir() if group(p.relative_to(R).as_posix())]+list((R/H/'Downloads').glob('HDRemixEnhanced-*'))

# Immutable LLVM distribution binaries only. Replacing a tool must use a new file.
llvm='llvm-f229769f11d6/clang+llvm-20.1.8-x86_64-pc-windows-msvc/'
canonical=root+'linux-x86_64/out/l4-validacao/toolchain/'+llvm
protected=('.git','ggpo','custom_music','settings','/user/','/game/','vulkan','certificate','keystore','/runtime/','ps4','ps5')
disposable=tuple(build+'bootstrap-'+x+'/' for x in ('beta','delivery','final','repair-20261207','round-2','round-3'))+(
 temp+'hdremix-live-beta1-20261217/kit-rtc-validation/',
 temp+'hdremix-live-beta1-20261217/kit/',
 root+'desenvolvimento/out-v051/pacote-windows-r6/dependencies/')
def plan(stage):
 table={n:r for n,*r in files(stage) if r[0]>=65536 and group(n)}
 bysize=collections.defaultdict(list)
 for n,r in table.items():
  if n.startswith((own+'build-cache/',root+'beta-validation/live/windows/',root+'phase0-v0.4.0/tools/')):
   bysize[(r[0],Path(n).name.lower())].append(n)
 for n,r in table.items():
  if any(x in n.lower() for x in protected):continue
  if not n.lower().endswith(('.exe','.dll','.lib','.pyd','.obj','.a','.so')):continue
  candidates=[]
  for prefix in (build+'llvm/',own+'build-cache/tools/'+llvm,canonical):
   if n.startswith(prefix):
    q=canonical+n[len(prefix):]
    if q!=n:candidates.append(q)
    if n.endswith(('/clang++.exe','/clang-cpp.exe','/clang-cl.exe')):candidates.append(canonical+'bin/clang.exe')
  action='link'
  if n.startswith(disposable):
   action='remove'
   candidates=bysize[(r[0],Path(n).name.lower())]
   if 'EpicOnlineServicesInstaller-' in n:candidates=[own+'build-cache/EpicOnlineServicesInstaller.exe']
  for q in candidates[::-1]:
   if q not in table or q==n:continue
   t=table[q]
   if r[2]==t[2] or r[0]!=t[0] or action=='link' and r[4]!=t[4]:continue
   p=valid(n,r)
   if p.stat().st_nlink!=1:continue
   h=digest(valid(q,t))
   if h==digest(p):
    yield action,n,q,h,r,t
    break
def main():
 import argparse
 parser=argparse.ArgumentParser()
 parser.add_argument('stage',type=str)
 parser.add_argument('--apply',action='store_true')
 parser.add_argument('--inventory-only',action='store_true')
 args=parser.parse_args()
 name=args.stage
 if not re.fullmatch('[a-z0-9_-]+',name) or (D/(name+'.json')).exists():raise SystemExit('Choose a new inventory name')
 scan(name)
 totals(name)
 if json.loads((D/(name+'.json')).read_bytes())['erros']: raise SystemExit('Incomplete inventory')
 if args.inventory_only:return
 jobs=list(plan(name))
 (D/(name+'-plan.json')).write_text(json.dumps(jobs))
 print('Estimated bytes',sum(r[1] for _,_,_,_,r,_ in jobs),len(jobs),flush=True)
 if not args.apply:return
 with (D/(name+'-done.jsonl')).open('x') as log:
  for job in jobs:
   action,n,q,h,r,t=job
   p=valid(n,r)
   target=valid(q,t)
   if p.stat().st_nlink!=1 or digest(p)!=h or digest(target)!=h:raise RuntimeError(n)
   if action=='link':
    tmp=p.with_name(p.name+'.hdre-link')
    os.link(target,tmp)
    try:os.replace(tmp,p)
    finally:tmp.unlink(missing_ok=True)
   else:p.unlink()
   print(json.dumps(job),file=log,flush=True)
if __name__=='__main__':main()
