"""prices.py - THE ROW PRICES, this box's data worked out by the build server (the lead repo's SPECS/TEST_COST_1_SPEC.md stage D, its
ruled calls 4-6; SERVER-UPG-1 item 3). PURE: fed records, a fed table text - no I/O, no clock (jobd.py's price step reads the
records and writes the table).

THE PRICE (call 4): a row's price is the LOWEST seconds of a PASS record (`source` "run": never a served one; a Debug run's alone:
PRICED_BUILD_TYPE) of the row's CURRENT
version - the records whose declaration hash, data hash and build type equal the row's NEWEST record's - at this box's
card and driver, with
no in-frame compile (`inframe` 0; DEV_ERRORS 49) unless the row is COLD (`coldRow`). A pool's arm and a session's verdict (a record
with `arm`) price `<suite>::<arm's short name>`; an arm record counts no compiles of its own and is COLD as its row is, so its
row's record of the same run answers for it. A newer version restarts the price; a row whose current version has no such PASS is UNPRICED (no line).
THE TABLE (one a box: `$JAH_ROW_PRICES`, else the box-local root's prices.txt): `# env <card> <driver>` (the box the lines are of: a
record of another card or driver is not this table's - the newest record's env restarts it, the old env's lines dropped), `#
through <ts>` (the newest record folded: the next step folds from there), then `<name> <seconds> <version> <run>` sorted by name -
a reader takes the first two fields (the price file's form: testcut.prices_text, row_budget.prices_of)."""
import datetime

HEAD = ("# THE ROW PRICES OF THIS BOX - written by the build server's price step after every card job (buildserver/lib/prices.py; "
        "never by hand)\n# <name> <seconds> <version: declaration.data> <the run that set it>\n")


def ts_of(rec):
    """a record's time as an aware datetime, or None"""
    try:
        t = datetime.datetime.fromisoformat(str(rec.get("ts") or ""))
    except ValueError:
        return None
    return t if t.tzinfo else None


def env_of(rec):
    """(card, driver) of a record, or None"""
    e = rec.get("env") or {}
    card, driver = e.get("card"), (e.get("fields") or {}).get("driver")
    return (str(card), str(driver)) if card and driver else None


def name_of(rec):
    """the price's name: the row (`suite`), or `<suite>::<arm short name>` for an arm record (a pool `pool.<p>`'s arm `<p>.<a>`, a
    session `<row>`'s verdict `<row>.<v>`)"""
    suite, arm = rec.get("suite") or "", rec.get("arm")
    if not arm:
        return suite or None
    stem = suite[5:] if suite.startswith("pool.") else suite
    return f"{suite}::{arm[len(stem) + 1:] if arm.startswith(stem + '.') else arm}"


def build_type_of(rec):
    return str((rec.get("config") or {}).get("build_type") or "-")


def version_of(rec):
    """the row's version: its declaration hash, its data hash and the BUILD TYPE it ran in (the record's config.build_type:
    FINAL-READ-8cb56e9d9 (3)(b) - a Release run's seconds are never a Debug price)"""
    return f"{str((rec.get('declaration') or {}).get('hash') or '-')[:12]}.{str(rec.get('data_hash') or '-')[:12]}.{build_type_of(rec)}"


# THE TABLE's BUILD TYPE (SERVER-UPG-4 (5); CODING_RULES § 1: Debug is the daily driver, Release a measuring stick): only a Debug
# record is folded. A record of another build type neither prices a row nor restarts its price - with one line a row, a Release
# run made its version the newest and a Debug run after it restarted the Debug price, its history lost (A -> B -> A:
# FINAL-READ-b1dad9b37). Every PASS record of this box since 2026-12-01 is Debug (spikes/server-upg-4/evidence/item5-*.txt).
PRICED_BUILD_TYPE = "Debug"


def parse(text):
    """{env: (card, driver) | None, through: datetime | None, rows: {name: (seconds, version, run)}} of a table's text"""
    t = {"env": None, "through": None, "rows": {}}
    for ln in (text or "").splitlines():
        w = ln.split()
        if ln.startswith("# env ") and len(w) == 4:
            t["env"] = (w[2], w[3])
        elif ln.startswith("# through ") and len(w) == 3:
            t["through"] = ts_of({"ts": w[2]})
        elif w and not ln.startswith("#") and len(w) >= 4:
            try:
                t["rows"][w[0]] = (float(w[1]), w[2], w[3])
            except ValueError:
                pass
    return t


