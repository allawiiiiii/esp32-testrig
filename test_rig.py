import os
import socket
import threading
import time

import pytest
import serial

COM_PORT = os.environ.get("ESP_PORT", "COM3")


class FakeCar:
    """Pretends to be the adapter in the car."""

    def __init__(self):
        self.rpm = 0
        self.reply = None
        self.server = socket.create_server(("0.0.0.0", 35000))
        threading.Thread(target=self.listen, daemon=True).start()

    def listen(self):
        while True:
            conn, _ = self.server.accept()
            threading.Thread(target=self.talk, args=(conn,), daemon=True).start()

    def talk(self, conn):
        cmd = b""
        try:
            while b := conn.recv(1):
                if b != b"\r":
                    cmd += b
                    continue
                conn.sendall(self.answer(cmd).encode() + b"\r\r>")
                cmd = b""
        except OSError:
            pass

    def answer(self, cmd):
        if cmd == b"010C":
            if self.reply:
                return self.reply
            raw = self.rpm * 4
            return f"41 0C {raw // 256:02X} {raw % 256:02X}"
        return "OK"


@pytest.fixture(scope="session")
def car():
    return FakeCar()


@pytest.fixture(scope="session")
def board():
    with serial.Serial(COM_PORT, 115200, timeout=1) as port:
        yield port


def wait_for(board, text, seconds=30):
    end = time.time() + seconds
    while time.time() < end:
        line = board.readline().decode(errors="ignore").strip()
        if line == text:
            return True
    return False


@pytest.mark.parametrize("rpm", [800, 2000, 3500])
def test_board_shows_correct_rpm(car, board, rpm):
    car.rpm = rpm
    assert wait_for(board, f"Varvtal: {rpm}")


@pytest.mark.parametrize("reply", ["NO DATA", "41 0C 1F", "41 0C ZZ ZZ"])
def test_bad_answer_shows_dashes(car, board, reply):
    car.reply = reply
    wait_for(board, "finns inte", seconds=3)  # let old answers pass
    line = board.readline().decode(errors="ignore").strip()
    assert line == "Varvtal: --"
