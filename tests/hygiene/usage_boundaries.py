#!/usr/bin/env python3
"""source.usage_boundaries (USAGE-STATS-1 stage 2, R8, C14, C15): THE USAGE TALLY IS FED ONLY AT BOUNDARIES THAT EXIST.

The owner's cost law: usage data is collected only at boundaries that already exist (a world's close, the quit, an
undo push, an action's trigger, a space switch, an open's end) - never inside a render loop or an application loop. So:
  (1) every file that NAMES the usage machinery (UsageTally, UsageService, usageengine, usage::fold / usagefold, or
      includes services/usagetally.h or services/usageservice.h) is on THE FILE LIST below; NONE is under irisgl/ or
      src/bridge/ (the engine and its bridge never call into usage);
  (2) in a hook file (a file on the list that is not the usage machinery's own), every usage CALL sits inside a
      FUNCTION on THE FUNCTION LIST (brace-matched): a call added in a tick, a frame or an event handler is named.
It prints the count of allowed call sites (CONTROL: above zero - the two writes at least).

usage: usage_boundaries.py <studio root>     (a toy self-test runs first: each law shown red on a planted file)
"""
import fnmatch
import os
import re
import sys

# THE FILE LIST: the usage machinery's own files, the hooks' files and the two headers that hold its pointer.
OWN = ["usage*.cpp", "usage*.h", "usageapi.cpp", "usageapi.h", "usagestore.cpp", "usagestore.h"]
HOOKS = ["undoservice.cpp", "actionhost.cpp", "mainwindow.cpp", "loadtimeline.cpp", "shelllifecycle.cpp",
         "shellservices.cpp", "scriptworker.cpp"]
# A forward declaration and the pointer (or its setter): no call.
DECLARE = ["services.h", "shellservices.h", "undoservice.h", "actionhost.h"]

# THE FUNCTION LIST: the boundaries (the verb dispatcher: the signing ruling) and the service's construction and
# wiring.
FUNCTIONS = {"UndoService::push", "ActionHost::trigger", "MainWindow::switchSpace", "LoadTimeline::end",
             "MainWindow::closeWorld", "ShellLifecycle::closeRequested", "ShellServices::ShellServices",
             "MainWindow::setupServices", "VerbDispatcher::dispatch"}

NAMES = re.compile(r"\bUsageTally\b|\bUsageService\b|\busageengine\b|\busagefold\b|\busage::fold\b|"
                   r"services/usagetally\.h|services/usageservice\.h")
# A CALL: the service reached through its pointer (`usage->`, `services->usage->`, `services()->usage()->`), or its
# types and the reader named in code.
CALL = re.compile(r"\busage\s*->|(->|\.)usage\b(\(\))?\s*->|\bUsageService\b|\bUsageTally\b|\busageengine::|\.tally\(\)")
HEAD = re.compile(r"([A-Za-z_][\w:~]*)\s*\(")
KEYWORDS = {"if", "for", "while", "switch", "return", "sizeof", "catch", "defined", "decltype", "static_assert",
            "alignof", "noexcept", "Q_OBJECT", "Q_DECLARE_METATYPE"}


def strip(text):
    """Comments and string/char literals blanked (newlines kept), so braces and names are code's only."""
    out = []
    i, n = 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif text.startswith('R"', i):
            m = re.match(r'R"([^(\s]*)\(', text[i:])
            end = text.find(")" + (m.group(1) if m else "") + '"', i)
            j = n if end < 0 else end + len(m.group(1) if m else "") + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(" " * (j - i))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def functions(code):
    """[(name, first line, last line)] of every function body at namespace scope (namespaces are transparent)."""
    spans = []
    depth = 0          # function depth (0 = namespace scope)
    stack = []         # for each open brace: 'ns' or 'fn' or 'in'
    start = 0          # where the current declaration began (after the last ; or } at scope 0)
    fn_name, fn_line = None, 0
    line = 1
    for i, c in enumerate(code):
        if c == "\n":
            line += 1
        elif c == "{":
            if depth == 0:
                head = code[start:i]
                if re.search(r"\bnamespace\b[^;{]*$|\bextern\s*$", head) or re.search(r"\b(struct|class|union|enum)\b[^;(){]*$", head):
                    kind = "ns" if "namespace" in head or "extern" in head else "type"
                    stack.append(kind)
                    if kind == "type":
                        depth += 1   # a type's members are not namespace-scope functions (inline members: skipped)
                        fn_name = None
                    start = i + 1
                    continue
                names = [m.group(1) for m in HEAD.finditer(head) if m.group(1).split("::")[-1] not in KEYWORDS]
                fn_name, fn_line = (names[0] if names else None), line
                stack.append("fn")
                depth += 1
            else:
                stack.append("in")
                depth += 1
        elif c == "}":
            kind = stack.pop() if stack else "ns"
            if kind == "ns":
                start = i + 1
                continue
            depth -= 1
            if depth == 0:
                if kind == "fn" and fn_name:
                    spans.append((fn_name, fn_line, line))
                start = i + 1
        elif c == ";" and depth == 0:
            start = i + 1
    return spans


