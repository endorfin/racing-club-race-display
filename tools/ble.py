"""Shows a race on the display over Bluetooth and measures it, for a board with this firmware.
Run: uv run --no-project --with bleak tools/ble.py"""
import asyncio, statistics, time
from bleak import BleakClient, BleakScanner

SERVICE, RX, TX = (f'6e40000{i}-b5a3-f393-e0a9-e50e24dcca9d' for i in (1, 2, 3))
NAMES = ['Mika', 'Jürgen', 'Tom', 'Bahnmeister77', 'Ayşe', 'Slotti', 'Kurvenkönig', 'Lea', 'Björn', 'Racer_X', 'Nils', 'Opa Heinz']


def packets(rows, room):
    text = 'CMD_ROWS:'
    for row in rows:
        more = ('' if text.endswith(':') else '\x1e') + row
        if len((text + more).encode()) > room:
            yield text
            text, more = 'CMD_ROWS:', row
        text += more
    yield text


async def main():
    device = await BleakScanner.find_device_by_filter(lambda d, a: SERVICE in a.service_uuids, timeout=10)
    if not device:
        raise SystemExit('no display found')
    async with BleakClient(device) as client:
        answers = asyncio.Queue()
        await client.start_notify(TX, lambda _, data: answers.put_nowait(data.decode()))
        room = min(client.mtu_size - 3, 244)
        send = lambda text: client.write_gatt_char(RX, text.encode(), response=True)
        await send('CMD_CLEAR')
        times = []
        for turn in range(20):
            names = NAMES[turn % 3:] + NAMES[:turn % 3]
            rows = [f'{i + 1}\t{name}\t{"Leader" if i == 0 else f"+{i},{turn:03d}"}\t{"o" if name == "Tom" else ""}' for i, name in enumerate(names)]
            began, count = time.monotonic(), 1
            await send(f'CMD_STATE:phase=race\tround={turn + 1}\trounds=20\trows=12')
            for packet in packets(rows, room):
                await send(packet)
                count += 1
            await send(f'CMD_COMMIT:{count}')
            answer = await asyncio.wait_for(answers.get(), 5)
            times.append(time.monotonic() - began)
            assert answer == 'MSG_COMMIT:OK', answer
        print(f'mtu {client.mtu_size}, 12 rows: median {statistics.median(times):.2f} s, longest {max(times):.2f} s')


asyncio.run(main())
