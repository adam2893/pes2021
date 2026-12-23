"""Captured game states for pesemu specs: an EditData dump mapped at its captured base, with the owner object the code reaches it by.

Every value placed here names its evidence (Emu.define). Paths are under private-reference/ (never committed).
"""
from __future__ import annotations

import os
import struct
from dataclasses import dataclass, field

from pesemu import Emu

EDITDATA_SIZE = 0x1877068           # owner initialiser 0x1414B6F50 (FINDINGS 2026-11-21, probe 56)
OWNER_GLOBAL = 0x143705E10          # EditData_GetOwner 0x1414B6A60: mov rax, [0x143705E10]; ret (confirmed)
MODE_MANAGER_GLOBAL = 0x143704E38   # GameMode_GetCurrentManager 0x14149A470 returns this pointer


@dataclass
class Capture:
    name: str
    edit_path: str
    edit_base: int     # EditData address in the game at capture time
    evidence: str      # where the base comes from
    # Other owner objects captured at the same moment: owner offset -> (dump path, address in the game, evidence)
    owner_objects: dict[int, tuple[str, int, str]] = field(default_factory=dict)


# Probe 61 (2026-11-23): one session, EditData at the same base for every dump (MLRUN and BSENTRY lines of run61.log).
P61 = 'private-reference/probe61/'
PROBE61_BS = Capture('probe61 BuildSeason entry', P61 + 'edit61_bs.bin', 0x7FF4DA750010, 'run61.log BSENTRY edit=00007ff4da750010', {
    0x78: (P61 + 'rt61_bs.bin', 0x7FF4F9880010, 'owner+0x78 runtime block, 0x39A8F0 bytes (run61.log BSENTRY rt=00007ff4f9880010)'),
    0x50: (P61 + 'sys61b_bs.bin', 0x7FF4FC840010, 'owner+0x50 system data, 0x40000 bytes (run61.log MLRUN sys=00007ff4fc840010)')})
PROBE61_ML = Capture('probe61 MLSetup_Run entry', P61 + 'edit61_ml.bin', 0x7FF4DA750010, 'run61.log MLRUN edit=00007ff4da750010')

# Probe 64 (2026-11-25): MLSetup_RemapContracts entry (A), loop 1 exit (B), return (C), MLSetup_NormalizeLoanEnds entry (D) and
# return (E), one session and one thread. Owner +0x48/+0x50/+0x78 in the logged owner bytes equal the A line's pointers.
P64 = 'private-reference/probe64/'
PROBE64_A = Capture('probe64 remap entry', P64 + 'edit64_a.bin', 0x7FF4DA4B0010, 'run64.log A edit=00007ff4da4b0010', {
    0x78: (P64 + 'rt64_a.bin', 0x7FF4DD970010, 'owner+0x78 runtime block, 0x39A8F0 bytes (run64.log A rt=00007ff4dd970010)'),
    0x50: (P64 + 'sys64_a.bin', 0x7FF4DE100010, 'owner+0x50 system data, 0x40000 bytes (run64.log A sys=00007ff4de100010)')})
PROBE64_RNG = {  # generator words logged at each point (run64.log A_RNG .. E_RNG)
    'A': (0x13A31A65, 0x159A55E5, 0x1F123BB5, 0x05491333),
    'B': (0xDF5E03F3, 0x67C5B65F, 0x516CAB60, 0xA9C8D971)}
PROBE64_DATA = (P64 + 'data64_a.bin', 0x14339B000)  # the whole .data section at A (0x72A000 bytes)


def map_editdata(e: Emu, cap: Capture, edit: bytes | None = None) -> int:
    """Map EditData at its captured base and give the code its only route to it: the owner global and owner +0x48.
    The rest of the owner object stays undefined (reading it stops the run)."""
    data = edit if edit is not None else open(cap.edit_path, 'rb').read()
    assert len(data) == EDITDATA_SIZE, len(data)
    e.load('editdata', cap.edit_base, data)
    owner = e.synthetic('owner', 0xE0)  # owner object size 0xE0 (Memory_AllocFrom at 0x1414B60B8, probe 56)
    e.define(owner + 0x48, struct.pack('<Q', cap.edit_base), 'owner+0x48', 'EditData pointer: ' + cap.evidence)
    for off, (path, va, why) in cap.owner_objects.items():
        e.load('owner+%#x' % off, va, open(path, 'rb').read())
        e.define(owner + off, struct.pack('<Q', va), 'owner+%#x' % off, why)
    e.define(OWNER_GLOBAL, struct.pack('<Q', owner), 'owner global', 'EditData_GetOwner reads [0x143705E10] (confirmed read)')
    return cap.edit_base


def define_mode_manager(e: Emu, mode_id: int = 0x13) -> None:
    """The game-mode manager with only its mode id (+0xF0): 0x13 = UEFA Master League (kind 9), read at run time by probe 8."""
    mgr = e.synthetic('mode manager', 0x100)
    e.define(mgr + 0xF0, struct.pack('<I', mode_id), 'mode id', 'manager +0xF0 = 0x13 read at run time (probe 8, FINDINGS 2026-11-04)')
    e.define(MODE_MANAGER_GLOBAL, struct.pack('<Q', mgr), 'mode manager global', 'GameMode_GetCurrentManager 0x14149A470 returns [0x143704E38]')


def define_kickoff_table(e: Emu) -> None:
    """Competition_KickoffConfig_Table: 165 rows of 0x108 bytes that a static initialiser fills at start-up, from the captured .data section of
    probe 64. PES_PRIVATE names the private-reference folder when the current directory does not hold it."""
    table, size = 0x1434FDF00, 165 * 0x108
    with open(PROBE64_DATA[0].replace('private-reference', os.environ.get('PES_PRIVATE', 'private-reference'), 1), 'rb') as f:
        f.seek(table - PROBE64_DATA[1])
        e.define(table, f.read(size), 'kick-off table', 'filled by a static initialiser; the captured .data section of probe 64')


def define_static_globals(e: Emu) -> None:
    """Globals written only by static initialisers, whose values are known from reading those initialisers."""
    e.define(0x1437F47F8, struct.pack('<I', 0x0000FFFF), 'Date_Invalid',
             'static initializer 0x140222210: or dword [0x1437F47F8], 0xFFFF; mov word [0x1437F47FA], 0 (FINDINGS 2026-11-24)')
