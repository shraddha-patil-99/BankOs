# BankOS Build and Test Status

Build tested in the current Linux environment using GCC 14.2, CMake 3.31, SQLite 3.46, and C++17.

Command used:

```bash
./scripts/build.sh
```

Result:

```text
100% tests passed, 0 tests failed out of 1
```

The single CTest integration group includes checks for:

- Server startup and ping
- Concurrent withdrawals: ten requests of Rs 2,000 against a Rs 10,000 account; exactly five succeed
- Deposit and duplicate-deposit protection
- Insufficient-balance rejection
- Atomic transfer and duplicate-transfer protection
- Wrong PIN rejection
- ATM cash-limit rejection
- Concurrent transfers in opposite directions
- Transaction history and account listing
- Audit log output
- Clean server shutdown

A separate interactive ATM smoke test was also run: account 1001 logged in, withdrew Rs 1,000, viewed history, and logged out. The persisted balance and audit entry were checked.

This is an educational local Linux project. The cash dispenser is simulated with a POSIX semaphore; no physical ATM hardware is connected.
