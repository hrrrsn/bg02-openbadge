"""Read-only BG02 MODE inventory with Tony v1.11.1's Qix service.

Requires qix-ble. Reports only sector ranges. The transport may require a Bluetooth bond. No firmware transfer,
flash writes, or raw contents stored. A sample cannot establish erasure.
"""
import argparse
from itertools import groupby

from inspect_mode import START, END, SECTOR


def classify(read, base, full):
    if not START <= base < END or base % SECTOR:
        raise ValueError("Outside MODE or unaligned")
    probes = (0, 2048, 4080, 1024)
    def check(offset):
        data = read(base + offset, 16)
        if len(data) != 16:
            raise IOError("Short read")
        return data != b'\xff' * 16
    if any(check(i) for i in probes):
        return 'contains data'
    if not full:
        return 'sampled FF only'
    for i in range(0, SECTOR, 16):
        if i not in probes and check(i):
            return 'contains data'
    return 'all FF'


def main():
    from qix_ble.transport import QixTransport
    from qix_ble.stager import StagerClient
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mac')
    parser.add_argument('--full', action='store_true',
                        help='Read every remaining block before calling a sector all FF')
    args = parser.parse_args()
    states = []
    with QixTransport(args.mac) as transport:
        client = StagerClient(transport, timeout=5)
        for addr in range(START, END, SECTOR):
            states.append(classify(client.read, addr, args.full))
            if len(states) == 1 or len(states) % 16 == 0:
                print(f'{len(states)}/137 sectors checked', flush=True)
    pos = START
    for label, run in groupby(states):
        stop = pos + len(list(run)) * SECTOR
        print(f'[{pos:#08x}, {stop:#08x}) {(stop-pos)//1024:3} KiB  {label}')
        pos = stop
    print('Data-bearing sectors:', states.count('contains data'), 'of', len(states))
    print('FF alone does not establish that a sector is safe to reuse.')


if __name__ == '__main__':
    main()
