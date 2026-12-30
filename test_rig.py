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
        self.reply = None    # send this instead of the rpm
        self.codes = "43 00"  # answer to 03, no fault codes
        self.silent = False  # never answer
        self.delay = 0       # wait this many seconds, one time
        self.search = 0      # seconds to find the protocol after connecting
        self.connections = []
        self.server = socket.create_server(("0.0.0.0", 35000))
        threading.Thread(target=self.listen, daemon=True).start()

    def listen(self):
        while True:
            conn, _ = self.server.accept()
            self.connections.append(conn)
            threading.Thread(target=self.talk, args=(conn,), daemon=True).start()

    def hang_up(self):
        for conn in self.connections:
            try:
                conn.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
        self.connections.clear()

    def talk(self, conn):
        cmd = b""
        searched = False
        try:
            while b := conn.recv(1):
                if b != b"\r":
                    cmd += b
                    continue
                answer = self.answer(cmd)
                if cmd.startswith(b"01") and not searched:
                    searched = True
                    time.sleep(self.search)
                cmd = b""
                if self.silent:
                    continue
                if self.delay:
                    seconds, self.delay = self.delay, 0
                    time.sleep(seconds)
                conn.sendall(answer.encode() + b"\r\r>")
        except OSError:
            pass

    def answer(self, cmd):
        if cmd == b"010C":
            if self.reply:
                return self.reply
            raw = self.rpm * 4
            return f"41 0C {raw // 256:02X} {raw % 256:02X}"
        if cmd == b"03":
            return self.codes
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
    car.reply = None
    car.rpm = rpm
    assert wait_for(board, f"Varvtal: {rpm}")


@pytest.mark.parametrize("reply", ["NO DATA", "41 0C 1F", "41 0C ZZ ZZ"])
def test_bad_answer_shows_dashes(car, board, reply):
    car.reply = reply
    wait_for(board, "finns inte", seconds=3)  # let old answers pass
    line = board.readline().decode(errors="ignore").strip()
    assert line == "Varvtal: --"


def test_silent_car_shows_dashes(car, board):
    car.reply = None
    car.rpm = 1500
    assert wait_for(board, "Varvtal: 1500")

    car.silent = True
    try:
        assert wait_for(board, "Varvtal: --")
    finally:
        car.silent = False


def test_late_answer_is_ignored(car, board):
    car.reply = None
    car.rpm = 1111
    assert wait_for(board, "Varvtal: 1111")

    car.delay = 6  # the board gives up after 5 seconds
    assert wait_for(board, "Varvtal: --")

    car.rpm = 2000
    assert not wait_for(board, "Varvtal: 1111", seconds=5)
    assert wait_for(board, "Varvtal: 2000")


def test_slow_protocol_search(car, board):
    """A real adapter can need several seconds before its first answer."""
    car.reply = None
    car.rpm = 1700
    car.search = 8
    car.hang_up()
    try:
        assert wait_for(board, "Adapter: ...")
        assert wait_for(board, "Varvtal: 1700", seconds=40)
    finally:
        car.search = 0


@pytest.mark.parametrize("reply, shown", [
    ("43 00", "inga"),
    ("43 02 03 00 01 33", "P0300 P0133"),
    ("43 00\r43 01 C1 00", "U0100"),  # two control units answer
    ("43 02 03 00", "--"),            # says two codes, contains one
    ("NO DATA", "--"),
])
def test_fault_codes(car, board, reply, shown):
    car.reply = None
    car.codes = reply
    car.hang_up()  # the codes are read once after connecting
    try:
        assert wait_for(board, "Adapter: ...")
        assert wait_for(board, f"Felkoder: {shown}")
    finally:
        car.codes = "43 00"
