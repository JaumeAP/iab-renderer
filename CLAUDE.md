# iab-renderer

The rules for building, testing and verifying this repository are in the `build-config-reference` skill of the `build-rules` plugin.

Build profile: macos-cmake

Mutation: sh -c 'tools/mutation.sh "${TMPDIR:-/tmp}/iab-renderer-mutation"'
Mutation paths: src/lib/
