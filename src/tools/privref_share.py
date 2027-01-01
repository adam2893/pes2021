#!/usr/bin/env python3
"""Let large files of private-reference share disk blocks with their Git LFS objects (docs/storage-plan.md).

A file over 10 MB is stored twice: as the working file and as the LFS object. This replaces the working file by an
independent APFS clone of the object (no hard link, no symbolic link: a later write to one never reaches the other).

usage: privref_share.py [--apply] <repository>     without --apply it only checks and counts
       privref_share.py --self-test

Run it through `privref_backup.sh share`, which holds the backup lock and has checked that the backup is on the server.
A file is left alone when it is excluded, in use, changed since the backup, hard linked, different from its committed
pointer, or when the object does not have the hash its name says. Repeating a run is harmless.

A file's age does not matter. A write that ended before the swap shows in the old file's size and time; a program that could
still write to the old file has it open or mapped, which is asked after the swap, when no program can newly open it by name; a
program that opens the file later gets the clone. In the first two cases the old file goes back to its place.
"""
import ctypes, hashlib, mmap, os, re, stat, struct, subprocess, sys, tempfile, time

EXCLUDE = ('me/port-c/', 'me/tools/')   # written during the day by the match-engine work
LIBC = ctypes.CDLL(None, use_errno=True)
RENAME_SWAP, COPYFILE_METADATA, CLONE_ID = 2, 7, 0x100


class AttrList(ctypes.Structure):
    _fields_ = [('count', ctypes.c_ushort), ('reserved', ctypes.c_ushort)] + [
        (n, ctypes.c_uint) for n in ('common', 'volume', 'directory', 'file', 'fork')]


def clone_id(path):
    """The APFS id that a file and its unmodified clones have in common; None when the system does not give one."""
    wanted, buffer = AttrList(5, 0, 0, 0, 0, 0, CLONE_ID), ctypes.create_string_buffer(64)
    if LIBC.getattrlist(os.fsencode(path), ctypes.byref(wanted), buffer, 64, 0x21) != 0:
        return None
    length, value = struct.unpack_from('<IQ', buffer)
    return value if length == 12 else None


def check(result, what):
    if result != 0:
        raise OSError(ctypes.get_errno(), what)


def git(repo, *args):
    return subprocess.run(['git', '-C', repo, *args], capture_output=True, check=True).stdout


def committed_objects(repo):
    """(path, object id, size) of every LFS pointer at HEAD."""
    entries = []
    for entry in git(repo, 'ls-tree', '-r', '-l', '-z', 'HEAD').split(b'\0'):
        if entry:
            head, path = entry.split(b'\t', 1)
            _, kind, blob, size = head.split()
            if kind == b'blob' and int(size) < 1024:
                entries.append((os.fsdecode(path), blob))
    answers = subprocess.run(['git', '-C', repo, 'cat-file', '--batch'], input=b'\n'.join(b for _, b in entries) + b'\n',
                             capture_output=True, check=True).stdout
    at = 0
    for path, _ in entries:
        end = answers.index(b'\n', at)
        size = int(answers[at:end].split()[2])
        text = answers[end + 1:end + 1 + size]
        at = end + 2 + size
        found = re.fullmatch(rb'version https://git-lfs[^\n]*\noid sha256:([0-9a-f]{64})\nsize (\d+)\n', text)
        if found:
            yield path, found[1].decode(), int(found[2])


def open_for_writing(repo):
    """Paths below the repository that some program of this user holds open for writing."""
    out = subprocess.run(['/usr/sbin/lsof', '-w', '-n', '-P', '-u', str(os.getuid()), '-F', 'an'], capture_output=True).stdout
    if not out:
        raise RuntimeError('lsof gave no answer')
    paths, access = set(), ''
    for line in os.fsdecode(out).splitlines():
        if line[0] == 'f':
            access = ''
        elif line[0] == 'a':
            access = line[1:]
        elif line[0] == 'n' and access in ('w', 'u') and line[1:].startswith(repo + '/'):
            paths.add(line[1:])
    return paths


def in_use(path):
    """True when a program of this user has the file open or mapped, for reading too (mere watchers do not count)."""
    found = LIBC.proc_listpidspath(1, 0, os.fsencode(path), 2, (ctypes.c_int * 64)(), 256)
    check(min(found, 0), 'proc_listpidspath')
    return found > 0


