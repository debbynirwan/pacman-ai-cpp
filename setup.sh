#!/bin/bash

IMAGE=pacman-ai-cpp:latest

run_on_mac()
{
    echo "Setting up on Mac OS..."

    if ! XHOST=$(PATH="${PATH}:/opt/X11/bin" command -v xhost); then
        echo "xhost not found, please install XQuartz: https://www.xquartz.org/"
        exit 1
    fi

    # Containers reach XQuartz through Docker, which connects from localhost.
    ACCESS=localhost
    export DISPLAY=host.docker.internal:0
    XHOST_DISPLAY=:0
}

run_on_linux()
{
    echo "Setting up on Linux..."

    XHOST=xhost
    ACCESS=local:
    XHOST_DISPLAY=${DISPLAY}
    DOCKER_ARGS=(--volume /tmp/.X11-unix/:/tmp/.X11-unix:ro --network host)
}

DOCKER_ARGS=()
OS=$(uname -s)

if [[ ${OS} == "Darwin" ]]; then
    run_on_mac
elif [[ ${OS} == "Linux" ]]; then
    run_on_linux
else
    echo "Unsupported Os ${OS}"
    exit 1
fi

if ! docker image inspect "${IMAGE}" > /dev/null 2>&1; then
    echo "Docker image ${IMAGE} not found, please build it first (see README.md)"
    exit 1
fi

# Only allow access to the display while the container is running.
DISPLAY=${XHOST_DISPLAY} "${XHOST}" "+${ACCESS}"
trap 'DISPLAY=${XHOST_DISPLAY} "${XHOST}" "-${ACCESS}"' EXIT

docker run --rm -it --mount "type=bind,src=${PWD},dst=/work" --env "DISPLAY=${DISPLAY}" \
        "${DOCKER_ARGS[@]}" "${IMAGE}"
