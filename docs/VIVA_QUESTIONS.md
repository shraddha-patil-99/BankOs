# BankOS — Viva Questions and Short Answers

## 1. Why do we need a mutex for an account?
Multiple ATMs may try to update the same account at once. A mutex makes the balance update a critical section, preventing lost updates and incorrect balances.

## 2. What race condition could happen without a mutex?
If the account has Rs 10,000, ATM A and ATM B might both read Rs 10,000 before either writes. Both could approve withdrawals that together exceed the available balance. Synchronization ensures the second transaction sees the updated balance.

## 3. Why does a transfer lock two accounts?
A transfer changes both the source and destination balances. Locking both accounts protects the complete operation from conflicting transactions.

## 4. How does BankOS prevent deadlock during a transfer?
It sorts the account IDs and acquires the locks in ascending order. Every transfer follows the same global lock order, so two opposite-direction transfers cannot form a circular wait through reversed lock ordering.

## 5. What is the purpose of the semaphore?
The POSIX counting semaphore represents two available cash-dispensing slots. At most two withdrawal handlers can be in the simulated dispensing section at once.

## 6. What IPC mechanism is used?
Unix Domain Sockets. They allow local ATM processes to send requests to the bank server without using a network interface.

## 7. Where is the producer-consumer problem used?
Transaction handlers produce audit events and put them into a queue. A separate logger thread consumes those events and appends them to the audit file.

## 8. Why use SQLite transactions?
A transfer must debit one account and credit another as a single atomic operation. SQLite commits both updates and the transaction record together, or rolls them all back.

## 9. What is idempotency in BankOS?
Every money operation has a unique transaction ID. If the same request is sent again with the same ID, BankOS recognizes it and does not apply the money movement twice.

## 10. Why is SQLite WAL enabled?
Write-Ahead Logging records changes in a log before checkpointing them into the main database. It supports recovery after an interrupted server process and allows readers while a write is in progress.

## 11. Why do we have a separate ATM cash balance?
A customer's account can have enough money while a particular ATM does not have enough physical cash. Both balances must be checked before approving a withdrawal.

## 12. Is this a real banking product?
No. It is an educational Operating Systems project. It uses demo PINs and local IPC and does not implement production banking security, encryption, network protocols, or regulatory requirements.
