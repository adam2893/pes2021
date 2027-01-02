#!/usr/bin/env python3
"""Are the inputs of two verification passes identical? Decides, by hashes alone, whether the full pass after a merge may be left out.

  same_inputs.py record <tree> <out.json>     hash everything a full pass reads (the tree must be clean); run it before AND after a pass
  same_inputs.py compare <a.json> <b.json>    exit 0 = every input identical, 3 = only the name records differ, 1 = something else differs
  same_inputs.py --self-test

Rule (user decision 2026-12-26, docs/user-decisions.md): the second full pass is left out only when `compare` says 0 or 3 between the record
taken AFTER a green pass and the record of the merged tree; with 3 the tests with the label `naming`, the only readers of the name records,
run again. In every other case the full pass runs. The light checks (src/tools/light_checks.sh) always run.

Fail closed: every tracked file counts unless it is on the short list NOT_READ; of a capture the whole folder counts that the
tests name; a missing or unreadable input stops the recording. The name database is not an input: every pass builds it anew from the seeds,
the executable and the tools, which all count. Hashes of large files are kept with size, time and inode in private-reference/.
"""
import hashlib, json, os, re, subprocess, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import MAIN, PRIVATE  # noqa: E402

GAME = f'{MAIN}/eFootball-PES-2021/eFootball PES 2021'
SCRIPTS = ['remediation/run_s1c.sh', 'remediation/gates.sh', 'remediation/fresh.sh', 'remediation/posts.sh', 'ia2b/run.sh']
READERS = ('tests/', 'CMakeLists.txt', 'cmake/', 'src/platform/', 'src/tools/oracle/', 'src/tools/me/')  # code that names capture files
NOT_READ = ('docs/', '.github/', '.claude/')      # and Markdown at the top, FINDINGS.md excepted
NAMES = ('FINDINGS.md', 'db/seeds/', 'db/sigs.tsv')  # read by the tests with the label `naming` only


def group_of(path):
    if path.startswith(NAMES): return 'names'
    if path.startswith(NOT_READ) or ('/' not in path and path.endswith('.md')): return None
    return 'program'


def git(tree, *a):
    return subprocess.run(['git', '-C', tree, *a], check=True, capture_output=True, text=True).stdout


def digest(items):
    return hashlib.sha256('\n'.join(sorted(items)).encode()).hexdigest()


class Hasher:
    def __init__(self, store):
        self.store = store
        self.known = json.load(open(store)) if store and os.path.exists(store) else {}

    def __call__(self, path):
        s = os.stat(path); key = [s.st_size, s.st_mtime_ns, s.st_ino]
        if self.known.get(path, [None])[0] != key:
            with open(path, 'rb') as f: self.known[path] = [key, hashlib.file_digest(f, 'sha256').hexdigest()]
        return self.known[path][1]

    def save(self):
        with open(self.store + '.new', 'w') as f: json.dump(self.known, f)
        os.replace(self.store + '.new', self.store)


def capture_folders(texts, root):
    """Folders below `root` that the code names: of each name the longest part that is a folder, all of its content."""
    top = {d for d in os.listdir(root) if os.path.isdir(f'{root}/{d}') and not d.startswith('.')}
    named = re.compile(r"""(?:["']/?|private-reference/)([\w-]+(?:/[\w.+-]+)*)""")   # after a quote, whichever quote it is: no pairs to lose count of
    stem = re.compile(r"""["']/?([a-z]{3,})["']""")                                  # "/probe" + number
    key = re.compile(r"""\[(["'])\w+\1\]|(["'])\w+\2:""")                            # s['me'] and {'me': 1} are keys, no folder (3 January 2027, pass s169a)
    use = set()
    for text in texts:
        for line in text.split('\n'):
            if line.lstrip().startswith(('//', '#include')): continue
            line = key.sub(' ', line)
            for word in stem.findall(line): use |= {d for d in top if re.fullmatch(word + r'\d+\w*', d)}
            for name in named.findall(line):
                part = name.split('/')
                if part[0] not in top: continue
                if '..' in part: part = part[:1]
                while not os.path.isdir('/'.join([root, *part])): part.pop()
                use.add('/'.join(part))
    return sorted(d for d in use if not any(d.startswith(o + '/') for o in use))


def files_below(path):
    if os.path.isfile(path): return [path]
    return [os.path.join(d, f) for d, _, fs in os.walk(path) for f in fs if not f.startswith('.')]


