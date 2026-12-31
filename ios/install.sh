#!/bin/sh
cd "$(dirname "$0")" || exit 1
PATH=/opt/homebrew/bin:$PATH
[ -f Local.xcconfig ] || { echo "Create Local.xcconfig with the line: DEVELOPMENT_TEAM = your team id"; exit 1; }
xcodegen generate > /dev/null || exit 1
phone=${1:-$(xcrun devicectl list devices 2> /dev/null | grep -E 'iPhone[0-9]+,' | grep -E 'physical' | grep -vE 'unavailable' | grep -oE '[0-9A-F]{8}-[0-9A-F]{16}' | head -1)}
[ -n "$phone" ] || { echo "No iPhone found. Unlock it, and connect it by cable or put it on the same Wi-Fi."; exit 1; }
echo "Building"
xcodebuild -scheme Ommatidion -configuration Release -destination "generic/platform=iOS" -derivedDataPath build/phone -allowProvisioningUpdates build > build.log 2>&1 || { grep -E 'error:' build.log | sort -u | head; echo "Build failed. See build.log"; exit 1; }
echo "Installing"
xcrun devicectl device install app --device "$phone" build/phone/Build/Products/Release-iphoneos/Ommatidion.app > install.log 2>&1 && echo "Done. Open Ommatidion on the iPhone." || { tail -5 install.log; exit 1; }
