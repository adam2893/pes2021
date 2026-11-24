"""Captured game states for pesemu specs: an EditData dump mapped at its captured base, with the owner object the code reaches it by.

Every value placed here names its evidence (Emu.define). Paths are under private-reference/ (never committed).
"""
from __future__ import annotations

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


def define_static_globals(e: Emu) -> None:
    """Globals written only by static initialisers, whose values are known from reading those initialisers."""
    e.define(0x1437F47F8, struct.pack('<I', 0x0000FFFF), 'Date_Invalid',
             'static initializer 0x140222210: or dword [0x1437F47F8], 0xFFFF; mov word [0x1437F47FA], 0 (FINDINGS 2026-11-24)')
