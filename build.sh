#!/bin/sh
# Builds everything with w64devkit (g++ for Windows) or any MinGW-w64: sh build.sh
cd "$(dirname "$0")"; mkdir -p build/obj; MU=third_party/musashi
if [ ! -f build/obj/m68kops.c ]; then gcc -O2 -w -o build/obj/m68kmake.exe $MU/m68kmake.c && build/obj/m68kmake.exe build/obj $MU/m68k_in.c > /dev/null || exit 1; fi
CF="-O2 -Ibuild/obj -I$MU -Isrc/cpu -Isrc -DMUSASHI_CNF=\"m68kconf_board.h\""
p=""      # all at the same time
for f in $MU/m68kcpu.c build/obj/m68kops.c; do gcc $CF -w -c -o build/obj/$(basename $f .c).o $f & p="$p $!"; done
for f in src/*.cpp; do g++ $CF -std=c++17 -Wall -Wno-misleading-indentation -c -o build/obj/$(basename $f .cpp).o $f & p="$p $!"; done
for q in $p; do wait $q || exit 1; done; p=""
B=build/obj; CORE="$B/rom.o $B/datos.o $B/fondo.o $B/placa.o $B/video.o $B/sonido.o $B/suave.o $B/m68kcpu.o $B/m68kops.o"
g++ -O2 -std=c++17 -Wall -static -s -o build/pack.exe tools/pack.cpp && build/pack.exe data build/outrump.dat || exit 1      # drawings, sounds and the patch
(cd src && windres app.rc -O coff -o ../build/obj/app.o) || exit 1
g++ -static -s -mwindows -o build/outrump.exe $B/app.o $B/ventana.o $B/hd.o $B/hd_vivos.o $B/hd_menus.o $B/hd_siembra.o $B/hd_marcador.o $B/rival.o $B/red.o $B/nube.o $B/menu.o $B/altavoz.o $CORE -lopengl32 -lgdi32 -lwinmm -lcomdlg32 -lws2_32 -lwinhttp & p="$p $!"
for t in rom replay; do g++ $CF -std=c++17 -Wall -Wno-misleading-indentation -static -o build/$t.exe tests/$t.cpp $CORE & p="$p $!"; done
g++ $CF -std=c++17 -Wall -static -o build/menu.exe tests/menu.cpp $B/menu.o $CORE & p="$p $!"
for q in $p; do wait $q || exit 1; done
# The installer carries the program inside, so it goes last
(cd installer && windres setup.rc -O coff -o ../build/obj/setup.o) || exit 1
g++ -O2 -std=c++17 -Wall -Wno-misleading-indentation -static -s -municode -mwindows -DUNICODE -o build/outrump-setup.exe installer/setup.cpp $B/rom.o $B/setup.o -lole32 -luuid -lcomctl32 -lgdi32 -lshell32 || exit 1
# The 3D drawings are not in the repository (see README.md). With them in the hd folder, they go at the end of the installer
if [ -d hd ]; then build/pack.exe hd build/hd.zip hd && cat build/hd.zip >> build/outrump-setup.exe && rm build/hd.zip || exit 1; fi
