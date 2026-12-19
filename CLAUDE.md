# iab-renderer

The rules for building, testing and verifying this repository are in the `build-config-reference` skill of the `build-rules` plugin.

Build profile: macos-cmake
Neutral profile: portable

Author: Jaume Puig <67775269+JaumeAP@users.noreply.github.com>
Authorship since: 4d1dc170140d390970812e168ec44c8cdebe8b49
Test glob: \*Test.cpp, \*Tests.cpp, \*\_CheckParameters.cpp

Mutation: sh -c 'tools/mutation.sh "${TMPDIR:-/tmp}/iab-renderer-mutation"'
Mutation paths: src/lib/
