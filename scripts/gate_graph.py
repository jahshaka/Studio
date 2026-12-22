"""gate_graph — what a change CAN REACH, read from the build's own graph (MODULAR-GATE-1).

gate-scope.py's selectors, as a library (no CLI of its own):

  NinjaGraph   the build dir's ninja graph — every build edge of build.ninja plus the header
               dependencies ninja recorded for every object (`ninja -t deps`). `reach(path)` is
               ninja's own question turned into an answer: which EXECUTABLES would relink (or,
               for a shared library, load new code) if this file's bytes changed. A compiled
               suite runs iff one of its executables is in that set.
  header_identifiers
               the identifiers a C/C++ hunk touches — the names declared or used on the changed
               lines and the named scope (struct / class / enum / function) each changed line sits
               in — with comments and whitespace stripped first, so a comment-only hunk touches
               nothing.
  cmake_reach  what an edit to a CMake file names: the ctest rows, the build targets, the source
               files, the sub-directories, the helper functions and the variables its changed
               commands carry; a directory-scope setting reaches every target under that directory.

Nothing here is a list a human maintains: the graph, the deps log, the ctest inventory and the
diff are read fresh on every run (the parsed graph is cached in the build dir, keyed on the
mtimes of build.ninja and .ninja_deps).
"""
import collections
import os
import pickle
import re
import subprocess
import sys

CXX_EXT = (".cpp", ".cc", ".cxx", ".c", ".h", ".hh", ".hpp", ".hxx", ".inl", ".mm", ".ipp")
HEADER_EXT = (".h", ".hh", ".hpp", ".hxx", ".inl", ".ipp")
_CACHE_VERSION = 9                 # 9: outside_all + the deps lent to never-compiled objects (ENGINE-HEADERS-1); 8: nodes as
                                   # build.ninja spells them; lookups resolve another spelling by realpath (SYMLINK-ROOT-2)
# the nm cache's own version: bumped whenever what a cached entry means changes (2: the refusal
# of H1 — no entry may hold an nm failure's empty tables; 3: TESTING-CLEANUP-2B H8b — an EMPTY member
# whose nm SUCCEEDED is an answer and is cached: only a failed nm is never one, and that raises)
SYMS_VERSION = 3


def _split_ninja(s):
    """Split a ninja path list honouring `$ ` (escaped space), `$:` and `$$`."""
    out, cur, i = [], [], 0
    while i < len(s):
        c = s[i]
        if c == "$" and i + 1 < len(s):
            n = s[i + 1]
            if n in " :$":
                cur.append(n); i += 2; continue
        if c == " ":
            if cur: out.append("".join(cur)); cur = []
            i += 1; continue
        cur.append(c); i += 1
    if cur: out.append("".join(cur))
    return out


def _find_unescaped(s, token):
    """Index of `token` in s that is not preceded by a `$` escape, or -1."""
    i = 0
    while True:
        j = s.find(token, i)
        if j < 0: return -1
        # count the `$` characters right before j: an odd count escapes it
        k, d = j - 1, 0
        while k >= 0 and s[k] == "$": d += 1; k -= 1
        if d % 2 == 0: return j
        i = j + 1


class GraphError(RuntimeError):
    """The build graph cannot be read honestly: the selector refuses rather than under-select."""


def require_nm():
    import shutil
    if shutil.which("nm") is None:
        raise GraphError("`nm` (binutils) is not on PATH: the link graph cannot be read")


