# -*- coding: utf-8 -*-
"""Xulek-local readers ported to Python (read-only on acervo; outputs only under UNREAL_ROOT).

Ported from local Xulek repo (github.com/xulek/muonline local copy):
  - FileCryptor.Decrypt (BMD version 12 / 0x0C, and MAP/ATT fallback)
  - OZTReader (32-bit BGRA bottom-up raw texture)
  - ATTReader (encoded terrain attribute) for terrain sample preview
Algorithms belong to the owner's local Xulek source; no external assets downloaded.
"""
import os
import struct
import zlib

MAP_XOR_KEY = [0xD1, 0x73, 0x52, 0xF6, 0xD2, 0x9A, 0xCB, 0x27,
               0x3E, 0xAF, 0x59, 0x31, 0x37, 0xB3, 0xE7, 0xA2]


def file_cryptor_decrypt(src):
    """Xulek FileCryptor.Decrypt: rolling XOR-key + (byte + 0x3D) state."""
    dst = bytearray(len(src))
    mk = 0x5E
    key = MAP_XOR_KEY
    for i, b in enumerate(src):
        dst[i] = ((b ^ key[i & 15]) - mk) & 0xFF
        mk = (b + 0x3D) & 0xFF
    return bytes(dst)


def load_bmd_bytes(path):
    """Return (pseudo-v10 bytes, original_version, decrypted_bool) or raise."""
    with open(path, 'rb') as f:
        d = f.read()
    if len(d) < 8 or d[:3] != b'BMD':
        raise ValueError('not BMD')
    ver = d[3]
    if ver == 10:
        return d, ver, False
    if ver == 12:
        size = struct.unpack_from('<i', d, 4)[0]
        if size < 0 or 8 + size > len(d):
            raise ValueError('bad v12 size')
        dec = file_cryptor_decrypt(d[8:8 + size])
        return b'BMD\n' + dec + d[8 + size:], ver, True
    if ver == 15:
        raise ValueError('v15 LEA not ported')
    raise ValueError('version_%02X' % ver)


def parse_bmd_v10_or_dec(data, max_actions=4096, full=False):
    """Parse BMD layout (v10 or decrypted v12). Returns summary dict (or full if full=True)."""
    if len(data) < 42 or data[:3] != b'BMD':
        raise ValueError('bad header')
    off = 4
    name = data[off:off + 32].split(b'\0')[0].decode('latin1', 'replace'); off += 32
    mc, bc, ac = struct.unpack_from('<HHH', data, off); off += 6
    if mc > 4096 or bc > 4096 or ac > 1024:
        raise ValueError('implausible counts %d/%d/%d' % (mc, bc, ac))
    meshes = []
    for mi in range(mc):
        if off + 10 > len(data):
            raise ValueError('trunc mesh hdr')
        nv, nn, nt, nf, tid = struct.unpack_from('<5h', data, off); off += 10
        if min(nv, nn, nt, nf) < 0:
            raise ValueError('neg counts')
        off += 16 * nv + 20 * nn + 8 * nt + 64 * nf
        if off + 32 > len(data):
            raise ValueError('trunc mesh data')
        tex = data[off:off + 32].split(b'\0')[0].decode('latin1', 'replace'); off += 32
        meshes.append((nv, nf, tex))
    actions = []
    for ai in range(ac):
        if off + 3 > len(data):
            raise ValueError('trunc action')
        nk = struct.unpack_from('<h', data, off)[0]; off += 2
        lock = data[off]; off += 1
        if nk < 0:
            raise ValueError('neg keys')
        if lock:
            off += nk * 12
        actions.append((nk, bool(lock)))
    bones = []
    for bi in range(bc):
        if off + 1 > len(data):
            raise ValueError('trunc bone')
        dummy = data[off]; off += 1
        if dummy:
            bones.append(None); continue
        if off + 34 > len(data):
            raise ValueError('trunc bone data')
        bname = data[off:off + 32].split(b'\0')[0].decode('latin1', 'replace'); off += 32
        par = struct.unpack_from('<h', data, off)[0]; off += 2
        for nk, lock in actions:
            off += nk * 24
        bones.append((bname, par))
    nb = sum(1 for b in bones if b)
    summary = dict(name=name, meshes=mc, bones_total=bc, bones_real=nb, actions=ac,
                   vertices=sum(m[0] for m in meshes), triangles=sum(m[1] for m in meshes),
                   action_keys=[a[0] for a in actions][:8], max_keys=max([a[0] for a in actions], default=0),
                   textures=[m[2] for m in meshes if m[2]][:8], trail=len(data) - off)
    return summary


