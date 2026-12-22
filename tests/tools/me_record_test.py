#!/usr/bin/env python3
"""The match recorder on a made-up memory image: me_record.ps1 -SelfTest writes a recording, recording.py reads it back.

usage: python3 -I tests/tools/me_record_test.py   (exit 0 ok, 1 fail, 77 no pwsh)
"""
import os
import shutil
import subprocess
import sys
import tempfile

root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
if not shutil.which('pwsh'):
    print('me_record: skipped (pwsh missing)')
    sys.exit(77)
with tempfile.TemporaryDirectory() as tmp:
    run = lambda *c: subprocess.run(c, capture_output=True, text=True, env={**os.environ, 'TMPDIR': tmp, 'TEMP': tmp})
    r = run('pwsh', '-NoProfile', '-File', root + '/src/tools/vm/me_record.ps1', '-SelfTest')
    where = next((x.split(' ', 2)[2] for x in r.stdout.splitlines() if x.startswith('selftest ok ')), None)
    if where: r = run(sys.executable, '-I', root + '/src/tools/me/recording.py', 'selftest', where)
    ok = bool(where) and r.returncode == 0
    print('me_record: ok' if ok else 'me_record: FAIL\n%s%s' % (r.stdout, r.stderr))
    sys.exit(0 if ok else 1)