class NinjaGraph:
    """The build graph of one configured, BUILT build dir.

    rev[node]  -> the build outputs that list `node` as an explicit or implicit input, or (from the
                  deps log) the objects whose compile read `node` as a header. Order-only inputs
                  are ignored: they never make ninja rebuild anything.
    exes       -> every executable a link edge produces.
    app_driving-> executables compiled with a JAHSHAKA_BINARY define: the harnesses that spawn
                  bin/Jahshaka (open.responsive, avatar.responsive, ...). Their rows reach the app.
    """

    def __init__(self, build):
        self.build = os.path.abspath(build)
        self.rev = collections.defaultdict(set)
        self.exes = set()
        self.kind = {}              # output -> "exe" | "shared" | "static" | "object" | "other"
        self.app_driving = set()
        self.deps_objects = 0
        self.targets = {}           # cmake target name -> artefact (abs)
        self._memo = {}
        self.link_inputs = {}       # artefact -> its link edge's inputs (objects, archives, libs)
        self.obj_src = {}           # object -> the source its compile edge compiles
        self.outside_all = set()    # objects and executables outside the closure of `all`: an on-demand target's (EXCLUDE_FROM_ALL)
        self.deps_lent = {}         # never-compiled object -> how its header set was read ("twin <object>" / "compiler")
        self._syms = None           # lazily: object/exe -> (defined, undefined) symbol sets
        self._closure = {}

    # -- loading ---------------------------------------------------------------------------
    @classmethod
    def load(cls, build):
        build = os.path.abspath(build)
        bn = os.path.join(build, "build.ninja")
        dl = os.path.join(build, ".ninja_deps")
        if not os.path.isfile(bn):
            return None
        # A BUILD DIR WITHOUT ITS DEPS LOG IS A BLIND GRAPH (PHOTON-7 stage 10-3): no header and no compiled source is
        # an input of anything, every lookup answers "not in the build graph" and the selection falls back to rules -
        # said once, loudly, never silently (the tree needs a build: ninja treats every object without deps as dirty).
        if not os.path.exists(dl) and os.path.isfile(os.path.join(build, ".ninja_log")):
            sys.stderr.write(f"gate_graph: {build} has a .ninja_log but NO .ninja_deps - the graph is blind (no header or "
                             f"compiled source is anyone's input); rebuild the tree before trusting a selection\n")
        # the spelling is part of the key: nodes are joined onto it, and another spelling of the same dir
        # (a symlinked root) must not reuse a graph whose nodes answer only to the first
        key = (_CACHE_VERSION, build, os.path.getmtime(bn), os.path.getmtime(dl) if os.path.exists(dl) else 0)
        cache = os.path.join(build, ".gate-scope-graph.pickle")
        try:
            with open(cache, "rb") as f:
                k, g = pickle.load(f)
            if k == key:
                g._load_syms()
                return g
        except Exception:
            pass
        g = cls(build)
        g._parse_build_ninja(bn)
        g._parse_deps()
        g._memo = {}
        g._syms = None
        try:
            tmp = f"{cache}.{os.getpid()}.tmp"
            with open(tmp, "wb") as f:
                pickle.dump((key, g), f, protocol=pickle.HIGHEST_PROTOCOL)
            os.replace(tmp, cache)
        except OSError:
            pass
        g._load_syms()
        return g

    # the nm answers persist across runs (keyed per file on its mtime): a lane's second selection
    # pays only for the objects its build rewrote
    def _load_syms(self):
        self._syms_dirty = False
        self._libdefs = None
        self._members_all = None
        self._maps = None
        # VERSIONED, and an empty member answer never survives a load (the second Fable read, (c)):
        # a cache written by a tool that could cache nm's failure as empty tables is discarded
        self._syms = {}
        try:
            with open(os.path.join(self.build, ".gate-scope-syms.pickle"), "rb") as f:
                data = pickle.load(f)
            if isinstance(data, dict) and data.get("version") == SYMS_VERSION:
                self._syms = dict(data["syms"])
        except Exception:
            self._syms = {}

    def save_syms(self):
        if not getattr(self, "_syms_dirty", False) or self._syms is None: return
        p = os.path.join(self.build, ".gate-scope-syms.pickle")
        try:
            tmp = f"{p}.{os.getpid()}.tmp"   # (several selection rows save at once: each its own file, then the rename)
            with open(tmp, "wb") as f:
                pickle.dump({"version": SYMS_VERSION, "syms": self._syms}, f, protocol=pickle.HIGHEST_PROTOCOL)
            os.replace(tmp, p)
            self._syms_dirty = False
        except OSError:
            pass

    def _abs(self, p):
        return os.path.normpath(p if os.path.isabs(p) else os.path.join(self.build, p))

    def _parse_build_ninja(self, path):
        lines = open(path, errors="replace").read().replace("$\n", "").split("\n")
        cur_out = None
        fwd = collections.defaultdict(list)   # output -> its inputs (the closure of `all`, below)
        for line in lines:
            if line.startswith("build "):
                body = line[6:]
                c = _find_unescaped(body, ":")
                if c < 0:
                    cur_out = None; continue
                outs_s, rest = body[:c], body[c + 1:]
                bar = _find_unescaped(outs_s, "|")
                outs = _split_ninja(outs_s[:bar] if bar >= 0 else outs_s)
                imp_outs = _split_ninja(outs_s[bar + 1:]) if bar >= 0 else []
                oo = _find_unescaped(rest, "||")
                if oo >= 0: rest = rest[:oo]
                ib = _find_unescaped(rest, "|")
                expl = _split_ninja(rest[:ib] if ib >= 0 else rest)
                impl = _split_ninja(rest[ib + 1:]) if ib >= 0 else []
                if not expl:
                    cur_out = None; continue
                rule, ins = expl[0], expl[1:] + impl
                all_outs = [self._abs(o) for o in outs + imp_outs]
                if "EXECUTABLE_LINKER" in rule: k = "exe"
                elif "SHARED_LIBRARY_LINKER" in rule or "MODULE_LIBRARY_LINKER" in rule: k = "shared"
                elif "STATIC_LIBRARY_LINKER" in rule: k = "static"
                elif "_COMPILER_" in rule: k = "object"
                elif rule == "phony": k = "phony"
                else: k = "other"
                for o in all_outs:
                    self.kind.setdefault(o, k)
                    if k == "exe": self.exes.add(o)
                if rule == "phony" and len(outs) == 1 and len(ins) == 1 and "/" not in outs[0]:
                    # `build <target>: phony <artefact>` — CMake's name for the artefact
                    self.targets[outs[0]] = self._abs(ins[0])
                src = [self._abs(i) for i in ins]
                if k in ("exe", "shared", "static") and all_outs:
                    self.link_inputs[all_outs[0]] = [self._abs(i) for i in expl[1:] + impl]
                elif k == "object" and all_outs and len(expl) > 1:
                    self.obj_src[all_outs[0]] = self._abs(expl[1])
                for i in src:
                    for o in all_outs:
                        self.rev[i].add(o)
                for o in all_outs:
                    fwd[o].extend(src)
                cur_out = all_outs[0] if all_outs else None
                cur_kind = k
            elif line.startswith("  DEFINES") and cur_out and cur_kind == "object":
                if "JAHSHAKA_BINARY=" in line:
                    self.app_driving.add(cur_out)      # an object; resolved to its exes below
            elif line and not line.startswith(" "):
                cur_out = None
        # WHAT A DEFAULT BUILD MAKES: the closure of `all` (an EXCLUDE_FROM_ALL target's objects are outside it)
        seen, stack = set(), [self._abs("all")]
        while stack:
            for i in fwd.get(stack.pop(), ()):
                if i not in seen:
                    seen.add(i)
                    stack.append(i)
        self.outside_all = {o for o, k in self.kind.items() if k in ("object", "exe") and o not in seen} if seen else set()
        # objects compiled with JAHSHAKA_BINARY -> the executables they link into
        objs = set(self.app_driving)
        self.app_driving = set()
        for o in objs:
            self.app_driving |= self._forward_exes(o)

    def _parse_deps(self):
        try:
            r = subprocess.run(["ninja", "-C", self.build, "-t", "deps"], capture_output=True, text=True)
        except OSError:
            return
        if r.returncode != 0:
            return
        cur, od = None, collections.defaultdict(list)
        for line in r.stdout.splitlines():
            if not line:
                cur = None; continue
            if not line.startswith(" "):
                cur = self._abs(line.split(":", 1)[0])
                self.deps_objects += 1
                od[cur]
                continue
            if cur:
                h = self._abs(line.strip())
                self.rev[h].add(cur)
                od[cur].append(h)
        self._lend_deps(od)

    def _lend_deps(self, od):
        """A NEVER-COMPILED OBJECT STILL READS ITS HEADERS (ENGINE-HEADERS-1 stage 0). An object of an on-demand target (outside
        `all`: the sanitizer twin, EXCLUDE_FROM_ALL) has no deps record until a run first builds it - in a fresh tree, never - so
        a header it reads would reach none of its rows: a sanitizer row lost from the selection, silently. Its header set is
        the record of an object compiling the SAME source (the plain library's copy of an engine source: the same text, the
        same include path); with none (a twin whose plain row was archived: test_gi_rayquery.cpp), the compiler's own answer
        (`-M` on its compile_commands.json command, no object written), kept per object while its source, its headers and its
        command stand still (ninja's own rule for a record). Only objects outside `all`: an object of the default build with no
        record is a tree not yet built (said by `load`)."""
        lone = [o for o in sorted(self.outside_all) if o in self.obj_src and o not in od]
        if not lone:
            return
        by_src = collections.defaultdict(list)
        for o, s in self.obj_src.items():
            if o in od:
                by_src[s].append(o)
        need = []
        for o in lone:
            twin = sorted(by_src.get(self.obj_src[o], ()))
            if twin:
                for h in od[twin[0]]:
                    self.rev[h].add(o)
                self.deps_lent[o] = "twin " + twin[0]
            else:
                need.append(o)
        for o, hs in self._compiler_deps(need).items():
            for h in hs:
                self.rev[h].add(o)
            self.deps_lent[o] = "compiler"

    def _compiler_deps(self, objs):
        """{object: [the headers its compile reads]} by the compiler's `-M` (compile_commands.json), cached in the build dir per
        object on (its command, every input's mtime). An object whose command is not in compile_commands.json, or whose `-M`
        fails, is REFUSED: the selection would lose its rows (GraphError)."""
        if not objs:
            return {}
        import concurrent.futures
        import hashlib
        import json
        import shlex
        cc = os.path.join(self.build, "compile_commands.json")
        try:
            # keyed by the object's path RELATIVE to its build (an entry names it absolute, in the configuring spelling; a
            # private view of the build, or another spelling of it, is the same object)
            cmds = {os.path.normpath(os.path.relpath(e["output"], e["directory"]) if os.path.isabs(e["output"]) else e["output"]): e
                    for e in json.load(open(cc)) if "output" in e}
        except (OSError, ValueError) as e:
            raise GraphError(f"{len(objs)} object(s) of on-demand targets have no deps record and {cc} is unreadable ({e}): "
                             f"their headers cannot be read - build them once (`cmake --build {self.build} --target <target>`)")
        cache_p = os.path.join(self.build, ".gate-scope-mdeps.pickle")
        try:
            cache = pickle.load(open(cache_p, "rb"))
        except Exception:
            cache = {}
        mt = lambda f: os.path.getmtime(f) if os.path.exists(f) else -1.0   # noqa: E731

        def one(o):
            e = cmds.get(os.path.normpath(os.path.relpath(o, self.build)))
            if e is None:
                raise GraphError(f"{o} (an on-demand target's object) has no deps record and no compile_commands.json entry")
            key = hashlib.sha256(e["command"].encode()).hexdigest()
            c = cache.get(o)
            if c and c[0] == key and all(mt(f) == m for f, m in c[1].items()):
                return o, c[2], c
            a = shlex.split(e["command"])
            out, skip = [], False
            for i, w in enumerate(a):
                if skip:
                    skip = False
                    continue
                if w in ("-o", "-MT", "-MF", "-MQ"):
                    skip = True
                    continue
                if w in ("-c", "-MD", "-MMD"):
                    continue
                out.append(w)
            p = subprocess.run(out + ["-M", "-MT", "x"], cwd=e["directory"], capture_output=True, text=True, errors="replace")
            if p.returncode != 0:
                raise GraphError(f"`-M` of {o} failed ({p.returncode}): {p.stderr.strip()[:200]}")
            words = p.stdout.replace("\\\n", " ").split(":", 1)[1].replace("\\ ", "\0").split()
            hs = [os.path.normpath(os.path.join(e["directory"], w.replace("\0", " "))) for w in words]
            hs = [h for h in hs if h != os.path.normpath(os.path.join(e["directory"], e["file"]))]
            return o, hs, (key, {f: mt(f) for f in hs + [os.path.join(e["directory"], e["file"])]}, hs)

        got = {}
        with concurrent.futures.ThreadPoolExecutor(max_workers=min(8, len(objs))) as ex:
            for o, hs, c in ex.map(one, objs):
                got[o] = hs
                cache[o] = c
        try:
            tmp = f"{cache_p}.{os.getpid()}.tmp"
            with open(tmp, "wb") as f:
                pickle.dump(cache, f, protocol=pickle.HIGHEST_PROTOCOL)
            os.replace(tmp, cache_p)
        except OSError:
            pass
        return got

    # -- queries ---------------------------------------------------------------------------
    def _forward_exes(self, node):
        seen, stack, exes = {node}, [node], set()
        while stack:
            n = stack.pop()
            for o in self.rev.get(n, ()):
                if o in seen: continue
                seen.add(o)
                if o in self.exes: exes.add(o)
                stack.append(o)
        return exes

    def known(self, path_abs):
        """True when the graph has the file as an input (a compiled source, a header some object
        read, a custom command's input)."""
        return path_abs in self.rev

    def reach(self, path_abs):
        """The executables whose bytes (or whose shared libraries' bytes) depend on this file."""
        if path_abs not in self._memo:
            self._memo[path_abs] = frozenset(self._forward_exes(path_abs))
        return self._memo[path_abs]

    def includers(self, header_abs):
        """The objects whose compile read this header (the deps log)."""
        return {o for o in self.rev.get(header_abs, ()) if self.kind.get(o) == "object"}

    # -- the link graph inside a shared library ---------------------------------------------
    # A shared library is loaded whole, but its code runs only where something reaches it: the
    # executable's own references (its dynamic undefined symbols), the library's static
    # initialisers, and from there every symbol one object of the library takes from another.
    # That is the linker's own reference graph, read with `nm` — so an object of libIrisGL that
    # no reference chain from a test executable reaches (the mesh bake, for a document test)
    # cannot change what that executable does. Measured on the tree this landed on: the bake's
    # object is in 24 of the 154 executables that load libIrisGL.

    def libdefs(self):
        """Every symbol a member of one of the tree's own libraries defines (the only names a
        reference needs to be kept for: a Qt or Ogre symbol links nothing of ours)."""
        if getattr(self, "_libdefs", None) is None:
            ds = set()
            self._nm_ahead(self._member_set(), member=True)
            for o in self._member_set():
                ds |= self._nm(o, member=True)[0]
            if not ds:
                raise GraphError("the tree's libraries define no symbol by `nm`: the link graph is unreadable")
            self._libdefs = ds
        return self._libdefs

    def _nm_ahead(self, paths, dynamic=False, member=None):
        """The answers of `_nm` for these files, those not cached read at once by a pool: a tree just built has none (about 2,000
        `nm` processes, 45 s one after the other), a rebuilt one owes its new objects and executables."""
        import concurrent.futures

        def fresh(p):
            c = (self._syms or {}).get((p, dynamic))
            return c is not None and os.path.exists(p) and c[0] == os.path.getmtime(p)
        todo = [p for p in paths if not fresh(p)]
        if not todo: return
        if self._syms is None: self._syms = {}
        if not member: self.libdefs()   # (what a reference is kept for: read before the threads, never inside one)
        with concurrent.futures.ThreadPoolExecutor(max_workers=min(8, len(todo))) as ex:
            for _ in ex.map(lambda p: self._nm(p, dynamic, member), todo): pass

    def _nm(self, path, dynamic=False, member=None):
        """(defined, undefined, has_static_init) for an object or (dynamic=True) an executable.
        Kept small on purpose (a Debug tree's full symbol tables pickled to 380 MB): names are
        interned, a library member keeps its definitions, and every other file keeps only the
        references that some library of ours can answer."""
        if self._syms is None: self._syms = {}
        if member is None:
            member = path in self._member_set()
        try:
            mt = os.path.getmtime(path)
        except OSError:
            return set(), set(), False
        k = (path, dynamic)
        c = self._syms.get(k)
        if c and c[0] == mt: return c[1]
        args = ["nm", "-P", "--no-sort"] + (["-D"] if dynamic else []) + [path]
        # NO nm, NO ANSWER (the Fable read, H1): an empty symbol table would give the link graph no
        # roots, an engine change would reach no compiled row — silently, and cached. Refuse.
        try:
            r = subprocess.run(args, capture_output=True, text=True)
        except OSError as e:
            raise GraphError(f"`nm` could not run ({e}): the link graph cannot be read")
        if r.returncode != 0:
            raise GraphError(f"`nm` failed on {path} ({r.returncode}): {r.stderr.strip()[:200]}")
        out = r.stdout
        d, u, init = set(), set(), False
        intern = sys.intern
        for line in out.splitlines():
            f = line.split()
            if len(f) < 2: continue
            name, t = f[0], f[1]
            if t == "U": u.add(intern(name))
            elif member and t in "TDBRVWuiv": d.add(intern(name))
            elif t == "t" and name.startswith("_GLOBAL__sub_I_"): init = True
        if not member:
            u &= self.libdefs()
        v = (frozenset(d), frozenset(u), init)
        # AN EMPTY MEMBER IS AN ANSWER (TESTING-CLEANUP-2B H8b). A member whose nm SUCCEEDED with no symbols
        # (bullet's btThreadSupportWin32.cpp.o on Linux: its code is #ifdef'd out; six such members in a
        # tree) was never cached, so every closure_static re-ran nm on it — 366 nm processes for ONE
        # selection of an engine file, every run, the bulk of source.gate_scope_rules' 21 TIMEOUTs and
        # gate.selection's 304 s on a loaded disk. An nm FAILURE never reaches this line (it raises above),
        # so nothing here can persist a failure as an empty table — the case the rule was written for.
        self._syms[k] = (mt, v)
        self._syms_dirty = True
        return v

    def _member_set(self):
        if getattr(self, "_members_all", None) is None:
            ms = set()
            for a, k in self.kind.items():
                if k in ("shared", "static") and a in self.link_inputs:
                    ms |= self.members(a)
            self._members_all = ms
        return self._members_all

    def members(self, lib):
        """The objects a library is linked from, archive members included (an archive linked into
        a shared library contributes the members something references — the closure decides). Memoised: the link graph
        does not move under a loaded graph, and reach_objects asks it once per node it walks."""
        k = ("members", lib)
        if k not in self._memo:
            self._memo[k] = frozenset(self._members(lib))
        return self._memo[k]

    def _members(self, lib):
        out, stack, seen = set(), [lib], set()
        while stack:
            a = stack.pop()
            if a in seen: continue
            seen.add(a)
            for i in self.link_inputs.get(a, ()):
                if self.kind.get(i) == "object": out.add(i)
                elif self.kind.get(i) == "static": stack.append(i)
        return out

    def _lib_maps(self, lib):
        """symbol -> defining members, member -> its references, members with static init."""
        if not hasattr(self, "_maps") or self._maps is None: self._maps = {}
        if lib not in self._maps:
            defs, und, inits = collections.defaultdict(set), {}, set()
            # (what closure and closure_static ask next: the references of each executable or library that links it, or the
            # own objects of each executable)
            if self.kind.get(lib) == "shared":
                self._nm_ahead([x for x in self.rev.get(lib, ()) if x in self.exes or self.kind.get(x) == "shared"], dynamic=True)
            else:
                self._nm_ahead({i for x in self.rev.get(lib, ()) if x in self.exes for i in self.link_inputs.get(x, ())
                                if self.kind.get(i) == "object"})
            for o in self.members(lib):
                d, u, init = self._nm(o, member=True)
                und[o] = u
                if init: inits.add(o)
                for s_ in d: defs[s_].add(o)
            self._maps[lib] = (defs, und, inits)
        return self._maps[lib]

    def closure(self, exe, lib):
        """The objects of `lib` that `exe` can reach through symbol references."""
        key = (exe, lib)
        if key in self._closure: return self._closure[key]
        mem = self.members(lib)
        defs, und, inits = self._lib_maps(lib)
        _, eu, _ = self._nm(exe, dynamic=True)
        direct = set(self.link_inputs.get(lib, ()))
        roots = {o for s_ in eu for o in defs.get(s_, ())} | {o for o in inits if o in direct}
        seen, stack = set(roots), list(roots)
        while stack:
            o = stack.pop()
            for s_ in und.get(o, ()):
                for d_ in defs.get(s_, ()):
                    if d_ not in seen: seen.add(d_); stack.append(d_)
        self._closure[key] = seen
        return seen

    def closure_static(self, exe, archive):
        """The members of `archive` the linker extracts into `exe`: reached by reference from the
        executable's own objects (and, conservatively, from every member of the other archives it
        links)."""
        key = ("static", exe, archive)
        if key in self._closure: return self._closure[key]
        defs, und, _ = self._lib_maps(archive)
        roots = set()
        for i in self.link_inputs.get(exe, ()):
            k = self.kind.get(i)
            srcs = [i] if k == "object" else (list(self.members(i)) if k == "static" and i != archive else [])
            for o in srcs:
                for s_ in self._nm(o)[1]:
                    roots |= defs.get(s_, set())
        seen, stack = set(roots), list(roots)
        while stack:
            o = stack.pop()
            for s_ in und.get(o, ()):
                for d_ in defs.get(s_, ()):
                    if d_ not in seen: seen.add(d_); stack.append(d_)
        self._closure[key] = seen
        return seen

    def reach_objects(self, objs):
        """Executables reached from these objects. Through a library, only where the link graph
        says the executable reaches the object: an archive member must be extracted (closure_
        static), a shared library's object must be referenced from the executable or from the
        library's static initialisers (closure) — an archive linked INTO a shared library is
        judged by that library's closure. Memoised per object set (a loaded graph does not move)."""
        key = ("reach_objects", frozenset(objs))
        if key not in self._memo:
            self._memo[key] = frozenset(self._reach_objects(objs))
        return set(self._memo[key])

    def _reach_objects(self, objs):
        exes = set()
        for o in objs:
            seen, stack = {o}, [o]
            while stack:
                n = stack.pop()
                for x in self.rev.get(n, ()):
                    if x in seen: continue
                    seen.add(x)
                    if x in self.exes:
                        exes.add(x); continue
                    k = self.kind.get(x)
                    if k in ("static", "shared") and o in self.members(x):
                        for c in self.rev.get(x, ()):
                            if c in seen: continue
                            if c in self.exes:
                                inside = self.closure_static(c, x) if k == "static" else self.closure(c, x)
                                if o in inside: exes.add(c)
                            elif self.kind.get(c) == "shared" and o in self.members(c):
                                seen.add(c)
                                for e in self.rev.get(c, ()):
                                    if e in self.exes:
                                        if o in self.closure(e, c): exes.add(e)
                                    elif self.kind.get(e) == "shared":
                                        # A SHARED LIBRARY LINKING THIS ONE (libIrisGL over libIrisDocument, NOQT-DOCUMENT-1
                                        # stage 6) is no reach of its own: its executables load `c` and are judged by c's
                                        # closure like any other. Pushed onto the blind walk instead, every executable of it
                                        # was added unchecked - and only when the archive's consumers came in the order
                                        # that met `c` before `e` (a set's, by Python's per-process string hash): a Bullet
                                        # flag change selected 365 rows under some hash seeds, 326 under others
                                        # (spikes/noqt-document-1/s6/gate-selection/). AND by e's OWN references into c
                                        # (the stage's audit): an executable that runs the member only THROUGH e's code
                                        # (exe -> libIrisGL -> libIrisDocument -> Bullet) is reached - conservatively, as
                                        # every executable of e (source.gate_scope_rules case 28).
                                        through = o in self.closure(e, c)
                                        for ex in self.rev.get(e, ()):
                                            if ex in self.exes and (through or o in self.closure(ex, c)): exes.add(ex)
                                    elif e not in seen:
                                        seen.add(e); stack.append(e)
                            else:
                                seen.add(c); stack.append(c)
                        continue
                    stack.append(x)
        return exes

    def reach_refined(self, path_abs):
        """reach(), with the shared-library link graph applied to the objects compiled from or
        including this file."""
        k = ("refined", path_abs)
        if k in self._memo: return self._memo[k]
        objs = {o for o in self.rev.get(path_abs, ()) if self.kind.get(o) == "object"}
        if not objs:
            r = self.reach(path_abs)
        else:
            r = frozenset(self.reach_objects(objs))
            # anything else the file feeds (a generated header, a custom command) stays unrefined
            others = {x for x in self.rev.get(path_abs, ()) if self.kind.get(x) != "object"}
            for x in others:
                r = r | self._forward_exes(x) | ({x} if x in self.exes else set())
        self._memo[k] = frozenset(r)
        return self._memo[k]

    def first_party_referrers(self, lib_static, vendored_prefixes):
        """The first-party objects whose OWN code takes a symbol from a (vendored) static library's members — the way
        its code enters ours. A reference made only from a COPY OF VENDORED INLINE CODE the object carries (a COMDAT
        section of a symbol some vendored archive defines too: btTypedConstraint's vtable, btAlignedObjectArray's
        deallocate, emitted into every TU that includes the header) is the vendored code's, not ours (TOOLING-2 stage 1:
        28 Studio sources "called" Bullet that way and dragged the picture set and the VR rows into a flag change)."""
        mem = self.members(lib_static)
        dset = set()
        for o in mem: dset |= self._nm(o)[0]
        cands = []
        for consumer in (x for x in self.rev.get(lib_static, ()) if self.kind.get(x) in ("shared", "exe")):
            for o in self.members(consumer):
                src = self.obj_src.get(o, "")
                if not src or any(v in src for v in vendored_prefixes): continue
                hit = self._nm(o)[1] & dset
                if hit: cands.append((o, hit))
        if not cands:
            return set()
        vdefs = self.vendored_defs(vendored_prefixes)
        todo = sorted({o for o, _ in cands if self._owned_cached(o) is None})
        if todo:
            from concurrent.futures import ThreadPoolExecutor
            with ThreadPoolExecutor(4) as ex:
                list(ex.map(self.owned_refs, todo))
        out = set()
        for o, hit in cands:
            own = self.owned_refs(o)
            ws = {w for s_ in hit for w in own.get(s_, ("",))}
            # an owner no vendored archive defines (btAlignedAllocator<btTriangleInfo>::deallocate: a template of a
            # vendored header no vendored TU instantiates) is vendored when its code's first line is a vendored file
            if "" in ws or any(w not in vdefs and not self.comdat_vendored(o, w, vendored_prefixes) for w in ws):
                out.add(o)
        return out

    def comdat_vendored(self, obj, owner, vendored_prefixes):
        """Whether the COMDAT copy of `owner` in `obj` is VENDORED code: the line its section starts at (addr2line, the
        object's debug info) is in a vendored file. Unknown (no line: a data section, no debug info) is ours."""
        try:
            mt = os.path.getmtime(obj)
        except OSError:
            return False
        c = (self._syms or {}).get((obj, "origin"))
        if not c or c[0] != mt:
            c = (mt, {})
            if self._syms is None: self._syms = {}
            self._syms[(obj, "origin")] = c
        if owner not in c[1]:
            r = subprocess.run(["addr2line", "-e", obj, "-j", ".text." + owner, "0"], capture_output=True, text=True,
                               errors="replace")
            line = r.stdout.strip() if r.returncode == 0 else ""
            c[1][owner] = line.rsplit(":", 1)[0] if line and not line.startswith("??") else ""
            self._syms_dirty = True
        return any(v in c[1][owner] for v in vendored_prefixes)

    def referrers_reaching(self, objs, vendored_prefixes):
        """The first-party objects whose references REACH one of these vendored objects: every vendored archive member
        that can call into them (the archives' own reference graph, walked backwards from them), and then every first-party
        object that takes a symbol from one of those members — a copy of their inline code included (sound for a change
        INSIDE the source: btAlignedAllocInternal is called from btAlignedObjectArray's copies in every TU that holds
        one). A member nothing of theirs reaches (btBatchedConstraints.cpp, called only from the MT solver) is not
        reached through the vtable copy of btTypedConstraint a viewport TU carries (the reader's fix round)."""
        vmem = set()
        for a, kind in self.kind.items():
            if kind != "static" or a not in self.link_inputs: continue
            mem = self.members(a)
            if mem and all(any(v in self.obj_src.get(o, "") for v in vendored_prefixes) for o in mem):
                vmem |= mem
        defs = {m: self._nm(m, member=True)[0] for m in vmem}
        und = {m: self._nm(m, member=True)[1] for m in vmem}
        reached, frontier = set(o for o in objs if o in vmem), set(o for o in objs if o in vmem)
        while frontier:
            ds = set().union(*(defs[m] for m in frontier))
            frontier = {m for m in vmem - reached if und[m] & ds}
            reached |= frontier
        syms = set().union(*(defs[m] for m in reached)) if reached else set()
        out = set()
        if not syms:
            return out
        consumers = {x for m in reached for x in self.rev.get(m, ()) if self.kind.get(x) == "static"}
        consumers = {c for a in consumers for c in self.rev.get(a, ()) if self.kind.get(c) in ("shared", "exe")}
        for consumer in consumers:
            for o in self.members(consumer):
                src = self.obj_src.get(o, "")
                if not src or any(v in src for v in vendored_prefixes): continue
                if self._nm(o)[1] & syms: out.add(o)
        return out

    def vendored_defs(self, vendored_prefixes):
        """Every symbol a member of a VENDORED archive defines (an archive whose members all compile vendored sources)."""
        k = ("vendored_defs", tuple(vendored_prefixes))
        if k not in self._memo:
            ds = set()
            for a, kind in self.kind.items():
                if kind != "static" or a not in self.link_inputs: continue
                mem = self.members(a)
                if mem and all(any(v in self.obj_src.get(o, "") for v in vendored_prefixes) for o in mem):
                    for o in mem: ds |= self._nm(o, member=True)[0]
            self._memo[k] = frozenset(ds)
        return self._memo[k]

    # the section-name prefixes GCC/Clang give a COMDAT copy of one symbol (`.text.<sym>`, `.data.rel.ro.<sym>`, …)
    _COMDAT_PREFIXES = (".text.", ".data.rel.ro.local.", ".data.rel.ro.", ".data.rel.local.", ".data.rel.", ".rodata.",
                        ".data.", ".bss.", ".tbss.", ".tdata.", ".gcc_except_table.")

    def _owned_cached(self, obj):
        try:
            mt = os.path.getmtime(obj)
        except OSError:
            return {}
        c = (self._syms or {}).get((obj, "owned"))
        return c[1] if c and c[0] == mt else None

    def owned_refs(self, obj):
        """{undefined symbol (of `_nm`'s references): (the owners of the sections that reference it)} — an owner is the
        symbol a COMDAT section is a copy of, or '' for the object's own code (`.text`, `.data`); debug and unwind
        sections are not references. Read with `readelf -r`, cached beside nm's answers (per file, on its mtime)."""
        c = self._owned_cached(obj)
        if c is not None:
            return c
        if self._syms is None: self._syms = {}
        want = self._nm(obj)[1]
        try:
            r = subprocess.run(["readelf", "-rW", obj], capture_output=True, text=True, errors="replace")
        except OSError as e:
            raise GraphError(f"`readelf` could not run ({e}): the link graph cannot be read")
        if r.returncode != 0:
            raise GraphError(f"`readelf -r` failed on {obj} ({r.returncode}): {r.stderr.strip()[:200]}")
        out, owner = collections.defaultdict(set), None
        for line in r.stdout.splitlines():
            if line.startswith("Relocation section '.rela"):
                s = line.split("'")[1][len(".rela"):]
                owner = None if s.startswith((".debug", ".eh_frame", ".note", ".comment")) else \
                    next((s[len(p_):] for p_ in self._COMDAT_PREFIXES if s.startswith(p_)), "")
                continue
            if owner is None: continue
            f = line.split()
            if len(f) >= 5:
                sym = f[4].split("@")[0]
                if sym in want: out[sym].add(owner)
        v = {s_: tuple(sorted(w)) for s_, w in out.items()}
        self._syms[(obj, "owned")] = (os.path.getmtime(obj), v)
        self._syms_dirty = True
        return v

    def target_reach(self, name):
        a = self.targets.get(name)
        if not a: return None
        s = set(self._forward_exes(a))
        if a in self.exes: s.add(a)
        return s


