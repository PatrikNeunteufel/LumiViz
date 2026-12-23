"""Split source files into code, comments and string literals.

Taken over from UART (tools/lang), adapted to the folders of LumiViz.

One lexer per language, all returning the same token list, so that the audit
(audit.py), the text catalogue (catalog.py) and the comparison with an earlier
commit (code_diff.py) see a file in exactly the same way.

Token kinds:
  comment  comment text, for Python also docstrings
  string   string literal with its quotes and prefix, as written
  ident    identifier or keyword
  other    numbers, operators, punctuation, character literals
  nl       end of a preprocessor line (C++) or logical line (Python, scripts):
           a line break that has a meaning there
"""
from __future__ import annotations

import io
import re
import subprocess
import tokenize
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]

# What the conversion covers. Documentation with its probes (EN3 c), foreign code and
# the archive of older generations are not part of it.
SOURCE_DIRS = ("projects", "tools", "asset")
ROOT_FILES = ("CMakeLists.txt",)
_NOT_COVERED = re.compile(r"(^|/)docs/|^asset/Milkdrop3/")

LANG_BY_SUFFIX = {
    ".cpp": "cpp", ".hpp": "cpp", ".h": "cpp", ".c": "cpp", ".inc": "cpp",
    ".py": "python", ".ps1": "powershell", ".cmake": "cmake",
    ".cmd": "batch", ".bat": "batch", ".tpp": "cpp", ".inl": "cpp",
}


@dataclass(frozen=True)
class Token:
    kind: str
    text: str
    line: int


def language_of(path: str) -> str | None:
    p = Path(path)
    if p.name == "CMakeLists.txt":
        return "cmake"
    if p.name.endswith(".rc.in"):
        return "cpp"
    return LANG_BY_SUFFIX.get(p.suffix.lower())


def tracked_files(ref: str | None = None) -> list[str]:
    """Source files below SOURCE_DIRS, from the working tree or from a commit."""
    if ref:
        cmd = ["git", "-C", str(REPO), "ls-tree", "-r", "--name-only", "-z", ref]
    else:
        # Tracked plus new files that are not ignored: a file added during the
        # conversion counts before it is committed.
        cmd = ["git", "-C", str(REPO), "ls-files", "-z", "--cached", "--others",
               "--exclude-standard"]
    out = subprocess.run(cmd, capture_output=True, check=True).stdout.decode("utf-8")
    result = []
    for name in sorted(set(n for n in out.split("\0") if n)):
        top = name.split("/", 1)[0]
        if _NOT_COVERED.search(name):
            continue
        if (top in SOURCE_DIRS and language_of(name)) or name in ROOT_FILES:
            if ref or (REPO / name).is_file():
                result.append(name)
    return result


@lru_cache(maxsize=2)
def _files_of_commit(ref: str) -> dict[str, bytes]:
    """All source files of a commit in one call; a call per file takes half a minute."""
    names = tracked_files(ref)
    out = subprocess.run(["git", "-C", str(REPO), "cat-file", "--batch"], check=True,
                         input="".join(f"{ref}:{n}\n" for n in names).encode("utf-8"),
                         capture_output=True).stdout
    files, at = {}, 0
    for name in names:
        end = out.index(b"\n", at)
        size = int(out[at:end].split()[2])
        files[name] = out[end + 1:end + 1 + size]
        at = end + 1 + size + 1
    return files


def raw_bytes(name: str, ref: str | None = None) -> bytes:
    return _files_of_commit(ref)[name] if ref else (REPO / name).read_bytes()


def read_source(name: str, ref: str | None = None) -> str:
    text = raw_bytes(name, ref).decode("utf-8-sig", errors="replace")
    return text.replace("\r\n", "\n").replace("\r", "\n")


# --- C++ ---------------------------------------------------------

_CPP = re.compile(r"""
    (?P<lcom>//(?:\\\n|[^\n])*)
  | (?P<bcom>/\*.*?\*/)
  | (?P<raw>(?:u8|[uUL])?R"(?P<delim>[^()\\\s]{0,16})\(.*?\)(?P=delim)")
  | (?P<str>(?:u8|[uUL])?"(?:\\.|[^"\\\n])*")
  | (?P<num>\.?[0-9](?:[eEpP][+-]|'?[0-9A-Za-z_]|\.)*)
  | (?P<chr>(?:u8|[uUL])?'(?:\\.|[^'\\\n])+')
  | (?P<id>[^\W\d]\w*)
  | (?P<cont>\\\n)
  | (?P<nl>\n)
  | (?P<ws>[ \t\f\v]+)
  | (?P<op>.)
""", re.X | re.S)



