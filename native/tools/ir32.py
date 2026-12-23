"""ir32.py -- the game's code for a 64-bit processor, with 32-bit pointers.

The reconstruction's classes, views and link lists hold for one layout only,
that of 32-bit Visual C++. So on 64-bit machines the game is still compiled by
clang for i686-pc-windows-msvc-elf, as far as LLVM's intermediate form; this
rewrites that text for a 64-bit target whose pointers are 32 bits (x32, or
AArch64's ILP32), which LLVM then turns into machine code. Everything the game
points to has to be below 4 GB; native/host/ sees to that.

What changes, besides the target:

- Calling conventions become the one the target has. On x86 an argument is so
  many bytes of the stack, whatever its type, and code that declares one as
  another (the reconstruction's views do) still works. To keep that, every
  float and double argument is passed as an integer of its size, and a struct
  returned through a pointer is an ordinary first argument, with the pointer
  returned as well, as x86 does it.
- A struct passed by value is its 4-byte words, one argument each (up to
  WORDS of them), again as the x86 stack has it.
- '...' becomes a pointer to the arguments laid out as on the x86 stack,
  which is what va_list was compiled to walk.
- A float to an integer goes through 64 bits, as Visual C++'s _ftol did, so
  one out of range wraps instead of sticking at the end.
- The deleting destructors of abstract classes, which clang leaves as a trap,
  are left undefined: mklink.py writes them.
- Names lose '?' and '@', which ELF linkers and scripts choke on (mklink.py).

The host's functions follow the same rules (native/host/bridge.h).
"""
import re
import subprocess

TARGETS = {
    "x86_64": ("x86_64-unknown-linux-gnux32",
               "e-m:e-p:32:32-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"),
    "aarch64": ("aarch64-unknown-linux-gnu_ilp32", "e-m:e-p:32:32-i8:8:32-i16:16:32-i64:64-i128:128-n32:64-S128"),
}
# The C library's mathematics keep their own types: LLVM knows these names.
MATHS = set("""acos asin atan atan2 ceil cos cosh exp exp2 fabs floor fmod log log10 modf pow sin sinh sqrt tan tanh
acosf asinf atanf atan2f ceilf cosf expf fabsf floorf fmodf logf log10f powf sinf sqrtf tanf""".split())

NAME = re.compile(r'([@$])"(?:\\01)?([^"]*)"')
CALLEE = re.compile(r'(?:@"[^"]*"|@[-\w.$]+|%"[^"]*"|%[-\w.$]+)(?=\()')
CC = re.compile(r"\bx86_(?:thiscall|stdcall|fastcall|vectorcall)cc ")
FPTOI = re.compile(r"^(\s*)(%\S+) = fpto([su])i (float|double) (\S+) to (i1|i8|i16|i32)\b(.*)$")
SRET = re.compile(r"\bsret\((?:[^()]|\([^()]*\))*\) ?")
INALLOCA = re.compile(r"\binalloca\((?:[^()]|\([^()]*\))*\) ?")
BYVAL = re.compile(r"\bbyval\(")
TYPEDEF = re.compile(r'^(%(?:"[^"]*"|[-\w.$]+)) = type (.*)$')
WORDS = 16
SIZES = {"i32": 4, "ptr": 4, "double": 8, "i64": 8, "float": 4}


def esc(n):
    # as mklink.py's ("$d..." and "$x..." are marks of the linker's own on ARM)
    m = "v" if n[:2] in ("?d", "?x") else ""
    return m + n.replace("?", "$").replace("@", ".")


def closing(s, i):
    """The index of the bracket that closes the one at i (strings skipped)."""
    depth = 0
    while True:
        c = s[i]
        if c == '"':
            i = s.index('"', i + 1)
        elif c in "([{<":
            depth += 1
        elif c in ")]}>":
            depth -= 1
            if not depth:
                return i
        i += 1