def outputs(build):
    """{build-relative path} of every file build.ninja's edges OUTPUT (explicit and implicit outputs; `${cmake_ninja_workdir}`
    and absolute spellings under the build made relative) - WHAT THIS BUILD MAKES, from its own graph (ITEM 33, URGENT #240's
    class: a row that listed a build directory counted a stale file another build left there - QUEUE-72's two REDS-C8 SPIR-V
    headers). A directory listing is never the answer to "what did this build make"."""
    bd = os.path.realpath(build)
    out = set()
    with open(os.path.join(build, "build.ninja"), errors="replace") as fh:
        text = fh.read().replace("$\n", "")
    for line in text.split("\n"):
        if not line.startswith("build "):
            continue
        body = line[6:]
        c = _find_unescaped(body, ":")
        if c < 0:
            continue
        outs_s = body[:c]
        bar = _find_unescaped(outs_s, "|")
        for o in _split_ninja(outs_s[:bar] if bar >= 0 else outs_s) + (_split_ninja(outs_s[bar + 1:]) if bar >= 0 else []):
            o = o.replace("${cmake_ninja_workdir}", "")
            if os.path.isabs(o):
                if not o.startswith(bd + os.sep):
                    continue
                o = os.path.relpath(o, bd)
            out.add(os.path.normpath(o))
    return out


