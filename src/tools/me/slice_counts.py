#!/usr/bin/env python3
"""Progress of a slice of the match engine in numbers, from the list of its functions. usage: slice_counts.py docs/me/slice-a-functions.tsv"""
import collections
import sys

STATES = ('identified', 'understood', 'ported')  # each includes the ones after it
rows = [line.rstrip('\n').split('\t') for line in open(sys.argv[1]) if line.startswith('0x')]
if wrong := [r[0] for r in rows if r[3] not in STATES] + [a for a, n in collections.Counter(r[0] for r in rows).items() if n > 1]: sys.exit('unknown state or listed twice: ' + ', '.join(wrong))
print('%-8s' % 'part' + ''.join('%14s' % s for s in STATES) + '%14s' % 'bytes ported')
for part in sorted({r[2] for r in rows}) + ['all']:
    of = [r for r in rows if part in (r[2], 'all')]
    print('%-8s' % part + ''.join('%14d' % sum(STATES.index(r[3]) >= i for r in of) for i in range(3)) + '%9d of %d' % (sum(int(r[1]) for r in of if r[3] == 'ported'), sum(int(r[1]) for r in of)))
