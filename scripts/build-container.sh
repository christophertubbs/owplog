#!/usr/bin/env bash
###############################################################################
#
#   Create a container that produces an environment that the CI environment
#   will see
#
###############################################################################

set -euo pipefail

# Ensure paths are relative to the repository root
cd "$(git rev-parse --show-toplevel)"

# Create a temporary build context and remove it upon exit
CONTEXT="$(mktemp -d)"
trap 'rm -rf -- "$CONTEXT"' EXIT

# Copy tracked files using their current working-tree contents
git ls-files -z |
    tar --null --no-recursion -T - -cf - |
    tar --verbose -xf - -C "$CONTEXT"

# Build using only the selected files, overriding ignore rules
podman build \
    --layers \
    --force-rm \
    --ignorefile /dev/null \
    -t owplog-ci \
    -f "${CONTEXT}/Containerfile" \
    "${CONTEXT}"