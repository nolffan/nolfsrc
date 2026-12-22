#!/usr/bin/env python3
"""Matching Microsoft-mangled names (the engine's link lists) with clang's
Itanium-mangled ones (the native objects), by what they demangle to.

The reconstruction's link inputs name symbols the way Visual C++ mangles
them (?dsi_PrintCount@@YAXPADH0@Z). The native objects have clang's names
for the same functions (_Z14dsi_PrintCountPciS_). Both demangle to a
qualified name and a parameter list; key() reduces either demangling to a
form in which the two agree: no return type, calling convention, access,
'class'/'struct' or 'const' on parameters, and one spelling of each type.
"""

import re
import subprocess

_SPACES = re.compile(r"\s+")


def _split_top(s, sep=","):
    """s split at sep where no <> () [] is open."""
    out, depth, cur = [], 0, []
    for ch in s:
        if ch in "<([":
            depth += 1
        elif ch in ">)]":
            depth -= 1
        if ch == sep and depth == 0:
            out.append("".join(cur))
            cur = []
        else:
            cur.append(ch)
    out.append("".join(cur))
    return out


def norm_type(t):
    t = " " + t + " "
    t = re.sub(r"\b(class|struct|union|enum)\s+", "", t)
    t = re.sub(r"\bconst\b", "", t)
    t = re.sub(r"\bvolatile\b", "", t)
    t = re.sub(r"\b__ptr64\b", "", t)
    t = re.sub(r"\bunsigned __int64\b", "unsigned long long", t)
    t = re.sub(r"\b__int64\b", "long long", t)
    t = re.sub(r"\bsigned char\b", "signed char", t)
    t = re.sub(r"\b__cdecl\b|\b__stdcall\b|\b__thiscall\b|\b__fastcall\b", "", t)
    t = _SPACES.sub(" ", t).strip()
    t = re.sub(r"\s*([*&,<>()\[\]])\s*", r"\1", t)
    return t


def _find_params(s):
    """(index of the parameter list's '(', index of its ')') in a function
    demangling: the last top-level (...) group."""
    depth, close = 0, -1
    for i in range(len(s) - 1, -1, -1):
        ch = s[i]
        if ch == ")":
            if depth == 0:
                close = i
            depth += 1
        elif ch == "(":
            depth -= 1
            if depth == 0 and close >= 0:
                # skip function-pointer return types such as (*f)(int)
                return i, close
        elif ch in "<>" and depth == 0 and close < 0:
            continue
    return -1, -1


def key(dem):
    """The comparable form of a demangled name: 'Scope::name(params)' (with
    ' const' for a const method) for a function, 'Scope::name' for data."""
    s = dem.strip()
    if s.startswith("vtable for "):
        return "vtable:" + norm_type(s[len("vtable for "):])
    m = re.match(r"^const (.*)::`vftable'(\{for `(.*)'\})?$", s)
    if m:
        return "vtable:" + norm_type(m.group(1)) + ("|" + norm_type(m.group(3)) if m.group(3) else "")
    for p in ("public: ", "private: ", "protected: "):
        if s.startswith(p):
            s = s[len(p):]
    s = re.sub(r"^(virtual |static )+", "", s)
    s = re.sub(r"\b(__cdecl|__stdcall|__thiscall|__fastcall)\b", "", s)
    s = _SPACES.sub(" ", s).strip()
    o, c = _find_params(s)
    if o < 0:
        # data: the last top-level word is the name
        parts = _split_top(s, " ")
        name = parts[-1].lstrip("*&")
        return norm_type(name)
    head, params, tail = s[:o].strip(), s[o + 1:c], s[c + 1:].strip()
    # the name is the last top-level word of what precedes the parameters
    # operator names have spaces in them ("operator new[]", "operator
    # delete"): join them back before taking the last word
    head = re.sub(r"\boperator\s+", "operator", head)
    words = _split_top(head, " ")
    name = words[-1].lstrip("*&")
    ps = [norm_type(p) for p in _split_top(params)] if params.strip() else []
    if ps == ["void"]:
        ps = []
    const = " const" if re.search(r"\bconst\b", tail) else ""
    name = norm_type(name)
    # a template's constructor or destructor: Visual C++ repeats the
    # template arguments on the name (A<x>::A<x>), clang does not (A<x>::A)
    parts = _split_top(name, ":")
    parts = [x for x in parts if x != ""]
    # a function template's own arguments (CPacket::ReadType<unsigned char>):
    # the link lists name the function without them
    last = parts[-1] if parts else name
    if "<" in last and not last.startswith("operator") and last.endswith(">") and \
            (len(parts) < 2 or last.lstrip("~").split("<", 1)[0] != parts[-2].split("<", 1)[0]):
        name = name[:len(name) - len(last)] + last.split("<", 1)[0]
        parts = parts[:-1] + [last.split("<", 1)[0]]
    if len(parts) >= 2:
        cls, last = parts[-2], parts[-1]
        base = cls.split("<", 1)[0]
        if "<" in last and last.lstrip("~").split("<", 1)[0] == base:
            name = name[:len(name) - len(last)] + ("~" if last.startswith("~") else "") + base
    return name + "(" + ",".join(ps) + ")" + const


def name_of(k):
    """The qualified name part of a key."""
    return k.split("(", 1)[0]


def method_of(k):
    return name_of(k).rsplit("::", 1)[-1]


def nparams(k):
    if "(" not in k:
        return -1
    inner = k[k.index("(") + 1:k.rindex(")")]
    return 0 if not inner else len(_split_top(inner))


def undname(names):
    """Microsoft demanglings, one per name (the name itself when
    llvm-undname cannot)."""
    names = list(names)
    if not names:
        return {}
    out = subprocess.run(["llvm-undname"], input="\n".join(names) + "\n", capture_output=True,
                         text=True).stdout.split("\n")
    res, i = {}, 0
    # llvm-undname answers each input with: the input, its demangling, a blank
    while i + 1 < len(out):
        if out[i] in names or out[i].startswith("?"):
            res[out[i]] = out[i + 1] if not out[i + 1].startswith("error") else out[i]
            i += 3
        else:
            i += 1
    for n in names:
        if not res.get(n):
            res[n] = n                  # not a Visual C++ name (a C one)
    return res


def cxxfilt(names):
    names = list(names)
    if not names:
        return {}
    out = subprocess.run(["c++filt"], input="\n".join(names) + "\n", capture_output=True,
                         text=True).stdout.split("\n")
    return dict(zip(names, out))


def nm_symbols(paths):
    """(defined, undefined): symbol name -> object path, over objects and
    archives."""
    defined, undefined = {}, {}
    for p in paths:
        out = subprocess.run(["nm", "-A", "--defined-only", p], capture_output=True, text=True).stdout
        for line in out.splitlines():
            parts = line.split()
            if len(parts) >= 3 and parts[-2] not in ("U", "w", "v"):
                defined.setdefault(parts[-1], parts[0].split(":")[-2] if ":" in parts[0] else p)
        out = subprocess.run(["nm", "-A", "--undefined-only", p], capture_output=True, text=True).stdout
        for line in out.splitlines():
            parts = line.split()
            if len(parts) >= 2:
                undefined.setdefault(parts[-1], parts[0].rstrip(":"))
    for s in list(undefined):
        if s in defined:
            del undefined[s]
    return defined, undefined
