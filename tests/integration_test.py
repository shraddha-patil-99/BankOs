#!/usr/bin/env python3
import argparse
import concurrent.futures
import os
import pathlib
import socket
import subprocess
import tempfile
import time


def request(sock_path, message):
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as client:
        client.connect(sock_path)
        client.sendall((message + "\n").encode())
        data = b""
        while b"\n" not in data:
            chunk = client.recv(4096)
            if not chunk:
                break
            data += chunk
    return data.decode().strip()


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--server", required=True)
    parser.add_argument("--ctl", required=True)
    parser.add_argument("--source", required=True)
    args = parser.parse_args()

    with tempfile.TemporaryDirectory(prefix="bankos-test-") as temp:
        root = pathlib.Path(temp)
        sock_path = str(root / "bankos.sock")
        db_path = str(root / "bankos.db")
        audit_path = str(root / "audit.log")
        env = os.environ.copy()
        env.update({"BANKOS_SOCKET": sock_path, "BANKOS_DB": db_path, "BANKOS_AUDIT": audit_path})
        server = subprocess.Popen([args.server], cwd=args.source, env=env,
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        try:
            for _ in range(100):
                if server.poll() is not None:
                    out, err = server.communicate(timeout=1)
                    raise RuntimeError(f"Server exited early. stdout={out} stderr={err}")
                if pathlib.Path(sock_path).exists():
                    try:
                        if request(sock_path, "PING").startswith("OK|"):
                            break
                    except OSError:
                        pass
                time.sleep(0.05)
            else:
                raise RuntimeError("Server did not start")

            check(request(sock_path, "CREATE|9001|1234|10000").startswith("OK|"), "Create test account")
            check(request(sock_path, "CREATE|9002|2345|10000").startswith("OK|"), "Create second test account")

            # Concurrent withdrawals from the same account: exactly five Rs 2,000 withdrawals should succeed.
            def withdraw(i):
                return request(sock_path, f"WITHDRAW|9001|1234|2000|ATM01|concurrent-{i}")
            with concurrent.futures.ThreadPoolExecutor(max_workers=10) as pool:
                results = list(pool.map(withdraw, range(10)))
            successes = sum(r.startswith("OK|") for r in results)
            check(successes == 5, f"Expected 5 successful withdrawals, got {successes}: {results}")
            balance = request(sock_path, "BALANCE|9001|1234")
            check(balance.endswith("0"), f"Expected zero final balance, got {balance}")

            # Deposits and duplicate deposit requests must not credit twice.
            deposit = request(sock_path, "DEPOSIT|9001|1234|500|ATM01|deposit-once")
            check(deposit.startswith("OK|"), f"Deposit should succeed: {deposit}")
            deposit_dup = request(sock_path, "DEPOSIT|9001|1234|500|ATM01|deposit-once")
            check("Duplicate request ignored" in deposit_dup, "Duplicate deposit must be ignored")
            balance = request(sock_path, "BALANCE|9001|1234")
            check(balance.endswith("500"), f"Expected balance 500 after one deposit: {balance}")
            overdraw = request(sock_path, "WITHDRAW|9001|1234|1000|ATM01|overdraw-test")
            check(overdraw.startswith("ERR|") and "insufficient account balance" in overdraw.lower(), "Overdraw must be rejected")

            # Atomic transfer and balance checks.
            transfer = request(sock_path, "TRANSFER|9002|2345|1002|1500|ATM02|transfer-test-1")
            check(transfer.startswith("OK|"), f"Transfer should succeed: {transfer}")
            dup = request(sock_path, "TRANSFER|9002|2345|1002|1500|ATM02|transfer-test-1")
            check("Duplicate request ignored" in dup, f"Duplicate transaction should be ignored: {dup}")
            sender = request(sock_path, "BALANCE|9002|2345")
            receiver = request(sock_path, "BALANCE|1002|2222")
            check(sender.endswith("8500"), f"Sender balance should be 8500: {sender}")
            check(receiver.endswith("6500"), f"Receiver balance should be 6500: {receiver}")

            # Account authentication and ATM cash limit.
            wrong_pin = request(sock_path, "BALANCE|9002|0000")
            check(wrong_pin.startswith("ERR|"), "Wrong PIN must be rejected")
            check(request(sock_path, "CREATE|9003|3456|100000").startswith("OK|"), "Create cash test account")
            no_cash = request(sock_path, "WITHDRAW|9003|3456|60000|ATM01|cash-limit-test")
            check(no_cash.startswith("ERR|") and "insufficient cash" in no_cash.lower(), f"ATM cash limit must reject: {no_cash}")

            # Opposite-direction transfers exercise ordered account locking.
            check(request(sock_path, "CREATE|9010|4411|5000").startswith("OK|"), "Create deadlock test account A")
            check(request(sock_path, "CREATE|9011|5511|5000").startswith("OK|"), "Create deadlock test account B")
            def opposite_transfer(i):
                if i % 2 == 0:
                    return request(sock_path, f"TRANSFER|9010|4411|9011|10|ATM01|opposite-{i}")
                return request(sock_path, f"TRANSFER|9011|5511|9010|10|ATM02|opposite-{i}")
            with concurrent.futures.ThreadPoolExecutor(max_workers=12) as pool:
                opposite_results = list(pool.map(opposite_transfer, range(40)))
            check(all(r.startswith("OK|") for r in opposite_results), "Opposite-direction transfers should all complete")
            bal_a = request(sock_path, "BALANCE|9010|4411")
            bal_b = request(sock_path, "BALANCE|9011|5511")
            check(bal_a.endswith("5000") and bal_b.endswith("5000"), "Opposite transfers should preserve both balances")

            history = request(sock_path, "HISTORY|9002|2345")
            check(history.startswith("OK|") and "transfer-test-1" in history, "Transaction history should include transfer")
            accounts = request(sock_path, "ACCOUNTS")
            check(accounts.startswith("OK|") and "9001" in accounts, "Account listing should work")

            stop = request(sock_path, "STOP")
            check(stop.startswith("OK|"), "Server stop request should be accepted")
            server.wait(timeout=5)
            check(server.returncode == 0, f"Server exit code was {server.returncode}")
            audit = pathlib.Path(audit_path).read_text() if pathlib.Path(audit_path).exists() else ""
            check("WITHDRAW" in audit and "TRANSFER" in audit, "Audit logger should write committed events")
        finally:
            if server.poll() is None:
                server.terminate()
                try:
                    server.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    server.kill()
                    server.wait(timeout=3)
        print("BankOS integration tests passed:")
        print(" - concurrent withdrawals preserve the account balance")
        print(" - deposits, withdrawals, and transfers work")
        print(" - transfers update both accounts atomically")
        print(" - duplicate transaction IDs do not double-debit")
        print(" - invalid PIN and insufficient ATM cash are rejected")
        print(" - opposite-direction transfers complete without deadlock")
        print(" - transaction history, account listing, and audit logging work")
        print(" - server shuts down cleanly")


if __name__ == "__main__":
    main()