def same_and_whole(path, thing, oid):
    """True when both files hold the same bytes and these have the recorded hash."""
    digest = hashlib.sha256()
    with open(path, 'rb') as a, open(thing, 'rb') as b:
        while True:
            x, y = a.read(1 << 22), b.read(1 << 22)
            if x != y:
                return False
            if not x:
                return digest.hexdigest() == oid
            digest.update(x)


def mark(path):
    s = os.lstat(path)
    return s.st_ino, s.st_size, s.st_mtime_ns, s.st_ctime_ns, s.st_nlink


def swap_in(path, thing, before, spare):
    """Put a clone of the object in the file's place; False when the file changed or is in use (it then stays)."""
    with open(thing, 'rb') as f:
        os.fsync(f.fileno())
    check(LIBC.clonefile(os.fsencode(thing), os.fsencode(spare), 0), 'clonefile')
    check(LIBC.copyfile(os.fsencode(path), os.fsencode(spare), None, COPYFILE_METADATA), 'copyfile')
    s = os.lstat(path)
    os.utime(spare, ns=(s.st_atime_ns, s.st_mtime_ns))
    clone = mark(spare)
    if mark(path) != before or in_use(path):
        os.unlink(spare)
        return False
    check(LIBC.renamex_np(os.fsencode(spare), os.fsencode(path), RENAME_SWAP), 'renamex_np')
    # The old file now has the spare name. First who holds it, then whether it was written: a writer that lets go in between
    # shows in the second. The change time is left out: the renaming itself sets it.
    if not in_use(spare) and mark(spare)[:3] == before[:3]:
        os.unlink(spare)
        return True
    check(LIBC.renamex_np(os.fsencode(spare), os.fsencode(path), RENAME_SWAP), 'renamex_np back')
    for _ in range(50):
        if not in_use(spare):
            break
        time.sleep(0.1)
    if in_use(spare) or mark(spare)[:3] != clone[:3]:
        raise RuntimeError(f'{path} was used while it was exchanged; {spare} may hold a write: compare the two by hand')
    os.unlink(spare)
    return False


def run(repo, apply):
    repo = os.path.realpath(repo)
    spare = os.path.join(repo, '.git', 'share-spare')
    if os.path.lexists(spare):
        raise RuntimeError(spare + ' is left from a broken run; it may be the only copy of a file: look before removing it')
    busy, counts, failed = open_for_writing(repo), {}, 0
    shared = size_shared = 0
    for path, oid, size in committed_objects(repo):
        file, thing = os.path.join(repo, path), os.path.join(repo, '.git/lfs/objects', oid[:2], oid[2:4], oid)
        try:
            before = mark(file)
            reason = ('excluded' if path.startswith(EXCLUDE) else
                      'not a plain file' if not stat.S_ISREG(os.lstat(file).st_mode) else
                      'no local object' if not os.path.isfile(thing) else
                      'changed since the backup' if before[1] != size else
                      'hard linked' if before[4] != 1 else
                      'shared already' if clone_id(file) is not None and clone_id(file) == clone_id(thing) else
                      'open for writing' if file in busy else '')
            if not reason and not same_and_whole(file, thing, oid):
                reason = 'content differs from the backup'
                failed += 1
                print('DIFFERENT ' + path)
            if not reason and apply and not swap_in(file, thing, before, spare):
                reason = 'changed or in use during the run'
        except FileNotFoundError:
            if os.path.lexists(spare):
                raise
            reason = 'missing'
        if reason:
            counts[reason] = counts.get(reason, 0) + 1
        else:
            shared, size_shared = shared + 1, size_shared + size
    print('%s %d files, %.2f GB' % ('shared' if apply else 'would share', shared, size_shared / 2**30))
    print('left alone: ' + (', '.join('%s %d' % c for c in sorted(counts.items())) or 'none'))
    return 1 if failed else 0