def text(table):
    """the table's text (parse's inverse)"""
    out = [HEAD]
    if table["env"]:
        out.append(f"# env {table['env'][0]} {table['env'][1]}\n")
    if table["through"]:
        out.append(f"# through {table['through'].isoformat()}\n")
    out += [f"{n} {s:g} {v} {r}\n" for n, (s, v, r) in sorted(table["rows"].items())]
    return "".join(out)


def fold(table, records):
    """THE UPDATE: `table` (parse's) with `records` folded in - those at or after its `through` (a record folded twice changes
    nothing: the lowest stays the lowest). A new table; `table` is not changed."""
    recs = [(ts_of(r), r) for r in records if isinstance(r, dict) and r.get("source") == "run" and ts_of(r) and env_of(r)
            and build_type_of(r) == PRICED_BUILD_TYPE]
    if table["through"]:
        recs = [x for x in recs if x[0] >= table["through"]]
    if not recs:
        return {"env": table["env"], "through": table["through"], "rows": dict(table["rows"])}
    recs.sort(key=lambda x: x[0])
    env = env_of(recs[-1][1])   # THE BOX's card and driver: the newest record's (another env: the table restarts)
    rows = dict(table["rows"]) if table["env"] in (None, env) else {}
    recs = [(t, r) for t, r in recs if env_of(r) == env]
    row_of = row_records(r for _, r in recs)
    newest, best = {}, {}
    for _, r in recs:   # (in time order: the last record of a name is its newest)
        n = name_of(r)
        if n:
            newest[n] = version_of(r)
    for _, r in recs:
        n = name_of(r)
        s = fact_seconds(r, row_of)
        if not n or version_of(r) != newest[n] or s is None:
            continue
        if n not in best or s < best[n][0]:
            best[n] = (s, newest[n], str(r.get("run") or "-"))
    for n, v in newest.items():
        old = rows.get(n)
        keep = old if old and old[1] == v else None   # (the same version: the lowest of both; a new version restarts)
        new = best.get(n)
        low = min([x for x in (keep, new) if x], key=lambda x: x[0], default=None)
        if low:
            rows[n] = low
        else:
            rows.pop(n, None)   # (its current version has no PASS yet: unpriced)
    return {"env": env, "through": recs[-1][0], "rows": rows}


def row_records(recs):
    """{(suite, run): the row's record} of `recs` - the row record that answers for its arms (compile_of)"""
    return {(r.get("suite"), r.get("run")): r for r in recs if not r.get("arm")}


def compile_of(r, row_of):
    """(inframe, cold) of a record: an arm counts no compiles of its own and is COLD as its row is (FINAL-READ-060415b57: a COLD
    session's verdicts were never a fact) - its row's record in `row_of` (row_records) answers for both"""
    inframe, cold = r.get("inframe"), r.get("coldRow")
    if r.get("arm"):
        row = row_of.get((r.get("suite"), r.get("run"))) or {}
        inframe = row.get("inframe") if inframe is None else inframe
        cold = cold or row.get("coldRow")
    return inframe, bool(cold)


def fact_seconds(r, row_of):
    """a record's seconds when it is a PRICE's FACT (call 4: a PASS with no in-frame compile unless the row is COLD; an arm:
    compile_of), else None"""
    if r.get("verdict") != "PASS":
        return None
    inframe, cold = compile_of(r, row_of)
    if not (inframe == 0 or cold):
        return None
    try:
        return float(r.get("seconds"))
    except (TypeError, ValueError):
        return None


def prices(table):
    """{name: seconds} of a parsed table (the form row_budget.over takes)"""
    return {n: s for n, (s, _, _) in table["rows"].items()}


# A JOB's OWN RUN (SERVER-UPG-9; card job 20261209T182826.757426Z-666739 ran tooling.warm_off_taken in 5.60 s and was answered
# `OVER 10.18 > 10`: the table's one line a row is the NEWEST version of ANY tree - fold's `newest` - and that was another lane's
# run of the row's old code; a bare-ctest card job writes no record at all): a row THE JOB RAN is judged on this job's own run
# of it, at its tree; the box's table answers only for the rows the job SERVED.
def own_records(records, tip, since, ran):
    """THIS JOB's OWN RECORDS from the gate's records (a test, land or full job's call: gate_runlog writes them): each of a row
    in `ran` (the call record's `ran_rows`), at the call's studio `tip` (its record's `tip`, a prefix of the record's
    tip.studio), at or after `since` (the job's start, a datetime), of this box's priced build type. A record of another tree or
    time never counts."""
    ran = set(ran or ())
    return [r for r in records if isinstance(r, dict) and r.get("source") == "run" and build_type_of(r) == PRICED_BUILD_TYPE
            and tip and str((r.get("tip") or {}).get("studio") or "").startswith(tip)
            and ts_of(r) and since and ts_of(r) >= since and str(r.get("suite") or "") in ran]


