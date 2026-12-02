#!/usr/bin/env bash
set -euo pipefail

usage() {
  printf '%s\n' 'Usage: bash Scripts/build-mac.sh [doctor|prepare|editor|play|package|smoke]' \
    'Set UE_ROOT to the installed UE folder if it differs from /Users/Shared/Epic Games/UE_5.6.'
}

mode="${1:-prepare}"
case "$mode" in
  -h|--help) usage; exit 0 ;;
  doctor|prepare|editor|play|package|smoke) ;;
  *) usage >&2; exit 2 ;;
esac
if [[ "$(uname -s)" != Darwin ]]; then
  printf 'Mac build unavailable on %s (%s). Use a Mac with UE5 and Xcode.\n' "$(uname -s)" "$(uname -m)" >&2
  exit 3
fi

project_dir="$(cd "$(dirname "$0")/.." && pwd)"
project="$project_dir/FoldedFeather.uproject"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.6}"
editor_app="$engine/Engine/Binaries/Mac/UnrealEditor.app"
editor="$editor_app/Contents/MacOS/UnrealEditor"
build="$engine/Engine/Build/BatchFiles/Mac/Build.sh"
uat="$engine/Engine/Build/BatchFiles/RunUAT.sh"
version="$engine/Engine/Build/Build.version"
logs="$project_dir/Saved/FeatherBuild"
archive="$project_dir/BuildOutput/Mac"

sw_vers
printf 'Host architecture: %s\n' "$(uname -m)"
df -h "$project_dir"

if [[ ! -x "$editor" || ! -f "$build" || ! -f "$uat" || ! -f "$version" ]]; then
  printf 'UE installation not found under %s. Set UE_ROOT to the UE folder above Engine/.\n' "$engine" >&2
  exit 4
fi
cat "$version"
major="$(/usr/bin/plutil -extract MajorVersion raw -o - "$version")"
minor="$(/usr/bin/plutil -extract MinorVersion raw -o - "$version")"
if [[ "$major" != 5 || "$minor" -lt 6 ]]; then
  printf 'This source targets UE 5.6 or later within UE5. Found %s.%s.\n' "$major" "$minor" >&2
  exit 4
fi
xcode-select -p
xcodebuild -version
xcrun --sdk macosx --show-sdk-path
xcrun --find clang++
xcrun --sdk macosx --find metal
if [[ "$mode" == doctor ]]; then exit 0; fi

mkdir -p "$logs"

prepare() {
  /bin/bash "$build" FoldedFeatherEditor Mac Development "-Project=$project" -WaitMutex 2>&1 | tee "$logs/ubt-editor.log"
  "$editor" "$project" -run=FeatherBuildContent -unattended -nop4 -nosplash -nullrhi \
    -stdout -FullStdOutLogOutput "-abslog=$logs/content-engine.log" 2>&1 | tee "$logs/content.log"
  if [[ ! -s "$project_dir/Content/Maps/Graybox.umap" || ! -s "$project_dir/Content/Graybox/BP_GrayboxMatch.uasset" ]]; then
    printf 'Required map or match blueprint was not saved. Inspect %s.\n' "$logs" >&2
    exit 5
  fi
}

find_app() {
  if [[ ! -d "$archive" ]]; then return; fi
  /usr/bin/find "$archive" -type d -name FoldedFeather.app -print -quit
}

case "$mode" in
  prepare) prepare ;;
  editor)
    prepare
    open -a "$editor_app" "$project"
    ;;
  play)
    prepare
    "$editor" "$project" /Game/Maps/Graybox -game -windowed -ResX=1440 -ResY=900 -log
    ;;
  package)
    prepare
    /bin/bash "$uat" BuildCookRun "-project=$project" -platform=Mac -clientconfig=Development \
      -build -cook -map=Graybox -stage -pak -package -archive "-archivedirectory=$archive" \
      -unattended -nop4 -utf8output 2>&1 | tee "$logs/package.log"
    app="$(find_app)"
    if [[ -z "$app" ]]; then printf 'Packaging did not produce FoldedFeather.app\n' >&2; exit 6; fi
    printf 'Mac application: %s\n' "$app"
    ;;
  smoke)
    app="$(find_app)"
    if [[ -z "$app" ]]; then printf 'Run the package mode before smoke.\n' >&2; exit 6; fi
    exe_name="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$app/Contents/Info.plist")"
    exe="$app/Contents/MacOS/$exe_name"
    "$exe" -FeatherAuto -FeatherSeed=1 -unattended -nullrhi -nosound -nosplash \
      -stdout -FullStdOutLogOutput "-abslog=$logs/smoke-engine.log" 2>&1 | tee "$logs/smoke.log"
    if [[ ! -f "$logs/smoke-engine.log" ]] ||
      ! /usr/bin/fgrep -q '[FeatherSmoke] PASS ' "$logs/smoke-engine.log"; then
      printf 'No successful expedition marker in %s/smoke-engine.log\n' "$logs" >&2
      exit 7
    fi
    ;;
esac
