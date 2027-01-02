"""Compares two outputs of match_states frame by frame: python3 -I states_diff.py <one> <other>. Ends with 1 if a frame differs or is missing."""
import sys

def recordings(path):
    out = []
    for line in open(path):
        words = line.split()
        if words[:1] == ['recording']: out.append([])
        elif len(words) == 2 and out: out[-1].append(words[1])
    return out

def differences(one, other):
    """For every recording: (frames in each, the first frame that differs or None)."""
    rows = [(len(a), len(b), next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), None)) for a, b in zip(one, other)]
    return rows, bool(one) and len(one) == len(other) and all(a == b and a and first is None for a, b, first in rows)

if __name__ == '__main__':
    assert differences([['a', 'b']], [['a', 'b']]) == ([(2, 2, None)], True)
    assert differences([['a', 'b']], [['a', 'c']]) == ([(2, 2, 1)], False)
    assert not differences([['a', 'b']], [['a']])[1] and not differences([], [])[1]
    rows, equal = differences(recordings(sys.argv[1]), recordings(sys.argv[2]))
    for n, (a, b, first) in enumerate(rows, 1):
        print(f'recording {n}: {a} and {b} frames,', 'all equal' if first is None and a == b else f'first difference in frame {first}' if first is not None else 'one ends early')
    print('EQUAL' if equal else 'DIFFERENT')
    sys.exit(not equal)