def own_prices(records, tip, since, ran):
    """{name: seconds} of THIS JOB's OWN RUN: each of a row in `ran` or one of its verdicts `<row>::<v>` (name_of) - the LOWEST
    of its price facts (fact_seconds) among own_records. The lowest STANDS (TEST-COST-1 call 4, the lead repo's
    SPECS/TEST_COST_1_SPEC.md:51: a price is the LOWEST PASS - here of this job's own runs at this tip: a `--repeat`, a TIMEOUT's
    solo re-run)."""
    recs = own_records(records, tip, since, ran)
    return lowest_facts(recs, row_records(recs))


def lowest_facts(recs, row_of):
    """{name: seconds}: the LOWEST price fact (fact_seconds) a name of `recs`"""
    own = {}
    for r in recs:
        n, s = name_of(r), fact_seconds(r, row_of)
        if n and s is not None and (n not in own or s < own[n]):
            own[n] = s
    return own


def compiled_seconds(records, tip, since, ran):
    """{name: seconds} of THIS JOB's OWN PASSes that are no price fact ONLY because they compiled in their frames (inframe over 0,
    the row not COLD: compile_of) - the LOWEST a name (FINAL-READ-060415b57, the lead's ruling: a compile only ADDS time, so such
    a run AT OR UNDER its budget proves the row within it - judged so; over its budget it proves nothing: UNPRICED)"""
    recs = own_records(records, tip, since, ran)
    return lowest_compiled(recs, row_records(recs))


def lowest_compiled(recs, row_of):
    """{name: seconds}: the LOWEST PASS a name of `recs` that is no price fact ONLY because it compiled in its frames"""
    out = {}
    for r in recs:
        inframe, cold = compile_of(r, row_of)
        if r.get("verdict") != "PASS" or cold or not isinstance(inframe, int) or inframe <= 0:
            continue
        try:
            n, s = name_of(r), float(r.get("seconds"))
        except (TypeError, ValueError):
            continue
        if n and (n not in out or s < out[n]):
            out[n] = s
    return out


def newest_versions(records):
    """{name: version} of each name's NEWEST record in `records` (version_of; any verdict: the version is the row's code, not
    its result)"""
    out = {}
    for _, r in sorted(((ts_of(r), r) for r in records if ts_of(r)), key=lambda x: x[0]):
        n = name_of(r)
        if n:
            out[n] = version_of(r)
    return out


# A SERVED ROW IS PRICED FROM ITS TREE's OWN RECORDS (SERVER-UPG-10; landing 126, the lead repo's
# spikes/test-cost-1/e1/TRIAGE-126.md): the table holds ONE line a row, at the newest version ANY tree ran - another tree's run
# of the row at another version between the lane's run and its land's price step dropped the lane's line, and its 12 served own
# rows were UNPRICED. A lane is judged on its own runs: the table answers only for a name its tree never priced.
def tree_prices(records):
    """({name: seconds} facts, {name: seconds} compiled) of A TREE's OWN records (jobd.tree_records) at each name's NEWEST record
    alone: a row runs again only when its input moved, so that is the run its served answer stands on. Never the lowest of the
    tree's runs: a version holds the row's declaration and data, not the code it reads, and a row the lane itself made slow has
    its fast runs at the same version (landing 220, `source.estimator_census` 0.3 -> 11 s). A newest record that is no price fact
    (fact_seconds) is in the second map when it is a PASS that compiled in its frames (lowest_compiled), else in neither"""
    newest = {}
    for _, r in sorted(((ts_of(r), r) for r in records if ts_of(r)), key=lambda x: x[0]):
        if name_of(r):
            newest[name_of(r)] = r
    row_of = row_records(records)
    return lowest_facts(newest.values(), row_of), lowest_compiled(newest.values(), row_of)