def record(tree, out):
    dirty = git(tree, 'status', '--porcelain', '--untracked-files=no').strip()
    if dirty: sys.exit(f'the tree has uncommitted changes:\n{dirty}')
    hasher = Hasher(f'{PRIVATE}/remediation/.input_hashes.json'); groups = {'program': {}, 'names': {}}; texts = []
    for line in git(tree, 'ls-tree', '-r', '-z', 'HEAD').split('\0'):
        if not line: continue
        meta, path = line.split('\t', 1); g = group_of(path)
        if g: groups[g][path] = ' '.join(meta.split())
        if path.startswith(READERS) and path.endswith(('.cpp', '.h', '.txt', '.py', '.cmake')) and os.path.getsize(f'{tree}/{path}') < 3_000_000:
            texts.append(open(f'{tree}/{path}', errors='replace').read())
    folders = capture_folders(texts, PRIVATE)
    captures = {f: hasher(f) for d in folders for f in files_below(f'{PRIVATE}/{d}') if os.path.exists(f)}
    game = {f: hasher(f) for f in files_below(GAME)}
    if not captures or not game: sys.exit('no captures or no game files found')
    program = groups['program']
    program['<captures>'] = digest(f'{k} {v}' for k, v in captures.items()); program['<game files>'] = digest(f'{k} {v}' for k, v in game.items())
    for s in SCRIPTS: program[f'<script> {s}'] = hasher(f'{PRIVATE}/{s}')
    program['<compiler>'] = digest([subprocess.run(c, check=True, capture_output=True, text=True).stdout for c in (['c++', '--version'], ['cmake', '--version'], ['sw_vers'])])
    hasher.save()
    json.dump({'commit': git(tree, 'rev-parse', 'HEAD').strip(), 'folders': folders, 'files': len(captures) + len(game), 'groups': groups, 'captures': captures}, open(out, 'w'))
    print(f'{len(program)} program inputs, {len(groups["names"])} name records, {len(captures)} captures in {len(folders)} folders, {len(game)} game files: {out}')


def differences(a, b):
    return {g: sorted(k for k in a[g].keys() | b[g].keys() if a[g].get(k) != b[g].get(k)) for g in ('program', 'names')}


def compare(pa, pb):
    a, b = json.load(open(pa)), json.load(open(pb)); d = differences(a['groups'], b['groups'])
    for g, keys in d.items(): print(f'{g}: ' + (f'{len(keys)} differ: ' + ', '.join(keys[:8]) if keys else 'identical'))
    if '<captures>' in d['program']:
        ca, cb = a['captures'], b['captures']; print('captures: ' + ', '.join(sorted(k for k in ca.keys() | cb.keys() if ca.get(k) != cb.get(k))[:8]))
    if d['program']: print('RESULT: full pass needed'); return 1
    print('RESULT: identical, light checks only' if not d['names'] else 'RESULT: only name records differ, light checks with the naming tests'); return 3 if d['names'] else 0


def self_test():
    import tempfile
    assert group_of('src/game/ml/finance.cpp') == 'program' and group_of('CMakeLists.txt') == 'program' and group_of('db/relocated_ordinary.tsv') == 'program'
    assert group_of('docs/a.md') is None and group_of('README.md') is None and group_of('FINDINGS.md') == 'names' and group_of('db/seeds/ports/x.tsv') == 'names'
    assert group_of('tests/README.md') == 'program' and group_of('new_folder/file') == 'program'  # unknown files count
    with tempfile.TemporaryDirectory() as t:
        os.makedirs(f'{t}/probe1/out'); os.makedirs(f'{t}/me/ball/one'); os.makedirs(f'{t}/unused')
        assert capture_folders(['x("/probe1/out/a.bin")', '// "unused/x"\ny("me/ball/one/f_" + n)'], t) == ['me/ball/one', 'probe1/out']
        assert capture_folders(['x("/probe1/out/a.bin"); y("/probe1/" + n)'], t) == ['probe1']  # named in part: all of it
        assert capture_folders(['x("/probe" + n)'], t) == ['probe1']
        assert capture_folders(["a = s['me'], {'me': 1}\nb = P + '/me/ball/one/' + s['me']"], t) == ['me/ball/one']  # a key beside a place
        assert capture_folders(["x(b ? 'probe1' : 'y')", "y(P, 'me')"], t) == ['me', 'probe1']
        assert capture_folders(['x(p + "/" + d, f), g(p + "/me/ball/game_" + n + ".txt")'], t) == ['me/ball']  # a one-character string before it
        p = f'{t}/f'; open(p, 'w').write('one'); h = Hasher(None); first = h(p); open(p, 'w').write('two!'); assert h(p) != first
    base = {'program': {'a': '1'}, 'names': {'n': '1'}}
    assert differences(base, {'program': {'a': '1', 'b': '2'}, 'names': {'n': '1'}}) == {'program': ['b'], 'names': []}  # an added file is a difference
    assert differences(base, {'program': {}, 'names': {'n': '2'}}) == {'program': ['a'], 'names': ['n']}
    print('same_inputs self-test ok')


if __name__ == '__main__':
    if sys.argv[1:] == ['--self-test']: self_test()
    elif len(sys.argv) == 4 and sys.argv[1] == 'record': record(sys.argv[2], sys.argv[3])
    elif len(sys.argv) == 4 and sys.argv[1] == 'compare': sys.exit(compare(sys.argv[2], sys.argv[3]))
    else: sys.exit(__doc__)
