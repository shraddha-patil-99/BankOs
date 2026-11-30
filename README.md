# BankOS — Beginner-Friendly OS Banking Project

BankOS is a small, educational banking and ATM system written in C++17 for Linux/Ubuntu/WSL. It demonstrates real operating-system concepts through a central bank server and multiple independent ATM client processes.

> **Educational project only.** Do not use real bank accounts, real PINs, or real money. This project uses a simple local demo PIN mechanism and is not a secure banking product.

## What you can do

- Run one central bank server.
- Open several ATM terminal processes at the same time.
- Create accounts and check balances.
- Deposit, withdraw, and transfer money.
- Maintain cash reserves for individual ATMs.
- View transaction history.
- Safely process concurrent requests without allowing a negative account balance.
- Prevent duplicate transaction IDs from applying twice.
- Write audit events in the background.

## OS concepts demonstrated

| OS concept | Where it appears |
|---|---|
| Processes | Each ATM is a separate Linux process; the bank server is another process. |
| Threads | The server handles concurrent ATM connections using threads. |
| Mutexes | Per-account locks protect concurrent changes to the same account. |
| Deadlock prevention | Transfers lock account IDs in sorted order, preventing circular lock ordering. |
| Semaphores | A counting POSIX semaphore limits simultaneous cash-dispensing critical sections to two. |
| IPC | ATMs and the bank server communicate using Unix Domain Sockets. |
| Producer-consumer | Transaction handlers enqueue audit messages; a logger thread consumes them. |
| Filesystem / persistence | SQLite stores account balances, ATM cash, and transaction history; audit output is written to a file. |
| Crash consistency | SQLite transactions and WAL journaling ensure account updates are committed atomically. |

## Requirements

- Ubuntu 20.04+ or WSL2 with Ubuntu
- g++ with C++17 support
- CMake 3.16+
- SQLite development headers
- Python 3 (for automated integration tests)

## Using the ZIP with Windows and WSL

1. Download `BankOS.zip` from the ChatGPT conversation into your Windows Downloads folder.
2. In Ubuntu/WSL, run `mkdir -p ~/projects && cd ~/projects && explorer.exe .`.
3. Drag `BankOS.zip` from Windows Downloads into the File Explorer window showing the Ubuntu `projects` folder.
4. Back in Ubuntu, run `unzip BankOS.zip && cd BankOS`.

## 1. Install dependencies

```bash
sudo apt update
sudo apt install -y build-essential cmake libsqlite3-dev python3
```

## 2. Build and test

From the BankOS folder:

```bash
chmod +x scripts/*.sh
./scripts/build.sh
```

The build script compiles the programs and runs the integration test. A successful build ends with `100% tests passed`.

## 3. Start the bank server

Open Terminal 1:

```bash
./scripts/start.sh
```

Keep this terminal open. On first run, BankOS creates a local database and these demo accounts:

| Account | Demo PIN | Opening balance |
|---|---:|---:|
| 1001 | 1111 | Rs 10,000 |
| 1002 | 2222 | Rs 5,000 |
| 1003 | 3333 | Rs 20,000 |

Demo ATMs ATM01, ATM02, and ATM03 each start with Rs 50,000 cash.

## 4. Open ATM terminals

Open separate Ubuntu terminal tabs/windows.

Terminal 2:

```bash
./build/bank-atm --id ATM01
```

Terminal 3:

```bash
./build/bank-atm --id ATM02
```

Terminal 4 (optional):

```bash
./build/bank-atm --id ATM03
```

Log in with one of the demo accounts above. The ATM menu is interactive and explains each operation.

## 5. Admin commands

Use a separate terminal, from the BankOS folder:

```bash
./build/bankctl ping
./build/bankctl accounts
./build/bankctl create-account 2001 2468 15000
./build/bankctl cash ATM01
./build/bankctl refill ATM01 10000
./build/bankctl history 1001 1111
```

Stop the server cleanly:

```bash
./build/bankctl stop
```

Or press Ctrl+C in the server terminal.

## A quick demonstration

1. Start the server.
2. Open ATM01 and ATM02 in two different terminals.
3. Log into both using account 1001 / PIN 1111.
4. Try to withdraw Rs 8,000 from both ATMs at nearly the same time.
5. Only one withdrawal can succeed because the account has Rs 10,000 and the account mutex plus SQLite transaction protects the shared balance.
6. Check account history using `./build/bankctl history 1001 1111`.

You can create a separate account with a larger balance if you want to test more withdrawals.

## Data files

- `data/bankos.db` — SQLite database
- `data/bankos.sock` — local IPC socket (created while the server runs)
- `logs/audit.log` — asynchronous audit log

These files are generated at runtime and are intentionally not included in the source ZIP.

## How the transaction code works

For a transfer, the server:

1. Acquires both account mutexes in sorted account-ID order.
2. Starts a SQLite `BEGIN IMMEDIATE` transaction.
3. Checks whether the transaction ID has already been processed.
4. Validates the PIN and source balance.
5. Debits the source and credits the destination.
6. Inserts the transaction record.
7. Commits all changes together.
8. Publishes an audit event for the logger thread.

If an error occurs before commit, SQLite rolls the transaction back. The account locks are released automatically when the operation leaves scope.

## Limitations and security notes

- This is a single-machine educational system, not an internet-facing bank.
- Demo PINs are stored as plain text to keep the project focused on OS mechanisms. Never use real credentials.
- The Unix socket is restricted to the current local user (mode 0600), but this is not a complete security model.
- The server uses a thread per connected ATM request. It is intended for a small class project, not production-scale traffic.
- The cash-dispenser semaphore models two simultaneous dispensing slots. Actual cash hardware is not connected.
- SQLite serializes write transactions. The per-account mutexes are included to demonstrate application-level synchronization and ordered locking.
- The audit file is an asynchronous convenience log. The SQLite transaction table is the authoritative record.
- This project does not implement real bank authentication, encryption, networking over the internet, or regulatory controls.

## Suggested viva topics

1. Why is an account mutex necessary?
2. What race condition can occur without synchronization?
3. How does sorted account locking prevent deadlock?
4. Why does a transfer need an atomic database transaction?
5. What is the producer-consumer problem in the audit logger?
6. Why is a semaphore suitable for a limited number of cash dispensers?
7. How do Unix Domain Sockets provide IPC?
8. What is the role of SQLite WAL mode?

## License

Educational use. Adapt freely for your Operating Systems course, while clearly documenting any modifications.