# A ROW WITH NO PRICE OF ITS OWN (SERVER-UPG-9's FINAL-READ-5c3779538, the lead's ruling): a land check's own row ran, PASS, but
# compiled in its frames (no price fact) - the table's line was dropped and nothing judged it; the base had judged it OVER at
# its same-version price. Such a name is judged at the table ONLY at the version THIS job ran (or, a lane's own row it served,
# THIS tree's newest record of it): never at another version a later run of any tree set; otherwise it is UNPRICED, named.
def judged(rows, held, own, at):
    """THE PRICES A JOB IS JUDGED AT ({name: seconds}, row_budget.over's form). `rows`: the table's {name: (seconds, version,
    run)}. A name of a row in `held` (the rows the job RAN; a land job's lane's own rows it SERVED too) - the row's own and its
    verdicts' `<row>::<v>` - at `own` (this job's own run: own_prices, or a card job's junit seconds; a served own row's: its
    tree's newest record, tree_prices), else at the table's line
    ONLY when its version is `at`'s for the name (the version of this job's own record of it; a served own row's: this tree's
    newest record's); every other name - a row the job served or did not select - at the table's. `held` None (a job that cannot
    say what it ran): the table's."""
    if held is None:
        return {n: s for n, (s, _, _) in rows.items()}
    out = {n: s for n, (s, v, _) in rows.items() if n.split("::", 1)[0] not in held or (n not in own and at.get(n) == v)}
    out.update({n: s for n, s in own.items() if n.split("::", 1)[0] in held})
    return out


def law_names(tests, rows):
    """the names the budget law judges (row_budget.over: a row not labelled `measure`, and each of its session's declared
    verdicts `<row>::<v>`) of the rows `rows`, from ctest's json-v1 `tests`"""
    out = set()
    for t in tests:
        p = {x["name"]: x["value"] for x in t.get("properties", [])}
        labels = p.get("LABELS") or []
        if t.get("name") not in rows or "measure" in ([labels] if isinstance(labels, str) else labels):
            continue
        vs = p.get("JAH_VERDICTS") or []
        out |= {t["name"]} | {f"{t['name']}::{v}" for v in (vs.split(";") if isinstance(vs, str) else vs)}
    return out


def declared_names(decl):
    """THE NAMES A PRICE IS MATCHED AGAINST (SERVER-UPG-4): lead main's committed OPEN_REDS rows (reds.declared's keys: each table
    row's EXACT first cell) as the names before any " (" note - `gi.bounce_series.high.fade (over its budget)` declares
    `gi.bounce_series.high.fade`."""
    return {k.split(" (", 1)[0] for k in decl}


def is_declared(name, names):
    """a price's name declared in `names` (declared_names): a verdict's `<row>::<v>` (name_of) is the declared `<row>.<v>` - the
    full name a session verdict is declared by (util.records indexes it so); a row's, its own"""
    return name.replace("::", ".", 1) in names


def beside(name, seconds, records, rows):
    """WHAT AN OVER PRICE RAN BESIDE: "" or " (beside <row> for <n> s; the table: <price> at this version)" of the run that made
    the price `seconds` of `name` (its newest record in `records` at those seconds; none: ""), so a cost that comes and goes with
    a neighbour is read on its line. A record's `ts` is its END (gate_runlog writes it at the row's result, whole seconds), its
    start `seconds` before; the neighbour is the row of the same `run` that overlaps it the longest, over 1 s (ts's step). A
    verdict's span is its row's. `rows`: the table's {name: (seconds, version, run)}"""
    row_of = row_records(records)
    mine = [r for r in records if name_of(r) == name and r.get("seconds") == seconds and ts_of(r)]
    if not mine:
        return ""
    r = max(mine, key=ts_of)

    def span(x):
        end = ts_of(x).timestamp()
        return end - float(x.get("seconds") or 0), end
    a, b = span(row_of.get((r.get("suite"), r.get("run"))) or r)
    laps = [(min(b, e) - max(a, s), x["suite"]) for x in row_of.values()
            if x.get("run") == r.get("run") and x.get("suite") != r.get("suite") and ts_of(x) for s, e in [span(x)]]
    lap, other = max(laps, default=(0, None))
    line = rows.get(name)
    return (f" ({f'beside {other} for {lap:.0f} s' if lap > 1 else 'beside no other row'}; the table: "
            f"{f'{line[0]:g}' if line and line[1] == version_of(r) else 'no price'} at this version)")


