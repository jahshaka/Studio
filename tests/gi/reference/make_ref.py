#!/usr/bin/env python3
"""Write a box scene's reference data file from the generator's two tables: the production level's values, each cell's
error bound = |production - coarse| (the convergence's own step: the finer check level moves the production values by
far less, see run.sh check). usage: make_ref.py <coarse table> <production table> <out.ref> <sha> <scene line> [<check table>]"""
import math, sys


def load(path):
    t, C, head = {}, None, []
    for line in open(path):
        if line.startswith('# cells C'):
            C = float(line.split()[3].rstrip(':'))
            continue
        if line.startswith('#'):
            head.append(line.rstrip('\n'))
            continue
        if not line.strip():
            continue
        k, a, b, M, Mc = line.split()
        t[(C, k, int(a), int(b))] = (float(M), float(Mc))
    return t, head


def step(L):
    a = abs(L)
    return 5.9604645e-8 if a < 6.1035156e-5 else math.ldexp(1.0, math.floor(math.log2(a)) - 10)


coarse, _ = load(sys.argv[1])
prod, head = load(sys.argv[2])
out, sha, scene = sys.argv[3], sys.argv[4], sys.argv[5]
check = load(sys.argv[6])[0] if len(sys.argv) > 6 else None
Lstar = float([h for h in head if "L*" in h][0].split()[-1])
with open(out, 'w') as f:
    f.write('# GATHER-TRUTH-1 stage 0: THE LOBE-TRUE REFERENCE - %s\n' % scene)
    f.write('# generator: tests/gi/reference/ (lobe_reference.cpp lobe.h quad.h expand.h box.h pair.h linalg.h ref_cells.h; irisgl/lab/ggx_albedo.h), '
            'sources sha256 %s; run.sh writes this file\n' % sha)
    f.write('# THE LOBE: HlmsPbs BRDF_Default at metalness 0 - (rho/pi) g, the coupled diffuse (Form B) + GGX D x height-correlated Smith Vis x '
            'Schlick F (F0 0.04, kS 1, no diffuse Fresnel); anchors in lobe.h\n')
    f.write('# THE QUANTITY: M = the EXITANCE / pi of the visible surface in the cell, (1/pi) INT Lo cos dw = E + (1/pi) INT Lin '
            'A(mu_i) cos dw, averaged over the cell\'s face (2 x 2 Gauss) - what a half holds: S = E + a\' <Lin>_cos, re-read '
            'toward a viewer by w(mu) = A(mu) / a\', A the WHOLE lobe\'s directional albedo rho (1 - Es(mu)) + Es(mu) (GATHER-TRUTH-1 stage 3)\n')
    f.write('# THE METHOD: the transport Lo(z, w) = E + INT f Lin cos solved for every wall point and direction - the lobe in '
            'separable Fourier-eigen terms, Nystrom on graded Gauss panels, wall-by-wall area quadrature graded about the '
            'foot, the box\'s symmetry folded, GMRES to 1e-11 (box.h)\n')
    for h in head:
        f.write('#   ' + h.lstrip('# ') + '\n')
    for C in sorted({k[0] for k in prod}):
        keys = sorted(k for k in prod if k[0] == C)
        bnd = {k: abs(prod[k][0] - coarse[k][0]) for k in keys}
        worst = max(bnd[k] / step(prod[k][0]) for k in keys)
        vals = [prod[k][0] for k in keys]
        f.write('# cells C %.6f: %d folded cells. the largest bound %.3e = %.4f store steps (the bar: 0.1)' %
                (C, len(keys), max(bnd.values()), worst))
        if check:
            dc = max(abs(check[k][0] - prod[k][0]) / step(prod[k][0]) for k in keys)
            f.write('; the check level moves them %.4f steps at most' % dc)
        f.write('\n# range %.8f .. %.8f (%+.4f .. %+.4f %% of the Lambertian L* %.8f)\n' %
                (min(vals), max(vals), 100 * (min(vals) / Lstar - 1), 100 * (max(vals) / Lstar - 1), Lstar))
        f.write('# LOOKUP: a voxel of centre p, cell C: on the floor or the ceiling row F kx kz, kx = floor(|p.x| / C), '
                'kz = floor(|p.z| / C); on a wall x = +-HX row W kt ky, kt = floor(|p.z| / C), ky = floor(p.y / C); on a wall '
                'z = +-HZ the same with kt = floor(|p.x| / C)\n')
        f.write('# columns: F|W k1 k2 M bound\n')
        f.write('C %.6f\n' % C)
        for k in keys:
            f.write('%s %d %d %.9f %.2e\n' % (k[1], k[2], k[3], prod[k][0], bnd[k]))
print('wrote', out)
