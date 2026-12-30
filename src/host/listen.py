import argparse
import time

import serial

ap = argparse.ArgumentParser(description='Saves what the watch prints over USB.')
ap.add_argument('port')
ap.add_argument('seconds', type=float)
ap.add_argument('file')
a = ap.parse_args()

end = time.time() + a.seconds
port = None
with open(a.file, 'w', encoding='utf-8') as out:
    while time.time() < end:
        try:
            if port is None:
                port = serial.Serial()
                port.port, port.baudrate, port.timeout = a.port, 115200, .3
                port.dtr = port.rts = False
                port.open()
            data = port.read(4096)
            if data:
                out.write(data.decode('utf-8', 'replace'))
                out.flush()
        except (serial.SerialException, OSError):
            port = None
            time.sleep(.2)
