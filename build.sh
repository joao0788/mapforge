#!/usr/bin/env bash
# MAPFORGE — build manual do APK (NDK + aapt2 + d8 + apksigner).
# Uso: ANDROID_HOME=/caminho/android-sdk JAVA_HOME=/caminho/jdk17 ./build.sh
# Sem Gradle: compila a engine C++17 nativa e a casca Java mínima.
set -euo pipefail
cd "$(dirname "$0")"

SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-$HOME/workspace/.tools/android-sdk}}"
JAVA_HOME="${JAVA_HOME:-$HOME/workspace/.tools/jdk17}"
NDK="$SDK/ndk/26.1.10909125"
BT="$SDK/build-tools/34.0.0"
CLANG_DIR="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
OUT="build/manual"
export PATH="$JAVA_HOME/bin:$PATH"
rm -rf "$OUT"
mkdir -p "$OUT/lib/arm64-v8a" "$OUT/lib/armeabi-v7a" "$OUT/classes" "$OUT/res"

./scripts-decodificar-icones.sh

echo "== Compilando engine C++ (arm64-v8a) =="
"$CLANG_DIR/aarch64-linux-android24-clang++" -std=c++17 -O2 -fPIC -shared \
  -Wall -Wextra -Wno-unused-parameter \
  -Iengine -Ieditor -Iplatform/android \
  platform/android/main_jni.cpp \
  -o "$OUT/lib/arm64-v8a/libmapforge.so" \
  -landroid -lEGL -lGLESv3 -llog -lz -static-libstdc++ \
  -Wl,-z,max-page-size=16384

echo "== Compilando engine C++ (armeabi-v7a) =="
"$CLANG_DIR/armv7a-linux-androideabi24-clang++" -std=c++17 -O2 -fPIC -shared \
  -Wall -Wextra -Wno-unused-parameter \
  -Iengine -Ieditor -Iplatform/android \
  platform/android/main_jni.cpp \
  -o "$OUT/lib/armeabi-v7a/libmapforge.so" \
  -landroid -lEGL -lGLESv3 -llog -lz -static-libstdc++ \
  -Wl,-z,max-page-size=16384

echo "== Compilando casca Java =="
"$JAVA_HOME/bin/javac" -encoding UTF-8 -source 17 -target 17 \
  -cp "$SDK/platforms/android-34/android.jar" \
  -d "$OUT/classes" \
  android/app/src/main/java/com/b13/mapforge/MainActivity.java
"$BT/d8" --release --lib "$SDK/platforms/android-34/android.jar" \
  --output "$OUT" $(find "$OUT/classes" -name '*.class')

echo "== Recursos e manifesto (aapt2) =="
"$BT/aapt2" compile --dir android/app/src/main/res -o "$OUT/res.zip"
"$BT/aapt2" link \
  -I "$SDK/platforms/android-34/android.jar" \
  --manifest android/app/src/main/AndroidManifest.xml \
  -A android/app/src/main/assets \
  --min-sdk-version 24 --target-sdk-version 34 \
  --version-code 3 --version-name 1.1.0 \
  -o "$OUT/base.apk" "$OUT/res.zip"

echo "== Empacotando APK =="
cd "$OUT"
zip -q base.apk classes.dex
zip -q -r base.apk lib
"$BT/zipalign" -f 4 base.apk aligned.apk
cd ../..

if [ ! -f "$OUT/debug.keystore" ]; then
  "$JAVA_HOME/bin/keytool" -genkeypair -keystore "$OUT/debug.keystore" \
    -storepass android -keypass android -alias androiddebugkey \
    -keyalg RSA -keysize 2048 -validity 10000 \
    -dname "CN=Android Debug,O=MAPFORGE,C=BR" >/dev/null 2>&1
fi
"$BT/apksigner" sign --ks "$OUT/debug.keystore" \
  --ks-pass pass:android --key-pass pass:android \
  --out "$OUT/mapforge-v1.1.0.apk" "$OUT/aligned.apk"
"$BT/apksigner" verify "$OUT/mapforge-v1.1.0.apk"
echo "APK pronto: $OUT/mapforge-v1.1.0.apk"
ls -lh "$OUT/mapforge-v1.1.0.apk"