def ctest_testfiles(build):
    """[(dir relative to `build`, mtime_ns, size)] of EXACTLY the CTestTestfile.cmake files ctest reads: the build's top
    one and every `subdirs("...")` it names, recursively - never an os.walk of the tree (2026-11-04, ROUTE-ROWS-1: a
    row's own scratch build under the tree - tooling.width_pair's width-pair-budget-*/clean - was created and deleted
    while a sibling row walked, and source.timeout_cap died copying a CTestTestfile that had vanished; ctest never reads
    such a file, so it is neither the inventory's key nor its copy)."""
    out, seen, stack = [], set(), ["."]
    while stack:
        rel = os.path.normpath(stack.pop())
        if rel in seen or rel == ".." or rel.startswith(".." + os.sep) or os.path.isabs(rel):
            continue
        seen.add(rel)
        f = os.path.join(build, rel, "CTestTestfile.cmake")
        try:
            st = os.stat(f)
            with open(f, errors="replace") as fh:
                text = fh.read()
        except OSError:
            continue
        out.append((rel, st.st_mtime_ns, st.st_size))
        stack.extend(os.path.join(rel, m.group(1)) for m in re.finditer(r'^\s*subdirs\("([^"]+)"\)', text, re.M))
    return sorted(out)


def ctest_inventory(build):
    """`ctest --show-only=json-v1` for a build dir, run in a COPY of its CTestTestfile.cmake tree (a listing in the
    build dir itself truncates a running ctest's LastTest.log), cached per build state in .gate-scope-inventory.json
    (every CTestTestfile's mtime and size, ninja's log). Returns (stdout, returncode)."""
    import hashlib
    import json as _json
    import shutil
    import tempfile
    files = ctest_testfiles(build)
    try:
        nl = os.stat(os.path.join(build, ".ninja_log")).st_mtime_ns
    except OSError:
        nl = 0
    key = hashlib.sha256(repr((_CACHE_VERSION, os.path.abspath(build), nl, files)).encode()).hexdigest()
    cache = os.path.join(build, ".gate-scope-inventory.json")
    try:
        with open(cache) as fh:
            c = _json.load(fh)
        if c.get("key") == key:
            return c["stdout"], 0
    except (OSError, ValueError, KeyError):
        pass
    tmp = tempfile.mkdtemp(prefix="gate-inventory-")
    try:
        for rel, _, _ in files:
            os.makedirs(os.path.join(tmp, rel), exist_ok=True)
            shutil.copy2(os.path.join(build, rel, "CTestTestfile.cmake"), os.path.join(tmp, rel, "CTestTestfile.cmake"))
        r = subprocess.run(["ctest", "--show-only=json-v1"], cwd=tmp, capture_output=True, text=True)
        # a listing with a row whose command is missing (an executable mid-link, a build killed half-way) is never
        # cached: the next listing, after the build, must see the commands
        if r.returncode == 0 and r.stdout.strip() and '"command"' in r.stdout and all(
                "command" in t for t in _json.loads(r.stdout).get("tests", [])):
            try:
                part = f"{cache}.{os.getpid()}.tmp"
                with open(part, "w") as fh:
                    _json.dump({"key": key, "stdout": r.stdout}, fh)
                os.replace(part, cache)
            except OSError:
                pass
        return r.stdout, r.returncode
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


# -- THE ROW'S DECLARATION, ITS DATA, THE BUILD'S CONFIGURATION (RUNNER-A1; TESTING_RUNNER_SPEC §3.1) -----------------
# Every run-log record carries what the row WAS when it ran: its declaration (ctest's properties and its command line) and
# a hash of the data files its command names, so a later selection can tell "the row did not change" from "the row's
# declaration or data moved" (§3.2). THE TREE ROOT IS STRIPPED (preflight 2, P12): ctest's command and WORKING_DIRECTORY
# carry the worktree's path (<worktree>/scripts/gpu-exclusive.sh, …/build-linux/tests/gi) — a raw hash would re-key every
# row per tree. The paths are rewritten to `<root>` / `<build>` from the build's OWN CMakeCache (CMAKE_HOME_DIRECTORY,
# CMAKE_CACHEFILE_DIR: a copied or moved build dir still names the tree it was configured in) and from the directory the
# build sits in now; ctest_inventory's temporary copy (a row with no WORKING_DIRECTORY of its own defaults to the copy's
# directory) is `<build>` too.
_DECL_IGNORED = ("COST",)          # ctest's scheduling order: it changes what runs first, never what a row runs
_INV_COPY = re.compile(r"[^\s\"'=;:]*/gate-inventory-[A-Za-z0-9_]+")
_CONFIG_KEYS = ("CMAKE_BUILD_TYPE", "CMAKE_GENERATOR", "CMAKE_C_COMPILER", "CMAKE_CXX_COMPILER", "CMAKE_LINKER_TYPE",
                "CMAKE_C_FLAGS", "CMAKE_CXX_FLAGS", "CMAKE_EXE_LINKER_FLAGS", "CMAKE_SHARED_LINKER_FLAGS",
                "CMAKE_POSITION_INDEPENDENT_CODE", "CMAKE_JOB_POOL_LINK")


def misread_internal(value):
    """IS AN UNINITIALIZED CACHE VALUE A MIS-READ INTERNAL ENTRY? THE PREDICATE: its value itself parses as `<text with no ':'>:INTERNAL=
    <anything>`. CMake's own round trip of a probe variable whose name carries '=' writes it so (quickjs-ng, a vendored tree:
    check_c_compiler_flag(-Wformat=2 COMPILER_SUPPORTS_Wformat=2) -> `COMPILER_SUPPORTS_Wformat:UNINITIALIZED=2:INTERNAL=1`): a probe
    result, never a configure-line switch (the census of 2026-11-23: its arrival made 315 of 429 run-named records "differ")."""
    return re.match(r"^[^:]*:INTERNAL=", str(value)) is not None


def _cache_entries(build):
    """{name: (type, value)} of <build>/CMakeCache.txt, or None without one."""
    out = {}
    try:
        with open(os.path.join(build, "CMakeCache.txt"), errors="replace") as f:
            for line in f:
                m = re.match(r"^([A-Za-z_][A-Za-z0-9_.+-]*):([A-Z]+)=(.*)$", line.rstrip("\n"))
                if m:
                    t, v = m.group(2), m.group(3)
                    if t == "UNINITIALIZED" and misread_internal(v):
                        t = "INTERNAL"
                    out[m.group(1)] = (t, v)
    except OSError:
        return None
    return out


def build_roots(build, cache=None):
    """{root, build, cur_root, cur_build}: the source root and build dir the build was CONFIGURED as (its CMakeCache —
    what its CTestTestfiles name) and where they are NOW (the build dir given; its root = the same relative place), or
    None without a CMakeCache."""
    c = _cache_entries(build) if cache is None else cache
    if not c:
        return None
    root = (c.get("CMAKE_HOME_DIRECTORY") or ("", ""))[1].rstrip("/")
    bdir = (c.get("CMAKE_CACHEFILE_DIR") or ("", ""))[1].rstrip("/")
    cur_build = os.path.abspath(build).rstrip("/")
    cur_root = root
    if root and bdir:
        rel = os.path.relpath(bdir, root)
        if not rel.startswith("..") and rel != "." and cur_build.endswith("/" + rel):
            cur_root = cur_build[:-len(rel) - 1]
    return {"root": root, "build": bdir or cur_build, "cur_root": cur_root, "cur_build": cur_build}


def _prefixes(roots):
    """[(prefix, token)] longest first: the build dirs before the roots they sit in."""
    out = []
    for k, tok in (("build", "<build>"), ("cur_build", "<build>"), ("root", "<root>"), ("cur_root", "<root>")):
        p = (roots or {}).get(k)
        if p and p != "/" and (p, tok) not in out:
            out.append((p, tok))
    return sorted(out, key=lambda x: -len(x[0]))


