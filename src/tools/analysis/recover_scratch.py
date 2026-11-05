# Rebuild private-reference/scratch files from session transcripts (Write calls and cat heredocs), in time order.
import json, re, sys, glob, os
OUT = sys.argv[1]
files = sorted(glob.glob(os.path.expanduser('~/.claude/projects/-Users-Adam-Documents-pes2021/**/*.jsonl'), recursive=True))
ops = []
HD = re.compile(r"cat\s+(>>?)\s*(\S*scratch/[^\s<;&|]+)\s*<<\s*'?(\w+)'?\n(.*?)\n\3(?:\n|$)", re.S)
SED = re.compile(r"sed -i ''? ?.*?(\S*scratch/[\w./-]+\.py)")
for f in files:
    for line in open(f, errors='replace'):
        try: d = json.loads(line)
        except Exception: continue
        ts = d.get('timestamp', '')
        msg = d.get('message') or {}
        for c in (msg.get('content') or []) if isinstance(msg.get('content'), list) else []:
            if c.get('type') != 'tool_use': continue
            i = c.get('input') or {}
            if c.get('name') == 'Write' and '/scratch/' in i.get('file_path', ''):
                ops.append((ts, 'w', i['file_path'].split('/scratch/')[1], i.get('content', ''), f))
            if c.get('name') == 'Bash':
                cmd = i.get('command', '')
                for m in HD.finditer(cmd):
                    ops.append((ts, 'a' if m.group(1) == '>>' else 'w', m.group(2).split('scratch/')[1], m.group(4) + '\n', f))
                for m in SED.finditer(cmd):
                    ops.append((ts, 'sed', m.group(1).split('scratch/')[1], cmd, f))
ops.sort(key=lambda o: o[0])
state, seds = {}, {}
for ts, k, name, body, f in ops:
    if k == 'w': state[name] = body
    elif k == 'a': state[name] = state.get(name, '') + body
    else: seds.setdefault(name, []).append((ts, body))
for name, body in state.items():
    p = os.path.join(OUT, name); os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, 'w').write(body)
print('files', len(state)); print('\n'.join(sorted(state)))
print('--- sed edits to re-apply by hand:')
for name, l in seds.items():
    for ts, c in l: print(name, ts, c[:300].replace('\n', ' | '))
