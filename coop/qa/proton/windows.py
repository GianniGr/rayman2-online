"""Run inside the bundle's Windows Python with the actual released co-op modules."""
import json
import socket
import subprocess
import sys
from pathlib import Path

import traceback

import launch


def check_slots():
    assert launch.check_files() == "32cbb8e22617"
    result = subprocess.run([sys.executable, "-B", "launch.py", "--launcher-v1", "slots"],
                            capture_output=True, text=True, timeout=25)
    print(result)
    result.check_returncode()
    assert json.loads(result.stdout) == [{"State": "new"}] * 3, result
    print("SLOTS_OK")


def check_tcp():
    from net.menu_host import host_addresses
    assert "127.0.0.1" in host_addresses(Path.cwd())
    with socket.socket() as listener:
        listener.bind(("127.0.0.1", 0))
        listener.settimeout(8)
        listener.listen()
        with socket.create_connection(listener.getsockname(), timeout=8) as client:
            conn, _ = listener.accept()
            with conn:
                conn.settimeout(8)
                client.sendall(b"hello")
                assert conn.makefile("rb").read(5) == b"hello"
                conn.sendall(b"ok")
                assert client.makefile("rb").read(2) == b"ok"
    print("TCP_OK")


def check_jobs():
    from net.host import start_engine
    from net.menu_host import ServerJob
    child = start_engine([sys.executable, "-c", "print(42)"], stdout=subprocess.PIPE)
    assert child.communicate(timeout=10)[0].strip() == b"42" and child.returncode == 0
    child = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)"])
    try:
        job = ServerJob(child)
        assert child.poll() is None
        job.close()
        child.wait(timeout=10)
    finally:
        if child.poll() is None:
            child.kill()
            child.wait()
    print("JOBS_OK")


if __name__ == "__main__":
    with open(sys.argv[1] + ".result", "w", encoding="utf-8") as result:
        sys.stdout = sys.stderr = result
        try:
            assert sys.platform == "win32"
            print(sys.version)
            {"slots": check_slots, "tcp": check_tcp, "jobs": check_jobs}[sys.argv[1]]()
        except Exception:
            traceback.print_exc()
            sys.exit(1)
