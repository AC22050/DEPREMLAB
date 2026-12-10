#!/usr/bin/env bash
# DEPREM LAB - tek komutla .pkg uretir:  bash build_pkg.sh
# Adimlar: derle+bagla -> eboot.bin -> sce_sys/sce_module kopyala -> param.sfo -> pkg.gp4 -> .pkg
# Gerekli: OO_PS4_TOOLCHAIN ortam degiskeni (OpenOrbis PS4Toolchain dizini).
# Adimlar OpenOrbis hello_world ornegi Makefile'indaki komutlarin birebir uyarlamasidir.
set -euo pipefail
cd "$(dirname "$0")"

# ---- ayarlar (istersen degistir) -------------------------------------------------
TITLE="Deprem Lab"
TITLE_ID="DPRM00001"                          # 9 karakter
CONTENT_ID="IV0000-DPRM00001_00-DEPREMLAB0000000"   # 36 karakter: 6+1+9+3+1+16
VERSION="01.00"
SDL_LIBS="-lSDL2 -lSceVideoOut -lSceUserService -lScePad -lSceAudioOut -lSceSysmodule"
SAMPLE="hello_world"                          # sce_sys / sce_module bu ornekten alinir
# ----------------------------------------------------------------------------------

hata() { echo; echo "HATA: $*" >&2; exit 1; }
adim() { echo; echo "==> $*"; }

[ -n "${OO_PS4_TOOLCHAIN:-}" ] || hata "OO_PS4_TOOLCHAIN ayarli degil. Ornek:
  export OO_PS4_TOOLCHAIN=\"\$HOME/İndirilenler/toolchain-llvm-18/OpenOrbis/PS4Toolchain\""
[ -d "$OO_PS4_TOOLCHAIN" ] || hata "Dizin yok: $OO_PS4_TOOLCHAIN"
[ "${#CONTENT_ID}" -eq 36 ] || hata "CONTENT_ID 36 karakter olmali (simdi ${#CONTENT_ID})"

T="$OO_PS4_TOOLCHAIN/bin/linux"
[ -x "$T/PkgTool.Core" ] || hata "PkgTool.Core bulunamadi/calistirilamiyor: $T/PkgTool.Core"
[ -x "$T/create-gp4" ]   || hata "create-gp4 bulunamadi: $T/create-gp4"
EX="$OO_PS4_TOOLCHAIN/samples/$SAMPLE"
[ -d "$EX/sce_sys" ] || hata "Ornek proje bulunamadi: $EX (sce_sys/ icin gerekli)"

adim "1/5  Derle ve bagla (eboot.bin)"
make SDL_LIBS="$SDL_LIBS"
[ -f build/eboot.bin ] || hata "build/eboot.bin olusmadi (yukaridaki derleme/baglama hatasina bak)"

adim "2/5  sce_sys ve sce_module kopyala"
mkdir -p build
[ -d build/sce_sys ]    || cp -r "$EX/sce_sys" build/
[ -d build/sce_module ] || cp -r "$EX/sce_module" build/
for f in sce_sys/about/right.sprx sce_sys/icon0.png sce_module/libc.prx sce_module/libSceFios2.prx; do
  [ -f "build/$f" ] || hata "Eksik dosya: build/$f (ornek projede yok: surumuna gore farkli olabilir)"
done

adim "3/5  param.sfo uret"
cd build
rm -f sce_sys/param.sfo
S=sce_sys/param.sfo
"$T/PkgTool.Core" sfo_new "$S"
"$T/PkgTool.Core" sfo_setentry "$S" APP_TYPE           --type Integer --maxsize 4   --value 1
"$T/PkgTool.Core" sfo_setentry "$S" APP_VER            --type Utf8    --maxsize 8   --value "$VERSION"
"$T/PkgTool.Core" sfo_setentry "$S" ATTRIBUTE          --type Integer --maxsize 4   --value 0
"$T/PkgTool.Core" sfo_setentry "$S" CATEGORY           --type Utf8    --maxsize 4   --value 'gd'
"$T/PkgTool.Core" sfo_setentry "$S" CONTENT_ID         --type Utf8    --maxsize 48  --value "$CONTENT_ID"
"$T/PkgTool.Core" sfo_setentry "$S" DOWNLOAD_DATA_SIZE --type Integer --maxsize 4   --value 0
"$T/PkgTool.Core" sfo_setentry "$S" SYSTEM_VER         --type Integer --maxsize 4   --value 0
"$T/PkgTool.Core" sfo_setentry "$S" TITLE              --type Utf8    --maxsize 128 --value "$TITLE"
"$T/PkgTool.Core" sfo_setentry "$S" TITLE_ID           --type Utf8    --maxsize 12  --value "$TITLE_ID"
"$T/PkgTool.Core" sfo_setentry "$S" VERSION            --type Utf8    --maxsize 8   --value "$VERSION"

adim "4/5  pkg.gp4 uret"
rm -f pkg.gp4
"$T/create-gp4" -out pkg.gp4 --content-id="$CONTENT_ID" \
  --files "eboot.bin sce_sys/about/right.sprx sce_sys/param.sfo sce_sys/icon0.png sce_module/libc.prx sce_module/libSceFios2.prx"

adim "5/5  .pkg olustur"
rm -f ./*.pkg
"$T/PkgTool.Core" pkg_build pkg.gp4 .

PKG="$(ls -1 ./*.pkg 2>/dev/null | head -1 || true)"
[ -n "$PKG" ] || hata ".pkg olusmadi (PkgTool ciktisina bak)"
echo
echo "TAMAM  ->  $(pwd)/${PKG#./}"
ls -la "$PKG"
