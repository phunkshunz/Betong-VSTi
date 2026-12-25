#!/usr/bin/env python3
import os,sys,pathlib as P,shutil,subprocess,plistlib,zipfile,tempfile,stat
OS=sys.argv[1]; V='1.13.2'; output=P.Path('dist');output.mkdir(exist_ok=True)
formats={'OSX':('VST3','AU','CLAP'),'WIN':('VST3','CLAP'),'LINUX':('VST3','CLAP')}[OS]
for slug,target,name in [('BETONG_XL','BetongXL','BETONG XL')]:
 for fmt in formats:
  ext={'VST3':'vst3','AU':'component','CLAP':'clap'}[fmt]
  artifact=P.Path('build')/(target+'_artefacts')/'Release'/fmt/(name+'.'+ext)
  assert artifact.exists(),artifact
  label=f'{slug}_{OS}_{fmt}_{V}'
  folder=output/'work'/label;folder.mkdir(parents=True,exist_ok=False)
  dest=folder/artifact.name
  if artifact.is_dir():shutil.copytree(artifact,dest,symlinks=True)
  else:shutil.copy2(artifact,dest)
  if OS=='OSX':
   info=plistlib.loads((dest/'Contents/Info.plist').read_bytes()); binary=dest/'Contents/MacOS'/info['CFBundleExecutable']
   assert binary.exists();subprocess.run(['lipo',str(binary),'-verify_arch','x86_64','arm64'],check=True)
   subprocess.run(['codesign','--force','--deep','--sign','-',str(dest)],check=True);subprocess.run(['codesign','--verify','--deep','--strict',str(dest)],check=True)
   kind={'VST3':'VST3','AU':'Components','CLAP':'CLAP'}[fmt]; installer=folder/'installera.command'
   installer.write_text(f'''#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
bundle='{dest.name}'
/usr/bin/codesign --verify --deep --strict "$bundle"
/usr/bin/lipo "$bundle/Contents/MacOS/{info['CFBundleExecutable']}" -verify_arch x86_64 arm64
root="$HOME/Library/Audio/Plug-Ins/{kind}"
backup="$HOME/Library/Application Support/Phunkshunz/{slug}/Backups/$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$root"
stage="$root/.{slug}-stage-$$"
/usr/bin/ditto "$bundle" "$stage"
if [ -e "$root/$bundle" ]; then mkdir -p "$backup"; /bin/mv "$root/$bundle" "$backup/$bundle"; fi
if ! /bin/mv "$stage" "$root/$bundle"; then if [ -e "$backup/$bundle" ]; then /bin/mv "$backup/$bundle" "$root/$bundle"; fi; exit 1; fi
printf 'Installed {name}. Restart and rescan your DAW.\\n'
''');installer.chmod(0o755)
   with tempfile.TemporaryDirectory() as h:
    subprocess.run(['bash',str(installer.resolve())],env={**os.environ,'HOME':h},check=True)
    subprocess.run(['bash',str(installer.resolve())],env={**os.environ,'HOME':h},check=True)
    assert (P.Path(h)/'Library/Audio/Plug-Ins'/kind/dest.name).exists()
   message='Double-click installera.command and follow macOS verification prompts. Ad-hoc signed, not notarized. Restart and rescan the DAW.'
  elif OS=='WIN':
   binary=dest if fmt=='CLAP' else dest/'Contents/x86_64-win'/dest.name
   data=binary.read_bytes();off=int.from_bytes(data[60:64],'little');assert data[off:off+4]==b'PE\x00\x00' and data[off+4:off+6]==b'd\x86'
   installer=folder/'installera.bat'
   # Use the Windows-native file API for a repeatable, reversible, same-volume rename.
   # No execution-policy override is used. Inline commands work with Windows PowerShell.
   primary=(f'Contents\\x86_64-win\\{dest.name}' if artifact.is_dir() else '')
   ps=f"""$ErrorActionPreference='Stop';
$src=Join-Path $env:BETONG_INSTALL_SOURCE '{dest.name}';
$common=$env:CommonProgramFiles;$local=$env:LOCALAPPDATA;
if($env:GITHUB_ACTIONS -eq 'true' -and $env:BETONG_SMOKE_PLUGIN_ROOT -and $env:BETONG_SMOKE_BACKUP_ROOT){{$common=$env:BETONG_SMOKE_PLUGIN_ROOT;$local=$env:BETONG_SMOKE_BACKUP_ROOT}};
$root=Join-Path $common '{fmt}';
$dest=Join-Path $root '{dest.name}';
$nonce=[guid]::NewGuid().ToString('N');
$stage=Join-Path $root ('.{slug}-stage-'+$nonce);
$old=Join-Path $root ('.{slug}-old-'+$nonce);
$back=Join-Path $local ('Phunkshunz\\{slug}\\Backups\\{fmt}\\'+$nonce);
$backPlugin=Join-Path $back '{dest.name}';
$renamed=$false;$activated=$false;$installed=$false;
function Retry([scriptblock]$Action,[string]$Label){{for($n=1;$n -le 6;$n++){{try{{& $Action;return}}catch{{if($n -eq 6){{throw}};Write-Warning ($Label+' retry '+$n+': '+$_.Exception.Message);Start-Sleep -Milliseconds (250*$n)}}}}}};
function HashFile([string]$P){{$stream=[IO.File]::OpenRead($P);$sha=[Security.Cryptography.SHA256]::Create();try{{[Convert]::ToBase64String($sha.ComputeHash($stream))}}finally{{$stream.Dispose();$sha.Dispose()}}}};
function Verify([string]$A,[string]$B){{if('{primary}' -ne ''){{$A=Join-Path $A '{primary}';$B=Join-Path $B '{primary}'}};if((HashFile $A) -ne (HashFile $B)){{throw 'Copied plugin hash does not match'}}}};
try{{New-Item -ItemType Directory -Force -Path $root | Out-Null;
Write-Host ('Install folder: '+$root);Write-Host 'Staging and verifying plugin';Retry {{if(Test-Path -LiteralPath $stage){{Remove-Item -LiteralPath $stage -Recurse -Force}};Copy-Item -LiteralPath $src -Destination $stage -Recurse -Force}} 'Stage copy';Verify $src $stage;
if(Test-Path -LiteralPath $dest){{Write-Host 'Backing up previous plugin';New-Item -ItemType Directory -Force -Path $back | Out-Null;Retry {{if(Test-Path -LiteralPath $backPlugin){{Remove-Item -LiteralPath $backPlugin -Recurse -Force}};Copy-Item -LiteralPath $dest -Destination $backPlugin -Recurse -Force}} 'Backup copy';Verify $dest $backPlugin;Retry {{Rename-Item -LiteralPath $dest -NewName (Split-Path -Leaf $old)}} 'Rename previous';$renamed=$true}};
Write-Host 'Activating staged plugin';Retry {{Rename-Item -LiteralPath $stage -NewName '{dest.name}'}} 'Activate';$activated=$true;Verify $src $dest;$installed=$true;
if($renamed){{try{{Retry {{Remove-Item -LiteralPath $old -Recurse -Force}} 'Clear previous staged copy'}}catch{{Write-Warning ('Previous copy retained outside plugin extension: '+$old)}}}};
Write-Host 'Installed {name}. Restart and rescan your DAW.';exit 0;
}}catch{{[Console]::Error.WriteLine($_.Exception.Message);if($activated -and -not $installed -and (Test-Path -LiteralPath $dest)){{try{{Retry {{Rename-Item -LiteralPath $dest -NewName ('.{slug}-failed-'+$nonce)}} 'Quarantine failed install'}}catch{{[Console]::Error.WriteLine('Could not rename unverified installation: '+$_.Exception.Message)}}}};if($renamed -and -not $installed -and (Test-Path -LiteralPath $old) -and -not (Test-Path -LiteralPath $dest)){{try{{Retry {{Rename-Item -LiteralPath $old -NewName '{dest.name}'}} 'Restore previous'}}catch{{[Console]::Error.WriteLine('Rollback failed; verified backup at '+$back)}}}};if(Test-Path -LiteralPath $stage){{Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue}};[Console]::Error.WriteLine('Installation failed. Close the DAW and run this installer as Administrator if needed.');exit 1}}"""
   installer.write_text('@echo off\nsetlocal\nset "BETONG_INSTALL_SOURCE=%~dp0"\npowershell.exe -NoLogo -NoProfile -NonInteractive -Command "'+''.join(ps.splitlines())+'"\nexit /b %ERRORLEVEL%\n',newline='\r\n')
   message='Close the DAW, run installera.bat as Administrator if the standard common plug-in folder requires permission, then rescan. Unsigned test binary.'
  else:
   binary=dest if fmt=='CLAP' else dest/'Contents/x86_64-linux'/(name+'.so');data=binary.read_bytes();assert data[:5]==b'\x7fELF\x02' and data[18:20]==b'>\0'
   kind='.vst3' if fmt=='VST3' else '.clap';installer=folder/'installera.sh';installer.write_text(f'''#!/bin/sh
set -eu
cd "$(dirname "$0")"
root="$HOME/{kind}"
plugin='{dest.name}'
backup="$HOME/.local/share/Phunkshunz/{slug}/Backups/$(date +%Y%m%d-%H%M%S)-$$"
mkdir -p "$root"
stage="$root/.{slug}-stage-$$"
cp -a "$plugin" "$stage"
if [ -e "$root/$plugin" ]; then mkdir -p "$backup"; mv "$root/$plugin" "$backup/$plugin"; fi
if ! mv "$stage" "$root/$plugin"; then if [ -e "$backup/$plugin" ]; then mv "$backup/$plugin" "$root/$plugin"; fi; exit 1; fi
printf 'Installed {name}. Restart and rescan your DAW.\\n'
''');installer.chmod(0o755)
   with tempfile.TemporaryDirectory() as h:
    subprocess.run(['sh',str(installer.resolve())],env={**os.environ,'HOME':h},check=True);subprocess.run(['sh',str(installer.resolve())],env={**os.environ,'HOME':h},check=True);assert(P.Path(h)/kind/dest.name).exists()
   message='Run installera.sh using your shell, then restart and rescan the DAW. x86-64 Linux.'
  lic='FREE. No key required.' if slug=='BETONG' else 'BETONG XL accepts existing BETONG XL or MASKINHALLEN bundle keys. Existing customer keys remain valid; other machine-specific keys are not accepted. No keys are included. Enable Direct 1–16 stereo buses in your host as needed; direct outputs omit the master/global sends.'
  (folder/'INSTALL.txt').write_text(f'{name} {V} / {OS} / {fmt}\n{message}\n{lic}\nTest candidate; DAW-specific physical listening remains pending.\n')
  archive=output/f'{slug}_{V}_{OS}_{fmt}.zip'
  if OS=='OSX':subprocess.run(['ditto','-c','-k','--keepParent',str(folder),str(archive)],check=True)
  else:
   with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
    for path in folder.rglob('*'):
     if path.is_file():z.write(path,path.relative_to(folder.parent))
  with zipfile.ZipFile(archive) as z:
   assert z.testzip() is None
   assert {n.split('/')[0] for n in z.namelist() if not n.startswith('__MACOSX/')}=={label}
   assert not any(n.lower().endswith('.zip') for n in z.namelist())
  assert archive.stat().st_size<95_000_000,(archive,archive.stat().st_size)
  print('Verified',archive,archive.stat().st_size)