def _lex_c_like(text: str, rx: re.Pattern, preprocessor: bool) -> list[Token]:
    out: list[Token] = []
    line = 1
    in_directive = False
    line_empty = True        # nothing but blanks and comments so far on this line
    for m in rx.finditer(text):
        s = m.group()
        kind = next(k for k in rx.groupindex if k != "delim" and m.group(k) is not None)
        if kind in ("lcom", "bcom"):
            out.append(Token("comment", s, line))
        elif kind in ("raw", "str"):
            out.append(Token("string", s, line))
            line_empty = False
        elif kind == "id":
            out.append(Token("ident", s, line))
            line_empty = False
        elif kind == "nl":
            if in_directive:
                out.append(Token("nl", "\n", line))
            in_directive, line_empty = False, True
        elif kind in ("ws", "cont"):
            pass
        else:
            if preprocessor and s == "#" and line_empty:
                in_directive = True
            out.append(Token("other", s, line))
            line_empty = False
        line += s.count("\n")
    return out


# --- Python ---------------------------------------------------------------------

def _lex_python(text: str) -> list[Token]:
    out: list[Token] = []
    skip = {tokenize.NL, tokenize.ENCODING, tokenize.ENDMARKER}
    fstring = {getattr(tokenize, n) for n in
               ("FSTRING_START", "FSTRING_MIDDLE", "FSTRING_END") if hasattr(tokenize, n)}
    statement_start = True
    pending = None           # a string that opens a statement: docstring if it stays alone
    for t in tokenize.generate_tokens(io.StringIO(text).readline):
        if t.type in skip:
            continue
        if t.type == tokenize.COMMENT:
            out.append(Token("comment", t.string, t.start[0]))
            continue
        if pending is not None:
            if t.type == tokenize.STRING:            # implicit concatenation
                pending.append(Token("string", t.string, t.start[0]))
                continue
            kind = "comment" if t.type == tokenize.NEWLINE else "string"
            out += [Token(kind, p.text, p.line) for p in pending]
            pending = None
        if t.type == tokenize.STRING:
            if statement_start:
                pending = [Token("string", t.string, t.start[0])]
            else:
                out.append(Token("string", t.string, t.start[0]))
        elif t.type in fstring:
            out.append(Token("string", t.string, t.start[0]))
        elif t.type == tokenize.NAME:
            out.append(Token("ident", t.string, t.start[0]))
        elif t.type == tokenize.NEWLINE:
            out.append(Token("nl", "\n", t.start[0]))
        elif t.type == tokenize.INDENT:
            out.append(Token("other", "<indent>", t.start[0]))
        elif t.type == tokenize.DEDENT:
            out.append(Token("other", "<dedent>", t.start[0]))
        else:
            out.append(Token("other", t.string, t.start[0]))
        statement_start = t.type in (tokenize.NEWLINE, tokenize.INDENT, tokenize.DEDENT)
    return out


# --- PowerShell -----------------------------------------------------------------

def _ps_string_end(s: str, i: int) -> int:
    """Index behind the double-quoted string that starts at s[i]."""
    i += 1
    while i < len(s):
        c = s[i]
        if c == "`":
            i += 2
        elif c == '"':
            if s[i + 1:i + 2] == '"':
                i += 2
            else:
                return i + 1
        elif c == "$" and s[i + 1:i + 2] == "(":
            depth, i = 1, i + 2
            while i < len(s) and depth:
                if s[i] == '"':
                    i = _ps_string_end(s, i)
                    continue
                if s[i] == "'":
                    i = s.index("'", i + 1) + 1
                    continue
                depth += {"(": 1, ")": -1}.get(s[i], 0)
                i += 1
        else:
            i += 1
    return i


def _lex_powershell(s: str) -> list[Token]:
    out: list[Token] = []
    i, line = 0, 1
    word = re.compile(r"[^\W\d]\w*")
    while i < len(s):
        c, start = s[i], i
        if s.startswith("<#", i):
            end = s.find("#>", i)
            i = len(s) if end < 0 else end + 2
            kind = "comment"
        elif c == "#" and (i == 0 or s[i - 1] in " \t\n;(){}|,"):
            end = s.find("\n", i)
            i = len(s) if end < 0 else end
            kind = "comment"
        elif s.startswith("@'\n", i) or s.startswith('@"\n', i):
            end = s.find("\n" + s[i + 1] + "@", i)
            i = len(s) if end < 0 else end + 3
            kind = "string"
        elif c == "'":
            i += 1
            while i < len(s):
                if s[i] == "'":
                    if s[i + 1:i + 2] != "'":
                        break
                    i += 1
                i += 1
            i += 1
            kind = "string"
        elif c == '"':
            i, kind = _ps_string_end(s, i), "string"
        elif c == "\n":
            i, kind = i + 1, "nl"
        elif c in " \t":
            i += 1
            continue
        elif m := word.match(s, i):
            i, kind = m.end(), "ident"
        else:
            i += 2 if c == "`" else 1
            kind = "other"
        text = s[start:i]
        out.append(Token(kind, text, line))
        line += text.count("\n")
    return _drop_blank_lines(out)


def _drop_blank_lines(tokens: list[Token]) -> list[Token]:
    """Lines without code (blank or comment only) must not leave a line break behind."""
    out: list[Token] = []
    code_on_line = False
    for t in tokens:
        if t.kind == "nl":
            if not code_on_line:
                continue
            code_on_line = False
        elif t.kind != "comment":
            code_on_line = True
        out.append(t)
    return out


