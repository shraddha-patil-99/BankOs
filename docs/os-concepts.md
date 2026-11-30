# OS Concepts in BankOS

## Process management

The bank server and each ATM client are separate processes. The user launches ATM instances as independent executables. The operating system schedules these processes and manages their resources.

## Threads and concurrency

The server creates a handler thread for each accepted client connection. Requests from multiple ATM processes can therefore be in progress concurrently.

## Mutex synchronization

Per-account mutexes protect critical sections that read and update the same account. Transfers acquire two account locks in sorted ID order to prevent circular wait.

## Semaphores

A POSIX counting semaphore with an initial value of two models two available cash-dispensing slots. A withdrawal must acquire a slot before entering the simulated dispense section and releases it afterward.

## IPC

ATMs communicate with the bank server through Unix Domain Sockets. This is local inter-process communication and does not require a network connection.

## Producer-consumer

Transaction handlers produce audit events. A dedicated logger thread consumes those events and writes them to a file. A mutex protects the queue and a condition variable wakes the logger when work is available.

## Atomicity and recovery

A money transfer changes two account balances. SQLite transactions ensure that both changes and the transaction row commit together or are rolled back together. SQLite WAL journaling supports database recovery after an interrupted process.

## Scope note

BankOS demonstrates application-level OS concepts; it does not replace the Linux scheduler, virtual-memory manager, filesystem, or kernel synchronization primitives.
