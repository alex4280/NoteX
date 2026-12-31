"""Rebuild NoteX's byte-to-Unicode mappings from the Python 3.15 standard library.

The resource starts with an entry count, then the names, offsets and sizes of the
compressed tables. Each table contains sorted decode and encode mappings, then
the four-byte GB18030 ranges in each direction. All integer fields are big-endian.
"""

import struct
import zlib
from itertools import product
from pathlib import Path


CODECS = {
    "Windows-1252": "cp1252",
    "ISO-8859-1": "iso8859_1",
    "ISO-8859-3": "iso8859_3",
    "ISO-8859-15": "iso8859_15",
    "Macintosh": "mac_roman",
    "IBM437": "cp437",
    "Windows-1256": "cp1256",
    "ISO-8859-6": "iso8859_6",
    "Windows-1257": "cp1257",
    "ISO-8859-4": "iso8859_4",
    "Windows-1250": "cp1250",
    "x-mac-ce": "mac_latin2",
    "ISO-8859-2": "iso8859_2",
    "IBM852": "cp852",
    "x-mac-cyrillic": "mac_cyrillic",
    "CP866": "cp866",
    "IBM855": "cp855",
    "ISO-8859-5": "iso8859_5",
    "KOI8-R": "koi8_r",
    "KOI8-U": "koi8_u",
    "ISO-8859-13": "iso8859_13",
    "Windows-1253": "cp1253",
    "ISO-8859-7": "iso8859_7",
    "Windows-1255": "cp1255",
    "ISO-8859-8": "iso8859_8",
    "Shift_JIS": "shift_jis",
    "EUC-JP": "euc_jp",
    "EUC-KR": "euc_kr",
    "ks_c_5601-1987": "cp949",
    "IBM865": "cp865",
    "GB2312": "gb2312",
    "GB18030": "gb18030",
    "Windows-874": "cp874",
    "Windows-1254": "cp1254",
    "ISO-8859-9": "iso8859_9",
    "Big5": "big5",
    "Windows-1258": "cp1258",
    "IBM850": "cp850",
}

MULTIBYTE = {"shift_jis", "euc_jp", "euc_kr", "cp949", "gb2312", "gb18030", "big5"}


def short_sequences(codec):
    yield from (bytes([byte]) for byte in range(0x80, 0x100))
    if codec in MULTIBYTE:
        yield from map(bytes, product(range(0x80, 0x100), range(0x100)))
    if codec == "euc_jp":
        yield from (bytes([0x8F, *pair]) for pair in product(range(0xA1, 0xFF), repeat=2))


def short_mappings(codec):
    decode = {}
    encode = {}
    for sequence in short_sequences(codec):
        try:
            text = sequence.decode(codec)
        except UnicodeDecodeError:
            continue
        if len(text) == 1:
            point = ord(text)
            code = int.from_bytes(sequence, "big")
            decode[code] = point
            encode.setdefault(point, code)
    if codec == "cp1252":
        for byte in (0x81, 0x8D, 0x8F, 0x90, 0x9D):
            decode[byte] = encode[byte] = byte
    for point in encode:
        try:
            canonical = int.from_bytes(chr(point).encode(codec), "big")
        except UnicodeEncodeError:
            continue
        if decode.get(canonical) == point:
            encode[point] = canonical
    return decode, encode


def gb18030_ranges():
    decode = []
    for index, sequence in enumerate(product(range(0x81, 0xFF), range(0x30, 0x3A),
                                             range(0x81, 0xFF), range(0x30, 0x3A))):
        try:
            point = ord(bytes(sequence).decode("gb18030"))
        except UnicodeDecodeError:
            continue
        if decode:
            last_index, last_point, length = decode[-1]
            if index == last_index + length and point == last_point + length:
                decode[-1][2] += 1
                continue
        decode.append([index, point, 1])
    return decode, sorted((point, index, length) for index, point, length in decode)


def pack_rows(rows, width):
    return struct.pack(">I", len(rows)) + b"".join(struct.pack(">" + "I" * width, *row)
                                                   for row in rows)


def main():
    directory = bytearray()
    payload = bytearray()
    for name, codec in CODECS.items():
        decode, encode = short_mappings(codec)
        ranges, reverse_ranges = gb18030_ranges() if codec == "gb18030" else ([], [])
        raw = (pack_rows(sorted(decode.items()), 2) + pack_rows(sorted(encode.items()), 2)
               + pack_rows(ranges, 3) + pack_rows(reverse_ranges, 3))
        # qUncompress reads a big-endian size followed by a zlib stream.
        compressed = struct.pack(">I", len(raw)) + zlib.compress(raw, 9)
        directory.extend(struct.pack(">24sII", name.encode("ascii"), len(payload), len(compressed)))
        payload.extend(compressed)
    output = Path(__file__).resolve().parents[1] / "src/core/legacy_encoding_tables.bin"
    output.write_bytes(struct.pack(">I", len(CODECS)) + directory + payload)


if __name__ == "__main__":
    main()