def self_test():
    with tempfile.TemporaryDirectory() as folder:
        repo = os.path.realpath(folder)
        for args in (['init', '-q'], ['config', 'user.name', 't'], ['config', 'user.email', 't@example.invalid'],
                     ['lfs', 'install', '--local'], ['lfs', 'track', '*.bin']):
            git(repo, *args)
        names = ['a.bin', 'new.bin', 'open.bin', 'edited.bin', 'bad.bin', 'me/tools/x.bin']
        os.makedirs(repo + '/me/tools')
        old = time.time() - 3 * 86400
        content = {n: os.urandom(1 << 20) for n in names}
        for n, data in content.items():
            with open(os.path.join(repo, n), 'wb') as f:
                f.write(data)
            os.utime(os.path.join(repo, n), (old, old))
        os.chmod(repo + '/a.bin', 0o600)
        git(repo, 'add', '-A')
        git(repo, 'commit', '-qm', 't')
        os.utime(repo + '/new.bin')
        with open(repo + '/edited.bin', 'r+b') as f:   # same size, old time: only the comparison can notice it
            f.write(b'edited')
        os.utime(repo + '/edited.bin', (old, old))
        content['edited.bin'] = b'edited' + content['edited.bin'][6:]
        oid = {p: o for p, o, _ in committed_objects(repo)}
        assert set(oid) == set(names)
        thing = lambda n: os.path.join(repo, '.git/lfs/objects', oid[n][:2], oid[n][2:4], oid[n])
        os.chmod(thing('bad.bin'), 0o644)
        with open(thing('bad.bin'), 'r+b') as f:       # a damaged object must never replace a file
            f.write(b'damage')
        before = os.stat(repo + '/a.bin')
        with open(repo + '/open.bin', 'r+b'):
            assert run(repo, True) == 1                # the two differences are reported
        after = os.stat(repo + '/a.bin')
        assert clone_id(repo + '/a.bin') == clone_id(thing('a.bin')) and after.st_nlink == 1
        assert clone_id(repo + '/new.bin') == clone_id(thing('new.bin'))    # written a moment ago
        assert (after.st_mode, after.st_mtime_ns, after.st_uid) == (before.st_mode, before.st_mtime_ns, before.st_uid)
        for n in names:
            with open(os.path.join(repo, n), 'rb') as f:
                assert f.read() == content[n], n
            assert os.stat(os.path.join(repo, n)).st_ino != os.stat(thing(n)).st_ino
            assert n in ('a.bin', 'new.bin') or clone_id(os.path.join(repo, n)) != clone_id(thing(n)), n
        inode = after.st_ino
        run(repo, True)
        assert os.stat(repo + '/a.bin').st_ino == inode    # a second run changes nothing
        with open(repo + '/a.bin', 'r+b') as f:            # independent: a write does not reach the object
            f.write(b'written')
        with open(thing('a.bin'), 'rb') as f:
            assert f.read() == content['a.bin']
        # A write between the comparison and the swap keeps the written file.
        seen = mark(repo + '/open.bin')
        with open(repo + '/open.bin', 'r+b') as f:
            f.write(b'late')
        assert not swap_in(repo + '/open.bin', thing('open.bin'), seen, repo + '/.git/share-spare')
        with open(repo + '/open.bin', 'rb') as f:
            assert f.read(4) == b'late'
        # A program that still has the file, open or only mapped, keeps it, whatever moment it came: also just before the swap.
        late, path, spare = in_use, repo + '/new.bin', repo + '/.git/share-spare'
        for hold in ('open', 'mapped', 'at the swap'):
            before, f = mark(path), None if hold == 'at the swap' else open(path, 'r+b')
            if hold == 'mapped':
                f, handle = mmap.mmap(f.fileno(), 0), f
                handle.close()
            if hold == 'at the swap':
                def in_use_late(p):
                    nonlocal f
                    if p == path and f is None:
                        assert not late(p)
                        f = open(p, 'r+b')
                        return False
                    return late(p)
                globals()['in_use'] = in_use_late
            assert not swap_in(path, thing('new.bin'), before, spare), hold
            globals()['in_use'] = late
            assert not os.path.lexists(spare) and mark(path)[0] == before[0], hold
            f.write(hold.encode())
            f.close()
            with open(path, 'rb') as g:
                assert g.read(len(hold)) == hold.encode()
        open(repo + '/.git/share-spare', 'w').close()
        try:
            run(repo, True)
            raise AssertionError('a left-over spare file was not noticed')
        except RuntimeError:
            pass
    print('self-test passed')
    return 0


if __name__ == '__main__':
    arguments = sys.argv[1:]
    if arguments == ['--self-test']:
        sys.exit(self_test())
    apply = '--apply' in arguments
    rest = [a for a in arguments if a != '--apply']
    if len(rest) != 1 or rest[0].startswith('-'):
        sys.exit(__doc__)
    sys.exit(run(rest[0], apply))
