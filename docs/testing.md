# BankOS Test Plan

Run all automated checks with:

```bash
./scripts/build.sh
```

The integration test uses a temporary database and temporary Unix socket so it does not change your demo data.

It checks:

1. Server startup and ping.
2. Account creation.
3. Ten simultaneous Rs 2,000 withdrawals against a Rs 10,000 balance — exactly five must succeed.
4. Transfer updates both accounts.
5. Repeating a transaction ID does not apply the transfer twice.
6. Incorrect PIN is rejected.
7. A withdrawal larger than the ATM's cash balance is rejected.
8. Opposite-direction concurrent transfers finish and preserve the balances.
9. Account history and account listing work.
10. Server stops cleanly.

Manual demonstration:

- Open two ATM terminals.
- Log into the same account from both.
- Attempt competing withdrawals.
- Perform a transfer in each direction between two accounts.
- Check balances and transaction history with `bankctl`.
