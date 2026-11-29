#!/usr/bin/env python3
"""Compare two lobe_reference tables cell by cell: the largest change, relative and in store steps (the row's
storeStep, test_gi_feedback_closed_box.cpp:66-70: 2^(floor(log2 L) - 10)), and how many cells move past a tenth of a step.
usage: compare.py A B [label]"""
import math, sys


def load(path):
    t, C = {}, None
    for line in open(path):
        if line.startswith('# cells C'):
            C = float(line.split()[3].rstrip(':'))
            continue
        if line.startswith('#') or not line.strip():
            continue
        k, a, b, M, Mc = line.split()
        t[(C, k, int(a), int(b))] = float(M)
    return t


def step(L):
    a = abs(L)
    return 5.9604645e-8 if a < 6.1035156e-5 else math.ldexp(1.0, math.floor(math.log2(a)) - 10)


A, B = load(sys.argv[1]), load(sys.argv[2])
label = sys.argv[3] if len(sys.argv) > 3 else ''
keys = sorted(set(A) & set(B))
worst_rel = max(abs(B[k] - A[k]) / abs(B[k]) for k in keys)
worst_steps = max(abs(B[k] - A[k]) / step(B[k]) for k in keys)
over = sum(1 for k in keys if abs(B[k] - A[k]) > 0.1 * step(B[k]))
print('%s %d cells: the largest change %.2e relative = %.4f store steps; %d cells past a tenth of a step' %
      (label, len(keys), worst_rel, worst_steps, over))
