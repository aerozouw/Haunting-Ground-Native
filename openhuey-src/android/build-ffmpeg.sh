#!/bin/sh
# FFmpeg's MPEG-2 decoder for the APK's movies (LGPL 2.1+: two shared libraries, nothing else in
# them). FFMPEG_SRC: FFmpeg 7.1's source.   android/build-ffmpeg.sh OUT-DIR   (then FFMPEG=OUT-DIR)
set -eu
mkdir -p "$1/build"; OUT=$(cd "$1" && pwd); B=$(ls -d "$NDK"/toolchains/llvm/prebuilt/*/bin)
cd "$OUT/build"
"$FFMPEG_SRC/configure" --disable-everything --disable-programs --disable-doc --disable-avformat --disable-avfilter \
  --disable-avdevice --disable-swscale --disable-swresample --disable-network --disable-autodetect --enable-shared \
  --disable-static --enable-decoder=mpeg2video --enable-decoder=mpegvideo --enable-parser=mpegvideo --enable-pic \
  --prefix="$OUT" --target-os=android --arch=aarch64 --enable-cross-compile --cc="$B/aarch64-linux-android28-clang" \
  --cxx="$B/aarch64-linux-android28-clang++" --ar="$B/llvm-ar" --nm="$B/llvm-nm" --ranlib="$B/llvm-ranlib" \
  --strip="$B/llvm-strip" --extra-ldflags="-Wl,-z,max-page-size=16384"
make -j4 install
