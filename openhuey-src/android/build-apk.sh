#!/bin/sh
# The experimental APK, without Gradle. Needs: ANDROID_HOME (platforms;android-36, build-tools;36.0.0),
# NDK, SDL_SRC (SDL 3.4's source), FFMPEG (build-ffmpeg.sh's), a JDK, cmake, ninja, python3.   android/build-apk.sh OUT-DIR
set -eu
SRC=$(cd "$(dirname "$0")/.." && pwd); OUT=$1; mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
BT=$ANDROID_HOME/build-tools/36.0.0; JAR=$ANDROID_HOME/platforms/android-36/android.jar
A="-G Ninja -DCMAKE_TOOLCHAIN_FILE=$NDK/build/cmake/android.toolchain.cmake -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DCMAKE_BUILD_TYPE=RelWithDebInfo"
cmake -S "$SDL_SRC" -B "$OUT/sdl" $A -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DCMAKE_INSTALL_PREFIX="$OUT/sdl-inst" >/dev/null
ninja -C "$OUT/sdl" install >/dev/null
cmake -S "$SRC" -B "$OUT/hga" $A -DHGA_RELEASE=ON -DCLANKFORTH_TESTS=OFF -DSDL3_DIR="$OUT/sdl-inst/lib/cmake/SDL3" >/dev/null
ninja -C "$OUT/hga" hga
rm -rf "$OUT/pkg" "$OUT/classes" "$OUT/dex"; mkdir -p "$OUT/pkg/lib/arm64-v8a" "$OUT/pkg/assets/selftest/data/SYSTEM" "$OUT/classes" "$OUT/dex"
STRIP=$(ls "$NDK"/toolchains/llvm/prebuilt/*/bin/llvm-strip)
"$STRIP" -o "$OUT/pkg/lib/arm64-v8a/libopenhuey.so" "$OUT/hga/libopenhuey.so"
"$STRIP" -o "$OUT/pkg/lib/arm64-v8a/libSDL3.so" "$OUT/sdl-inst/lib/libSDL3.so"
cp "$FFMPEG/lib/libavutil.so" "$FFMPEG/lib/libavcodec.so" "$OUT/pkg/lib/arm64-v8a/"
cp -r "$SRC/scripts" "$OUT/pkg/assets/scripts"
mkdir -p "$OUT/pkg/assets/licenses" && cp "$SRC/licenses/"* "$OUT/pkg/assets/licenses/"
cp -r "$SRC/examples/mods/item-props" "$OUT/pkg/assets/selftest/mod"
echo "a folder the self test opens as the game's data: nothing in it" > "$OUT/pkg/assets/selftest/data/SYSTEM/empty.txt"
(cd "$OUT/pkg/assets" && { cat $(find . -type f | LC_ALL=C sort) | sha256sum | cut -c1-16; find * -type f | LC_ALL=C sort; } > "$OUT/files.txt" && mv "$OUT/files.txt" files.txt)
javac -nowarn -source 11 -target 11 -classpath "$JAR" -d "$OUT/classes" $(find "$SRC/android/java" "$SDL_SRC/android-project/app/src/main/java" -name '*.java') 2>&1 | grep -v "^warning\|^Note\|warnings\?$" || true
[ -f "$OUT/classes/org/openhuey/experiment/MainActivity.class" ] || { echo "the Java didn't compile" >&2; exit 1; }
"$BT/d8" --release --min-api 28 --lib "$JAR" --output "$OUT/dex" $(find "$OUT/classes" -name '*.class')
"$BT/aapt2" compile --dir "$SRC/android/res" -o "$OUT/res.zip"
"$BT/aapt2" link -o "$OUT/base.apk" -I "$JAR" --manifest "$SRC/android/AndroidManifest.xml" -A "$OUT/pkg/assets" "$OUT/res.zip"
python3 -I - "$OUT" <<'P'
import sys, zipfile, os
o = sys.argv[1]
with zipfile.ZipFile(o + "/base.apk", "a") as z:
    z.write(o + "/dex/classes.dex", "classes.dex", zipfile.ZIP_DEFLATED)
    for n in ("libSDL3.so", "libavutil.so", "libavcodec.so", "libopenhuey.so"):
        z.write(o + "/pkg/lib/arm64-v8a/" + n, "lib/arm64-v8a/" + n, zipfile.ZIP_STORED)
P
"$BT/zipalign" -f -P 16 4 "$OUT/base.apk" "$OUT/aligned.apk"
[ -f "$OUT/debug.keystore" ] || keytool -genkeypair -keystore "$OUT/debug.keystore" -storepass android -keypass android -alias debug -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug" 2>/dev/null
"$BT/apksigner" sign --ks "$OUT/debug.keystore" --ks-pass pass:android --out "$OUT/openhuey-experiment.apk" "$OUT/aligned.apk"
ls -l "$OUT/openhuey-experiment.apk"
