#!/usr/bin/env bash
set -e
export PATH=/mingw32/bin:/usr/bin:$PATH
cd "$(dirname "$0")"
exec cmake --build build-win32 "$@"
