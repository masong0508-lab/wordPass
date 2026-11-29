"""WordPass CJK1/CJK2 codecs, independent of fonts and external packages."""
import struct

HEADER = struct.Struct('<4sHHHHI')
TILE_RECORD = struct.Struct('<6HBB')
GLYPH = struct.Struct('<17H')
LABEL = struct.Struct('<15H')
MAX_PACK_BYTES = 4 * 1024 * 1024


def require(condition, message):
    if not condition:
        raise ValueError(message)


def checksum(data):
    value = 2166136261
    for byte in data:
        value = ((value ^ byte) * 16777619) & 0xffffffff
    return value


def bmp(cp):
    return 0 < cp <= 0xffff and not 0xd800 <= cp <= 0xdfff


def metadata_bytes(reading, meaning):
    require(all(bmp(ord(c)) and (ord(c) >= 160 or 32 <= ord(c) <= 126)
                for c in reading), 'invalid BMP reading')
    r = reading.encode('utf-8')
    require(len(r) <= 63, 'reading exceeds 63 bytes')
    require(1 <= len(meaning) <= 255 and all(' ' <= c <= '~' for c in meaning),
            'invalid ASCII meaning')
    return r + b'\0' + meaning.encode('ascii') + b'\0'


def check_coverage(records, glyphs, labels):
    required = {cp for tiles, _, _ in records for cp in tiles}
    required.update(ord(c) for _, reading, _ in records for c in reading if ord(c) >= 128)
    require(all(cp in glyphs and any(glyphs[cp]) for cp in required), 'missing visible glyph')
    require(all(1 <= len(label) <= 14 and all(cp in glyphs for cp in label)
                for label in labels), 'invalid UI label')


def encode_v2(records, glyphs, labels, ascii_font):
    """Encode (tile tuple, reading, meaning) records without changing their indices."""
    count = len(records)
    require(1 <= count <= 32768 and 1 <= len(glyphs) <= 8192, 'invalid pack counts')
    require(1 <= len(labels) <= 65535 and len(ascii_font) == 950, 'invalid font/label count')
    payload = bytearray()
    metadata = bytearray()
    offsets = [0]
    for tiles, reading, meaning in records:
        require(2 <= len(tiles) <= 6 and all(bmp(cp) for cp in tiles), 'invalid tile sequence')
        payload.extend(TILE_RECORD.pack(*tiles, *([0]*(6-len(tiles))), len(tiles), 0))
        metadata.extend(metadata_bytes(reading, meaning))
        offsets.append(len(metadata))
    order = sorted(range(count), key=lambda i: tuple(records[i][0]))
    payload.extend(struct.pack(f'<{count}H', *order))
    payload.extend(struct.pack(f'<{count+1}I', *offsets))
    for cp, rows in sorted(glyphs.items()):
        require(bmp(cp) and len(rows)==16 and all(0 <= r <= 65535 for r in rows), 'invalid glyph')
        payload.extend(GLYPH.pack(cp, *rows))
    check_coverage(records, glyphs, labels)
    for label in labels:
        payload.extend(LABEL.pack(*label, *([0]*(15-len(label)))))
    payload.extend(ascii_font)
    payload.extend(metadata)
    require(len(payload)+24 <= MAX_PACK_BYTES, 'pack exceeds 4 MiB')
    return (HEADER.pack(b'CJK2', count, len(glyphs), len(labels), 0, checksum(payload))
            + struct.pack('<II', len(metadata), 0) + payload)


def decode_pack(data):
    """Return a dict with records, glyphs, labels, ascii_font, order, format, resident_bytes.

    records is a list of (tuple(tile IDs), reading, meaning), glyphs maps IDs to
    tuples of 16 row masks, labels is a list of ID tuples, ascii_font is bytes.
    order is None for format 1 and a list of original indices for format 2.
    resident_bytes counts heap allocations on DS (24-byte descriptors and the
    retained sections), excluding the CjPack structure, cache and FILE state.
    """
    require(len(data) >= 16, 'short header')
    magic, count, ng, nu, flags, expected = HEADER.unpack_from(data)
    require(magic in (b'CJK1', b'CJK2') and flags == 0, 'invalid header')
    v2 = magic == b'CJK2'
    header_size = 24 if v2 else 16
    require(header_size <= len(data) <= (MAX_PACK_BYTES if v2 else 65536), 'invalid file length')
    require(nu and 1 <= count <= (32768 if v2 else 1024) and 1 <= ng <= (8192 if v2 else 1024),
            'invalid pack counts')
    require(checksum(memoryview(data)[header_size:]) == expected, 'checksum mismatch')
    metadata_len = 0
    tables_size = 0
    if v2:
        metadata_len, reserved = struct.unpack_from('<II',data,16)
        require(reserved == 0, 'nonzero reserved field')
        tables_size = count*2 + (count+1)*4
    stride = 14 if v2 else 76
    retained = tables_size + ng*34 + nu*30 + 950
    require(len(data) == header_size + stride*count + retained + metadata_len,
            'section lengths do not match')
    pos = header_size
    records = []
    for _ in range(count):
        fields = TILE_RECORD.unpack_from(data,pos)
        n = fields[6]
        require(2 <= n <= 6 and fields[7] == 0, 'invalid record length/padding')
        require(all(bmp(cp) for cp in fields[:n]), 'invalid tile')
        if v2:
            require(not any(fields[n:6]), 'nonzero unused tiles')
        reading, meaning = '', ''
        if not v2:
            texts = [bytes(data[pos+start:pos+start+31]).partition(b'\0') for start in (14,45)]
            require(all(text[1] for text in texts), 'unterminated legacy text')
            reading, meaning = (text[0].decode('ascii') for text in texts)
        records.append((fields[:n], reading, meaning))
        pos += stride
    order = None
    if v2:
        order = list(struct.unpack_from(f'<{count}H',data,pos))
        require(order == sorted(range(count),key=lambda i: records[i][0]), 'incorrect word order')
        pos += count*2
        offsets = struct.unpack_from(f'<{count+1}I',data,pos)
        require(offsets[0]==0 and offsets[-1]==metadata_len and
                all(a<b for a,b in zip(offsets,offsets[1:])), 'invalid metadata offsets')
        pos += (count+1)*4
    glyphs = {}
    last = 0
    for _ in range(ng):
        cp, *rows = GLYPH.unpack_from(data,pos)
        require(bmp(cp) and cp > last, 'invalid glyph order')
        glyphs[cp] = tuple(rows)
        last = cp
        pos += GLYPH.size
    labels = []
    for _ in range(nu):
        label = LABEL.unpack_from(data,pos)
        require(label[0] and label[-1]==0, 'unterminated or empty UI label')
        end = label.index(0)
        require(not v2 or not any(label[end:]), 'nonzero label padding')
        labels.append(label[:end])
        pos += LABEL.size
    ascii_font = bytes(data[pos:pos+950])
    pos += 950
    if v2:
        for i,(a,b) in enumerate(zip(offsets,offsets[1:])):
            require(b-a <= 320, 'oversize metadata')
            parts = bytes(data[pos+a:pos+b]).split(b'\0')
            require(len(parts)==3 and not parts[2], 'invalid metadata terminators')
            reading, meaning = parts[0].decode('utf-8'), parts[1].decode('ascii')
            metadata_bytes(reading,meaning)
            records[i] = (records[i][0],reading,meaning)
    check_coverage(records,glyphs,labels)
    return dict(records=records, glyphs=glyphs, labels=labels, ascii_font=ascii_font,
                order=order, format=2 if v2 else 1,
                resident_bytes=24*count + (retained if v2 else len(data)))
