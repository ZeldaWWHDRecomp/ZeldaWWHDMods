"""rmc.py: reference reader of .rmc music assets (rime codec), used by the guard and by reviewers.

An .rmc file holds one or more tracks of 32 kHz stereo music in the rime codec (decoder: tools/rmc/rmc.h, MPL-2.0): MDCT
frames of 1024 samples (or eight of 128), 25 bands, rANS-coded with context tables stored in the file. Layout, all
little-endian:

    0     4  magic "RMC1"
    4     2  version, 1
    6     2  track count, 1..64
    8     4  sample rate, 32000
    12    4  coded bytes: the sum of all tracks' bytes; the file ends right after them
    16  168  step tables, u16[2][42]
    184 1530 coefficient tables, u16[3][15][17]
    1714  2  zero
    1716 48 per track: name (28 bytes, a-z 0-9 _ -, zero-padded), offset, bytes, frames, last, flags (bit 0: loop)
    ...      the coded tracks, each starting at its offset from the end of the track list, in order, without gaps

`check` decodes every symbol of every track (the entropy layer; the MDCT synthesis cannot fail) and refuses a file that
reads past a track, leaves bytes over, or whose header and tables are not exactly as described. `wav` needs the C
reference decoder: cc -O2 -o rmc_decode tools/rmc/rmc_decode.c && ./rmc_decode file.rmc track out.wav
"""
import struct
import sys

N, NC, NB = 1024, 968, 25
HEADER = 1716
TRACK = 48
MAX_TRACKS = 64
MAX_FRAMES = 1 << 20
CTX = bytes([0,1,2,3,4,5,5,6,6,7,7,7,8,8,8,8,9,9,9,9,9,9,10,10,10,10,10,10,10,10,11,11,11,11,11,11,11,11,11,11,11,11,
             12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,12,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,13,
             13,13,13,13,13,13,13,13,14])
EDGE = [0,8,16,24,32,40,48,56,64,80,96,112,128,152,176,208,240,280,328,384,448,528,624,736,848,968]


class RmcError(ValueError):
    pass


def _table(values, rows, size):
    """cumulative frequency rows: 0, rising, ending in 4096, every symbol at least one"""
    out = []
    for r in range(rows):
        row = values[r * size:(r + 1) * size]
        if row[0] != 0 or row[-1] != 4096 or any(b <= a for a, b in zip(row, row[1:])):
            raise RmcError('frequency table is not a valid cumulative table')
        out.append(row)
    return out


def parse(data):
    """header, tables and the track list; raises RmcError"""
    if len(data) < HEADER or data[:4] != b'RMC1': raise RmcError('not an .rmc file')
    version, tracks, rate, coded = struct.unpack_from('<HHII', data, 4)
    if version != 1: raise RmcError('unknown .rmc version %d' % version)
    if not 1 <= tracks <= MAX_TRACKS: raise RmcError('track count out of range')
    if rate != 32000: raise RmcError('sample rate must be 32000')
    if data[1714:1716] != b'\0\0': raise RmcError('header padding is not zero')
    step = _table(struct.unpack_from('<84H', data, 16), 2, 42)
    flat = struct.unpack_from('<765H', data, 184)
    cum = [_table(flat[k * 255:(k + 1) * 255], 15, 17) for k in range(3)]
    start = HEADER + tracks * TRACK
    if len(data) != start + coded: raise RmcError('file size does not match the header (trailing or missing data)')
    names, entries, at = set(), [], 0
    for i in range(tracks):
        raw = data[HEADER + i * TRACK:HEADER + i * TRACK + 28]
        name = raw.rstrip(b'\0')
        if not name or b'\0' in name or any(c not in b'abcdefghijklmnopqrstuvwxyz0123456789_-' for c in name):
            raise RmcError('track %d: invalid name' % i)
        name = name.decode()
        if name in names: raise RmcError('duplicate track name ' + name)
        names.add(name)
        offset, size, frames, last, flags = struct.unpack_from('<5I', data, HEADER + i * TRACK + 28)
        if offset != at: raise RmcError(name + ': tracks must follow each other without gaps')
        if not 2 <= frames <= MAX_FRAMES or flags & ~1 or size < 8 or last + 4 > size: raise RmcError(name + ': invalid track entry')
        at += size
        entries.append(dict(name=name, offset=offset, bytes=size, frames=frames, last=last, loop=flags & 1))
    if at != coded: raise RmcError('track sizes do not add up to the coded bytes')
    return dict(step=step, cum=cum, tracks=entries, start=start)