def split(s):
    out, depth, start, i = [], 0, 0, 0
    while i < len(s):
        c = s[i]
        if c == '"':
            i = s.index('"', i + 1)
        elif c in "([{<":
            depth += 1
        elif c in ")]}>":
            depth -= 1
        elif c == "," and not depth:
            out.append(s[start:i].strip())
            start = i + 1
        i += 1
    last = s[start:].strip()
    return out + [last] if last else out


def typ(arg):
    """(type, the rest) of an argument"""
    if arg[0] in "<[{":
        i = closing(arg, 0) + 1
        return arg[:i], arg[i:].strip()
    a = arg.split(" ", 1)
    return a[0], a[1] if len(a) > 1 else ""


def clean(arg):
    arg = SRET.sub("", INALLOCA.sub("", arg))
    return re.sub(r"\b(inreg|dead_on_unwind|writable|noalias|returned) ", "", arg)


def find_callee(line, start):
    """Where the called or defined name is: outside any bracket, a '(' after it"""
    depth, i = 0, start
    while i < len(line):
        c = line[i]
        if depth == 0 and c in "@%":
            m = CALLEE.match(line, i)
            if m:
                return m
        if c == '"':
            i = line.index('"', i + 1)
        elif c in "([{<":
            depth += 1
        elif c in ")]}>":
            depth -= 1
        i += 1
    return None


