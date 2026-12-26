import hashlib
import json
import signal
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FIXTURES = ROOT / "tests" / "fixtures"
RESULTS = ROOT / "build" / "test-results"

TEST_CASES = [
    ("empty_file", "empty.bin", []),
    ("normal_transfer", "kathara_8k.bin", []),
    ("data_loss", "kathara_8k.bin", [
        "--drop-data", "1"
    ]),
    ("ack_loss", "kathara_8k.bin", [
        "--drop-ack", "1"
    ]),
    ("packet_delay", "kathara_8k.bin", [
        "--delay-data", "1",
        "--delay-ms", "200"
    ]),
    ("packet_duplication", "kathara_8k.bin", [
        "--duplicate-data", "1"
    ]),
    ("packet_corruption", "kathara_8k.bin", [
        "--corrupt-data", "1"
    ]),
    ("combined_faults", "kathara_8k.bin", [
        "--drop-data", "1",
        "--drop-ack", "2",
        "--delay-data", "3",
        "--delay-ms", "200",
        "--duplicate-data", "4",
        "--corrupt-data", "5"
    ]),
]


def allocate_ports():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as first:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as second:
            first.bind(("127.0.0.1", 0))
            second.bind(("127.0.0.1", 0))

            return (
                first.getsockname()[1],
                second.getsockname()[1]
            )


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def stop_process(process):
    if process is None or process.poll() is not None:
        return

    process.send_signal(signal.SIGINT)

    try:
        process.wait(timeout=2)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()


def wait_ready(process, log_path, marker, timeout=5):
    deadline = time.monotonic() + timeout

    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError(
                f"Process exited during startup: {log_path}"
            )

        if marker in log_path.read_text(errors="replace"):
            return

        time.sleep(0.05)

    raise RuntimeError(f"Startup timed out: {log_path}")


def expected_fault_counts(options):
    return {
        "DROPPED": (
            int("--drop-data" in options)
            + int("--drop-ack" in options)
        ),
        "DELAYED": int("--delay-data" in options),
        "DUPLICATED": int("--duplicate-data" in options),
        "CORRUPTED": int("--corrupt-data" in options),
    }


def run_case(name, fixture, options):
    case_dir = RESULTS / name
    case_dir.mkdir(parents=True, exist_ok=True)

    input_file = FIXTURES / fixture

    receiver_port, relay_port = allocate_ports()

    receiver = None
    relay = None
    sender = None

    result = {
        "name": name,
        "status": "FAIL",
        "duration_seconds": None,
        "sender_exit": None,
        "receiver_exit": None,
        "input_sha256": None,
        "output_sha256": None,
        "error": None,
    }

    with tempfile.TemporaryDirectory() as temp:
        output_file = Path(temp) / "output.bin"

        receiver_log = case_dir / "receiver.log"
        relay_log = case_dir / "relay.log"
        sender_log = case_dir / "sender.log"

        with (
            receiver_log.open("w") as recv_out,
            relay_log.open("w") as relay_out,
            sender_log.open("w") as send_out,
        ):
            try:
                receiver = subprocess.Popen(
                    [
                        "stdbuf", "-oL", "-eL",
                        str(ROOT / "fielddrop-recv"),
                        str(output_file),
                        str(receiver_port),
                    ],
                    stdout=recv_out,
                    stderr=subprocess.STDOUT,
                    cwd=ROOT,
                )

                wait_ready(
                    receiver,
                    receiver_log,
                    "Receiver listening"
                )

                relay = subprocess.Popen(
                    [
                        sys.executable,
                        str(ROOT / "tools" / "udp_relay.py"),
                        "--listen-port", str(relay_port),
                        "--receiver-port", str(receiver_port),
                        *options,
                    ],
                    stdout=relay_out,
                    stderr=subprocess.STDOUT,
                    cwd=ROOT,
                )

                wait_ready(
                    relay,
                    relay_log,
                    "Relay listening"
                )

                start = time.monotonic()

                sender = subprocess.Popen(
                    [
                        str(ROOT / "fielddrop-send"),
                        str(input_file),
                        "127.0.0.1",
                        str(relay_port),
                    ],
                    stdout=send_out,
                    stderr=subprocess.STDOUT,
                    cwd=ROOT,
                )

                result["sender_exit"] = sender.wait(timeout=30)

                result["duration_seconds"] = round(
                    time.monotonic() - start, 3
                )

                result["receiver_exit"] = receiver.wait(
                    timeout=20
                )

                if result["sender_exit"] != 0:
                    raise RuntimeError("Sender failed")

                if result["receiver_exit"] != 0:
                    raise RuntimeError("Receiver failed")

                if not output_file.exists():
                    raise RuntimeError("Output file missing")

                result["input_sha256"] = sha256(input_file)
                result["output_sha256"] = sha256(output_file)

                if (
                    result["input_sha256"]
                    != result["output_sha256"]
                ):
                    raise RuntimeError("SHA-256 mismatch")

                if input_file.read_bytes() != output_file.read_bytes():
                    raise RuntimeError("Binary comparison failed")

                relay_text = relay_log.read_text(
                    errors="replace"
                )

                for event, expected in expected_fault_counts(
                    options
                ).items():
                    actual = sum(
                        f"] {event} " in line
                        for line in relay_text.splitlines()
                    )

                    if actual != expected:
                        raise RuntimeError(
                            f"{event}: expected {expected}, "
                            f"observed {actual}"
                        )

                result["status"] = "PASS"

            except Exception as error:
                result["error"] = str(error)

            finally:
                stop_process(sender)
                stop_process(receiver)
                stop_process(relay)

    (case_dir / "result.json").write_text(
        json.dumps(result, indent=2) + "\n"
    )

    return result


def main():
    RESULTS.mkdir(parents=True, exist_ok=True)

    print("Building FieldDrop...")
    subprocess.run(["make"], cwd=ROOT, check=True)

    print("\n=== FieldDrop Automated Network Tests ===\n")

    results = []

    for name, fixture, options in TEST_CASES:
        print(f"Running {name}...", flush=True)

        result = run_case(name, fixture, options)
        results.append(result)

        duration = result["duration_seconds"]

        print(
            f"  {result['status']} | "
            f"Duration: {duration}s",
            flush=True
        )

        if result["error"]:
            print(f"  Error: {result['error']}")

    passed = sum(
        result["status"] == "PASS"
        for result in results
    )

    summary = {
        "total": len(results),
        "passed": passed,
        "failed": len(results) - passed,
        "tests": results,
    }

    (RESULTS / "summary.json").write_text(
        json.dumps(summary, indent=2) + "\n"
    )

    print("\n=== Test Summary ===")
    print(f"Total:  {len(results)}")
    print(f"Passed: {passed}")
    print(f"Failed: {len(results) - passed}")
    print(f"Logs:   {RESULTS}")

    return 0 if passed == len(results) else 1


if __name__ == "__main__":
    sys.exit(main())
