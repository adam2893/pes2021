# MSVC STL std::sort (introsort) emulation: _Sort_unchecked with _Partition_by_median_guess_unchecked, ISORT_MAX 32.
def msvc_sort(a, lt):
    def med3(f, m, l):
        if lt(a[m], a[f]): a[m], a[f] = a[f], a[m]
        if lt(a[l], a[m]):
            a[l], a[m] = a[m], a[l]
            if lt(a[m], a[f]): a[m], a[f] = a[f], a[m]
    def guess_median(f, m, l):
        cnt = l - f
        if 40 < cnt:
            step = (cnt + 1) >> 3; two = step << 1
            med3(f, f + step, f + two); med3(m - step, m, m + step); med3(l - two, l - step, l); med3(f + step, m, l - step)
        else:
            med3(f, m, l)
    def partition(first, last):
        mid = first + ((last - first) >> 1)
        guess_median(first, mid, last - 1)
        pf, pl = mid, mid + 1
        while first < pf and not lt(a[pf - 1], a[pf]) and not lt(a[pf], a[pf - 1]): pf -= 1
        while pl < last and not lt(a[pl], a[pf]) and not lt(a[pf], a[pl]): pl += 1
        gf, gl = pl, pf
        while True:
            while gf < last:
                if lt(a[pf], a[gf]): gf += 1; continue
                elif lt(a[gf], a[pf]): break
                elif pl != gf: a[pl], a[gf] = a[gf], a[pl]; pl += 1
                else: pl += 1
                gf += 1
            while first < gl:
                if lt(a[gl - 1], a[pf]): gl -= 1; continue
                elif lt(a[pf], a[gl - 1]): break
                else:
                    pf -= 1
                    if pf != gl - 1: a[pf], a[gl - 1] = a[gl - 1], a[pf]
                gl -= 1
            if gl == first and gf == last: return pf, pl
            if gl == first:
                if pl != gf: a[pf], a[pl] = a[pl], a[pf]
                pl += 1
                a[pf], a[gf] = a[gf], a[pf]
                pf += 1; gf += 1
            elif gf == last:
                gl -= 1; pf -= 1
                if gl != pf: a[gl], a[pf] = a[pf], a[gl]
                pl -= 1
                a[pf], a[pl] = a[pl], a[pf]
            else:
                gl -= 1
                a[gf], a[gl] = a[gl], a[gf]
                gf += 1
    def insertion(first, last):
        for m in range(first + 1, last):
            v = a[m]
            if lt(v, a[first]):
                a[first + 1:m + 1] = a[first:m]; a[first] = v
            else:
                h = m
                while lt(v, a[h - 1]): a[h] = a[h - 1]; h -= 1
                a[h] = v
    def heap_sort(first, last):
        sub = a[first:last]
        import functools
        # shortcut: heap path not emulated exactly (only reached on pathological inputs); fall back to stable sort
        sub.sort(key=functools.cmp_to_key(lambda x, y: -1 if lt(x, y) else (1 if lt(y, x) else 0)))
        a[first:last] = sub
    def sort(first, last, ideal):
        while True:
            if last - first <= 32: insertion(first, last); return
            if ideal <= 0: heap_sort(first, last); return
            pf, pl = partition(first, last)
            ideal = (ideal >> 1) + (ideal >> 2)
            if pf - first < last - pl:
                sort(first, pf, ideal); first = pl
            else:
                sort(pl, last, ideal); last = pf
    sort(0, len(a), len(a))
    return a