def strip_roots(value, roots):
    """`value` (a string, or lists / dicts of them) with the tree's and the build's paths as `<root>` / `<build>` and
    the inventory's temporary copy as `<build>`."""
    if isinstance(value, str):
        s = _INV_COPY.sub("<build>", value)
        for p, tok in _prefixes(roots):
            s = re.sub(re.escape(p) + r"(?=/|$|[\s\"';:,=])", tok, s)
        return s
    if isinstance(value, list):
        return [strip_roots(v, roots) for v in value]
    if isinstance(value, dict):
        return {k: strip_roots(v, roots) for k, v in value.items()}
    return value


def _strip_root_bytes(data, roots):
    """A CONFIGURED COPY's bytes with the tree's and the build's paths as `<root>` / `<build>` (URGENT #154): configure_file
    writes the tree's absolute spelling into a row's script (cleanstart_<sample>.js: `var ZIP = "<tree>/scenes/…"`), so its
    raw hash - the row's data hash - differed in every tree and a lane's record never served its parent's tree."""
    for p, tok in _prefixes(roots):
        data = re.sub(re.escape(p.encode()) + rb"(?=/|$|[\s\"';:,=])", tok.encode(), data)
    return data


def _sha256(data):
    import hashlib
    return hashlib.sha256(data).hexdigest()


def _canon_json(v):
    import json as _json
    return _json.dumps(v, sort_keys=True, separators=(",", ":"))


def declaration(test, roots):
    """A ctest row's DECLARATION, the tree root stripped: {labels, timeout, tokens, run_serial, hash} — `hash` over
    EVERY property but COST (scheduling only) and the whole command line, root-free; `tokens` = the card's slots it takes
    (its RESOURCE_GROUPS vram slots, else 0)."""
    props = {p["name"]: p["value"] for p in test.get("properties", []) if p.get("name") not in _DECL_IGNORED}
    cmd = test.get("command") or []
    full = strip_roots({"command": cmd, "properties": props}, roots)
    tokens = 0
    for g in props.get("RESOURCE_GROUPS") or []:
        for r_ in (g or {}).get("requirements") or []:
            if r_.get(".type") == "vram":
                tokens += int(r_.get("slots") or 0)
    return {"labels": sorted(props.get("LABELS") or []), "timeout": props.get("TIMEOUT"),
            "tokens": tokens, "run_serial": bool(props.get("RUN_SERIAL")),
            "hash": _sha256(_canon_json(full).encode())}


def _is_elf(path):
    try:
        with open(path, "rb") as f:
            return f.read(4) == b"\x7fELF"
    except OSError:
        return False


# THE DATA EDGES (RUNNER-A2B; TESTING_RUNNER_SPEC v2.1 rule 2 "the row's data … unchanged"): every row's DATA SET — the files
# it reads beside its executable — from three sources, in this order of truth:
#   argument  a regular file on its command line (or `--opt=<path>`) inside the tree or the build: scripts, fixtures,
#             configured copies (not an ELF the build linked: BUILT_FROM keys the artefact; not an output it writes; not a
#             wrapper of the HARNESS — HARNESS_DIRS: scripts/, tests/support/ — which never makes a row's data known);
#   walked    a DIRECTORY argument inside the source tree, walked (every regular file, the VCS and cache dirs pruned) —
#             never the tree root itself (a lint's whole-tree argument: the selector's source rules own those rows) and
#             never a build dir;
#   declared  the IMPLICIT sets the row's CMake declares in its JAH_DATA test property (irisgl/tests/cmake/rows.cmake: the `DATA`
#             clause of jah_gpu_row / jah_gpu_exclusive_test / jah_add_pool, and the families' pass): `engine-media`,
#             `library-template`, `samples/<name>`, `fixtures/<tests dir>`, or `NONE` (a row that reads nothing).
# A row whose set is EMPTY is known ONLY when its CMake says DATA NONE; otherwise its data is UNKNOWN (null, never served:
# rule 2 — unknown is never equal). A named source file that is absent, an unknown set name or a missing set path is
# unknown too, with its reason.
DATA_PROPERTY = "JAH_DATA"
DATA_SETS = {                                  # a named set -> the source-tree paths it reads (the app resolves them
    "engine-media": ("irisgl/engine/media",),  # from beside its binary: CopyResources / the engine's media staging)
    "library-template": ("app/content", "app/templates"),
    "samples": ("scenes",),                    # every shipped sample (scenes/ beside the binary); samples/<name>: one
}
# THE HARNESS IS NOT DATA (the lead's read of RUNNER-A2B): a command-line path under these source-tree dirs is a wrapper of
# the harness (scripts/gpu-exclusive.sh, irisgl/tests/support/fresh_home.sh, run_pool.py …) — it never makes
# a row's data known; the row's set is its real data arguments, its walked directories and its declared families only.
HARNESS_DIRS = ("scripts/", "tests/support/", "irisgl/tests/support/")
# A PATH THE ROW REMOVES OR MAKES IS ITS OUTPUT, NEVER ITS DATA (URGENT #137b, 2026-11-02): the value after the harness's
# `--rm` / `--reset` / `--mkdir` (irisgl/tests/support/fresh_home.sh) names what the row wipes or creates - scripting.e2e.material_share
# .fresh_home's `--rm <build>/tests/scripting/material_share.jbundle`, a file its consumers write, hashed as its data: every
# run rewrote the hash, the row was never served, and `spec.sh test --all` stopped NO PROGRESS planning it again.
OUTPUT_FLAGS = ("--rm", "--reset", "--mkdir")
DATA_PRUNE ={".git", "__pycache__", ".cache", "build", "build-linux", "node_modules"}
DATA_WALK_MAX = 20000                          # files one walked directory may hold before it is UNKNOWN (said, never cut)


def data_set_paths(name, cur_root):
    """([tree-relative paths], why | None) of one declared set name."""
    if name in DATA_SETS:
        return list(DATA_SETS[name]), None
    if name.startswith("samples/") and len(name) > 8:
        n = name[len("samples/"):]
        for cand in (f"scenes/{n}", f"scenes/{n}.zip", f"tests/samples/data/{n}"):
            if cur_root and os.path.exists(os.path.join(cur_root, cand)):
                return [cand], None
        return [], f"sample '{n}' is in neither scenes/ nor tests/samples/data/"
    if name.startswith("fixtures/") and len(name) > 9:
        return [f"tests/{name[len('fixtures/'):]}/fixtures"], None
    if name.startswith("engine-fixtures/") and len(name) > 16:   # the engine suite's twin (irisgl/tests/<dir>)
        return [f"irisgl/tests/{name[len('engine-fixtures/'):]}/fixtures"], None
    return [], f"'{name}' is not a data set (engine-media, library-template, samples/<name>, fixtures/<dir>, engine-fixtures/<dir>, NONE)"


def _walk(path, memo):
    """{rel-to-path: sha256} of every regular file under `path` (pruned), cached; None when over DATA_WALK_MAX."""
    key = ("walk", path)
    if key in memo:
        return memo[key]
    out, n = {}, 0
    for dp, dns, fns in os.walk(path):
        dns[:] = sorted(d for d in dns if d not in DATA_PRUNE)
        for f in fns:
            p = os.path.join(dp, f)
            if not os.path.isfile(p) or os.path.islink(p):
                continue
            n += 1
            if n > DATA_WALK_MAX:
                memo[key] = None
                return None
            if p not in memo:
                with open(p, "rb") as fh:
                    memo[p] = _sha256(fh.read())
            out[os.path.relpath(p, path)] = memo[p]
    memo[key] = out
    return out


# the hash of the EMPTY data set (no file named, none declared): a row's data hash, never "unknown"
EMPTY_DATA_HASH = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"   # sha256 of b""


def data_set(test, roots, _memo=None, hashed=True):
    """THE ROW'S DATA SET: {hash | None, why | None, files {tree-or-build rel: sha}, sources {rel: argument|walked|
    declared}, dirs [tree-relative dir/file prefixes a change under which reaches the row], declared [names], none bool,
    bytes}. `hashed=False` (DOOR-HYGIENE-1): the DIRS only — a SELECTION reads the data edges (dirs), never the hashes;
    walking and hashing every row's files cost 1.1 s of a 1.9 s gate-scope call — no file is read, hash None, said."""
    memo = {} if _memo is None else _memo
    cur = {"<root>": (roots or {}).get("cur_root"), "<build>": (roots or {}).get("cur_build")}
    files, sources, dirs, problems = {}, {}, [], []
    props = {p["name"]: p["value"] for p in test.get("properties", [])}
    raw = props.get(DATA_PROPERTY)
    declared = [x.strip() for x in (raw if isinstance(raw, list) else str(raw or "").split(";")) if x.strip()]
    none = "NONE" in declared
    declared = [x for x in declared if x != "NONE"]

    def add_tree_path(rel_tree, source):
        """A tree-relative file or directory of the source tree: hashed (a directory walked)."""
        root = cur["<root>"]
        if not root:
            problems.append(f"no source root to read {rel_tree}")
            return
        p = os.path.join(root, rel_tree)
        if not hashed:
            if os.path.exists(p):
                dirs.append(rel_tree)
            else:
                problems.append(f"{rel_tree} is absent")
            return
        if os.path.isdir(p):
            w = _walk(p, memo)
            if w is None:
                problems.append(f"{rel_tree} holds more than {DATA_WALK_MAX} files")
                return
            for k, v in w.items():
                files[f"<root>/{rel_tree}/{k}"] = v
                sources[f"<root>/{rel_tree}/{k}"] = source
            dirs.append(rel_tree)
        elif os.path.isfile(p):
            if p not in memo:
                with open(p, "rb") as fh:
                    memo[p] = _sha256(fh.read())
            files[f"<root>/{rel_tree}"] = memo[p]
            sources[f"<root>/{rel_tree}"] = source
            dirs.append(rel_tree)
        else:
            problems.append(f"{rel_tree} is absent")
    cmd = test.get("command") or []
    outputs = {cmd[i + 1] for i in range(len(cmd) - 1) if cmd[i] in OUTPUT_FLAGS}
    for a in cmd:
        if a in outputs:
            continue                         # a path the row removes or makes: its output, never data (#137b)
        for part in [a] + ([a.split("=", 1)[1]] if a.startswith("-") and "=" in a else []):
            if not part.startswith("/"):
                continue
            rel = strip_roots(part, roots)
            if not (rel.startswith("<root>") or rel.startswith("<build>")):
                continue
            tok = "<build>" if rel.startswith("<build>") else "<root>"
            if not cur[tok]:
                continue
            path = cur[tok] + rel[len(tok):]
            if tok == "<root>" and rel[len("<root>/"):].startswith(HARNESS_DIRS):
                continue                     # a harness wrapper: never data
            if os.path.isdir(path):
                # a DIRECTORY ARGUMENT: walked when it is a source dir (never the tree root, never a build dir)
                if tok == "<root>" and rel not in ("<root>", "<root>/") and not any(
                        seg in DATA_PRUNE for seg in rel.split("/")[1:]):
                    add_tree_path(rel[len("<root>/"):].rstrip("/"), "walked")
                continue
            if not os.path.isfile(path):
                if tok == "<root>":
                    problems.append(f"{rel} is absent")
                continue
            if not hashed:
                if not _is_elf(path) and tok == "<root>":
                    dirs.append(rel[len("<root>/"):])
                continue
            if path not in memo:
                memo[path] = None if _is_elf(path) else _sha256(
                    _strip_root_bytes(open(path, "rb").read(), roots) if tok == "<build>" else open(path, "rb").read())
            if memo[path] is not None:
                files[rel] = memo[path]
                sources[rel] = "argument"
                if tok == "<root>":
                    dirs.append(rel[len("<root>/"):])
    for name in declared:
        paths, why = data_set_paths(name, cur["<root>"])
        if why:
            problems.append(why)
        for p in paths:
            add_tree_path(p, "declared")
    if not hashed:
        return {"files": {}, "sources": {}, "dirs": sorted(set(dirs)), "declared": declared + (["NONE"] if none else []),
                "none": none, "bytes": 0, "hash": None, "why": "not hashed (the data edges only: hashed=False)"}
    size = 0
    for k in files:
        tok = "<build>" if k.startswith("<build>") else "<root>"
        try:
            size += os.path.getsize((cur[tok] or "") + k[len(tok):])
        except OSError:
            pass
    out = {"files": files, "sources": sources, "dirs": sorted(set(dirs)), "declared": declared + (["NONE"] if none else []),
           "none": none, "bytes": size}
    if problems:
        out.update(hash=None, why="; ".join(sorted(set(problems)))[:300])
    elif not files and not none:
        # A ROW THAT NAMES NO DATA AND DECLARES NONE HAS THE EMPTY DATA SET (the lead, TESTING-SPEED-A round 15): its hash
        # is the empty set's — equal while it still names none — never "unknown" (its records then never served)
        out.update(hash=EMPTY_DATA_HASH, undeclared=True,
                   why="THE EMPTY SET: it names no data and its CMake declares none (comparable: equal while it still "
                       "names none; DATA NONE says it outright, else the sets it reads)")
    else:
        out.update(hash=_sha256("".join(f"{k}\0{v}\n" for k, v in sorted(files.items())).encode()), why=None)
    return out


