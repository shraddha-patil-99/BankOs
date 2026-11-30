# BankOS — Operating Systems Project Report

## 1. Abstract
BankOS is an educational concurrent banking and ATM management system. A central Linux server handles requests from multiple independent ATM client processes. It demonstrates process-based IPC, multithreaded request handling, mutex synchronization, POSIX semaphores, deadlock prevention, producer-consumer logging, and atomic database transactions.

## 2. Problem Statement
Multiple ATM terminals may access and modify shared customer accounts concurrently. Without synchronization, simultaneous withdrawals or transfers can cause race conditions, incorrect balances, or inconsistent transaction records. The system must coordinate access to shared accounts and limited ATM cash resources.

## 3. Objectives
- Implement a central bank server and multiple independent ATM clients.
- Support balance inquiry, deposits, withdrawals, transfers, and transaction history.
- Preserve account consistency during concurrent requests.
- Demonstrate mutexes, semaphores, IPC, and producer-consumer synchronization.
- Prevent deadlock when transfers lock two accounts.
- Persist transactions and recover consistently after a server restart.

## 4. System Architecture
Insert the diagram from `architecture.md`. Explain the ATM clients, Unix socket server, transaction handler threads, account lock manager, SQLite database, and audit logger.

## 5. OS Concepts
Use `os-concepts.md` and `VIVA_QUESTIONS.md` to describe processes, threads, mutexes, semaphores, IPC, deadlock prevention, and producer-consumer logging.

## 6. Implementation
Describe the C++17 server, ATM client, admin CLI, SQLite schema, transaction protocol, account mutex ordering, cash-dispensing semaphore, and audit queue.

## 7. Test Cases and Results
Run `./scripts/build.sh` and attach the output. Also capture a manual demonstration with two ATM terminals. The integration test checks simultaneous withdrawals, atomic transfers, duplicate transaction IDs, PIN validation, ATM cash limits, opposite-direction transfers, transaction history, and clean server shutdown.

Record observed outputs and screenshots here. Do not write results that were not actually observed on the submission machine.

## 8. Limitations
BankOS is a local educational prototype. Demo PINs are stored as plain text, the cash dispenser is simulated, and the server is designed for a small workload rather than production use.

## 9. Conclusion
Summarize how synchronization and IPC protect shared banking resources under concurrent ATM activity.

## 10. Future Work
Possible extensions include PIN hashing, role-based admin authentication, a bounded thread pool, stronger audit durability, networked ATM terminals, and a graphical user interface.
