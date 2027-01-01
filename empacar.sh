#!/usr/bin/env bash
# Prepara las piezas del sistema de Windows (Winlator, de código abierto) para la carpeta de Nexus.
# Uso: empacar.sh <clon de winlator-app> <salida>
set -euo pipefail
A=$(realpath "$1")/app/src/main/assets; S=$2; mkdir -p "$S"; S=$(realpath "$S")
python3 - "$A" "$S" <<'P'
# La ruta nueva mide lo mismo que la original, así que se cambia dentro de los programas sin recompilarlos.
import hashlib, io, json, os, subprocess, sys, tarfile
A, S = sys.argv[1:]
V, N = b"/data/data/com.winlator/files/rootfs", b"/data/data/co.mivibra.turbox7/rootfs"
assert len(V) == len(N)
r = {}
for d, _, l in os.walk(A):
    for f in sorted(l):
        if not f.endswith((".tzst", ".sf2")): continue
        o = os.path.join(d, f); rel = os.path.relpath(o, A); s = os.path.join(S, rel); os.makedirs(os.path.dirname(s), exist_ok=True)
        dat = open(o, "rb").read(); n = 0; suma = 0
        if f.endswith(".tzst"):
            t = subprocess.run(["zstd", "-dcq", o], check=True, capture_output=True).stdout
            sal = io.BytesIO(); e = tarfile.open(fileobj=io.BytesIO(t)); w = tarfile.open(fileobj=sal, mode="w", format=e.format if hasattr(e, "format") else tarfile.GNU_FORMAT)
            for m in e:
                b = None
                if m.isfile():
                    b = e.extractfile(m).read(); n += b.count(V); b = b.replace(V, N); suma += len(b)
                if m.linkname and V.decode() in m.linkname: m.linkname = m.linkname.replace(V.decode(), N.decode()); n += 1
                w.addfile(m, io.BytesIO(b) if b is not None else None)
            w.close()
            if n: dat = subprocess.run(["zstd", "-19", "-T0", "-cq"], input=sal.getvalue(), check=True, capture_output=True).stdout
        open(s, "wb").write(dat); r[rel] = {"sha256": hashlib.sha256(dat).hexdigest(), "tam": len(dat), "abierto": suma}
        print(rel, len(dat), "rutas", n)
json.dump(r, open(S + "/windows.json", "w"), indent=1)
P
