#!/usr/bin/env bash
# Read-only PS5Upload MCP preflight. The former FTP path is disabled.
set -euo pipefail
case "${1:-}" in
    --check|--verify) [[ $# == 1 ]] || exit 2 ;;
    *) echo "usage: bash scripts/deploy.sh --check | --verify (read only). See docs/DEPLOY.md." >&2; exit 2 ;;
esac
args=()
if [[ $1 == --verify ]]; then args+=(--verify); fi
exec python3 -B "$(dirname -- "${BASH_SOURCE[0]}")/check-deploy.py" "${args[@]}"
