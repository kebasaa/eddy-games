#!/usr/bin/env python3
"""Cleans Flux Run's runner strips: clears the faint background noise and the
coloured halos that background removers leave behind, and drops small scraps
that are not part of a figure. The figures themselves are left as they are.

- Pixels with alpha below 48 become fully transparent.
- Of what is left, any separate scrap smaller than 0.5 % of the largest figure
  is cleared too.

Standard library only. Cleans the strips in place:

    python tools/clean_sprites.py "Flux Run/img/figure3.png" "Flux Run/img/figure4.png"
"""

import struct
import sys
import zlib

ALPHA_FLOOR = 48
SCRAP_SHARE = 0.005


def read_png(path):
    """An 8-bit RGBA, non-interlaced PNG as (width, height, bytearray of RGBA)."""
    data = open(path, 'rb').read()
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError(f'{path}: not a PNG')
    pos, idat = 8, b''
    width = height = 0
    while pos < len(data):
        length, kind = struct.unpack('>I4s', data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        if kind == b'IHDR':
            width, height, depth, colour, _, _, interlace = struct.unpack('>IIBBBBB', body)
            if (depth, colour, interlace) != (8, 6, 0):
                raise ValueError(f'{path}: needs 8-bit RGBA without interlacing')
        elif kind == b'IDAT':
            idat += body
        pos += 12 + length
    raw = zlib.decompress(idat)
    stride = width * 4
    pixels = bytearray(height * stride)
    prev = bytearray(stride)
    i = 0
    for y in range(height):
        kind = raw[i]
        i += 1
        line = bytearray(raw[i:i + stride])
        i += stride
        if kind == 1:
            for x in range(4, stride):
                line[x] = (line[x] + line[x - 4]) & 255
        elif kind == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 255
        elif kind == 3:
            for x in range(stride):
                left = line[x - 4] if x >= 4 else 0
                line[x] = (line[x] + (left + prev[x]) // 2) & 255
        elif kind == 4:
            for x in range(stride):
                a = line[x - 4] if x >= 4 else 0
                b = prev[x]
                c = prev[x - 4] if x >= 4 else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        pixels[y * stride:(y + 1) * stride] = line
        prev = line
    return width, height, pixels


def write_png(path, width, height, pixels):
    stride = width * 4
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        raw += pixels[y * stride:(y + 1) * stride]

    def chunk(kind, body):
        return (struct.pack('>I', len(body)) + kind + body
                + struct.pack('>I', zlib.crc32(kind + body) & 0xffffffff))

    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n')
        f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0)))
        f.write(chunk(b'IDAT', zlib.compress(bytes(raw), 9)))
        f.write(chunk(b'IEND', b''))


def clean(path):
    width, height, px = read_png(path)
    faint = 0
    for k in range(3, len(px), 4):
        if 0 < px[k] < ALPHA_FLOOR:
            faint += 1
        if px[k] < ALPHA_FLOOR:
            px[k - 3:k + 1] = b'\0\0\0\0'

    # the separate pieces, 8-connected
    label = [-1] * (width * height)
    sizes = []
    for start in range(width * height):
        if label[start] >= 0 or px[start * 4 + 3] == 0:
            continue
        piece = len(sizes)
        label[start] = piece
        stack = [start]
        size = 0
        while stack:
            i = stack.pop()
            size += 1
            x, y = i % width, i // width
            for dy in (-1, 0, 1):
                ny = y + dy
                if ny < 0 or ny >= height:
                    continue
                for dx in (-1, 0, 1):
                    nx = x + dx
                    if nx < 0 or nx >= width:
                        continue
                    n = ny * width + nx
                    if label[n] < 0 and px[n * 4 + 3]:
                        label[n] = piece
                        stack.append(n)
        sizes.append(size)

    if not sizes:
        raise ValueError(f'{path}: nothing opaque left')
    smallest = max(sizes) * SCRAP_SHARE
    scraps = {piece for piece, size in enumerate(sizes) if size < smallest}
    cleared = 0
    for i, piece in enumerate(label):
        if piece in scraps:
            px[i * 4:i * 4 + 4] = b'\0\0\0\0'
            cleared += 1
    write_png(path, width, height, px)
    kept = len(sizes) - len(scraps)
    print(f'{path}: {faint} faint pixels cleared, {len(scraps)} scraps ({cleared} px) dropped, {kept} pieces kept')


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for name in sys.argv[1:]:
        clean(name)