class Rewriter:
    def __init__(self, arch, where):
        self.types = {}
        self.triple, self.layout = TARGETS[arch]
        self.where = where
        self.n = 0
        self.entry = []             # lines for the top of the function

    def fail(self, why, line):
        raise SystemExit(f"ir32: {self.where}: {why}: {line.strip()[:300]}")

    def size(self, t):
        """(size, alignment) of a type, as 32-bit Windows lays it out"""
        t = t.strip()
        if t in self.types:
            if isinstance(self.types[t], str):
                self.types[t] = self.size(self.types[t])
            return self.types[t]
        if t in ("ptr", "float"):
            return 4, 4
        if t == "double":
            return 8, 8
        if re.fullmatch(r"i\d+", t):
            n = max(1, (int(t[1:]) + 7) // 8)
            n = 1 << (n - 1).bit_length()
            return n, min(n, 8)
        if t[0] == "[":
            n, e = t[1:-1].split(" x ", 1)
            s, a = self.size(e)
            return int(n) * s, a
        packed = t[0] == "<"
        at, align = 0, 1
        for f in split(t.strip("<>").strip()[1:-1]):
            s, a = self.size(f)
            a = 1 if packed else a
            at = (at + a - 1) // a * a + s
            align = max(align, a)
        return (at + align - 1) // align * align, align

    def words(self, arg):
        """How many words a byval argument is, or 0 to leave it one"""
        m = BYVAL.search(arg)
        if not m:
            return 0
        n = (self.size(arg[m.end():closing(arg, m.end() - 1)])[0] + 3) // 4
        return n if n <= WORDS else 0

    def call(self, line):
        c = re.match(r"^(\s*(?:%\S+ = )?)((?:tail |musttail |notail )?call )", line)
        m = find_callee(line, c.end())
        if not m or " asm " in line[:m.start()]:
            return [line]
        name = m.group()
        if name.startswith("@llvm."):
            return self.intrinsic(line, name, m)
        if name[1:] in MATHS:
            return [CC.sub("", line)]
        o = m.end()
        e = closing(line, o)
        args = split(line[o + 1:e])
        head = line[c.end():m.start()]
        pre, post = [], line[e + 1:]
        fixed = None
        f = re.search(r"\(([^()]*(?:\([^()]*\)[^()]*)*)\) $", head)
        if f and f.group(1).endswith("..."):
            fixed = len(split(f.group(1))) - 1
            head = head[:f.start()]
        elif f:
            head = head[:f.start()]         # a whole function type: its result is enough
        sret = any(SRET.search(a) for a in args)
        if sret:
            head = re.sub(r"\bvoid\b", "ptr", head)
        out = []
        for i, a in enumerate(args[:fixed]):
            t, r = typ(clean(a))
            w = self.words(a)
            if w:
                v = r.split(" ")[-1]
                self.n += 1
                for k in range(w):
                    pre.append(f"  %ir32.{self.n}.a{k} = getelementptr i8, ptr {v}, i32 {k * 4}")
                    pre.append(f"  %ir32.{self.n}.w{k} = load i32, ptr %ir32.{self.n}.a{k}, align 1")
                    out.append(f"i32 %ir32.{self.n}.w{k}")
            elif t in ("float", "double"):
                v = r.split(" ")[-1]
                self.n += 1
                it = "i32" if t == "float" else "i64"
                pre.append(f"  %ir32.{self.n} = bitcast {t} {v} to {it}")
                out.append(f"{it} %ir32.{self.n}")
            else:
                out.append(f"{t} {r}")
        if fixed is not None:
            rest, at = args[fixed:], 0
            if not rest:
                out.append("ptr null")
            else:
                self.n += 1
                va = f"%ir32.va{self.n}"
                for a in rest:
                    t, r = typ(a)
                    if t not in SIZES or "byval" in r:
                        self.fail("an argument to '...' of type " + t, line)
                    v = re.sub(r"^(?:(?:noundef|nonnull|signext|zeroext|align \d+|dereferenceable\w*\(\d+\)) )*", "", r)
                    pre.append(f"  {va}.{at} = getelementptr i8, ptr {va}, i32 {at}")
                    pre.append(f"  store {t} {v}, ptr {va}.{at}, align 4")
                    at += SIZES[t]
                self.entry.append(f"  {va} = alloca [{at} x i8], align 8")
                out.append("ptr " + va)
        kind = c.group(2).replace("musttail ", "").replace("tail ", "") if pre else c.group(2).replace("musttail", "tail")
        return pre + [c.group(1) + kind + CC.sub("", clean(head)) + name + "(" + ", ".join(out) + ")" + post]

    def intrinsic(self, line, name, m):
        if name.startswith("@llvm.va_"):
            args = [a.split(" ")[-1] for a in split(line[m.end() + 1:closing(line, m.end())])]
            if "va_start" in name:
                return [f"  store ptr %ir32.va, ptr {args[0]}, align 4"]
            if "va_end" in name:
                return []
            self.n += 1
            return [f"  %ir32.{self.n} = load ptr, ptr {args[1]}, align 4",
                    f"  store ptr %ir32.{self.n}, ptr {args[0]}, align 4"]
        return [line]

    def function(self, line):
        """A define or declare line. Returns it, and what its body starts with."""
        m = find_callee(line, 0)
        name = m.group()
        if name.startswith("@llvm."):
            return ("" if name.startswith("@llvm.va_") else line), [], None
        if name[1:] in MATHS and line.startswith("declare"):
            return CC.sub("", line), [], None
        o = m.end()
        e = closing(line, o)
        args = split(line[o + 1:e])
        head, tops, out, ret = CC.sub("", line[:m.start()]), [], [], None
        for a in args:
            if a == "...":
                out.append("ptr" + (" %ir32.va" if line.startswith("define") else ""))
                continue
            if SRET.search(a):
                head = re.sub(r"\bvoid $", "ptr ", head)
                ret = a.split(" ")[-1] if line.startswith("define") else None
            t, r = typ(clean(a))
            w = self.words(a)
            if w and line.startswith("define"):
                v = r.split(" ")[-1]
                tops.append(f"  {v} = alloca [{w} x i32], align 16")
                q = v[:-1] if v.endswith('"') else v
                z = '"' if v.endswith('"') else ""
                for k in range(w):
                    tops.append(f"  {q}.a{k}{z} = getelementptr i8, ptr {v}, i32 {k * 4}")
                    tops.append(f"  store i32 {q}.w{k}{z}, ptr {q}.a{k}{z}, align 4")
                    out.append(f"i32 {q}.w{k}{z}")
            elif w:
                out += ["i32"] * w
            elif t in ("float", "double"):
                it = "i32" if t == "float" else "i64"
                v = r.split(" ")[-1] if r else ""
                if v.startswith("%"):
                    q = v[:-1] + '.i"' if v.endswith('"') else v + ".i"
                    tops.append(f"  {v} = bitcast {it} {q} to {t}")
                    out.append(f"{it} {q}")
                else:
                    out.append(it)
            else:
                out.append((t + " " + r).strip())
        return clean(head) + name + "(" + ", ".join(out) + ")" + line[e + 1:], tops, ret

    def run(self, text):
        out, body, ret = [], None, None
        for line in text.split("\n"):
            if body is None:
                if line.startswith("target triple"):
                    line = f'target triple = "{self.triple}"'
                elif line.startswith("%") and TYPEDEF.match(line):
                    m = TYPEDEF.match(line)
                    self.types[m.group(1)] = m.group(2)
                elif line.startswith("target datalayout"):
                    line = f'target datalayout = "{self.layout}"'
                elif line.startswith("declare "):
                    line = self.function(line)[0]
                elif line.startswith("define "):
                    first, self.entry, ret = line, *self.function(line)[1:]
                    line = self.function(line)[0]
                    body = []
                    out.append(line)
                    continue
                elif line.startswith("attributes "):
                    line = re.sub(r' "(?:target-cpu|target-features|tune-cpu|stackrealign|frame-pointer|'
                                  r'min-legal-vector-width)"(?:="[^"]*")?', "", line)
                    line = re.sub(r"alignstack=\d+ ?", "", line).replace("{ ", '{ "frame-pointer"="all" ', 1)
                elif '"override-stack-alignment"' in line:
                    line = line.replace("override-stack-alignment", "nolf-was-stack-alignment")
                out.append(line)
                continue
            if line == "}":
                code = [re.split(r" #|, !", b)[0].strip() for b in body if b.strip()]
                calls = [b for b in code if re.search(r"\bcall\b", b)]
                if re.search(r'@"(?:\\01)?\?\?_G', first) and calls == ["call void @llvm.trap()"] and code[-1] == "unreachable":
                    d = out.pop()
                    d = re.sub(r"^define (?:(?:weak_odr|linkonce_odr|internal|dso_local|hidden) )*", "declare ", d)
                    d = re.sub(r"(,? (?:comdat|align \d+|!dbg !\d+))+ \{$| \{$", "", d)
                    out.append(re.sub(r"%[-\w.$]+(?=[,)])", "", d))
                    body = None
                    continue
                # allocas and the arguments' own types go under the first label
                i = 1 if body and re.match(r'^(?:[-\w.$]+|"[^"]*"):', body[0]) else 0
                out += body[:i] + self.entry + body[i:] + [line]
                body = None
                continue
            if " call " in line or line.startswith("call "):
                if re.match(r"^\s*(?:%\S+ = )?(?:tail |musttail |notail )?call ", line):
                    body += self.call(line)
                    continue
            f = FPTOI.match(line)
            if f:
                sp, dst, _, t, v, it, rest = f.groups()
                self.n += 1
                body += [f"{sp}%ir32.{self.n} = fptosi {t} {v} to i64", f"{sp}{dst} = trunc i64 %ir32.{self.n} to {it}{rest}"]
                continue
            if ret and re.match(r"^\s*ret void", line):
                line = line.replace("ret void", "ret ptr " + ret)
            elif " alloca inalloca " in line:
                line = line.replace(" alloca inalloca ", " alloca ")
            elif re.search(r"\binvoke\b", line):
                self.fail("an invoke", line)
            body.append(line)
        return NAME.sub(lambda m: m.group(1) + '"' + esc(m.group(2)) + '"', "\n".join(out))


def rewrite(text, arch, where, opt="opt"):
    named = subprocess.run([opt, "-passes=instnamer", "-S", "-o", "-", "-"], input=text, capture_output=True, text=True)
    if named.returncode:
        raise SystemExit(f"ir32: {where}: {named.stderr[:2000]}")
    return Rewriter(arch, where).run(named.stdout)