# --- CMake, batch, JSON ---------------------------------------------------------

_CMAKE = re.compile(r"""
    (?P<comment>\#\[(?P<eq>=*)\[.*?\](?P=eq)\]|\#[^\n]*)
  | (?P<string>"(?:\\.|[^"\\])*"|\[(?P<eq2>=*)\[.*?\](?P=eq2)\])
  | (?P<ident>[^\W\d]\w*)
  | (?P<ws>\s+)
  | (?P<other>.)
""", re.X | re.S)

_JSON = re.compile(r'(?P<string>"(?:\\.|[^"\\])*")|(?P<ws>\s+)|(?P<other>.)', re.S)


def _lex_simple(text: str, rx: re.Pattern) -> list[Token]:
    out, line = [], 1
    for m in rx.finditer(text):
        kind = next(k for k in ("comment", "string", "ident", "ws", "other")
                    if k in rx.groupindex and m.group(k) is not None)
        if kind != "ws":
            out.append(Token(kind, m.group(), line))
        line += m.group().count("\n")
    return out


def _lex_batch(text: str) -> list[Token]:
    out = []
    for no, raw in enumerate(text.split("\n"), 1):
        s = raw.strip()
        if not s:
            continue
        if re.match(r"@?(rem\b|::)", s, re.I):
            out.append(Token("comment", s, no))
            continue
        # A batch file has no string syntax of its own: the whole echo line is text.
        m = re.match(r"@?echo[ .](.*)", s, re.I)
        is_text = m and m.group(1).strip().lower() != "off"
        out.append(Token("string" if is_text else "other", s, no))
        out.append(Token("nl", "\n", no))
    return out


@lru_cache(maxsize=8)        # the comparisons look at the same file several times
def lex(name: str, text: str) -> tuple[Token, ...]:
    return tuple(_lex(name, text))


def _lex(name: str, text: str) -> list[Token]:
    lang = language_of(name)
    if lang == "cpp":
        return _lex_c_like(text, _CPP, True)
    if lang == "python":
        return _lex_python(text)
    if lang == "powershell":
        return _lex_powershell(text)
    if lang == "cmake":
        return _lex_simple(text, _CMAKE)
    if lang == "batch":
        return _lex_batch(text)
    if name.endswith(".json"):
        return _lex_simple(text, _JSON)
    raise ValueError(f"no lexer for {name}")


# --- string literals ------------------------------------------------------------

_ESCAPES = {"n": "\n", "t": "\t", "r": "\r", "0": "\0", "a": "\a", "b": "\b",
            "f": "\f", "v": "\v"}


# Bytes written as "\\xc3" are kept apart from real characters until they are decoded:
# "ß«" in the source is no byte sequence, although U+00DF U+00AB would pass for one.
_BYTE = 0xE000


def _utf8_bytes(m: re.Match) -> str:
    """An umlaut written as its bytes ("\\xc3\\xa4"); a lone byte is its Latin-1 character."""
    raw = bytes(ord(c) - _BYTE for c in m.group())
    try:
        return raw.decode("utf-8")
    except UnicodeDecodeError:
        return raw.decode("latin-1")


def literal_value(token: str, lang: str | None) -> str:
    """The text a literal stands for. Unknown escapes stay as they are."""
    if lang in ("cpp", "js", "cmake"):
        m = re.match(r'(?:u8|[uUL])?R"([^(]*)\((.*)\)\1"$', token, re.S)
        if m:
            return m.group(2)
        quote = token[-1]
        body = token[token.index(quote) + 1:-1] if quote in "\"'`" else token

        def unescape(e: re.Match) -> str:
            s = e.group(1)
            if s[0] in "xuU" and len(s) > 1:
                code = int(s[1:], 16)
                return chr(_BYTE + code) if s[0] == "x" and 0x80 <= code <= 0xFF else chr(code)
            if s[0] in "01234567" and len(s) > 1:
                return chr(int(s, 8))
            return _ESCAPES.get(s, s)
        text = re.sub(r"\\(x[0-9A-Fa-f]+|u[0-9A-Fa-f]{4}|U[0-9A-Fa-f]{8}|[0-7]{2,3}|.)",
                      unescape, body, flags=re.S)
        return re.sub(f"[{chr(_BYTE + 0x80)}-{chr(_BYTE + 0xFF)}]+", _utf8_bytes, text)
    if lang == "python":
        m = re.match(r"(?i)([rbuft]*)('''|\"\"\"|'|\")(.*)\2$", token, re.S)
        if not m:
            return token
        body = m.group(3)
        if "r" in m.group(1).lower():
            return body
        return re.sub(r"\\(.)", lambda e: _ESCAPES.get(e.group(1), e.group(1)), body, flags=re.S)
    if lang == "powershell":
        if token.startswith("@"):
            return token[3:-3]
        if token.startswith("'"):
            return token[1:-1].replace("''", "'")
        return token[1:-1].replace("`n", "\n").replace('""', '"').replace('`"', '"')
    return token.strip('"')
