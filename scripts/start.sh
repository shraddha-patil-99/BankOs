#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
mkdir -p data logs
if [[ -S data/bankos.sock ]]; then
  if ./build/bankctl ping >/dev/null 2>&1; then
    echo "BankOS is already running. Use another terminal for ATM clients."
    exit 0
  fi
  rm -f data/bankos.sock
fi
exec ./build/bank-server
