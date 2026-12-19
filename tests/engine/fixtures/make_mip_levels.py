#!/usr/bin/env python3
# make_mip_levels.py <out.dds> - THE MIP-LEVEL FIXTURE of upscale.mip_bias (UPSCALER-U1 e): a 64 x 64 RGBA8 DDS whose
# seven mip levels are each ONE flat grey, 30 x (the level + 1) (30, 60, ..., 210), alpha 255. A trilinear read of it at
# level of detail L returns 30 (L + 1) / 255 exactly (linear between two flat levels), so the sampled value IS the LOD the
# hardware used. Level 0 is not black, so a chain regenerated from level 0 (one flat 30 everywhere) reads LOD 0 at every
# scale and the row's control fails, instead of a black picture. Ogre keeps a file's own mips (GenerateSwMipmaps::
# _executeStreaming returns for an image with more than one level). Uncompressed legacy DDS (DDPF_RGB | DDPF_ALPHAPIXELS,
# masks R 0xff, G 0xff00, B 0xff0000, A 0xff000000); grey, so a channel order cannot matter.
import struct
import sys

SIZE, LEVELS, STEP = 64, 7, 30


def main():
    flags = 0x1 | 0x2 | 0x4 | 0x8 | 0x1000 | 0x20000            # CAPS HEIGHT WIDTH PITCH PIXELFORMAT MIPMAPCOUNT
    pixel_format = struct.pack('<8I', 32, 0x40 | 0x1, 0, 32, 0x000000FF, 0x0000FF00, 0x00FF0000, 0xFF000000)
    caps = 0x8 | 0x1000 | 0x400000                               # COMPLEX TEXTURE MIPMAP
    header = struct.pack('<7I', 124, flags, SIZE, SIZE, SIZE * 4, 0, LEVELS) + b'\0' * 44 + pixel_format + \
        struct.pack('<5I', caps, 0, 0, 0, 0)
    assert len(header) == 124
    body = b''
    for level in range(LEVELS):
        side = SIZE >> level
        v = STEP * (level + 1)
        body += bytes((v, v, v, 255)) * (side * side)
    with open(sys.argv[1], 'wb') as f:
        f.write(b'DDS ' + header + body)


main()
