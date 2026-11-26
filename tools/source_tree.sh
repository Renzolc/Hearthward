#!/bin/bash
# Writes the complete corresponding source of the committed tree to $1:
# git HEAD (CMake project, vcpkg.json, src, tests, third_party, esp/tools scripts, docs) plus the
# CommonLibSSE-NG source the DLL was built against, under external/CommonLibSSE-NG.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DEST="$1"
CL="${COMMONLIB_PATH:-${AW_TOOLCHAIN:-/workspace/autowheel-tc}/external/CommonLibSSE-NG}"
mkdir -p "$DEST"
git -C "$ROOT" archive --format=tar HEAD | tar -x -C "$DEST"
mkdir -p "$DEST/external"
# Everything but editor/assistant notes and VCS metadata.
tar -C "$(dirname "$CL")" -cf - \
  --exclude='.git' --exclude='.claude' --exclude='.factory' --exclude='.cursorrules' --exclude='.cody.md' \
  --exclude='.aiderignore' --exclude='AGENTS.md' --exclude='CLAUDE.md' --exclude='COPILOT.md' --exclude='build' --exclude='__pycache__' \
  "$(basename "$CL")" | tar -x -C "$DEST/external"
[ "$(basename "$CL")" = CommonLibSSE-NG ] || mv "$DEST/external/$(basename "$CL")" "$DEST/external/CommonLibSSE-NG"
