"""The reusable game image (src/tools/oracle/match_image.py): a function of the original runs on captured state, changes it, and after
rewind() the same call gives the same result from the same bytes, also from a checkpoint. Uses the match generator's draw on a global generator object.
Needs the owner's executable and any memory image of the game; skips (77) without them."""
import glob
import os
import struct
import sys

root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path.insert(0, os.path.join(root, 'src/tools/oracle'))
private = os.environ.get('PES_PRIVATE', os.path.join(root, 'private-reference'))
exe = os.path.join(os.environ.get('PES_DATA', os.path.join(root, 'eFootball-PES-2021/eFootball PES 2021/Data')), '..', 'PES2021.exe')
dump, library = os.path.join(private, 'probe65/out/ts65b.dmp'), os.path.join(private, 'me/crt/ucrtbase.img')
if not all(map(os.path.exists, (exe, dump, library))): sys.exit(77)
from match_image import MatchImage  # noqa: E402

DRAW, GENERATOR, STATE = 0x140A92470, 0x1436F36A8, 24
e = MatchImage(exe, dump, library)
captured = e.minidump.read(GENERATOR, STATE)
assert e.read(GENERATOR, STATE) == captured, 'the generator does not start from the captured bytes'


def draws(n):
    out = []
    for _ in range(n):
        r = e.call(DRAW, GENERATOR, 1)
        assert r.ok, r.stop
        out.append(r.rax & 0xffffffff)
    return out


first = draws(5)
changed = e.read(GENERATOR, STATE)
assert changed != captured and len(set(first)) > 1, 'the draw did not advance the generator'
page = e.minidump.threads[0].stack_start & ~0xfff  # heap or stack memory of the game: loaded on demand
before = e.read(page, 64)
e.write(page, b'\xee' * 64)
p = e.alloc(64)
assert e.rewind() == 2, 'expected the data section and one page to change'
assert e.read(GENERATOR, STATE) == captured and e.read(page, 64) == before, 'rewind left changed bytes'
assert e.alloc(64) == p, 'the heap does not start again at the same address'
assert draws(5) == first, 'the same call gave another result after rewind'
e.rewind()
e.write(GENERATOR + 12, struct.pack('<I', 12345))  # an experiment: the state of channel 1 changed
assert draws(5) != first, 'changing the input changed nothing'
e.rewind()
draws(2)
e.write(p := e.alloc(64), b'\xdd' * 64)
e.checkpoint()                                    # from here on rewind() comes back to this state
later, q = draws(3), e.alloc(64)
e.write(p, bytes(64))
e.rewind()
assert e.read(p, 64) == b'\xdd' * 64 and e.alloc(64) == q and draws(3) == later != first[:3], 'the checkpoint is not the state it was made in'
modes = e.float_modes()
assert modes.most_common(1)[0][0] == 0x1f80 and sum(modes.values()) == len(e.minidump.threads), modes
print('ok: %d blocks held, float modes %s' % (len(e._pristine), {hex(k): v for k, v in modes.items()}))