def png_write_rgba(path, width, height, rgba_rows):
    """Minimal PNG writer (RGBA8). rgba_rows: list of bytes per row (top-down)."""
    def chunk(tag, payload):
        c = struct.pack('>I', len(payload)) + tag + payload
        return c + struct.pack('>I', zlib.crc32(tag + payload) & 0xffffffff)
    raw = b''.join(b'\x00' + bytes(r) for r in rgba_rows)
    png = b'\x89PNG\r\n\x1a\n'
    png += chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0))
    png += chunk(b'IDAT', zlib.compress(raw, 6))
    png += chunk(b'IEND', b'')
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(png)
    return len(png)


def ozt_to_png(src_path, dst_path):
    """Port of Xulek OZTReader: 16B header, int16 nx/ny, u8 depth=32, u8 u1, nx*ny BGRA bottom-up."""
    with open(src_path, 'rb') as f:
        b = f.read()
    if len(b) < 22:
        raise ValueError('OZT too small')
    nx, ny = struct.unpack_from('<hh', b, 16)
    depth = b[20]
    if depth != 32 or nx <= 0 or ny <= 0 or nx > 1024 or ny > 1024:
        raise ValueError('invalid OZT header nx=%s ny=%s depth=%s' % (nx, ny, depth))
    need = 22 + nx * ny * 4
    if len(b) < need:
        raise ValueError('OZT truncated %d < %d' % (len(b), need))
    data = b[22:22 + nx * ny * 4]
    rows = []
    for y in range(ny):
        sy = ny - 1 - y
        row = bytearray(nx * 4)
        base = sy * nx * 4
        for x in range(nx):
            p = base + x * 4
            row[x * 4 + 0] = data[p + 2]  # R
            row[x * 4 + 1] = data[p + 1]  # G
            row[x * 4 + 2] = data[p + 0]  # B
            row[x * 4 + 3] = data[p + 3]  # A
        rows.append(row)
    size = png_write_rgba(dst_path, nx, ny, rows)
    return dict(src=src_path, dst=dst_path, width=nx, height=ny, depth=depth, u1=b[21],
                header_hex=b[:16].hex(), input_bytes=len(b), trailing=len(b) - need, png_bytes=size)


def att_decode(path):
    """Port of Xulek ATTReader for non-ATT1 payload using FileCryptor + XOR mask."""
    with open(path, 'rb') as f:
        raw = f.read()
    if len(raw) > 4 and raw[:4] == b'ATT\x01':
        raise ValueError('ATT1 (ModulusCryptor) not ported')
    buf = bytearray(file_cryptor_decrypt(raw))
    mask = (0xFC, 0xCF, 0xAB)
    for i in range(len(buf)):
        buf[i] ^= mask[i % 3]
    # Xulek Constants.TERRAIN_SIZE = 256 tiles (header width/height bytes = 255 = max index)
    if len(buf) not in (256 * 256 + 4, 256 * 256 * 2 + 4):
        raise ValueError('unexpected ATT decoded size %d' % len(buf))
    version, index, hwidth, hheight = buf[0], buf[1], buf[2], buf[3]
    if version != 0 or hwidth != 255 or hheight != 255:
        raise ValueError('bad ATT header %s %s %s' % (version, hwidth, hheight))
    width = height = 256
    ext = (len(buf) == 256 * 256 * 2 + 4)
    walls = []
    off = 4
    for i in range(256 * 256):
        if ext:
            w = struct.unpack_from('<H', buf, off)[0]; off += 2
        else:
            w = buf[off]; off += 1
        walls.append(w & 0xFF)
    return dict(version=version, index=index, width=width, height=height, extended=ext, walls=walls)