def matches(name, patterns):
    return any(fnmatch.fnmatch(name, p) for p in patterns)


def check(root):
    """The findings ([str]) and the allowed call sites' count."""
    findings, allowed = [], 0
    for top in ("src", "irisgl"):
        base = os.path.join(root, top)
        for d, dirs, files in os.walk(base):
            dirs[:] = [x for x in dirs if x not in ("thirdparty", ".git")]
            for f in files:
                if not f.endswith((".cpp", ".h")):
                    continue
                path = os.path.join(d, f)
                rel = os.path.relpath(path, root)
                with open(path, encoding="utf-8", errors="replace") as fh:
                    text = fh.read()
                code = strip(text)
                includes = re.findall(r'#\s*include\s*"(services/usage(?:tally|service)\.h)"', text)
                if not NAMES.search(code) and not CALL.search(code) and not includes:
                    continue
                if rel.startswith("irisgl" + os.sep) or rel.startswith(os.path.join("src", "bridge") + os.sep):
                    findings.append(f"{rel}: names the usage machinery - the engine and its bridge never call into usage")
                    continue
                if matches(f, OWN) or matches(f, DECLARE):
                    continue
                if not matches(f, HOOKS):
                    findings.append(f"{rel}: names the usage machinery and is not on the file list (a new boundary is "
                                    f"the lead's call: R8)")
                    continue
                spans = functions(code)
                for n, row in enumerate(code.split("\n"), 1):
                    if not CALL.search(row) or row.lstrip().startswith("#"):
                        continue
                    inside = [s for s in spans if s[1] <= n <= s[2]]
                    name = inside[0][0] if inside else None
                    if name in FUNCTIONS:
                        allowed += 1
                    else:
                        findings.append(f"{rel}:{n}: a usage call in {name or 'no function'} - not a boundary on the "
                                        f"function list ({', '.join(sorted(FUNCTIONS))})")
    return findings, allowed


def toy(tmp):
    """The laws shown red once each on a planted tree, and a clean toy green."""
    def tree(files):
        import shutil
        shutil.rmtree(tmp, ignore_errors=True)
        for rel, text in files.items():
            p = os.path.join(tmp, rel)
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "w") as fh:
                fh.write(text)
        return check(tmp)
    ok = True
    clean = {"src/shell/mainwindow.cpp": "bool MainWindow::closeWorld(bool a)\n{\n    if (a) { services->usage->sceneClosing(); }\n"
                                          "    // usage->fake() in a comment\n    return true;\n}\n",
             "src/services/usageservice.cpp": "void UsageService::sessionEnded() {}\n"}
    f, n = tree(clean)
    ok &= report("the clean toy passes, its one allowed call counted", not f and n == 1, f)
    tick = dict(clean)
    tick["src/shell/mainwindow.cpp"] += "void MainWindow::tick()\n{\n    services->usage->sceneClosing();\n}\n"
    f, _ = tree(tick)
    ok &= report("a usage call in a tick is red, by its function", any("MainWindow::tick" in x for x in f), f)
    stray = dict(clean)
    stray["src/viewport/enginerenderdriver.cpp"] = "void EngineRenderDriver::tick() { UsageService *u = nullptr; }\n"
    f, _ = tree(stray)
    ok &= report("a file off the list naming UsageService is red", any("enginerenderdriver.cpp" in x for x in f), f)
    engine = dict(clean)
    engine["irisgl/engine/src/OgreEngine.cpp"] = '#include "services/usagetally.h"\n'
    f, _ = tree(engine)
    ok &= report("irisgl including the tally is red", any("OgreEngine.cpp" in x for x in f), f)
    return ok


def report(what, ok, findings):
    print(f"  {'ok:  ' if ok else 'FAIL:'} {what} ({findings})", flush=True)
    return ok


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        print("source.usage_boundaries: FAILED (1)")
        return 2
    root = sys.argv[1]
    import tempfile
    failures = 0
    print("the laws catch (a toy tree):", flush=True)
    with tempfile.TemporaryDirectory(prefix="usage-boundaries-") as tmp:
        if not toy(os.path.join(tmp, "t")):
            failures += 1
    findings, allowed = check(root)
    print(f"the tree ({root}): {allowed} allowed usage call site(s) (CONTROL: above zero)", flush=True)
    for f in findings:
        print(f"  FAIL: {f}", flush=True)
    failures += len(findings)
    if allowed == 0:
        print("  FAIL: no allowed call site: the control reads zero (the walk found no hook)", flush=True)
        failures += 1
    if failures:
        print(f"source.usage_boundaries: FAILED ({failures})", flush=True)
        return 1
    print("source.usage_boundaries: PASSED", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
