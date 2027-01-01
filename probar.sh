#!/usr/bin/env bash
# Corre Wine con el puente en un Linux ARM, sin ejecutar nunca un archivo de rootfs directamente.
set -uo pipefail
R=/data/data/co.mivibra.turbox7/rootfs; sudo mkdir -p $R; sudo chown -R "$USER" /data
for f in rootfs rootfs_patches box64/box64-0.4.4; do zstd -dcq paquete/$f.tzst | tar x -C $R; done
ls $R $R/usr/local/bin $R/usr/bin | head -60; file -L $R/lib/ld-linux-aarch64.so.1 $R/usr/local/bin/box64
mkdir -p $R/home/xuser-1 $R/tmp/.X11-unix $R/tmp/shm; zstd -dcq paquete/container_pattern.tzst | tar x -C $R/home/xuser-1; ln -sfn xuser-1 $R/home/xuser
python3 - $R <<'P'
import json,sys,shutil,os
R=sys.argv[1]; c=json.load(open('winlator/app/src/main/assets/common_dlls.json'))
for s,d in(('x86_64-windows','system32'),('i386-windows','syswow64')):
    for n in c[d]: shutil.copy(f'{R}/opt/wine/lib/wine/{s}/{n}',f'{R}/home/xuser-1/.wine/drive_c/windows/{d}/{n}')
P
mkdir -p /tmp/nativas; cp -L $R/lib/ld-linux-aarch64.so.1 /tmp/nativas/libcargador.so; chmod +x /tmp/nativas/libcargador.so
gcc -shared -fPIC -O2 -o /tmp/nativas/libpuente.so windows/puente.c -ldl; objdump -T /tmp/nativas/libpuente.so | grep -oE 'GLIBC_[0-9.]+' | sort -u
/tmp/nativas/libcargador.so --version | head -1
sudo apt-get install -y -qq xvfb strace x11-apps imagemagick > /dev/null
Xvfb :77 -screen 0 1280x720x24 & sleep 3; ln -sfn /tmp/.X11-unix/X77 $R/tmp/.X11-unix/X0
E=(NEXUS_CARGADOR=/tmp/nativas/libcargador.so NEXUS_PUENTE=/tmp/nativas/libpuente.so NEXUS_RAIZ=$R HOME=$R/home/xuser USER=xuser TMPDIR=$R/tmp DISPLAY=:0 LD_LIBRARY_PATH=$R/usr/lib
  BOX64_LD_LIBRARY_PATH=$R/lib/x86_64-linux-gnu WINEPREFIX=$R/home/xuser/.wine BOX64_NOBANNER=0 BOX64_LOG=1 WINEDEBUG=err+all WINEESYNC=1 BOX64_DYNAREC_NOHOSTEXT=lrcpc2 PATH=$R/opt/wine/bin:$R/usr/local/bin:$R/usr/bin)
mkdir -p salida
fin(){ pkill -9 -f libcargador; pkill -9 -f 'rootfs/|\.exe'; sleep 1; }
corre(){ local s=$1 t=$2; shift 2; env -i "${E[@]}" /usr/bin/timeout -k 5 $t /tmp/nativas/libcargador.so --preload /tmp/nativas/libpuente.so $R/usr/local/bin/box64 "$@" > salida/$s.txt 2>&1 < /dev/null; echo "== $s salida $?"; grep -v "Using \|Counted\|argv" salida/$s.txt | tail -25 | cut -c1-260; }
find $R -type f -exec chmod a+x {} +; chmod a-x $R/usr/local/bin/box64; ls -l $R/usr/local/bin/box64   # el único programa ARM no se puede ejecutar directo, como en Android
corre version 30 wine --version; fin
file $R/usr/local/bin/winpreexec; strings -n 6 $R/usr/local/bin/winpreexec | head -20
original(){ local s=$1 t=$2; shift 2; env -i "${E[@]:3}" /usr/bin/timeout -k 5 $t $R/usr/local/bin/box64 "$@" > salida/$s.txt 2>&1 < /dev/null; echo "== $s salida $?"; grep -v "Using \|Counted\|argv\|BOX64" salida/$s.txt | tail -12 | cut -c1-260; }
date; ( corre juego 200 wine explorer /desktop=shell,1280x720 winemine.exe ) & for t in 1 2 3; do sleep 60; DISPLAY=:77 timeout 20 import -window root salida/pantalla-$t.png; done; ps aux | grep "[c]argador" | cut -c1-150 | tee salida/procesos.txt; fin
date; time corre cmd 100 wine cmd /c "echo HOLA DESDE WINDOWS & ver"; fin
chmod a+x $R/usr/local/bin/box64; date; time original cmd-original 100 wine cmd /c "echo HOLA DESDE WINDOWS & ver"; fin
( original juego-original 70 wine explorer /desktop=shell,1280x720 winemine.exe ) & sleep 60; DISPLAY=:77 timeout 20 import -window root salida/pantalla-original.png; fin; pkill -9 Xvfb
true
