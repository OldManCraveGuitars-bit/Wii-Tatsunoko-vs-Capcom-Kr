"""Lossless Wii DATA-cluster normalization; preserves hash headers and all bytes.

The normalized file has the same length and prefix/suffix as its input. Within
the DATA encrypted range it stores all plaintext data followed by all plaintext
hash headers. This is a private delta format, never a playable disc image.
"""
from __future__ import annotations

import hashlib
from pathlib import Path
import struct

from Crypto.Cipher import AES

COMMON_KEY = bytes.fromhex('ebe42a225e8593e448d9c5457381aaf7')
CLUSTER, HEADER, DATA = 0x8000, 0x400, 0x7C00


def exact(stream, size):
    result = stream.read(size)
    if len(result) != size:
        raise ValueError('디스크 데이터가 잘렸습니다.')
    return result


def read_at(stream, offset, size):
    stream.seek(offset)
    return exact(stream, size)


def info(stream):
    length = stream.seek(0, 2)
    if read_at(stream, 0, 6) != b'STKJ08':
        raise ValueError('일본판 STKJ08 디스크가 아닙니다.')
    count, table = struct.unpack('>II', read_at(stream, 0x40000, 8))
    if not 1 <= count <= 4 or table * 4 + count * 8 > length:
        raise ValueError('파티션 목록이 올바르지 않습니다.')
    rows = [struct.unpack('>II', read_at(stream, table * 4 + n * 8, 8)) for n in range(count)]
    parts = [offset * 4 for offset, kind in rows if kind == 0]
    if len(parts) != 1:
        raise ValueError('게임 파티션 구성이 다릅니다.')
    part = parts[0]
    header = read_at(stream, part, 0x2C0)
    if header[0x1F1] != 0:
        raise ValueError('지원하지 않는 Wii 키 형식입니다.')
    start, size = struct.unpack_from('>II', header, 0x2B8)
    start = part + start * 4
    size *= 4
    if not size or size % CLUSTER or start < part + 0x2C0 or start + size > length:
        raise ValueError('게임 파티션 크기가 올바르지 않습니다.')
    key = AES.new(COMMON_KEY, AES.MODE_CBC, header[0x1DC:0x1E4] + bytes(8)).decrypt(header[0x1BF:0x1CF])
    return dict(start=start, size=size, blocks=size // CLUSTER, key=key, length=length)


def copy_count(reader, writer, count, check=lambda: None):
    while count:
        check()
        chunk = exact(reader, min(count, 4 * 1024 * 1024))
        writer.write(chunk)
        count -= len(chunk)


def transform(source, output, *, restore=False, progress=lambda n: None, check=lambda: None):
    source, output = Path(source).resolve(), Path(output).resolve()
    if source == output:
        raise ValueError('원본 파일은 덮어쓰지 않습니다.')
    with source.open('rb') as reader:
        disc = info(reader)
        # Exclusive creation prevents overwriting any pre-existing path.
        with output.open('xb') as writer:
            reader.seek(0)
            copy_count(reader, writer, disc['start'], check)
            headers_start = disc['start'] + disc['blocks'] * DATA
            for first in range(0, disc['blocks'], 64):
                check()
                count = min(64, disc['blocks'] - first)
                if restore:
                    payload = read_at(reader, disc['start'] + first * DATA, count * DATA)
                    headers = read_at(reader, headers_start + first * HEADER, count * HEADER)
                    clusters = bytearray()
                    for n in range(count):
                        h = AES.new(disc['key'], AES.MODE_CBC, bytes(16)).encrypt(headers[n * HEADER:(n + 1) * HEADER])
                        d = AES.new(disc['key'], AES.MODE_CBC, h[0x3D0:0x3E0]).encrypt(payload[n * DATA:(n + 1) * DATA])
                        clusters.extend(h + d)
                    writer.write(clusters)
                else:
                    raw = read_at(reader, disc['start'] + first * CLUSTER, count * CLUSTER)
                    payload, headers = bytearray(), bytearray()
                    for n in range(count):
                        cluster = raw[n * CLUSTER:(n + 1) * CLUSTER]
                        headers.extend(AES.new(disc['key'], AES.MODE_CBC, bytes(16)).decrypt(cluster[:HEADER]))
                        payload.extend(AES.new(disc['key'], AES.MODE_CBC, cluster[0x3D0:0x3E0]).decrypt(cluster[HEADER:]))
                    writer.seek(disc['start'] + first * DATA)
                    writer.write(payload)
                    writer.seek(headers_start + first * HEADER)
                    writer.write(headers)
                if first % 1024 == 0:
                    progress((first + count) / disc['blocks'])
            reader.seek(disc['start'] + disc['size'])
            writer.seek(disc['start'] + disc['size'])
            copy_count(reader, writer, disc['length'] - disc['start'] - disc['size'], check)
    progress(1.0)


def sha256(path, check=lambda: None, progress=lambda n: None):
    path = Path(path)
    size, done = path.stat().st_size, 0
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        while chunk := stream.read(8 * 1024 * 1024):
            check()
            digest.update(chunk)
            done += len(chunk)
            progress(done / max(1, size))
    return digest.hexdigest()


def compact_source(normalized, output, *, check=lambda: None):
    """Keep original prefix, boot region and FST files; omit unused disc junk.

    Only the source dictionary is compacted. The target remains a lossless
    normalized disc and the final ISO is still verified against the release hash.
    Wii FST offsets are word-addressed. File IDs/order and duplicate entries are
    retained so this dictionary is deterministic for the canonical original.
    """
    with Path(normalized).open('rb') as reader:
        disc = info(reader)
        start = disc['start']
        fst_offset, fst_size = struct.unpack('>II',read_at(reader,start+0x424,8))
        fst_offset, fst_size = fst_offset*4, fst_size*4
        if fst_size < 12 or fst_size > 16*1024*1024 or fst_offset+fst_size > disc['blocks']*DATA:
            raise ValueError('원본 파일 목록 범위가 올바르지 않습니다.')
        fst = read_at(reader,start+fst_offset,fst_size)
        count = struct.unpack_from('>I',fst,8)[0]
        if not count or count*12>len(fst) or fst[0]!=1:
            raise ValueError('원본 파일 목록이 올바르지 않습니다.')
        with Path(output).open('xb') as writer:
            reader.seek(0)
            copy_count(reader,writer,start+min(16*1024*1024,disc['blocks']*DATA),check)
            for n in range(1,count):
                check()
                kind_name,offset,size=struct.unpack_from('>III',fst,n*12)
                if kind_name>>24:
                    continue
                offset*=4
                if offset+size>disc['blocks']*DATA:
                    raise ValueError('원본 파일의 범위가 올바르지 않습니다.')
                reader.seek(start+offset)
                copy_count(reader,writer,size,check)
