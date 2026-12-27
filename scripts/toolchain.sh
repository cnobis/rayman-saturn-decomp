#!/bin/bash
# Runs a command in the toolchain container, with the repository at /work. Set IMAGE to use another image.
# usage: scripts/toolchain.sh COMMAND [ARGUMENT...]
here="$(cd "$(dirname "$0")/.." && pwd)"

# The tag is a checksum of docker/, so a change there builds a new image.
if [ -z "${IMAGE:-}" ]; then
    IMAGE="rayman-saturn-toolchain:$(cat "$here"/docker/* | cksum | cut -d' ' -f1)"
    if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
        echo "toolchain: building the image $IMAGE. This takes about ten minutes." >&2
        docker build -t "$IMAGE" "$here/docker" >&2 || exit 1
    fi
fi

mounts=(-v "$here:/work")
# If data or data/disc is a symbolic link, its target has to exist in the container too.
for link in "$here/data" "$here/data/disc"; do
    if [ -L "$link" ]; then
        target="$(cd "$link" && pwd -P)" && mounts+=(-v "$target:$target:ro")
    fi
done
exec docker run --rm --user "$(id -u):$(id -g)" "${mounts[@]}" "$IMAGE" "$@"
