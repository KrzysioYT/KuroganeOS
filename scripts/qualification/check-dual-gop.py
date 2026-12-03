#!/usr/bin/env python3
"""Verify that the setup-to-Home transition reached a real QEMU display."""
from pathlib import Path
import sys


def read_frame(path):
    magic, dimensions, depth, pixels = path.read_bytes().split(b'\n', 3)
    width, height = map(int, dimensions.split())
    if (magic != b'P6' or depth != b'255' or width <= 0 or height <= 0
            or len(pixels) != width * height * 3):
        raise ValueError(f'Invalid QEMU display image: {path}')
    return (width, height), pixels


def check(directory):
    rendered = False
    for device in ('screen1', 'screen2'):
        size, setup = read_frame(directory / f'setup-{device}.ppm')
        home_size, home = read_frame(directory / f'home-{device}.ppm')
        if size != home_size:
            raise ValueError(f'{device} changed resolution during the session')
        changed = sum(a != b for a, b in zip(setup, home)) / len(home)
        print(f'{device}: {size[0]}x{size[1]}, {changed:.1%} RGB samples changed')
        # A blinking cursor or a few lines of firmware output cannot pass.
        rendered |= changed >= 0.10
    if not rendered:
        raise ValueError('Neither display showed the transition from setup to Home')


if __name__ == '__main__':
    check(Path(sys.argv[1]))
