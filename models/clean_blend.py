"""Entfernt persönliche Ordnerpfade aus den .blend-Dateien (Blender speichert den zuletzt benutzten Ordner mit).
Aufruf: python3 models/clean_blend.py   Braucht das Programm zstd. Die Dateilänge bleibt gleich, nur der Pfad wird genullt."""
import glob, os, re, subprocess
for f in sorted(glob.glob(os.path.join(os.path.dirname(os.path.abspath(__file__)), '*.blend'))):
    raw = open(f, 'rb').read(); packed = raw[:4] == b'\x28\xb5\x2f\xfd'
    d = subprocess.run(['zstd', '-dcq'], input=raw, stdout=subprocess.PIPE, check=True).stdout if packed else raw
    if not d.startswith(b'BLENDER'): raise SystemExit(f'{f}: keine Blender-Datei')
    new, n = re.subn(rb'/(?:home|Users)/.*?(?=\0{8})', lambda m: b'\0' * len(m[0]), d, flags=re.S)
    if n:
        out = subprocess.run(['zstd', '-cq', '-10'], input=new, stdout=subprocess.PIPE, check=True).stdout if packed else new
        open(f, 'wb').write(out)
    print(f'{os.path.basename(f)}: {n} Pfad(e) entfernt')