def over_lines(over, own=None, mine=None, declared=None, notes=None):
    """[lines] of the budget law's answer `over` [(row, price, budget)] (Studio's tests/hygiene/row_budget.py `over`, the law's
    one definition - call 5): `OVER <row> <price> > <budget>` for each row THE JOB ran or served (`mine`: its junit's rows, its
    call record's `selected`; None - the full job - every row; SERVER-UPG-3 (4): TEST-COST-1-B1's card job listed rows it never
    ran). THE PRICE IS A WARN, NEVER A LANDING's RED (WORKSPACE-CLEANUP R2, decision 6 (a): the 60 s cap and the budget classes
    are judged at a stage's close, the `full` job): `own` (a LAND job: the rows its lane's diff REACHES - added, or whose own
    files it changed: the check's call record) - each over its budget is `WARN price: <row> <price> > <budget>`, listed even
    when the check did not select it; the job's verdict does not move. A VERDICT's or an arm's price, `<row>::<v>` (name_of), is
    judged against its own budget (the law's entry) and belongs to its ROW (TEST-COST-1 B2's FINAL-READ-32ef21020 S1).
    `notes` {row: what it ran beside} (beside) ends its line.
    `declared` (declared_names of lead main's committed OPEN_REDS, a land job's): a declared price of a row the lane's diff does
    NOT reach is listed `- DECLARED`; any other is listed bare."""
    def row(r):
        return r.split("::", 1)[0]
    lines = []
    for r, p, b in over:
        if own is not None and row(r) in own:
            lines.append(f"WARN price: {r} {p:g} > {b:g}" + (notes or {}).get(r, ""))
        elif mine is None or row(r) in mine:
            lines.append(f"OVER {r} {p:g} > {b:g}" + (" - DECLARED" if declared is not None and is_declared(r, declared) else "")
                         + (notes or {}).get(r, ""))
    return lines


PRICE_RED = " (over its budget)"   # (a price red's name in OPEN_REDS: `<row> (over its budget)` - the lead's reds.PRICE)


def claimed_closes(owed, over, ran, verdicts, unpriced=()):
    """THE CLAIMED PRICE REDS AT A LANDING (REDS-SYSTEM-1 stage 3 walk 5): ({red: {row, price}} closed, {red: why} still red) of
    the claims the land job's check OWED to the price step (`owed`: its working record's `reds_claim_owed` - queue.claims,
    gate.judge_claims: each a claimed `<row> (over its budget)` of lead main's committed table) against the price step's answer
    `over` [(row, price, budget)] (None: it answered none), `ran` (the rows the landing's check RAN: its call record's
    `ran_rows`, never a served row; None: the record cannot say), `verdicts` ({row: [v]}: the sessions' declared verdicts,
    the price step's answer) and `unpriced` (the price step's UNPRICED names, `<row>` or `<row>::<v>`: judged at no price):
    CLOSED when the claim names a row that RAN, or a DECLARED verdict `<row>.<v>` of one (never a row's dotted name: `A.x` is a
    row of its own unless x is a verdict of A), and the answer has NO OVER line for it and a price it judged; an OVER line, a
    name that did not run, an UNPRICED name or no answer - it stands, the lane's (the claimed fix not proved). A name that is no
    price red is not judged here."""
    def row(r):
        return r.split("::", 1)[0]
    overs = {}
    for r, p, b in over or []:
        overs[r.replace("::", ".", 1)] = overs[row(r)] = (r, p, b)
    ran_vs = {f"{m}.{v}" for m in ran or () for v in (verdicts or {}).get(m) or ()}
    nameless = {u.replace("::", ".", 1) for u in unpriced or ()}
    closed, red = {}, {}
    for c in owed:
        if not c.endswith(PRICE_RED):
            continue
        n = c[:-len(PRICE_RED)]
        if over is None:
            red[c] = "the price step answered no budget judgement at the landing - the claimed fix is not proved"
        elif ran is None:
            red[c] = "the check's call record names no ran rows (`ran_rows`) - the claimed fix is not proved"
        elif n in overs:
            r, p, b = overs[n]
            red[c] = f"OVER {r} {p:g} > {b:g} at the landing - still over its budget"
        elif n not in ran and n not in ran_vs:
            red[c] = (f"{n} did not run in the landing's check (served, or no declared verdict of a row it ran) - the claimed "
                      "fix is not proved")
        elif n in nameless:
            red[c] = (f"{n} ran with no price of its own at the landing (UNPRICED: no price fact, none at its version) - the "
                      "claimed fix is not proved")
        else:
            closed[c] = {"row": n, "price": "within its budget at the landing"}
    return closed, red
