"""Copies the two programs from an image of the disc to data/disc and checks their SHA-1.

usage: python3 -I tools/disc.py CUE

CUE is a cue sheet or the image of the data track. The build needs no other file of the disc.
"""
import hashlib
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import program as programs  # noqa: E402

SECTOR = 2048
# A raw sector starts with SYNC. Its user data follows after 16 bytes.
RAW, SYNC, HEADER = 2352, b"\x00" + b"\xff" * 10 + b"\x00", 16


def data_track(path):
    """Track 1 is the data track, so it is in the first file of the cue sheet."""
    if not path.lower().endswith(".cue"):
        return path
    with open(path, encoding="latin-1") as sheet:
        named = re.search(r'^\s*FILE\s+(?:"([^"]+)"|(\S+))', sheet.read(), re.M | re.I)
    if not named:
        raise SystemExit(f"disc: {path} names no file")
    return os.path.join(os.path.dirname(os.path.abspath(path)), named[1] or named[2])


class Disc:
    def __init__(self, path):
        self.image = open(path, "rb")
        self.raw = self.image.read(len(SYNC)) == SYNC
        volume = self.read(16, SECTOR)
        if volume[1:6] != b"CD001":
            raise SystemExit(f"disc: {path} holds no ISO 9660 file system")
        self.root = self.record(volume, 156)

    def read(self, sector, size):
        out = bytearray()
        while len(out) < size:
            self.image.seek(sector * RAW + HEADER if self.raw else sector * SECTOR)
            piece = self.image.read(SECTOR)
            if len(piece) < SECTOR:
                raise SystemExit("disc: the image ends too early")
            out += piece
            sector += 1
        return bytes(out[:size])

    @staticmethod
    def record(folder, at):
        """Returns name, first sector and size of a directory record."""
        sector, size = struct.unpack_from(">I4xI", folder, at + 6)
        name = folder[at + 33:at + 33 + folder[at + 32]]
        return name.split(b";")[0].decode("latin-1"), sector, size

    def file(self, wanted):
        _, sector, size = self.root
        folder = self.read(sector, size)
        at = 0
        while at < size:
            if not folder[at]:
                # Records don't cross sectors. The rest of this one is empty.
                at = (at // SECTOR + 1) * SECTOR
                continue
            name, first, length = self.record(folder, at)
            if name == wanted:
                return self.read(first, length)
            at += folder[at]
        return None


def main():
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        raise SystemExit(__doc__)
    disc = Disc(data_track(sys.argv[1]))
    found = {}
    for name, row in programs.programs().items():
        content = disc.file(row["file"])
        if content is None:
            raise SystemExit(f"disc: this disc has no file {row['file']}")
        have = hashlib.sha1(content).hexdigest()
        if have != row["sha1"]:
            raise SystemExit(f"disc: {row['file']} has SHA-1 {have}, but the USA release has {row['sha1']}")
        found[row["file"]] = content
    os.makedirs(programs.DISC, exist_ok=True)
    for file, content in found.items():
        with open(os.path.join(programs.DISC, file), "wb") as out:
            out.write(content)
        print(f"disc: {file} copied to data/disc, {len(content):,} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
