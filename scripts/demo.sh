#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
./build/bankctl accounts
printf '\nOpen separate terminals and run:\n'
printf '  ./build/bank-atm --id ATM01\n'
printf '  ./build/bank-atm --id ATM02\n'
printf '  ./build/bank-atm --id ATM03\n'
