# BankOS — Simple Demonstration Guide

## Before the demo

Build the project:

```bash
./scripts/build.sh
```

## Start the bank server

Terminal 1:

```bash
./scripts/start.sh
```

## Start two ATM clients

Terminal 2:

```bash
./build/bank-atm --id ATM01
```

Terminal 3:

```bash
./build/bank-atm --id ATM02
```

Use the demo login `1001` / `1111` in both ATM windows.

## Demonstrate a concurrent withdrawal

The demo account starts with Rs 10,000. From ATM01 and ATM02, try to withdraw Rs 8,000 at nearly the same time. The account mutex and database transaction ensure that only one withdrawal can spend that balance. The other request should be declined for insufficient funds.

## Demonstrate a transfer

Log into account 1001 and choose Transfer. Use destination account 1002 and enter an amount such as Rs 500. Then log into account 1002 using PIN 2222 and check its balance.

## Admin commands

From another terminal:

```bash
./build/bankctl accounts
./build/bankctl cash ATM01
./build/bankctl history 1001 1111
```

Stop the server:

```bash
./build/bankctl stop
```
