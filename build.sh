#!/bin/zsh
# Room Space Lab をビルドする
# 使い方:
#   ~/Developer/RoomSpaceLab/build.sh            -> ビルドして ~/Library/Audio/Plug-Ins にコピー + auval 検証
#   ~/Developer/RoomSpaceLab/build.sh --no-copy  -> ビルドのみ
set -e
cd "$(dirname "$0")"

COPY=ON
for arg in "$@"; do
  case "$arg" in
    --no-copy) COPY=OFF ;;
    *) echo "不明なオプション: $arg（使えるのは --no-copy）"; exit 1 ;;
  esac
done

# 外付けSSDのパスにスペースが含まれる場合の対策
if [ -d /private/tmp/RoomSpaceXcode.app/Contents/Developer ]; then
  export DEVELOPER_DIR="/private/tmp/RoomSpaceXcode.app/Contents/Developer"
  export PATH="$DEVELOPER_DIR/usr/bin:$PATH"
  MAKE_BIN="$DEVELOPER_DIR/usr/bin/make"
  CC_BIN="$DEVELOPER_DIR/Toolchains/XcodeDefault.xctoolchain/usr/bin/clang"
  CXX_BIN="$DEVELOPER_DIR/Toolchains/XcodeDefault.xctoolchain/usr/bin/clang++"
  SDK_PATH="$DEVELOPER_DIR/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk"
else
  MAKE_BIN="$(xcrun -f make)"
  CC_BIN="$(xcrun -f clang)"
  CXX_BIN="$(xcrun -f clang++)"
  SDK_PATH="$(xcrun --show-sdk-path)"
fi

JUCE_DIR="$HOME/Documents/jpkplugins/JUCE"

if [ ! -f build/CMakeCache.txt ]; then
  cmake -B build -G "Unix Makefiles" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_MAKE_PROGRAM="$MAKE_BIN" \
    -DCMAKE_C_COMPILER="$CC_BIN" \
    -DCMAKE_CXX_COMPILER="$CXX_BIN" \
    -DCMAKE_OSX_SYSROOT="$SDK_PATH" \
    -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
    -DJUCE_PATH="$JUCE_DIR"
fi

cmake -B build -DRSL_COPY_AFTER_BUILD="$COPY" > /dev/null
cmake --build build --config Release -j"$(sysctl -n hw.ncpu)" --target RoomSpaceLab_All

if [ "$COPY" = "ON" ]; then
  if [ -d "$HOME/Library/Audio/Plug-Ins/VST3/Room Space.vst3" ]; then
    rm -rf "/Library/Audio/Plug-Ins/VST3/Room Space.vst3"
    mv "$HOME/Library/Audio/Plug-Ins/VST3/Room Space.vst3" "/Library/Audio/Plug-Ins/VST3/"
  fi
  # AU のキャッシュを更新して検証
  killall -9 AudioComponentRegistrar 2>/dev/null || true
  auval -v aufx RmSp Jpkl | tail -5
  echo "完了：Ableton Live で Plug-Ins を再スキャンしてください"
else
  echo "完了（コピーなし）：成果物は build/RoomSpaceLab_artefacts/Release/"
fi
