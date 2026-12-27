#!/bin/bash
# Builds both programs and compares them with the disc.
# usage: [JOBS=4] scripts/build.sh
cd "$(dirname "$0")/.." || exit 1
python3 -I tools/split.py || exit 1
scripts/toolchain.sh make -rs -j"${JOBS:-4}" programs || exit 1
python3 -I tools/match.py
