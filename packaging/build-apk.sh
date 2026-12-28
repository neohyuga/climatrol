#!/usr/bin/env bash
# Build a local arm64 APK. No ROM, no generated C, no upload.
#
#   bash packaging/build-apk.sh [SDL3_SOURCE_DIR] [OUT_DIR]
#
# Needs the Android SDK in $ANDROID_HOME (default ~/android-sdk) with
# platform android-35, build-tools 35.0.1 and an NDK, plus CMake, Ninja,
# python3 (Pillow) and a JDK 17. If java is not on PATH, this uses
# /usr/lib/jvm/java-17-openjdk when that directory exists.
#
# Signing: $KEYSTORE (default ~/.climatrol-keys/climatrol.jks), created on first use
# with a random password beside it. Keep that key. Android installs an
# update only over an app signed with the same one.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
SDL_SRC=${1:-$ROOT/third_party/SDL3-3.4.22}
SDL_SRC=$(cd "$SDL_SRC" && pwd)
OUT=${2:-$ROOT/build/android}
SDK=${ANDROID_HOME:-$HOME/android-sdk}
NDK=${ANDROID_NDK:-$(ls -d "$SDK"/ndk/* | sort -V | tail -1)}
BT=$SDK/build-tools/35.0.1
JAR=$SDK/platforms/android-35/android.jar
MIN_API=24
TARGET_API=35
ABI=arm64-v8a
KEYSTORE=${KEYSTORE:-$HOME/.climatrol-keys/climatrol.jks}
PASS=${KEYSTORE%.jks}.pass
TOOLCHAIN=$NDK/build/cmake/android.toolchain.cmake
NM=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-nm
STRIP=$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip

if ! command -v java >/dev/null 2>&1; then
  if [ -x /usr/lib/jvm/java-17-openjdk/bin/java ]; then
    export JAVA_HOME=/usr/lib/jvm/java-17-openjdk
    export PATH="$JAVA_HOME/bin:$PATH"
  fi
fi
if ! command -v java >/dev/null 2>&1 || ! command -v javac >/dev/null 2>&1 || ! command -v keytool >/dev/null 2>&1; then
  echo "JDK 17 is missing. Set JAVA_HOME so java, javac and keytool are on PATH." >&2
  exit 1
fi
for need in "$BT/aapt2" "$BT/d8" "$BT/zipalign" "$BT/apksigner" "$JAR" "$TOOLCHAIN" "$NM" "$STRIP"; do
  if [ ! -e "$need" ]; then
    echo "missing $need" >&2
    exit 1
  fi
done
for lic in "$ROOT/LICENSE" "$SDL_SRC/LICENSE.txt" "$ROOT/third_party/chips/LICENSE" "$ROOT/third_party/ymfm/LICENSE" \
  "$ROOT/res/fonts/NotoSans-Regular.ttf" "$ROOT/res/fonts/OFL.txt"; do
  if [ ! -f "$lic" ]; then
    echo "missing licence $lic" >&2
    exit 1
  fi
done

# As CMakeLists.txt: the release tag, "+N" for N commits after it.
VERSION=$(git -C "$ROOT" describe --tags --match 'v[0-9]*' --always 2>/dev/null || echo local)
VERSION=$(printf %s "$VERSION" | sed -E 's/-([0-9]+)-g[0-9a-f]+$/+\1/')
if [ -z "${VERSION_CODE:-}" ]; then
  VERSION_CODE=$(date -u +%y%m%d%H)
  LAST=$(cat "$OUT/last-version-code" 2>/dev/null || echo 0)
  [ "$VERSION_CODE" -gt "$LAST" ] || VERSION_CODE=$((LAST + 1))
fi
mkdir -p "$OUT"
echo "Climatrol $VERSION ($VERSION_CODE) $ABI, NDK $(basename "$NDK")"

python3 - "$ROOT" <<'PY'
import sys
from pathlib import Path
from PIL import Image
root = Path(sys.argv[1])
src = Image.open(root / "packaging" / "climatrol.png").convert("RGBA")
sizes = {
    "mipmap-mdpi": 48,
    "mipmap-hdpi": 72,
    "mipmap-xhdpi": 96,
    "mipmap-xxhdpi": 144,
    "mipmap-xxxhdpi": 192,
}
for folder, n in sizes.items():
    out = root / "android" / "res" / folder / "ic_launcher.png"
    src.resize((n, n), Image.Resampling.LANCZOS).save(out, "PNG")
PY

echo "== $ABI: SDL3"
cmake -S "$SDL_SRC" -B "$OUT/sdl3-$ABI" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DANDROID_ABI="$ABI" -DANDROID_PLATFORM="android-$MIN_API" \
  -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_EXAMPLES=OFF \
  -DSDL_ANDROID_JAR=OFF -DSDL_INSTALL_DOCS=OFF -DCMAKE_INSTALL_PREFIX="$OUT/sdl3-$ABI-install" \
  > "$OUT/sdl3-$ABI.log" 2>&1
ninja -C "$OUT/sdl3-$ABI" install >> "$OUT/sdl3-$ABI.log" 2>&1

echo "== $ABI: the port"
cmake -S "$ROOT" -B "$OUT/climatrol-$ABI" -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DANDROID_ABI="$ABI" -DANDROID_PLATFORM="android-$MIN_API" \
  -DANDROID_STL=c++_static -DSDL3_DIR="$OUT/sdl3-$ABI-install/lib/cmake/SDL3" \
  -DCMAKE_FIND_ROOT_PATH="$OUT/sdl3-$ABI-install" > "$OUT/climatrol-$ABI.log" 2>&1
if ! ninja -C "$OUT/climatrol-$ABI" main >> "$OUT/climatrol-$ABI.log" 2>&1; then
  grep -E "error:|FAILED" "$OUT/climatrol-$ABI.log" | head -30 >&2 || true
  exit 1
fi

rm -rf "$OUT/apk"
mkdir -p "$OUT/apk/lib/$ABI"
cp "$OUT/sdl3-$ABI-install/lib/libSDL3.so" "$OUT/climatrol-$ABI/libmain.so" "$OUT/apk/lib/$ABI/"
"$STRIP" --strip-unneeded "$OUT/apk/lib/$ABI/"*.so
"$NM" -D "$OUT/apk/lib/$ABI/libmain.so" > "$OUT/libmain.sym"
if ! grep -q ' T SDL_main$' "$OUT/libmain.sym"; then
  echo "libmain.so does not export SDL_main" >&2
  exit 1
fi

echo "== resources"
J=$OUT/java
rm -rf "$J" "$OUT/assets"
mkdir -p "$J/gen" "$J/classes" "$OUT/assets"
cp "$ROOT/LICENSE" "$OUT/assets/LICENSE-GPL-3.0.txt"
cp "$ROOT/NOTICE.md" "$OUT/assets/NOTICE.md"
cp "$SDL_SRC/LICENSE.txt" "$OUT/assets/LICENSE-SDL3.txt"
cp "$ROOT/third_party/chips/LICENSE" "$OUT/assets/LICENSE-chips.txt"
cp "$ROOT/third_party/ymfm/LICENSE" "$OUT/assets/LICENSE-ymfm.txt"
cp "$ROOT/res/fonts/NotoSans-Regular.ttf" "$OUT/assets/NotoSans-Regular.ttf"
cp "$ROOT/res/fonts/OFL.txt" "$OUT/assets/OFL.txt"
"$BT/aapt2" compile --dir "$ROOT/android/res" -o "$J/res.zip"
"$BT/aapt2" link -o "$OUT/base.apk" -I "$JAR" --manifest "$ROOT/android/AndroidManifest.xml" \
  --min-sdk-version "$MIN_API" --target-sdk-version "$TARGET_API" \
  --version-code "$VERSION_CODE" --version-name "$VERSION" \
  -A "$OUT/assets" --java "$J/gen" "$J/res.zip"

echo "== java"
# The old com.psilok.psiv activity stays in the tree and is not compiled.
javac -encoding UTF-8 -source 8 -target 8 -bootclasspath "$JAR" -classpath "$JAR" -d "$J/classes" -nowarn -Xlint:-options \
  $(find "$SDL_SRC/android-project/app/src/main/java" "$J/gen" -name '*.java') \
  "$ROOT/android/java/local/climatrol/ClimatrolActivity.java"
(cd "$J/classes" && jar cf "$J/classes.jar" .)
"$BT/d8" --release --min-api "$MIN_API" --lib "$JAR" --output "$J" "$J/classes.jar"

echo "== apk"
cp "$OUT/base.apk" "$OUT/unsigned.apk"
python3 -I - "$OUT/unsigned.apk" "$J/classes.dex" "$OUT/apk" <<'EOF'
import os, sys, zipfile
apk, dex, root = sys.argv[1:4]
with zipfile.ZipFile(apk, "a") as z:
    z.write(dex, "classes.dex", compress_type=zipfile.ZIP_DEFLATED)
    lib = os.path.join(root, "lib")
    for d, _, files in sorted(os.walk(lib)):
        for f in sorted(files):
            p = os.path.join(d, f)
            # Stored, so zipalign -P 16 can page-align the libraries.
            z.write(p, os.path.relpath(p, root), compress_type=zipfile.ZIP_STORED)
EOF
"$BT/zipalign" -f -P 16 4 "$OUT/unsigned.apk" "$OUT/aligned.apk"
if [ ! -f "$KEYSTORE" ]; then
  echo "== a new signing key: $KEYSTORE"
  mkdir -p "$(dirname "$KEYSTORE")"
  chmod 700 "$(dirname "$KEYSTORE")"
  (umask 077 && head -c 24 /dev/urandom | base64 | tr -d '/+=\n' > "$PASS")
  chmod 600 "$PASS"
  keytool -genkeypair -keystore "$KEYSTORE" -storetype PKCS12 -storepass:file "$PASS" -keypass:file "$PASS" \
    -alias climatrol -keyalg RSA -keysize 4096 -validity 10000 -dname "CN=Climatrol, O=Local" -noprompt
  chmod 600 "$KEYSTORE"
fi
if [ ! -f "$PASS" ]; then
  echo "password file missing beside the keystore: $PASS" >&2
  exit 1
fi
mkdir -p "$ROOT/dist"
APK=$ROOT/dist/climatrol-arm64.apk
"$BT/apksigner" sign --ks "$KEYSTORE" --ks-pass "file:$PASS" --ks-key-alias climatrol --out "$APK" "$OUT/aligned.apk"
"$BT/apksigner" verify --verbose "$APK"
if unzip -l "$APK" | grep -E '(^|/)(climatrol\.bin|save\.sram|clim_[0-9]+\.c)$'; then
  echo "APK contains a ROM, a save, or generated C" >&2
  exit 1
fi
if ! unzip -l "$APK" | grep -q 'NotoSans-Regular.ttf' || ! unzip -l "$APK" | grep -q 'OFL.txt'; then
  echo "APK is missing the Noto font or its licence" >&2
  exit 1
fi
echo "$VERSION_CODE" > "$OUT/last-version-code"
echo "Keep $KEYSTORE and $PASS. Android installs an update only over this key."
ls -la "$APK"
