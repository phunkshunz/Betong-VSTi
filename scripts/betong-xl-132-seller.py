import pathlib as P,zipfile,hashlib,shutil
V='1.13.2'; root=P.Path('verified');out=P.Path('seller');out.mkdir(exist_ok=True)
formats=['OSX_VST3','OSX_AU','OSX_CLAP','WIN_VST3','WIN_CLAP','LINUX_VST3','LINUX_CLAP']
for slug in ('BETONG_XL',):
 expected=[f'{slug}_{V}_{fmt}.zip' for fmt in formats]
 shots=sorted(P.Path('native-preview').glob(('BETONG_FREE' if slug=='BETONG' else 'BETONG_XL')+'-*.png'));assert shots
 actual='BETONG' if slug=='BETONG' else 'BETONG XL'
 desc=('BETONG is a free 16-pad, eight-track techno sampler with independent polyrhythm, four scenes, groove, loop slicing, library-driven kit randomization and performance FX. The Real Grooves factory bank replaces the old stock catalogue with 108 original calibrated 24-bit one-shots, 8 kits, 29 sparse minimal and hypnotic patterns, dub and industrial rhythms, and controlled effect recipes.' if slug=='BETONG' else 'BETONG XL expands the sequencer to 16 tracks, 32 pads, 128 step pages and eight scenes. Four sample layers, velocity ranges, round robin and a mixer with 16 assignable stereo direct outputs provide extended production workflows. Real Grooves adds 140 original PCM24 factory sounds, 28 kits, 41 patterns and 12 effect recipes, an actual hybrid drum engine (kick, metal and skin), per-pad source/blend/body/strike/colour/decay, per-step decay/tone/groove locks, per-track timing profiles and separate sound/pattern generation guards. Existing BETONG XL or MASKINHALLEN bundle licence required. Existing XL keys remain valid.')+'\nPortable preset banks, bilingual scalable B layout. Original audio library, with legacy embedded sample IDs retained for existing sessions. Test candidate; physical DAW listening not yet certified.\n'
 archive=out/f'{slug}_{V}_ALL_FORMATS.zip'
 with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  for n in expected:
   src=root/n;assert src.is_file() and src.stat().st_size<95_000_000
   with zipfile.ZipFile(src) as inner:assert inner.testzip() is None
   z.write(src,n)
  z.writestr('README.txt',f'{actual} {V}: SELLER PACKAGE\nUpload the individual format ZIPs to Payhip. Customers extract their chosen ZIP once. PAYHIP and WEBB contain actual native editor images and English product descriptions. No licence keys included.\n')
  for kind in ('PAYHIP','WEBB'):
   z.writestr(f'{kind}/DESCRIPTION_EN.txt',desc)
   for shot in shots:z.write(shot,f'{kind}/{shot.name}')
 with zipfile.ZipFile(archive) as z:
  assert z.testzip() is None and {n for n in z.namelist() if n.endswith('.zip')}==set(expected)
  for n in expected:assert hashlib.sha256(z.read(n)).digest()==hashlib.sha256((root/n).read_bytes()).digest()
 print(archive,archive.stat().st_size,hashlib.sha256(archive.read_bytes()).hexdigest())
