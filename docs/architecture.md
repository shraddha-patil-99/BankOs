# BankOS Architecture

```mermaid
flowchart TB
  A1[ATM 01 process] --> S[Unix Domain Socket]
  A2[ATM 02 process] --> S
  A3[ATM 03 process] --> S
  S --> B[Bank Server]
  B --> T[Transaction Handler Threads]
  T --> L[Account Lock Manager]
  T --> D[(SQLite Database)]
  T --> Q[Audit Event Queue]
  Q --> G[Audit Logger Thread]
  G --> F[logs/audit.log]
```

## Processes and threads

The bank server is a Linux process. Each ATM client is a separate process. The server accepts each socket connection and runs its request handler in a separate thread. The small educational workload is suited to this straightforward thread-per-request design.

## Transaction locking

Each account has an associated mutex. A one-account operation locks that account. A transfer locks both account IDs in lexicographical order, so two transfers that touch the same pair of accounts acquire the locks in the same order. This removes the circular-wait condition caused by opposite lock ordering.

SQLite `BEGIN IMMEDIATE` then starts a write transaction. Both balance updates and the transaction record are committed together.

## ATM cash

Each ATM has a cash balance in SQLite. Withdrawals check both the customer's balance and the selected ATM's cash. A process-local POSIX counting semaphore represents two cash-dispensing slots.

## Audit producer-consumer

After a successful database commit, the transaction handler publishes an audit message to a bounded-by-memory queue protected by a mutex and condition variable. A background logger thread consumes the messages and appends them to the audit log. The SQLite transaction table remains the authoritative transaction history.
