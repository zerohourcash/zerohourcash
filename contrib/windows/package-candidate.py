#!/usr/bin/env python3
"""Package existing MinGW build outputs; reject unresolved non-system DLLs."""
import argparse
import hashlib
import json
import pathlib
import re
import shutil
import subprocess
import zipfile

parser = argparse.ArgumentParser()
parser.add_argument('--root', type=pathlib.Path, required=True)
parser.add_argument('--output', type=pathlib.Path, required=True)
a = parser.parse_args()
root = a.root.resolve()
out = a.output.resolve()
out.mkdir(parents=True, exist_ok=True)
stage = out / 'zhcash-windows-x64-candidate-2026-10-11'
if stage.exists():
    raise SystemExit('Refusing to overwrite an existing staging directory')
stage.mkdir()
system = set('advapi32 bcrypt comctl32 comdlg32 crypt32 dnsapi dwmapi gdi32 imm32 iphlpapi kernel32 mpr mswsock msvcrt ncrypt netapi32 ntdll ole32 oleaut32 powrprof psapi rpcrt4 secur32 setupapi shell32 shlwapi user32 userenv usp10 uxtheme version winhttp wininet winmm winspool ws2_32 wtsapi32'.split())
compiler = 'x86_64-w64-mingw32-g++-posix'
imports = {}
pending = []
for rel in ['src/qt/zerohour-qt.exe', 'src/zerohourd.exe', 'src/zerohour-cli.exe', 'src/zerohour-tx.exe', 'src/zerohour-wallet.exe']:
    source = root / rel
    if not source.is_file():
        raise SystemExit('Required executable missing: ' + str(source))
    destination = stage / source.name
    shutil.copy2(source, destination)
    pending.append(destination)
while pending:
    binary = pending.pop()
    headers = subprocess.check_output(['x86_64-w64-mingw32-objdump', '-p', str(binary)], text=True)
    if 'pei-x86-64' not in headers:
        raise SystemExit('Not a Windows x64 PE: ' + str(binary))
    dlls = re.findall(r'DLL Name:\s*(\S+)', headers)
    imports[binary.name] = dlls
    for dll in dlls:
        low = dll.lower()
        if pathlib.Path(low).stem in system or low.startswith(('api-ms-win-', 'ext-ms-win-')):
            continue
        if any(p.name.lower() == low for p in stage.iterdir()):
            continue
        found = subprocess.check_output([compiler, '-print-file-name=' + dll], text=True).strip()
        source = pathlib.Path(found)
        if not source.is_file():
            matches = list((root / 'depends/x86_64-w64-mingw32').rglob(dll))
            if len(matches) != 1:
                raise SystemExit('Unresolved runtime dependency: ' + dll)
            source = matches[0]
        destination = stage / dll
        shutil.copy2(source, destination)
        pending.append(destination)
# Keep matching debug symbols outside the user-facing archive.
symbols = out / 'debug-symbols'
symbols.mkdir(exist_ok=True)
for binary in stage.glob('*.exe'):
    symbol = symbols / (binary.name + '.debug')
    subprocess.run(['x86_64-w64-mingw32-objcopy', '--only-keep-debug', str(binary), str(symbol)], check=True)
    subprocess.run(['x86_64-w64-mingw32-strip', '--strip-unneeded', str(binary)], check=True)
    subprocess.run(['x86_64-w64-mingw32-objcopy', '--add-gnu-debuglink=' + str(symbol), str(binary)], check=True)
(symbols / 'SHA256SUMS').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest() + '  ' + p.name + '\n' for p in sorted(symbols.glob('*.debug'))))
(stage / 'PE-IMPORTS.json').write_text(json.dumps(imports, indent=2) + '\n')
if (root / 'COPYING').exists():
    shutil.copy2(root / 'COPYING', stage / 'COPYING')
notes = root / 'doc/releases/windows-candidate-2026-10-11.md'
if notes.exists():
    shutil.copy2(notes, stage / 'RELEASE-NOTES.md')
ru_notes = root / 'doc/releases/windows-candidate-2026-10-11.ru.txt'
if ru_notes.exists():
    shutil.copy2(ru_notes, stage / 'README.ru.txt')
(stage / 'SHA256SUMS').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest() + '  ' + p.name + '\n' for p in sorted(stage.iterdir()) if p.is_file()))
archive = out / (stage.name + '.zip')
with zipfile.ZipFile(archive, 'w', zipfile.ZIP_DEFLATED) as z:
    for p in sorted(stage.iterdir()):
        z.write(p, stage.name + '/' + p.name)
print(archive)
print(hashlib.sha256(archive.read_bytes()).hexdigest())