def data_hash(test, roots, _memo=None):
    """(sha256 | None, why | None, [the files hashed]) — data_set's answer (the record's `data_hash`)."""
    d = data_set(test, roots, _memo)
    return d["hash"], d["why"], sorted(d["files"])


def data_rows(facts, paths):
    """{row: the first touched path that reaches it through its DATA EDGES} — a touched tree path under a row's data
    dirs/files (row_facts' `data_dirs`)."""
    out = {}
    for n, f in (facts or {}).items():
        for p in paths:
            if any(p == d or p.startswith(d + "/") for d in f.get("data_dirs") or ()):
                out[n] = p
                break
    return out


def build_config(build, cache=None):
    """(the BUILD CONFIGURATION from <build>/CMakeCache.txt — {build_type, generator, compiler, linker, flags, options,
    hash}, None) or (None, why). `options` = every -D the configure line gave that the project does not declare
    (cache type UNINITIALIZED: DISABLE_BREAKPAD, the linker and PIC switches) and every JAH_/ENABLE_/WITH_/USE_ cache
    option; `hash` over all of it."""
    c = _cache_entries(build) if cache is None else cache
    if not c:
        return None, f"no CMakeCache.txt in {build}"
    keys, opts = _config_parts(c)
    cfg = {"build_type": (c.get("CMAKE_BUILD_TYPE") or ("", ""))[1] or None,
           "generator": (c.get("CMAKE_GENERATOR") or ("", ""))[1] or None,
           "compiler": (c.get("CMAKE_CXX_COMPILER") or ("", ""))[1] or None,
           "linker": (c.get("CMAKE_LINKER_TYPE") or ("", ""))[1] or None}
    full = {"keys": keys, "options": opts}
    cfg["options"] = opts
    cfg["hash"] = _sha256(_canon_json(full).encode())
    return cfg, None


# AN OPTION WHOSE OFF IS THE DEFAULT BUILD, BYTE FOR BYTE (TEST-STREAMLINE-1 stage 2): at OFF it is not a configuration -
# left out, so adding it changed no record's hash (every tree's records would have stopped serving once) - and at ON it is
# (the coverage build's records never serve the Debug tree's, nor its into them)
_OFF_IS_THE_DEFAULT = {"JAH_COVERAGE"}


def _config_parts(c):
    """(the flags and switches CMake builds with, the options) of a CMakeCache's entries - build_config's two halves."""
    keys = {k: v for k, (t, v) in c.items() if k in _CONFIG_KEYS or k.endswith("_FLAGS_" + (c.get("CMAKE_BUILD_TYPE") or ("", ""))[1].upper())}
    opts = {k: v for k, (t, v) in c.items()
            if (t == "UNINITIALIZED" or re.match(r"^(JAH|ENABLE|DISABLE|WITH|USE)_", k)) and k not in keys
            and not (k in _OFF_IS_THE_DEFAULT and str(v).upper() in ("OFF", "0", "FALSE", "NO", ""))}
    return keys, opts


def config_keys(build):
    """The flags half of <build>'s configuration (never recorded: config_equal reads it to check a record's hash), or None."""
    c = _cache_entries(build)
    return _config_parts(c)[0] if c else None


def _switches(opts):
    """The options that CONFIGURE a build: every option but a LOCATION (a value that is an absolute path - a tool, a data set,
    the tree's own spelling) and a mis-read INTERNAL probe (misread_internal: a record made before the rule stored it as an
    option). URGENT #154: #129's guard put JAH_CONFIGURED_SOURCE_DIR (the tree's path) into every build's options, so a record
    served no tree but its own - a landing at the very tip a lane had proved re-planned 329 rows."""
    return {k: v for k, v in (opts or {}).items() if not str(v).startswith("/") and not misread_internal(v)}


def config_equal(rec_cfg, cfg):
    """Is a record's build configuration this build's? (config_why says None.)"""
    return config_why(rec_cfg, cfg) is None


def config_why(rec_cfg, cfg):
    """None when a record's build configuration is this build's, else THE DIFFERING TERM, named (never the build type when it is
    equal: the census of 2026-11-23 read "Debug vs this build's Debug" for a probe entry). THE KEY (the lead's ruling 2026-11-23,
    the third and last): the cache's flags (CMAKE_BUILD_TYPE, CMAKE_<LANG>_FLAGS*, the compiler, the generator: config_keys) and
    its non-INTERNAL switches (_switches); a build-wide flag reaches the compiler only through those, through a CMake file (the
    REACH: scripts/gate-scope.py, "a target this command changes" and add_compile_options) or through the compiler and the
    environment (the record's ENVIRONMENT term). Equal hashes are equal; otherwise THE FLAGS are proved equal from the record's
    own hash (its hash over this build's flags and the record's stored options must reproduce it) and THE SWITCHES compared - a
    mis-read INTERNAL probe is no switch on either side, so a record made before this rule stands again. A record without a
    hash or its options is unknown."""
    rc = rec_cfg or {}
    rh = rc.get("hash")
    if not rh or not cfg or not cfg.get("hash"):
        return "its build configuration is unknown (no configuration hash)"
    if rh == cfg["hash"]:
        return None
    ro = rc.get("options")
    if not isinstance(ro, dict) or cfg.get("keys") is None:
        return "its build configuration is unknown (the record keeps no options)"
    if _sha256(_canon_json({"keys": cfg["keys"], "options": ro}).encode()) != rh:
        return "the cache's flags differ (" + ", ".join(sorted(cfg["keys"]))[:160] + ": one of them)"
    a, b = _switches(ro), _switches(cfg.get("options"))
    diff = sorted(k for k in set(a) | set(b) if a.get(k) != b.get(k))
    if diff:
        return "a switch differs: " + "; ".join(f"{k} {a.get(k)!r} vs this build's {b.get(k)!r}" for k in diff[:4])
    return None


def row_facts(build, hashed=True):
    """({row: {labels, declaration, verdicts, data_hash, data_why, data_dirs, data_declared, data_count, data_sources}}, roots) for
    every ctest row of <build> (its inventory:
    ctest_inventory, cached per build state), or ({}, None) when the build has none."""
    import json as _json
    cache = _cache_entries(build)
    roots = build_roots(build, cache) if cache else None
    try:
        raw, _ = ctest_inventory(build)
        inv = _json.loads(raw or "{}")
        tests = inv.get("tests", [])
    except (OSError, ValueError):
        return {}, roots
    memo, out = {}, {}
    for t in tests:
        props = {p["name"]: p["value"] for p in t.get("properties", [])}
        d = data_set(t, roots, memo, hashed=hashed)
        if not hashed:                     # a selection's data edges: the dirs, nothing hashed (data_set's hashed=False)
            out[t["name"]] = {"labels": props.get("LABELS", []) or [], "data_dirs": d["dirs"], "data_hash": None,
                              "data_why": d["why"]}
            continue
        verdicts = props.get("JAH_VERDICTS") or []   # a SESSION's declared verdicts (irisgl/tests/cmake/rows.cmake jah_gpu_row VERDICTS)
        out[t["name"]] = {"labels": props.get("LABELS", []) or [], "declaration": declaration(t, roots),
                          "verdicts": verdicts.split(";") if isinstance(verdicts, str) else list(verdicts),
                          "data_hash": d["hash"], "data_why": d["why"], "data_dirs": d["dirs"],
                          "data_declared": d["declared"], "data_count": len(d["files"]), "data_bytes": d["bytes"],
                          "data_sources": {k: sum(1 for v in d["sources"].values() if v == k)
                                           for k in ("argument", "walked", "declared")}}
    return out, roots


# -- C/C++ text ------------------------------------------------------------------------------
_CXX_KEYWORDS = set("""
alignas alignof and asm auto bool break case catch char char8_t char16_t char32_t class const
consteval constexpr constinit const_cast continue co_await co_return co_yield decltype default
delete do double dynamic_cast else enum explicit export extern false float for friend goto if
inline int long mutable namespace new noexcept not nullptr operator or private protected public
register reinterpret_cast requires return short signed sizeof static static_assert static_cast
struct switch template this thread_local throw true try typedef typeid typename union unsigned
using virtual void volatile wchar_t while override final include define ifdef ifndef endif pragma
elif undef error defined once std size_t uint8_t uint16_t uint32_t uint64_t int8_t int16_t int32_t
int64_t nullptr_t QString QStringList QVector QList QHash QMap QVariant QObject Q_OBJECT Q_INVOKABLE
Q_PROPERTY signals slots emit
""".split())
# Generic words a changed line carries that name nothing a family owns: an identifier is only a
# SELECTOR when it is specific enough. Names shorter than 4 characters are dropped as well.
_GENERIC = set("""
value values type name size data count index result other first second enabled mode kind flags
width height depth begin end item items node nodes list get set update reset clear init create
destroy apply valid state desc info text path file key keys id ids min max out args arg self
""".split())

_TOKEN = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")


_CXX_SKIP = re.compile(r'//[^\n]*|/\*.*?(?:\*/|\Z)|"(?:\\.|[^"\\\n])*(?:"|(?=\n)|\Z)|\'(?:\\.|[^\'\\\n])*(?:\'|(?=\n)|\Z)',
                       re.S)
_STRIPPED = {}


def _cxx_skip(m):
    s = m.group(0)
    if s[:2] == "//":
        return ""
    return "\n" * s.count("\n") if s[:2] == "/*" else s


def strip_cxx(text):
    """Remove comments and collapse whitespace per line, keeping line structure. String and char
    literals are kept (a changed string is a code change). Memoized: a selection strips the same file many times."""
    key = hash(text)
    if key not in _STRIPPED:
        _STRIPPED[key] = [" ".join(l.split()) for l in _CXX_SKIP.sub(_cxx_skip, text).split("\n")]
    return list(_STRIPPED[key])


