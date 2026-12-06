#!/bin/sh
# Point this clone's git hooks at the versioned .githooks folder. Run once per clone.
# Writes only the local repository configuration (core.hooksPath).

set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
git -C "$root" config core.hooksPath .githooks
chmod +x "$root/.githooks/pre-commit" "$root/tools/check.sh"
echo "core.hooksPath set to .githooks; pre-commit runs tools/check.sh --full"
