#!/bin/bash
# Configures and builds every format, then runs the tests.
#
#   scripts/build.sh                 native build in ./build
#   scripts/build.sh --universal     arm64 + x86_64 (macOS) in ./build-release, as shipped
#   scripts/build.sh --no-tests      skip the test run
set -euo pipefail
cd "$(dirname "$0")/.."

DIR=build
UNIVERSAL=OFF
TESTS=1
for arg in "$@"; do
    case "$arg" in
        --universal) UNIVERSAL=ON; DIR=build-release ;;
        --no-tests)  TESTS=0 ;;
        *) echo "Unknown option: $arg"; exit 2 ;;
    esac
done

GENERATOR=()
if command -v ninja > /dev/null 2>&1; then GENERATOR=(-G Ninja); fi

cmake -S . -B "$DIR" ${GENERATOR[@]+"${GENERATOR[@]}"} -DCMAKE_BUILD_TYPE=Release -DSOLITON_UNIVERSAL=$UNIVERSAL
cmake --build "$DIR" --config Release --parallel

if [ "$TESTS" = 1 ]; then
    (cd "$DIR" && ctest --output-on-failure -C Release)
fi

echo
echo "Built into $DIR/Soliton_artefacts/Release:"
ls "$DIR/Soliton_artefacts/Release" | grep -v '\.a$' | sed 's/^/    /'
echo "Install for this user with scripts/install-local.sh ${DIR}"
