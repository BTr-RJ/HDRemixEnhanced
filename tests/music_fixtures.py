import subprocess,zipfile,sys
from pathlib import Path
d=Path(sys.argv[1])
d.mkdir(exist_ok=False)
for pack,freq in [('a',440),('b',880)]:
    with zipfile.ZipFile(d/(pack+'.zip'),'w') as z:
        manifest=f'schema_version=1\nid="{pack}"\nname="Tone {freq}"\n'
        for i,ext in enumerate(['wav','ogg','mp3'] if pack=='a' else ['ogg']):
            name='tone.'+ext
            data=subprocess.check_output([sys.argv[2],'-loglevel','error','-f','lavfi','-i',f'sine=frequency={freq}:duration=1','-f',ext,'-'])
            z.writestr(name,data)
            manifest+=f'[tracks.bgm_{33+i}]\nfile="{name}"\nvolume=0.5\nloop_start_ms=200\nloop_end_ms=700\n'
        z.writestr('soundtrack.toml',manifest)
for kind,name,data in [('escape','../test.wav',b'x'),('bad','tone.ogg',b'x'),('exe','run.exe',b'x'),('bomb','tone.ogg',bytes(1000000))]:
    with zipfile.ZipFile(d/(kind+'.zip'),'w',zipfile.ZIP_DEFLATED) as z:
        z.writestr('soundtrack.toml',manifest if kind!='bad' else '[')
        z.writestr(name,data)
(d/'broken.ogg').write_bytes(b'bad')
(d/'broken.zip').write_bytes(b'bad')
