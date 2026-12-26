"""Verify raw USART0 echo over the Elbear USB serial bridge."""

import argparse
import time

import serial


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Serial port, e.g. /dev/ttyUSB0 or COM3")
    args = parser.parse_args()
    with serial.Serial(args.port, 115200, timeout=2, write_timeout=2) as port:
        # Opening the USB serial port can reset the board.
        time.sleep(3)
        port.reset_input_buffer()
        for data in (b"Bearflight UART Echo\r\n", bytes(range(256)), bytes(range(256)) * 16):
            port.write(data)
            result = port.read(len(data))
            if result != data:
                raise SystemExit(f"Echo mismatch: sent {len(data)}, received {len(result)} bytes")
            print(f"PASS: {len(data)} bytes")
        port.timeout = 0.15
        if port.read(1):
            raise SystemExit("Unexpected trailing data")


if __name__ == "__main__":
    main()