def check_track(data, info, track, exact=True):
    """decodes every symbol of one track exactly as rmc.h does; raises RmcError on any overrun or mismatch.
    Returns the bytes the track uses (with exact=False the track may be followed by unused bytes)."""
    base, end = info['start'] + track['offset'], info['start'] + track['offset'] + track['bytes']
    step, cum, frames = info['step'], info['cum'], track['frames']
    p, x = base, 0
    sf = [[0] * NB for _ in range(2)]
    prev = [bytearray(NC + 1) for _ in range(2)]

    def renorm():
        nonlocal p, x
        while x < (1 << 23):
            if p >= end: raise RmcError(track['name'] + ': reads past the end of the track')
            x = ((x << 8) | data[p]) & 0xffffffff; p += 1

    def flat(bits):
        nonlocal x
        v = x & 4095; f = 4096 >> bits; s = v // f; x = f * (x >> 12) + (v - s * f); renorm(); return s

    def sym(row, n):
        nonlocal x
        v = x & 4095; lo, hi = 0, n
        if v < row[1]: hi = 1
        else:
            while hi - lo > 1:
                mid = (lo + hi) >> 1
                if row[mid] <= v: lo = mid
                else: hi = mid
        x = (row[lo + 1] - row[lo]) * (x >> 12) + v - row[lo]; renorm(); return lo

    for t in range(frames):
        indep = t == 0 or t == frames - 1
        if t == frames - 1:
            if p != base + track['last']: raise RmcError(track['name'] + ': last frame does not start at its stated offset')
        if t == frames - 1 or (t & 7) == 0:
            if p + 4 > end: raise RmcError(track['name'] + ': reads past the end of the track')
            x = int.from_bytes(data[p:p + 4], 'big'); p += 4
        flat(1); flat(1); flat(1); flat(1)
        for c in range(2):
            last, s, q = -30, sf[c], prev[c]
            for b in range(NB):
                v = sym(step[indep], 41) - 20
                s[b] = last + v if indep else s[b] + v
                last = s[b]
                if not -400 <= s[b] <= 160: raise RmcError(track['name'] + ': band step out of range')
            a1 = a2 = a3 = old = 0
            for k in range(NC):
                p1 = q[k]; n = 3 * a1 + 2 * a2 + a3
                if not indep: n += 2 * p1 + (old if k else p1) + (q[k + 1] if k + 1 < NC else 0)
                a = sym(cum[0 if k < 64 else 1 if k < 328 else 2][CTX[n if n < 85 else 85]], 16)
                a3, a2, a1, old = a2, a1, a, p1; q[k] = a
                if a == 15:
                    nb = flat(4)
                    for _ in range(nb): flat(1)
                if a: flat(1)
    if exact and p != end: raise RmcError(track['name'] + ': %d bytes left over after the last frame' % (end - p))
    return p - base


def check(data):
    """problems of an .rmc file, empty when every track decodes exactly"""
    try:
        info = parse(data)
        for track in info['tracks']: check_track(data, info, track)
    except RmcError as error:
        return [str(error)]
    except (struct.error, IndexError):
        return ['truncated .rmc file']
    return []


def main(argv):
    if len(argv) != 3 or argv[1] not in ('check', 'info'):
        print('usage: rmc.py check|info file.rmc', file=sys.stderr); return 2
    data = open(argv[2], 'rb').read()
    if argv[1] == 'info':
        for t in parse(data)['tracks']:
            print('%-28s %8d bytes %6d frames %7.2f s%s' % (t['name'], t['bytes'], t['frames'], (t['frames'] - (0 if t['loop'] else 1)) * N / 32000, ' loop' if t['loop'] else ''))
        return 0
    problems = check(data)
    for problem in problems: print(argv[2] + ': ' + problem)
    if not problems: print(argv[2] + ': decodes fully')
    return 1 if problems else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
