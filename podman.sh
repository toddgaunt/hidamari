#!/bin/sh
# See LICENSE file for copyright and license details.
# Build and run hidamari, or one of the apso programs, in a container. Only
# podman is needed on the host.
#
# usage: ./podman.sh [hidamari | hidamari-pso | apso-tool | apso-tool-vis] [args...]
set -e
cd "$(dirname "$0")"

case "$1" in
-h|help)
	cat <<EOF
usage: $0 [hidamari | hidamari-pso | apso-tool | apso-tool-vis] [args...]

Build the container image, then run one of its programs (hidamari by default):
	hidamari                          play the game
	hidamari-pso <particles> <iters>  train the AI weights
	apso-tool <particles> <iters>     run the apso example
	apso-tool-vis <particles>         watch the swarm, click to move the target
EOF
	exit 0;;
esac

podman build -t hidamari .

set -- --rm --network none --userns keep-id --security-opt label=disable \
	-e HOME=/tmp hidamari "$@"
[ -e /dev/dri ] && set -- --device /dev/dri "$@"
if [ -n "$WAYLAND_DISPLAY" ]; then
	set -- -e SDL_VIDEODRIVER=wayland -e XDG_RUNTIME_DIR=/tmp \
		-e WAYLAND_DISPLAY=wayland-0 \
		-v "$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY:/tmp/wayland-0" "$@"
else
	set -- -e SDL_VIDEODRIVER=x11 -e DISPLAY \
		-v /tmp/.X11-unix:/tmp/.X11-unix "$@"
	[ -n "$XAUTHORITY" ] && set -- -e XAUTHORITY=/tmp/.Xauthority \
		-v "$XAUTHORITY:/tmp/.Xauthority:ro" "$@"
fi
exec podman run "$@"
