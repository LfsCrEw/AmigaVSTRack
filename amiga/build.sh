#!/bin/bash
# Amiga VST Rack - builds every Amiga program (vbcc + vasm, cross from macOS/Linux)
# Needs:  NDK 3.2 (os-include + SANA+RoadshowTCP-IP/netinclude, fine with Miami)
#         CAMD developer headers (camd.h, camd fd/proto)
#         AHI developer headers (devices/ahi.h) for VSTRack and RackAHI
#         graphics/graphint.h from the NDK 3.2 (copy it into compat/graphics if your NDK lacks it)
# Usage:  NDK=/path/NDK_3.2 CAMD=/path/camd-dev/camd AHI=/path/ahi/include ./build.sh
set -e
cd "$(dirname "$0")"
: "${NDK:?set NDK to your NDK 3.2 folder}"
: "${CAMD:?set CAMD to the folder with the CAMD headers}"
AHI=${AHI:-$NDK/os-include}
OS="-Icompat -I$NDK/os-include"
NET="$OS -I$NDK/SANA+RoadshowTCP-IP/netinclude"
mkdir -p obj bin
CC="vc +aos68k -cpu=68020 -c99 -O1 -DNULL=0L"

# VSTRack (the rack) + VSTKeys (on-screen keyboard)
$CC -DFLOAT=float $NET -I$CAMD -I$AHI -c rack/VSTRack.c -o obj/VSTRack.o
vc +aos68k -cpu=68020 -o bin/VSTRack obj/VSTRack.o -lamiga -lauto
$CC $NET -I$CAMD -c rack/VSTKeys.c -o obj/VSTKeys.o
vc +aos68k -cpu=68020 -o bin/VSTKeys obj/VSTKeys.o -lamiga -lauto

# RackA1 (sound from the Mac on one Arne channel)
vasmm68k_mot -Fhunk -m68020 -quiet -o obj/rack_asm.o racka1/rack_asm.s
$CC $NET -c racka1/RackA1.c -o obj/RackA1.o
$CC $OS -c racka1/tempo.c -o obj/tempo.o
vc +aos68k -cpu=68020 -o bin/RackA1 obj/RackA1.o obj/tempo.o obj/rack_asm.o -lamiga

# RackAHI (same, through AHI: for Amigas without Arne)
$CC $NET -I$AHI -Iracka1 -c rack/RackAHI.c -o obj/RackAHI.o
vc +aos68k -cpu=68020 -o bin/RackAHI obj/RackAHI.o obj/tempo.o -lamiga

# RackFinestra (the plugin window on the Amiga)
$CC -DFLOAT=float $NET -c rackfinestra/RackFinestra.c -o obj/RackFinestra.o
vc +aos68k -cpu=68020 -o bin/RackFinestra obj/RackFinestra.o -lamiga -lauto
ls -l bin
