"""rtreflect.portal_lag's laws (portal_lag.sh): two sessions' per-frame status - the scans' adoption frames and the portal
table's words equal (S), the early session's blocks 0 with scans > 0 (B), the late session's blocks >= 1 (the control).
usage: portal_lag.py <early.log> <late.log>"""
import json
import sys


def series(path):
    """[(lab frame, the status's reflect section)] in the log's order"""
    out = []
    with open(path, errors='replace') as f:
        for line in f:
            if line.startswith('LAB STATUS '):
                st = json.loads(line[len('LAB STATUS '):])
                out.append((st['lab']['frame'], st.get('reflect', {})))
    return out


def landings(ser):
    """{scan n: (the first lab frame whose status counts it, the table's words there)}"""
    got = {}
    for frame, r in ser:
        n = r.get('portalScans', 0)
        if n and n not in got:
            got[n] = (frame, r.get('portalWords', []))
    return got


def main():
    early, late = series(sys.argv[1]), series(sys.argv[2])
    fails = []
    for name, ser in (('early', early), ('late', late)):
        if not ser:
            print('  %s: no status line' % name, flush=True)
            return 1
        last = ser[-1][1]
        print('  %s: frames %d-%d, scans %d, blocks %d (last wait %.1f ms), the last scan %.2f ms, %d portal(s); adopted %s'
              % (name, ser[0][0], ser[-1][0], last.get('portalScans', 0), last.get('portalBlocks', 0),
                 last.get('portalBlockMs', 0.0), last.get('portalScanMs', 0.0), last.get('portals', 0),
                 ', '.join('scan %d at %d' % (n, f) for n, (f, _) in sorted(landings(ser).items())) or 'none'),
              flush=True)
    le, ll = landings(early), landings(late)
    if not le:
        fails.append('(S) the early session adopted no scan in frames %d-%d: no landing to compare' % (early[0][0], early[-1][0]))
    if sorted(le) != sorted(ll):
        fails.append('(S) the sessions adopted different scans: early %s, late %s' % (sorted(le), sorted(ll)))
    for n in sorted(set(le) & set(ll)):
        if le[n][0] != ll[n][0]:
            fails.append('(S) scan %d adopted at lab frame %d (early) against %d (late)' % (n, le[n][0], ll[n][0]))
        if le[n][1] != ll[n][1]:
            fails.append('(S) scan %d: the table words differ (early %s, late %s)' % (n, le[n][1], ll[n][1]))
    if early[-1][1].get('portalWords') != late[-1][1].get('portalWords'):
        fails.append('(S) the tables at the end differ')
    e, l = early[-1][1], late[-1][1]
    if not (e.get('portalScans', 0) > 0 and e.get('portalBlocks', -1) == 0):
        fails.append('(B) the early session: scans %d, blocks %d (want scans > 0, blocks 0)'
                     % (e.get('portalScans', 0), e.get('portalBlocks', -1)))
    if not l.get('portalBlocks', 0) >= 1:
        fails.append('CONTROL: the late session counted no wait (blocks %d): the delay never reached an adoption frame'
                     % l.get('portalBlocks', 0))
    for f in fails:
        print('  FAIL ' + f, flush=True)
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
