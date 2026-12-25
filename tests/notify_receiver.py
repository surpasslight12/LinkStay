#!/usr/bin/env python3
"""Minimal AF_UNIX datagram receiver for NOTIFY_SOCKET protocol tests."""

import os
import socket
import sys
import time


def main() -> int:
    path = sys.argv[1]
    duration = float(sys.argv[2])
    sock = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
    try:
        sock.bind(path)
        sock.settimeout(0.2)
        end = time.time() + duration
        while time.time() < end:
            try:
                data = sock.recv(1024)
            except socket.timeout:
                continue
            except OSError:
                break
            if not data:
                break
            print(data.decode(errors="replace"), flush=True)
    finally:
        sock.close()
        try:
            os.unlink(path)
        except FileNotFoundError:
            pass
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
