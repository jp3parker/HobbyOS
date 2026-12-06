#!/bin/sh
set -eu
cd "$(CDPATH= cd "$(dirname "$0")" && pwd)"
exec "${MAKE:-make}" headers "$@"