def _memo_lines(fn):
    """A selection walks the same stripped file many times: the scope walks are pure functions of its lines."""
    cache = {}

    def wrapped(lines):
        key = hash(tuple(lines))
        if key not in cache:
            cache[key] = fn(lines)
        return cache[key]
    wrapped.__name__, wrapped.__doc__ = fn.__name__, fn.__doc__
    return wrapped


@_memo_lines
def _scopes(lines):
    """For every stripped line, the named scopes (struct/class/enum/union/function names) it sits
    in — innermost last. Namespaces are skipped (too broad to select anything)."""
    res, stack, header = [], [], []
    decl = re.compile(r"\b(?:struct|class|union|enum(?:\s+class|\s+struct)?)\s+(?:\w+\s+)*?([A-Za-z_]\w*)\s*(?:final\s*)?(?::[^{]*)?$")
    for ln in lines:
        res.append([s for s in stack if s])
        for ch in re.split(r"([{};])", ln):
            if ch == "{":
                h = " ".join(header).strip()
                name = None
                if not re.match(r"^(?:inline\s+)?namespace\b", h) and not h.startswith("extern \"C\""):
                    m = decl.search(h)
                    if m:
                        name = m.group(1)
                    else:
                        # a function: the identifier right before the first top-level '('
                        m = re.search(r"([A-Za-z_~][\w:~]*)\s*\(", h)
                        if m and m.group(1).split("::")[-1] not in _CXX_KEYWORDS:
                            name = m.group(1).split("::")[-1]
                stack.append(name)
                header = []
            elif ch == "}":
                if stack: stack.pop()
                header = []
            elif ch == ";":
                header = []
            elif ch:
                header.append(ch)
    return res


_DECL_FN = re.compile(r"([A-Za-z_~][\w]*)\s*\(")
_DECL_VAR = re.compile(r"([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*(?:=[^;]*|\{[^;]*\})?\s*[;,]\s*$")
_DECL_TYPE = re.compile(r"\b(?:struct|class|union|enum(?:\s+class|\s+struct)?)\s+(?:\w+\s+)*?([A-Za-z_]\w*)")
_DECL_USING = re.compile(r"\busing\s+([A-Za-z_]\w*)\s*=")
_DECL_TYPEDEF = re.compile(r"\btypedef\b.*?([A-Za-z_]\w*)\s*;\s*$")
_NAMESPACE = re.compile(r"^(?:inline\s+)?namespace\b|^using\s+namespace\b|^extern\s+\"C\"")
_DECL_DEFINE = re.compile(r"^#\s*define\s+([A-Za-z_]\w*)")
_DECL_ENUMERATOR = re.compile(r"^([A-Za-z_]\w*)\s*(?:=\s*[^,]*)?,?$")


def declared_names(line, in_function):
    """(names, carries_scope): the names a stripped line DECLARES — a function, a member or
    variable, a type, a macro, an enumerator — and whether the enclosing named scope must select
    too. A member's or an enumerator's change moves its struct's layout or defaults for every
    user of the struct, so the struct selects; a method's declaration selects by the method.
    A line inside a function body declares nothing a family can name: its function selects."""
    if in_function: return set(), True
    if _NAMESPACE.match(line):
        return set(), False          # a namespace names every file in it: never a selector
    m = _DECL_DEFINE.match(line)
    if m: return {m.group(1)}, False
    m = _DECL_USING.search(line) or _DECL_TYPEDEF.search(line)
    if m: return {m.group(1)}, False
    out = set(m.group(1) for m in _DECL_TYPE.finditer(line))
    if out: return out, False
    m = _DECL_FN.search(line)
    if m and m.group(1) not in _CXX_KEYWORDS:
        return {m.group(1).lstrip("~")}, False
    m = _DECL_VAR.search(line)
    if m: return {m.group(1)}, True
    m = _DECL_ENUMERATOR.match(line)
    if m: return {m.group(1)}, True
    return set(), True


def _statement_starts(lines):
    """For every stripped line, the index of the line its statement began on: a declaration's
    parameter list continued over several lines belongs to the line that names the function."""
    res, start, depth = [], 0, 0
    for k, ln in enumerate(lines):
        if depth == 0 and not ln.strip():
            res.append(k); start = k + 1; continue
        res.append(start if depth > 0 else k)
        if depth == 0: start = k
        for ch in ln:
            if ch == "(": depth += 1
            elif ch == ")": depth = max(0, depth - 1)
        if depth == 0 and re.search(r"[;{}]\s*$", ln):
            start = k + 1
    return res


_ACCESS = re.compile(r"^(?:public|private|protected|signals|slots|Q_SIGNALS|Q_SLOTS|public slots|private slots|protected slots)\s*:$")


