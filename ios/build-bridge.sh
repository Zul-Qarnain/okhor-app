#!/bin/sh
# Build the Okhor engine as an iOS static library for Xcode.
#
#   sh ios/build-bridge.sh [simulator|device]
#
# simulator (default): aarch64-apple-ios-simulator — what CI
#                      builds and xcodebuild links on macOS
#                      runners (generic iOS Simulator dest).
# device:              aarch64-apple-ios — for a real iPhone
#                      build (still needs signing to install;
#                      see README.md in this directory).
#
# Blood 0.0.27 supports these targets; it errors only when
# no iOS SDK is present (install Xcode, or point
# BLOOD_IOS_SDK / BLOOD_IOS_SIMULATOR_SDK at one). Output:
# ios/lib/libokhor_ios.a + a refreshed bridge/okhor_abi.h.
set -eu
cd "$(dirname "$0")/.."
kind="${1:-simulator}"
case "$kind" in
  simulator) target="aarch64-apple-ios-simulator" ;;
  device)    target="aarch64-apple-ios" ;;
  *) echo "usage: sh ios/build-bridge.sh [simulator|device]" >&2; exit 2 ;;
esac
mkdir -p ios/lib
blood build . --target "$target" --emit staticlib \
  --emit-header bridge/okhor_abi.h \
  -o ios/lib/libokhor_ios.a
echo "built ios/lib/libokhor_ios.a ($target)"
