#!/usr/bin/env sh
# Build the per-job sandbox image used by the backend's docker executor.
# Rebuild after changing anything under compiler/ so jobs use the new cminorcc.
set -eu
cd "$(dirname "$0")/.."
docker build -f Dockerfile.runner -t "${CMINOR_RUNNER_IMAGE:-cminor-runner:local}" .
docker run --rm --network none "${CMINOR_RUNNER_IMAGE:-cminor-runner:local}" cminorcc --version