def hunks_of(diff_u0):
    """[(old_start, old_count, new_start, new_count)] of a -U0 diff (1-based starts)."""
    out = []
    for line in diff_u0.splitlines():
        m = re.match(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@", line)
        if m:
            out.append((int(m.group(1)), int(m.group(2) or 1), int(m.group(3)), int(m.group(4) or 1)))
    return out


def cxx_changed_identifiers(old_text, new_text, hunks=None):
    """The identifiers a C/C++ change touches. Empty when the change is comments/whitespace only.

    Returns (identifiers, changed_line_count). The identifiers are what the changed lines
    DECLARE (a function, member, variable, type, macro or enumerator name) and, where the
    change is to what a struct's users get without naming anything (a member's type or
    default MODIFIED, a statement inside a function body), the named scope it sits in — never
    the names a line merely USES (a parameter's type, a call inside a body): selecting by those
    turned one header edit into a thousand files. A member or enumerator that is only ADDED or
    REMOVED selects by its own name: code that does not name it compiles to the same meaning.
    Keywords, common Qt/std words and generic member words are dropped.

    `hunks` are git's (-U0); without them the two texts are diffed here (difflib: slow on a
    5,000-line header, so gate-scope always passes git's)."""
    a = strip_cxx(old_text or "")
    b = strip_cxx(new_text or "")
    if hunks is None:
        import difflib
        ops = [(t, i1, i2, j1, j2) for t, i1, i2, j1, j2 in
               difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes() if t != "equal"]
    else:
        ops = []
        for os_, oc, ns, nc in hunks:
            i1 = os_ - 1 if oc else os_
            j1 = ns - 1 if nc else ns
            i2, j2 = i1 + oc, j1 + nc
            # a hunk whose code (comments and whitespace stripped) is unchanged changes nothing
            if [x for x in a[i1:i2] if x.strip()] == [x for x in b[j1:j2] if x.strip()]:
                continue
            # (round 21) a side with no CODE (comments only) does not make a replace: a hunk that swaps a comment for
            # code inserts it
            ca, cb = any(x.strip() for x in a[i1:i2]), any(x.strip() for x in b[j1:j2])
            ops.append(("replace" if ca and cb else ("insert" if cb else "delete"), i1, i2, j1, j2))
    sa, sb = _scopes(a), _scopes(b)
    fa, fb = _function_depth(a), _function_depth(b)
    ta, tb = _statement_starts(a), _statement_starts(b)
    ids, changed = set(), 0
    fn_decl = re.compile(r"\b[A-Za-z_]\w*\s*\(")
    for tag, i1, i2, j1, j2 in ops:
        # A REPLACE THAT RENAMES, REMOVES OR ADDS MEMBERS (round 21: P1C's `mCardLights` removed and `walkCardLights`'s
        # signature changed inside OgreScene) selects by those names — code that does not name them compiles to the
        # same meaning; the enclosing scope only for a member DECLARED ON BOTH SIDES (its type or default modified) or a
        # line that declares nothing / sits in a function body. A function declaration's callers name the function.
        side_names = []
        for lines, fdep, starts, lo, hi in ((a, fa, ta, i1, i2), (b, fb, tb, j1, j2)):
            got = set()
            for k in range(lo, min(hi, len(lines))):
                ln = lines[k].strip()
                if ln and not _ACCESS.match(ln):
                    got |= declared_names(lines[starts[k]] if starts[k] < k else ln, fdep[k])[0]
            side_names.append(got)
        both = side_names[0] & side_names[1]
        for lines, scopes, fdep, starts, lo, hi in ((a, sa, fa, ta, i1, i2), (b, sb, fb, tb, j1, j2)):
            for k in range(lo, min(hi, len(lines))):
                ln = lines[k].strip()
                if not ln: continue
                changed += 1
                if _ACCESS.match(ln): continue
                if not re.search(r"[A-Za-z_]", ln) and starts[k] >= k:
                    continue                 # (round 21) a brace / punctuation line names nothing of its own
                head = lines[starts[k]] if starts[k] < k else ln
                names, with_scope = declared_names(head, fdep[k])
                ids |= names
                modified = tag == "replace" and bool(names & both) and not (
                    names and all(fn_decl.search(head[head.find(n):] or "") and
                                  re.search(r"\b" + re.escape(n) + r"\s*\(", head) for n in names))
                # (round 21) a body line of a function this very hunk INSERTS is new code: its function's name, declared on
                # the inserted head, carries it — never the enclosing class (PhotonVoxelLighting::lightBudgetFor)
                new_body = tag == "insert" and fdep[k] and any(declared_names(lines[q].strip(), fdep[q])[0]
                                                               for q in range(lo, k) if not fdep[q])
                if with_scope and (modified or (fdep[k] and not new_body) or not names):
                    ids |= set(scopes[k][-1:])
    ids = {t for t in ids if len(t) >= 4 and t not in _CXX_KEYWORDS and t.lower() not in _GENERIC}
    return ids, changed


@_memo_lines
def _function_depth(lines):
    """For every stripped line, True when it sits inside a function body."""
    res, stack, header = [], [], []
    decl = re.compile(r"\b(?:struct|class|union|enum|namespace)\b|^extern \"C\"")
    for ln in lines:
        res.append(any(stack))
        for ch in re.split(r"([{};])", ln):
            if ch == "{":
                h = " ".join(header).strip()
                is_fn = bool(re.search(r"\)\s*(?:const|noexcept|override|final|->[^{]*|\s)*$", h)) and not decl.search(h)
                stack.append(is_fn or (bool(stack) and stack[-1]))
                header = []
            elif ch == "}":
                if stack: stack.pop()
                header = []
            elif ch == ";":
                header = []
            elif ch:
                header.append(ch)
    return res


_NAMING = {}   # (root, roots, exclude) -> {identifier: {file}} - files_naming's answers, one process's tree


def files_naming(root, identifiers, roots=("src", "irisgl", "tests"), exclude=("irisgl/thirdparty",)):
    """Files under the given roots whose text names any of the identifiers (whole word).
    One `git grep` for the identifiers not asked before - the tracked tree only, fast. THE ANSWERS ARE KEPT PER
    IDENTIFIER for the process (the tree does not change under it): the serving selects one range per record's tip
    (ci_gate_check.py serve), and the same header's identifiers were grepped again for every range - 510 greps, 100 of
    a call's 128 s on PHOTON-7's master check (2026-10-24)."""
    if not identifiers: return {}
    known = _NAMING.setdefault((root, tuple(roots), tuple(exclude)), {})
    ask = sorted(t for t in identifiers if t not in known)
    if ask:
        found = _files_naming_grep(root, ask, roots, exclude)
        for t in ask:
            known[t] = set()
        for f, toks in found.items():
            for t in toks:
                known.setdefault(t, set()).add(f)
    hits = collections.defaultdict(set)
    for t in identifiers:
        for f in known.get(t, ()):
            hits[f].add(t)
    return hits


def _files_naming_grep(root, identifiers, roots, exclude):
    pats = []
    for t in sorted(identifiers):
        pats += ["-e", t]
    hits = collections.defaultdict(set)
    for r in roots:
        cwd = os.path.join(root, r) if r == "irisgl" else root
        spec = ["."] if r == "irisgl" else [r]
        try:
            p = subprocess.run(["git", "grep", "-w", "-o", "-I"] + pats + ["--"] + spec,
                               cwd=cwd, capture_output=True, text=True)
        except OSError:
            continue
        for line in p.stdout.splitlines():
            f, _, tok = line.partition(":")
            if r == "irisgl": f = "irisgl/" + f
            if any(f.startswith(x) for x in exclude): continue
            # code and the tests' scripts only: a CMake file, a doc or a bundled JS library that
            # happens to carry the word names no family (measured: a vendored three.js matched
            # a member name and pulled in the export rule)
            if not (f.endswith(CXX_EXT) or (f.startswith(("tests/", "irisgl/tests/")) and f.endswith((".js", ".js.in")))):
                continue
            hits[f].add(tok)
    return hits


# -- CMake ------------------------------------------------------------------------------------
_CMD = re.compile(r"([A-Za-z_][A-Za-z0-9_]*)\s*\(")


_CMAKE_PARSED = {}


def cmake_commands(text):
    """Parse a CMake file into commands: (name, first_line, last_line, args_text, function_scope).
    Comments stripped; parentheses balanced; `function`/`macro` bodies carry the function name.
    MEMOIZED BY THE TEXT (TEST-STREAMLINE-1: the selector re-parsed the same build files 2,206 times for one range whose diff
    added a CMake function - 47 s of a 60-s reach; gate.reach_cache timed out): a pure function of the text, each caller
    given its own list of the immutable tuples."""
    got = _CMAKE_PARSED.get(text)
    if got is None:
        got = _CMAKE_PARSED[text] = tuple(_cmake_commands(text))
    return list(got)


def _cmake_commands(text):
    lines = text.split("\n")
    clean = []
    for l in lines:
        # strip a # comment outside quotes (bracket comments are rare in our tree)
        out, q = [], False
        for i, ch in enumerate(l):
            if ch == '"' and (i == 0 or l[i - 1] != "\\"): q = not q
            if ch == "#" and not q: break
            out.append(ch)
        clean.append("".join(out))
    cmds, i, fn = [], 0, []
    flat = "\n".join(clean)
    pos = 0
    line_of = []
    ln = 1
    for ch in flat:
        line_of.append(ln)
        if ch == "\n": ln += 1
    while True:
        m = _CMD.search(flat, pos)
        if not m: break
        # must start a line (only whitespace before it on its line)
        ls = flat.rfind("\n", 0, m.start()) + 1
        if flat[ls:m.start()].strip():
            pos = m.end(); continue
        depth, j = 1, m.end()
        while j < len(flat) and depth:
            if flat[j] == "(": depth += 1
            elif flat[j] == ")": depth -= 1
            j += 1
        name = m.group(1).lower()
        args = flat[m.end():j - 1]
        first, last = line_of[m.start()], line_of[max(m.start(), j - 1)]
        if name in ("function", "macro"):
            a = args.split()
            fn.append(a[0].lower() if a else "?")
            cmds.append((name, first, last, args, None))
        elif name in ("endfunction", "endmacro"):
            if fn: fn.pop()
            cmds.append((name, first, last, args, None))
        else:
            cmds.append((name, first, last, args, fn[-1] if fn else None))
        pos = j
    return cmds


DIRECTORY_SCOPE = {"add_compile_options", "add_definitions", "add_compile_definitions",
                   "include_directories", "link_directories", "link_libraries", "project",
                   "cmake_minimum_required", "cmake_policy", "find_package", "include",
                   "set_property", "set_directory_properties", "enable_testing", "enable_language"}
TARGET_CMDS = {"target_sources", "target_link_libraries", "target_compile_options",
               "target_compile_definitions", "target_include_directories", "target_compile_features",
               "target_link_options", "target_precompile_headers", "set_target_properties",
               "add_executable", "add_library", "add_dependencies", "add_custom_target"}


@_memo_lines
def _outer_scopes(lines):
    """For every stripped line, the OUTERMOST named scope it belongs to (a top-level function or class: the first named
    entry of the scope stack, namespaces and unnamed blocks skipped), or None at namespace scope. Unlike _scopes this
    steps OUT of lambdas and local structs (a lambda inside renderOneFrame is renderOneFrame's line), and a function's
    signature lines — its name, a parameter on the next line, the line holding its `{` — belong to the function they
    open. No _GENERIC filter: `init` is `init`."""
    res = [None] * len(lines)
    stack, header, pending = [], [], []
    decl = re.compile(r"\b(?:struct|class|union|enum(?:\s+class|\s+struct)?)\s+(?:\w+\s+)*?([A-Za-z_]\w*)\s*(?:final\s*)?"
                      r"(?::[^{]*)?$")
    for k, ln in enumerate(lines):
        outer = next((s for s in stack if s), None)
        res[k] = outer
        if ln.startswith("#"):
            continue                 # a preprocessor line opens nothing and is no part of a signature
        if outer is None and ln.strip():
            pending.append(k)
        for ch in re.split(r"([{};])", ln):
            if ch == "{":
                h = " ".join(header).strip()
                name = None
                if not re.match(r"^(?:inline\s+)?namespace\b", h) and not h.startswith("extern \"C\""):
                    m = decl.search(h)
                    if m:
                        name = m.group(1)
                    else:
                        m = re.search(r"([A-Za-z_~][\w:~]*)\s*\(", h)
                        if m and m.group(1).split("::")[-1] not in _CXX_KEYWORDS:
                            name = m.group(1).split("::")[-1]
                if name and not any(stack):
                    for j in pending:        # the signature's lines are the function's own
                        res[j] = name
                stack.append(name)
                header, pending = [], []
            elif ch == "}":
                if stack: stack.pop()
                header = []
                if not any(stack): pending = []
            elif ch == ";":
                header = []
                if not any(stack): pending = []
            elif ch:
                header.append(ch)
    return res


def enclosing_functions(old_text, new_text, hunks):
    """THE ENCLOSING FUNCTION WALK (TESTING-SPEED-A item 4): {name or None: changed line count} — the top-level function
    (or class) of every changed CODE line on either side of `hunks` (git's -U0; comments and whitespace stripped, as
    cxx_changed_identifiers reads them), stepping out of lambdas and local structs to the member function. None = a line
    at namespace scope (an include, a constant, a using). Unfiltered: no _GENERIC word is dropped (`init` returns
    `init`). An empty dict = a comment/whitespace-only change."""
    a = strip_cxx(old_text or "")
    b = strip_cxx(new_text or "")
    oa, ob = _outer_scopes(a), _outer_scopes(b)
    out = {}
    for os_, oc, ns, nc in hunks or []:
        i1 = os_ - 1 if oc else os_
        j1 = ns - 1 if nc else ns
        if [x for x in a[i1:i1 + oc] if x.strip()] == [x for x in b[j1:j1 + nc] if x.strip()]:
            continue
        for lines, outer, lo, hi in ((a, oa, i1, i1 + oc), (b, ob, j1, j1 + nc)):
            for k in range(lo, min(hi, len(lines))):
                if lines[k].strip():
                    out[outer[k]] = out.get(outer[k], 0) + 1
    return out


def new_scope_ids(old_text, new_text, hunks, ids):
    """(ids, new) for an ENGINE header (TESTING-SPEED-A item 4: "a Types.h field add -> the users' subsystems"): the
    members declared INSIDE A SCOPE THE CHANGE CREATES (a new struct, enum or class: its name is nowhere in the old text)
    select through that scope's name only — a user of `GatherRay::distance` names GatherRay, and `distance` alone
    matches every file of the engine; `new` = the identifiers the old text never names at all (their users are in this
    very change: nothing outside it can name them)."""
    a = strip_cxx(old_text or "")
    b = strip_cxx(new_text or "")
    old_words = set(_TOKEN.findall(" ".join(a)))
    sb = _scopes(b)
    inside, outside, collapsed, added, removed = set(), set(), set(), set(), set()
    fb = _function_depth(b)
    for os_, oc, ns, nc in hunks or []:
        j1 = ns - 1 if nc else ns
        for k in range(j1, min(j1 + nc, len(b))):
            toks = set(_TOKEN.findall(b[k])) & set(ids)
            added |= declared_names(b[k], fb[k])[0] & set(ids)
            scope = next((x for x in sb[k] if x and x not in old_words), None)
            if scope:
                collapsed.add(scope)
                inside |= toks
            else:
                outside |= toks
        i1 = os_ - 1 if oc else os_
        for k in range(i1, min(i1 + oc, len(a))):
            outside |= set(_TOKEN.findall(a[k])) & set(ids)
            removed |= set(_TOKEN.findall(a[k]))
    out = (set(ids) - (inside - outside)) | collapsed
    # AN APPEND TO A LINE (`enum class V { A, B };` -> `{ A, B, C };`): the old line's tokens are a subsequence of the new
    # one's — only the INSERTED names changed; the line's old names (V, A, B) select nothing by this line
    appended = set()
    touched_elsewhere = set()
    for os_, oc, ns, nc in hunks or []:
        i1 = os_ - 1 if oc else os_
        j1 = ns - 1 if nc else ns
        olds = [x for x in a[i1:i1 + oc] if x.strip()]
        news = [x for x in b[j1:j1 + nc] if x.strip()]
        for k, nl in enumerate(news):
            lex = lambda t: re.findall(r"[A-Za-z_]\w*|\d[\w.']*|\S", t)
            ot = lex(olds[k]) if k < len(olds) else None
            nt = lex(nl)
            it = iter(nt)
            if ot is not None and len(olds) == len(news) and all(x in it for x in ot):
                appended |= set(ot) & set(ids)
            else:
                touched_elsewhere |= set(nt) & set(ids)
                if ot is not None:
                    touched_elsewhere |= set(ot) & set(ids)
    out -= (appended - touched_elsewhere - collapsed)
    # NEW: never named by the old text, or DECLARED on an added line and on no removed one (an added member: code that
    # names it is in this change; code naming an older namesake still means the namesake)
    return out, {t for t in out if t not in old_words or (t in added and t not in removed)}


def body_wrappers(text, ids):
    """The functions of `text` (a header) whose BODIES name one of `ids` — an inline helper's (or a default virtual's)
    callers name the helper, so the helper's NAME is what a symbol search follows next (one level)."""
    lines = strip_cxx(text or "")
    if not ids:
        return set()
    fd, sc = _function_depth(lines), _scopes(lines)
    rx = re.compile(r"\b(" + "|".join(re.escape(t) for t in sorted(ids)) + r")\b")
    out = set()
    for k, ln in enumerate(lines):
        if not rx.search(ln):
            continue
        if fd[k] and sc[k] and sc[k][-1]:
            out.add(sc[k][-1])
        else:
            # a one-line body on the declaration's own line: `virtual X f(Y y) const { return Y::Off; }`
            m = re.match(r".*?\b([A-Za-z_]\w*)\s*\([^;{]*\)[^;{]*\{(.*)\}\s*;?\s*$", ln)
            if m and rx.search(m.group(2)):
                out.add(m.group(1))
    return {t for t in out if t not in _CXX_KEYWORDS}
