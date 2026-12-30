# ESP32 test rig

Automated tests that run against a real ESP32 board. The board asks a car for its engine
speed and shows it on a small display. The tests play the role of the car, send both good
and broken answers, and check what the board does with them.

The rig has found four bugs in the firmware so far. The worst one: the car sent half an
answer, and the board showed 1984 rpm. That looks like a normal value, so nobody would
have noticed it on the display. All four are described in [BUGS.md](BUGS.md).

## How it works

```mermaid
flowchart LR
    A["test_rig.py<br/>simulated car"] -- "answers over WiFi (TCP 35000)" --> B["ESP32<br/>scanner.ino"]
    B -- "asks 010C (rpm)" --> A
    B --> C["OLED display"]
    B -- "same text over USB serial" --> D["test_rig.py<br/>checks the result"]
```

1. `test_rig.py` starts a TCP server that answers like an ELM327 WiFi adapter.
2. The ESP32 connects to it and asks for the rpm with the OBD-II command `010C`.
3. The board shows the value on the display and prints the same text on the serial port.
4. The test reads the serial port and compares the text with what the car sent.

The firmware is the same in the tests and in a car. Only the address in `secrets.h` changes.

## What is tested

| Test | What the car does | What the board must do |
|---|---|---|
| Correct rpm (3 values) | Sends 800, 2000 and 3500 rpm | Show the same number |
| Bad answer (3 kinds) | Sends `NO DATA`, half an answer or invalid characters | Show `--` |
| Silent car | Stops answering | Show `--` |
| Late answer | Answers after 6 seconds | Never show the old value |
| Slow start | Needs 8 seconds before the first answer | Wait, then show the rpm |

All 9 tests pass on the board. A full run takes about 50 seconds.

## Hardware

- ESP32 development board (ESP32 Dev Module, 2.4 GHz WiFi)
- SSD1306 OLED display, 128x64, I2C address `0x3C`
- Breadboard, 4 jumper wires and a USB data cable

| Display | ESP32 |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

## Run it

**1. Prepare the board**

- Install the ESP32 board package and the libraries *Adafruit SSD1306* and *Adafruit GFX*
  in Arduino IDE.
- Copy `scanner/secrets.example.h` to `scanner/secrets.h`. Fill in your WiFi and the IP
  address of the computer that runs the tests. Git ignores `secrets.h`.
- Upload `scanner/scanner.ino`, then close the Serial Monitor. Only one program can use
  the serial port at a time.

**2. Run the tests**

```
pip install pytest pyserial
pytest test_rig.py -v
```

The computer and the board must be on the same network, and the firewall must let the
board reach TCP port 35000 on the computer.

The serial port is `COM3` by default. Set `ESP_PORT` to use another one, for example in
PowerShell:

```
$env:ESP_PORT = "COM5"
```

## Limits

- Only tested against the simulated car so far, not in a real one.
- Reads engine speed only. Fault codes are next.
- The tests check the serial output, not the pixels on the display.
