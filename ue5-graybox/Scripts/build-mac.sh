#!/usr/bin/env bash
set -euo pipefail

usage() {
  printf '%s\n' 'Usage: bash Scripts/build-mac.sh [doctor|prepare|editor|play|package|smoke [path/to/FoldedFeather.app]]' \
    'Set UE_ROOT to the installed UE folder if it differs from /Users/Shared/Epic Games/UE_5.6.'
}

mode="${1:-prepare}"
case "$mode" in
  -h|--help) usage; exit 0 ;;
  doctor|prepare|editor|play|package|smoke) ;;
  *) usage >&2; exit 2 ;;
esac
if [[ "$(uname -s)" != Darwin ]]; then
  printf 'Mac build unavailable on %s (%s). Use a Mac with UE5 and Xcode for builds.\n' "$(uname -s)" "$(uname -m)" >&2
  exit 3
fi

project_dir="$(cd "$(dirname "$0")/.." && pwd)"
logs="$project_dir/Saved/FeatherBuild"
smoke_script="$project_dir/Scripts/run-app-smoke.py"

content_digest() {
  python3 "$smoke_script" --fingerprint-content "$project_dir/Content"
}

if [[ "$mode" == smoke ]]; then
  app="${2:-}"
  if [[ -z "$app" && -s "$logs/latest-package.txt" ]]; then
    IFS= read -r app < "$logs/latest-package.txt"
  fi
  if [[ -z "$app" ]]; then
    printf 'Run package first or give smoke the archived .app path.\n' >&2
    exit 6
  fi
  source="$(git -C "$project_dir" rev-parse --verify HEAD)"
  content="$(content_digest)"
  exec python3 "$smoke_script" "$app" "$logs" \
    --expect-source "$source" --content-sha256 "$content" --timeout "${FEATHER_SMOKE_TIMEOUT:-120}"
fi

project="$project_dir/FoldedFeather.uproject"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.6}"
editor_app="$engine/Engine/Binaries/Mac/UnrealEditor.app"
editor="$editor_app/Contents/MacOS/UnrealEditor"
build="$engine/Engine/Build/BatchFiles/Mac/Build.sh"
uat="$engine/Engine/Build/BatchFiles/RunUAT.sh"
version="$engine/Engine/Build/Build.version"
archive="$project_dir/BuildOutput/Mac"

sw_vers
printf 'Host architecture: %s\n' "$(uname -m)"
df -h "$project_dir"

if [[ ! -x "$editor" || ! -f "$build" || ! -f "$uat" || ! -f "$version" ]]; then
  printf 'UE installation not found under %s. Set UE_ROOT to the UE folder above Engine/.\n' "$engine" >&2
  exit 4
fi
cat "$version"
major="$(plutil -extract MajorVersion raw -o - "$version")"
minor="$(plutil -extract MinorVersion raw -o - "$version")"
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

package_source() {
  local revision changes
  revision="$(git -C "$project_dir" rev-parse --verify HEAD)" || return
  changes="$(git -C "$project_dir" status --porcelain --untracked-files=all -- Source Config Plugins Content/Rules FoldedFeather.uproject)" || return
  if [[ -n "$changes" ]] || ! git -C "$project_dir" diff --quiet HEAD -- .; then
    printf 'Commit graybox source changes before recording a package build.\n' >&2
    return 8
  fi
  printf '%s\n' "$revision"
}

prepare() {
  /bin/bash "$build" FoldedFeatherEditor Mac Development "-Project=$project" -WaitMutex 2>&1 | tee "$logs/ubt-editor.log"
  "$editor" "$project" -run=FeatherBuildContent -unattended -nop4 -nosplash -nullrhi \
    -stdout -FullStdOutLogOutput "-abslog=$logs/content-engine.log" 2>&1 | tee "$logs/content.log"
  if [[ ! -s "$project_dir/Content/Maps/Graybox.umap" || ! -s "$project_dir/Content/Graybox/BP_GrayboxMatch.uasset" ]]; then
    printf 'Required map or match blueprint was not saved. Inspect %s.\n' "$logs" >&2
    exit 5
  fi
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
    source="$(package_source)"
    prepare
    content="$(content_digest)"
    mkdir -p "$archive"
    package_dir="$(mktemp -d "$archive/build.XXXXXX")"
    /bin/bash "$uat" BuildCookRun "-project=$project" -platform=Mac -clientconfig=Development \
      -build -cook -map=Graybox -stage -pak -package -archive "-archivedirectory=$package_dir" \
      -unattended -nop4 -utf8output 2>&1 | tee "$logs/package.log"
    app="$(/usr/bin/find "$package_dir" -type d -name FoldedFeather.app -print -quit)"
    if [[ -z "$app" ]]; then
      printf 'Packaging did not produce FoldedFeather.app in %s.\n' "$package_dir" >&2
      exit 6
    fi
    current_source="$(package_source)"
    if [[ "$current_source" != "$source" ]]; then
      printf 'Source revision changed during packaging.\n' >&2
      exit 8
    fi
    current_content="$(content_digest)"
    if [[ "$current_content" != "$content" ]]; then
      printf 'Project Content changed during packaging.\n' >&2
      exit 8
    fi
    python3 "$smoke_script" "$app" "$logs" --record-build "$source" --content-sha256 "$content"
    pointer="$(mktemp "$logs/latest-package.XXXXXX")"
    printf '%s\n' "$app" > "$pointer"
    mv "$pointer" "$logs/latest-package.txt"
    printf 'Mac application: %s\n' "$app"
    ;;
esac
