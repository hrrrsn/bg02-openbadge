"""Offline sector inventory for raw 2 MiB LJ733_MB_V1.5 V35922 backups."""
import argparse
from itertools import groupby
from pathlib import Path

START, END, SECTOR = 0x104000, 0x18D000, 4096
ERASED = b'\xff' * SECTOR


def inventory(image, other=None):
    for source in (image, other):
        if source is None:
            continue
        if len(source) != 0x200000 or source.count(source[:1]) == len(source):
            raise ValueError('Expected a non-uniform raw 2 MiB dump')
    states = []
    for pos in range(START, END, SECTOR):
        block = image[pos:pos + SECTOR]
        if other is not None and block != other[pos:pos + SECTOR]:
            states.append('changed')
        else:
            states.append('all-FF' if block == ERASED else 'contains data')
    return states


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('comparison', type=Path, nargs='?')
    args = parser.parse_args()
    try:
        states = inventory(args.image.read_bytes(),
                           args.comparison.read_bytes() if args.comparison else None)
    except (OSError, ValueError) as exc:
        parser.error(str(exc))
    pos = START
    print('Assumes V35922 layout. All-FF does not imply safe to overwrite.')
    for label, group in groupby(states):
        end = pos + len(list(group)) * SECTOR
        print(f'[{pos:#08x}, {end:#08x}) {(end-pos)//1024:3} KiB  {label}')
        pos = end
    print(f'{states.count("all-FF")} of {len(states)} sectors all-FF in supplied dumps')


if __name__ == '__main__':
    main()
