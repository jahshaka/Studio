#!/usr/bin/env python3
"""Carries each shipped sample archive's ORIGINAL library thumbnail into its re-saved archive.

usage: carry_sample_thumbnails.py <tree> <git ref of the originals> <archive rel path>...

WHY (OLDWAYS-O5's fix round, the lead's ruling D): a re-save that changes a sample's stored format
(resave_samples_v2.js) runs engine-up, and an engine-up project.save refreshes the project's thumbnail
from the frame in hand (projectapi.cpp: "the thumbnail refreshes only when a viewport can render
one") - a re-shot tile for a change that is only the stored format. No verb sets a thumbnail and
project.save has no option that keeps it, so this step puts the tile the sample shipped with back:
the archive's ONE library .db member, its ONE projects row's `thumbnail` column, set to the blob of
the same archive at <ref>. Every other member is written back byte-same, in its order, with its own
zip entry fields; nothing else in the .db moves.

PROOF, printed per archive: the thumbnail's sha256 at <ref> and in the rewritten archive (equal), and
every other member's sha256 before and after this step (equal). Last line: CARRIED <n> of <m>.
Exit 1 on any inequality or any archive whose .db or projects row is not exactly one.
"""
import hashlib
import io
import os
import sqlite3
import subprocess
import sys
import tempfile
import zipfile

SQLITE = b"SQLite format 3\x00"


def sha(b):
    return hashlib.sha256(b or b"").hexdigest()[:16]


def one_db(z):
    names = [i.filename for i in z.infolist() if not i.is_dir() and z.read(i)[:16] == SQLITE]
    if len(names) != 1:
        raise SystemExit("expected one library .db member, found %d" % len(names))
    return names[0]


def read_thumb(db_bytes, tmp):
    p = os.path.join(tmp, "read.db")
    with open(p, "wb") as f:
        f.write(db_bytes)
    con = sqlite3.connect(p)
    rows = con.execute("select thumbnail from projects").fetchall()
    con.close()
    os.remove(p)
    if len(rows) != 1:
        raise SystemExit("expected one projects row, found %d" % len(rows))
    return rows[0][0]


def write_thumb(db_bytes, thumb, tmp):
    p = os.path.join(tmp, "write.db")
    with open(p, "wb") as f:
        f.write(db_bytes)
    con = sqlite3.connect(p)
    con.execute("update projects set thumbnail = ?", (thumb,))
    con.commit()
    con.close()
    with open(p, "rb") as f:
        out = f.read()
    os.remove(p)
    return out


def main():
    tree, ref, rels = sys.argv[1], sys.argv[2], sys.argv[3:]
    bad = 0
    carried = 0
    for rel in rels:
        path = os.path.join(tree, rel)
        orig = subprocess.run(["git", "-C", tree, "show", "%s:%s" % (ref, rel)], capture_output=True, check=True).stdout
        with tempfile.TemporaryDirectory() as tmp:
            with zipfile.ZipFile(io.BytesIO(orig)) as zo:
                want = read_thumb(zo.read(one_db(zo)), tmp)
            with open(path, "rb") as f:
                cur = f.read()
            entries = []
            with zipfile.ZipFile(io.BytesIO(cur)) as zc:
                dbname = one_db(zc)
                for info in zc.infolist():
                    entries.append((info, zc.read(info)))
            before = dict((i.filename, sha(b)) for i, b in entries)
            out = io.BytesIO()
            with zipfile.ZipFile(out, "w") as zw:
                for info, data in entries:
                    if info.filename == dbname:
                        data = write_thumb(data, want, tmp)
                    zw.writestr(info, data, compress_type=info.compress_type)
            with zipfile.ZipFile(io.BytesIO(out.getvalue())) as zn:
                got = read_thumb(zn.read(dbname), tmp)
                after = dict((i.filename, sha(zn.read(i))) for i in zn.infolist() if not i.is_dir())
        moved = [n for n in before if n != dbname and not n.endswith("/") and before[n] != after.get(n)]
        ok = sha(got) == sha(want) and not moved
        print("%s: thumbnail %s at %s -> %s rewritten (%s); other members %s" % (
            rel, sha(want), ref, sha(got), "equal" if sha(got) == sha(want) else "DIFFERENT",
            "byte-same" if not moved else "MOVED: %s" % moved))
        if not ok:
            bad += 1
            continue
        with open(path, "wb") as f:
            f.write(out.getvalue())
        carried += 1
    print("CARRIED %d of %d" % (carried, len(rels)))
    sys.stdout.flush()
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
