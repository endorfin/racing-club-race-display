"""Sends commands over USB and prints the answers: usb.py <port> <seconds> [--reset] [command ...]
Run: uv run --no-project --with pyserial tools/usb.py ..."""
import sys, time, serial

port, seconds, *commands = sys.argv[1:]
s = serial.Serial()
s.port, s.baudrate, s.timeout, s.dtr, s.rts = port, 115200, 0.05, False, False
s.open()
if '--reset' in commands:
    commands.remove('--reset')
    s.rts = True
    time.sleep(0.2)
    s.rts = False
end = time.time() + float(seconds)
pause = float(seconds) / (len(commands) + 1)
due = time.time() + pause
while time.time() < end:
    sys.stdout.write(s.read(4096).decode('utf8', 'replace'))
    sys.stdout.flush()
    if commands and time.time() > due:
        s.write(commands.pop(0).encode() + b'\n')
        due = time.time() + pause
s.close()
