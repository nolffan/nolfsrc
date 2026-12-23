#!/bin/bash
# build.sh -- the Android app: out/android/nolf.apk
#
#   ANDROID_NDK=<ndk> ANDROID_SDK=<folder with android.jar's platform and the build tools>
#   SDL2_SOURCE=<SDL2 2.30's source>  native/android/build.sh [x86_64]
#
# Needs what native/TESTING.md section 7 installs, and binutils-aarch64-linux-gnu,
# a JDK and zip. No Gradle: the app is two small classes and SDL's.
set -e
cd "$(dirname "$0")/../.."
: "${ANDROID_NDK:?}" "${SDL2_SOURCE:?}"
PLATFORM=${ANDROID_PLATFORM_DIR:-$ANDROID_SDK/platforms/android-35}
TOOLS=${ANDROID_BUILD_TOOLS:-$ANDROID_SDK/build-tools/35.0.0}
SDL2_SOURCE=$(realpath "$SDL2_SOURCE")
O=$PWD/out/android
ABI=arm64-v8a ARCH=aarch64
if [ "$1" = x86_64 ]; then      # for the emulator on a PC
    O=$PWD/out/android-x86_64 ABI=x86_64 ARCH=x86_64
fi
mkdir -p $O

# the game's code
cmake -S native -B $O/images -G Ninja -DNOLF_ARCH=$ARCH -DNOLF_IMAGES_ONLY=ON -DCMAKE_SYSTEM_NAME=Linux \
    -DCMAKE_SYSTEM_PROCESSOR=$ARCH -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
    -DCMAKE_C_COMPILER_TARGET=$ARCH-linux-gnu -DCMAKE_CXX_COMPILER_TARGET=$ARCH-linux-gnu \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY > /dev/null
cmake --build $O/images
# this side's
cmake -S native/android -B $O/main -G Ninja -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK/build/cmake/android.toolchain.cmake \
    -DANDROID_ABI=$ABI -DANDROID_PLATFORM=android-30 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release \
    -DSDL2_SOURCE=$SDL2_SOURCE > /dev/null
cmake --build $O/main -- -k 0

# the app
rm -rf $O/apk && mkdir -p $O/apk/lib/$ABI $O/classes
BIN=$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin
$BIN/llvm-strip -o $O/apk/lib/$ABI/libmain.so $O/main/libmain.so
$BIN/llvm-strip -o $O/apk/lib/$ABI/libSDL2.so $(find $O/main -name libSDL2.so | head -1)
for i in engine cshell object render; do cp $O/images/libnolf_$i.so $O/apk/lib/$ABI/; done
rm -rf $O/classes/*
javac -nowarn -source 11 -target 11 -classpath $PLATFORM/android.jar -d $O/classes \
    $(find native/android/java $SDL2_SOURCE/android-project/app/src/main/java -name '*.java') 2>&1 | grep -v "^Note\|warning\|Picked up" || true
$TOOLS/d8 --release --min-api 30 --lib $PLATFORM/android.jar --output $O/apk $(find $O/classes -name '*.class')
$TOOLS/aapt2 compile --dir native/android/res -o $O/res.zip
$TOOLS/aapt2 link -I $PLATFORM/android.jar --manifest native/android/AndroidManifest.xml --min-sdk-version 30 \
    --target-sdk-version 34 --version-code $(git rev-list --count HEAD) --version-name "$(git rev-parse --short HEAD)" \
    -o $O/unsigned.apk $O/res.zip
(cd $O/apk && zip -q -r $O/unsigned.apk classes.dex lib)
$TOOLS/zipalign -f 4 $O/unsigned.apk $O/aligned.apk
$TOOLS/apksigner sign --ks native/android/debug.keystore --ks-pass pass:android --out $O/nolf.apk $O/aligned.apk
ls -la $O/nolf.apk
