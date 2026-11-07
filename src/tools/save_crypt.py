#!/usr/bin/env python3
"""Decrypt and re-encrypt PES 2021 save containers (ML, EDIT, SYSTEM files).

usage: save_crypt.py check <save>...              decrypt, re-encrypt, compare byte for byte
       save_crypt.py decrypt <save> <out_dir>     write header.bin, description.bin, logo.png,
                                                  data.dat, serial.bin to out_dir

Container layout and cipher follow the design documented by pes21-ml-editor
(github.com/felipemikeias/pes21-ml-editor, docs/SAVE_FORMAT.md, Apache-2.0/MIT), itself based on
the public-domain pesXdecrypter. Written from that description, not copied.
The 64-byte master key is read from private-reference/keys/pes21_master.bin (git-ignored);
decrypted output is game data: write it under private-reference/ only.
"""
import random, struct, sys
from pathlib import Path

ENC, FH = 320, 208
KEY_FILE = Path(__file__).resolve().parents[2] / "private-reference/keys/pes21_master.bin"
M32 = 0xFFFFFFFF


def ror(x, n): return ((x >> n) | (x << (32 - n))) & M32
def rol(x, n): return ((x << n) | (x >> (32 - n))) & M32


def crypt(key, buf):
    """XOR keystream; its own inverse. MT19937 init_by_array over the key's 16 LE words."""
    if key[60:64] == b"\0\0\0\0":
        # shortcut: random.seed() drops leading zero words, which changes init_by_array; never seen
        raise ValueError("key top word is zero; seed via a real init_by_array")
    mt = random.Random(int.from_bytes(key, "little"))
    nxt = mt.getrandbits
    c0, c1, c2, c3 = nxt(32), nxt(32), nxt(32), nxt(32)
    n = len(buf) // 4
    words = list(struct.unpack_from("<%dI" % n, buf))
    for i in range(n):
        c4 = nxt(32)
        words[i] ^= c4 ^ c3 ^ c2 ^ c1 ^ c0
        c0, c1, c2, c3 = ror(c1, 15), rol(c2, 11), rol(c3, 7), ror(c4, 13)
    out = bytearray(struct.pack("<%dI" % n, *words))
    rest = buf[n * 4:]
    if rest:
        v = struct.unpack("<I", bytes(rest) + b"\0" * (4 - len(rest)))[0] ^ nxt(32) ^ c3 ^ c2 ^ c1 ^ c0
        out += struct.pack("<I", v)[:len(rest)]
    return bytes(out)


def shuffle(k):  # reverse bytes inside each 8-byte lane; its own inverse
    return b"".join(k[i:i + 8][::-1] for i in range(0, 64, 8))


def enc_header(hdr, master):  # bytes 256..320 are the clear-text per-save seed
    key = bytes(a ^ b for a, b in zip(hdr[256:320], shuffle(master)))
    return crypt(key, hdr)[:256] + hdr[256:320]


def rolling(plain):
    k = bytearray(plain[:64])
    for i, b in enumerate(plain[64:]):
        k[i & 63] ^= b
    return bytes(k)


def block_key(roll, param):
    return b"".join(struct.pack("<Q", struct.unpack_from("<Q", roll, i)[0] ^ param) for i in range(0, 64, 8))


def decrypt(file, master):
    eh = enc_header(file[:ENC], master)
    roll = rolling(eh)
    fh = crypt(block_key(roll, FH), file[ENC:ENC + FH])
    data_n, logo_n, desc_n, ser_n = struct.unpack_from("<4I", fh, 64)
    sizes = [desc_n, logo_n, data_n, ser_n * 2]
    if ENC + FH + sum(sizes) != len(file):
        raise ValueError("block sizes do not add up to the file length: wrong key or not a save")
    blocks, pos = [], ENC + FH
    for param, n in enumerate(sizes):
        blocks.append(crypt(block_key(roll, param), file[pos:pos + n]))
        pos += n
    return eh, fh, blocks


def encrypt(eh, fh, blocks, master):
    roll = rolling(eh)
    out = [enc_header(eh, master), crypt(block_key(roll, FH), fh)]
    out += [crypt(block_key(roll, p), b) for p, b in enumerate(blocks)]
    return b"".join(out)


def main():
    master = KEY_FILE.read_bytes()
    cmd, args = sys.argv[1], sys.argv[2:]
    if cmd == "check":
        bad = 0
        for p in args:
            f = Path(p).read_bytes()
            eh, fh, blocks = decrypt(f, master)
            same = encrypt(eh, fh, blocks, master) == f
            bad += not same
            print("%s %s type=%s version=%s data=%d" % ("ok" if same else "MISMATCH", p,
                  fh[144:176].split(b"\0")[0].decode(), fh[176:208].split(b"\0")[0].decode(), len(blocks[2])))
        sys.exit(1 if bad else 0)
    if cmd == "decrypt":
        eh, fh, blocks = decrypt(Path(args[0]).read_bytes(), master)
        out = Path(args[1]); out.mkdir(parents=True, exist_ok=True)
        for name, b in zip(["description.bin", "logo.png", "data.dat", "serial.bin"], blocks):
            (out / name).write_bytes(b)
        (out / "header.bin").write_bytes(fh)
        (out / "encrypt_header.bin").write_bytes(eh)
        print("wrote", out)
        return
    sys.exit(__doc__)


if __name__ == "__main__":
    main()
