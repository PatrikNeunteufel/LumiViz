"""Reader for LilyPond scores of Mutopia with several voices per staff (stage 37-10, S326): one staff per file -> bars for
`whole_piece.py`. `lily_bars.py` (KV 525) reads single string parts; this one also reads a piano: `<< … \\\\ … >>`, voices
side by side, repeats with endings, short and long grace notes, trills with their ending notes.

`read(text, ...)` returns a `Staff`: `bars` = {bar: {"v1": [...], "v2": [...], "dyn": [...]}}, `repeats` = [(first, last bar)],
`endings` = bars of the endings, `ornaments` = what was written out (for the check against the print). An entry is
(start, duration, [tone names], signs) in sixteenths. Unknown things abort instead of being skipped. Written out on the way:

- ties become one long note, also across the bar line; the same tone twice at one place (hidden heads) becomes one;
- grace notes lie on the beat and take at most half of the note after them together; they are slurred to it;
- a trill becomes thirty-seconds that start on the upper neighbour; ending notes (`\\\\afterGrace`) take their written value
  from its end;
- a turn stands at the end of its note: upper neighbour, main note, lower neighbour, main note in thirty-seconds, in
  sixty-fourths when the note (after a tie) is shorter than an eighth;
- a short trill (`\\\\prall`): main note, upper neighbour in thirty-seconds, then the main note;
- the neighbours follow the key and the accidentals of the bar; `ornaments` names those the print alters;
- signs: "L" = slurred to the note before it in the same voice, "." = staccato (also under a slur: then not slurred).
"""

import re
import sys
from fractions import Fraction

from lily_bars import _ALTER, _LETTERS, _NOTE, _midi, _name, _number

_VALUE = r"(?:##?[tf]|#'\S+|#-?[\d.]+|\"[^\"]*\")"
_TOKEN = re.compile(
    r"\\(?:once\s+)?\\?override\s+\S+\s+#'\S+\s*=\s*" + _VALUE + r"|\\revert\s+\S+(?:\s+#'\S+)?|\\set\s+\S+\s*=\s*" + _VALUE +
    r"|\\tweak\s+#'\S+\s+" + _VALUE + r"|\\key\s+[a-g](?:is|es|s)?\s+\\major|\\time\s+\d+/\d+|\\clef\s+\w+|\\version\s+\"[^\"]*\""
    r"|\\bar\s+\"[^\"]*\"|\\repeat\s+volta\s+\d+|\\relative\s+[a-g](?:is|es|s)?[',]*|\\times\s+\d+/\d+"
    r"|\\new\s+Voice|\\context\s+Voice\s*=\s*\"\w+\"|\\skip|\\\\|\\[<>!]|<<|>>|\\[a-zA-Z]+|\w+Mov\s*=|[-_^]\s*\.|[-_^](?=\s*\\)|[_^](?=\()"
    r"|\*\d+(?:/\d+)?|[a-g](?:isis|eses|is|es|s)?[!?]?[',]*[!?]?(?![a-z])|[rRs](?![a-z])|\d+\.*|[<>{}|~()\[\]]|\S")
_KEYS = {"c": "", "f": "b", "bes": "be", "es": "bea", "as": "bead"}  # major key -> letters lowered
_DYNAMICS = {"\\pp": "pp", "\\p": "p", "\\mp": "mp", "\\mf": "mf", "\\f": "f", "\\ff": "ff", "\\sf": "sfz", "\\fp": "sfp", "\\<": "<",
             "\\>": ">", "\\!": "!"}
_SILENT = {"[", "]", "^", "_", "-", "\\voiceOne", "\\voiceTwo", "\\voiceThree", "\\oneVoice", "\\stemUp", "\\stemDown", "\\stemNeutral",
           "\\slurUp", "\\slurDown", "\\slurNeutral", "\\tieUp", "\\tieDown", "\\tieNeutral", "\\noTupletBracket", "\\noTupletNum",
           "\\tupletNum", "\\tupletBracket", "\\smallNatural", "\\fermata", "\\stopTrillSpan"}


class _Event:
    def __init__(self, start, duration, tones, layer, slurred):
        self.start, self.duration, self.tones, self.layer, self.slurred = start, duration, tones, layer, slurred
        self.staccato = self.trill = self.prall = self.tied = False
        self.turn = None  # place of a turn within the note, from the start of the staff
        self.ending = []  # (tones, value)


class Staff:
    def __init__(self):
        self.bars, self.repeats, self.endings, self.ornaments = {}, [], [], []


def _strip_markup(text):
    """Takes `\\markup{…}` out: words of the dynamics become signs, turns become `\\turn`."""
    out, at = "", 0
    while (m := re.search(r"[-_^]?\s*\\markup\s*\{", text[at:])):
        out += text[at:at + m.start()]
        k, depth = at + m.end(), 1
        while depth:
            depth += {"{": 1, "}": -1}.get(text[k], 0)
            k += 1
        body = text[at + m.end():k - 1]
        words = re.search(r'\\dynamic "(\w+)"', body)
        if words:
            out += f" \\{words.group(1)} "
        if "scripts.turn" in body:
            out += " \\turn "
        if "cresc." in body:
            out += " \\cresc "
        at = k
    return out + text[at:]


class _Reader:
    def __init__(self, text):
        text = _strip_markup(re.sub(r"%[^\n]*", "", text))
        self.tokens, self.at = _TOKEN.findall(text), 0
        self.events, self.dynamics, self.checks, self.keys = [], [], [], [(Fraction(0), "")]
        self.repeats, self.endings, self.turns = [], [], []
        self.now, self.scale, self.unit = Fraction(0), Fraction(1), Fraction(4)
        self.reference, self.last = 0, Fraction(0)
        self.graces, self.slur = [], {}

    def take(self, pattern):
        if self.at < len(self.tokens) and re.fullmatch(pattern, self.tokens[self.at]):
            self.at += 1
            return self.tokens[self.at - 1]
        return None

    def fail(self, t):
        raise ValueError(f"LilyPond: {t!r} near {' '.join(self.tokens[max(0, self.at - 8):self.at + 4])}")

    def tone(self, token, against):
        letter, alter, marks = _NOTE.match(token).groups()
        place = _LETTERS.index(letter) + 7 * round((against - _LETTERS.index(letter)) / 7)
        return place + 7 * (marks.count("'") - marks.count(",")), _ALTER[alter]

    def length(self):
        token = self.take(r"\d+\.*")
        if token:
            number = token.rstrip(".")
            self.unit = Fraction(16, int(number)) * (2 - Fraction(1, 2 ** (len(token) - len(number))))
        times = self.take(r"\*\d+(?:/\d+)?")
        return self.unit * self.scale * (Fraction(times[1:]) if times else 1)

    def pitched(self, t):
        """A note or chord whose first token is `t`: its tones."""
        if t != "<":
            tone = self.tone(t, self.reference)
            self.reference = tone[0]
            return [tone]
        tones, against = [], self.reference
        while (x := self.tokens[self.at]) != ">":
            self.at += 1
            if not x.startswith("\\tweak"):
                tones.append(self.tone(x, against))
                against = tones[-1][0]
        self.at += 1
        self.reference = tones[0][0]
        return tones

    def small_notes(self):
        """The notes after a grace command: one note or a group in braces -> [(tones, value)]."""
        out, group, unit = [], self.take(r"\{"), self.unit
        while True:
            t = self.tokens[self.at]
            self.at += 1
            if t == "}":
                break
            if t == "<" or _NOTE.match(t):
                tones = self.pitched(t)
                out.append((tones, self.length()))
                if not group:
                    break
            elif t not in _SILENT and t not in "()":
                self.fail(t)
        self.unit = unit
        return out

    def add(self, tones, layer):
        duration = self.length()
        self.last, start, slurred = self.now, self.now, self.slur.get(layer, False)
        self.now += duration
        if self.graces:
            each = min(min(w for _, w in self.graces), duration / 2 / len(self.graces))
            for g, _ in self.graces:
                self.events.append(_Event(start, each, g, layer, slurred))
                start, duration, slurred = start + each, duration - each, True
            self.graces = []
        self.events.append(_Event(start, duration, tones, layer, slurred))

    def block(self, layer):
        """Reads up to the closing brace of the block whose opening brace has been taken."""
        while self.at < len(self.tokens):
            t = self.tokens[self.at]
            self.at += 1
            if t == "}":
                return
            self.one(t, layer)

    def simultaneous(self, layer):
        """`<< … >>`: every branch begins at the same place; `\\\\` or a new voice opens the next layer."""
        start, end, branch, after = self.now, self.now, layer, False
        while True:
            t = self.tokens[self.at]
            self.at += 1
            if t == ">>":
                break
            if t == "\\\\":
                after = True
                continue
            if t in _SILENT or t.startswith(("\\new", "\\context", "\\set", "\\once")):
                continue
            if after or self.now != start:
                branch, after = branch + 1, False
            end, self.now = max(end, self.now), start
            if t == "{":
                self.block(branch)
            else:
                self.one(t, branch)
                while self.tokens[self.at] in ("(", ")", "~", "-."):  # signs of a single note
                    self.at += 1
                    self.one(self.tokens[self.at - 1], branch)
            end = max(end, self.now)
        self.now = end

    def one(self, t, layer):
        if t == "<" or _NOTE.match(t):
            self.add(self.pitched(t), layer)
        elif t in ("r", "R", "s", "\\skip"):
            self.last = self.now
            self.now += self.length()
        elif t == "{":
            self.block(layer)
        elif t == "<<":
            self.simultaneous(layer)
        elif t == "|":
            self.checks.append(self.now)
        elif t.startswith("\\relative"):
            letter, _, marks = _NOTE.match(t.split()[1]).groups()
            self.reference = _LETTERS.index(letter) + 21 + 7 * (marks.count("'") - marks.count(","))
        elif t.startswith("\\times"):
            before = self.scale
            self.scale *= Fraction(t.split()[1])
            self.take(r"\{") or self.fail(t)
            self.block(layer)
            self.scale = before
        elif t.startswith("\\repeat"):
            self.take(r"\{") or self.fail(t)
            start = self.now
            self.block(layer)
            self.repeats.append([start, self.now])
        elif t == "\\alternative":
            self.take(r"\{") or self.fail(t)
            while self.take(r"\{"):
                start = self.now
                self.block(layer)
                self.endings.append((start, self.now))
            self.take(r"\}") or self.fail(t)
        elif t in ("\\grace", "\\appoggiatura", "\\acciaccatura"):
            self.graces += self.small_notes()
        elif t == "\\afterGrace":
            first = self.tokens[self.at]
            self.at += 1
            self.add(self.pitched(first), layer)
            main = self.events[-1]
            while self.tokens[self.at] != "{":
                self.at += 1
                self.one(self.tokens[self.at - 1], layer)
            main.ending = self.small_notes()
        elif t == "~":
            self.events[-1].tied = True
        elif t == "(":
            self.slur[layer] = True
        elif t == ")":
            self.slur[layer] = False
        elif re.fullmatch(r"[-_^]\s*\.", t):
            self.events[-1].staccato = True
        elif t in ("\\trill", "\\startTrillSpan"):
            self.events[-1].trill = True
        elif t == "\\prall":
            self.events[-1].prall = True
        elif t == "\\turn":
            self.turns.append((self.last, layer))
        elif t in _DYNAMICS:
            self.dynamics.append((self.last, _DYNAMICS[t]))
        elif t == "\\cresc":
            self.dynamics.append((self.last, "cresc."))
        elif t.startswith("\\key"):
            self.keys.append((self.now, _KEYS[t.split()[1]]))
        elif not (t in _SILENT or t.startswith(("\\override", "\\once", "\\revert", "\\set", "\\time", "\\clef", "\\version", "\\bar")) or "Mov" in t):
            self.fail(t)

    def run(self):
        while self.at < len(self.tokens):
            t = self.tokens[self.at]
            self.at += 1
            self.one(t, 0)
        return self


def _neighbour(tone, step, known):
    place = tone[0] + step
    alter = known.get(_LETTERS[place % 7], 0)
    if abs(_midi((place, alter)) - _midi(tone)) > 2:
        alter -= step
    return place, alter


def read(text, bar=16, ornaments=None):
    """`ornaments` = {(bar, start, kind): (upper, lower)}: names of the neighbours the print sets by an accidental beside the sign."""
    r = _Reader(text).run()
    staff = Staff()
    for place in r.checks:
        if place % bar:
            raise ValueError(f"LilyPond: bar line at {float(place)} sixteenths, bar {float(place / bar) + 1:.2f}")

    def bar_of(place):
        return int(place // bar) + 1, place % bar

    for place, layer in r.turns:  # the sign stands in a voice of rests beside the note
        note = next(e for e in r.events if e.start <= place < e.start + e.duration)
        while (before := next((e for e in r.events if e.tied and e.layer == note.layer and e.start + e.duration == note.start), None)):
            note = before
        note.turn = place

    # ties: the tone goes on in the event that begins where this one ends (first in its own voice)
    silent = set()
    lengths = {(k, _midi(t)): e.duration for k, e in enumerate(r.events) for t in e.tones}
    for k in range(len(r.events) - 1, -1, -1):
        e = r.events[k]
        if not e.tied:
            continue
        end, found = e.start + e.duration, False
        for tone in e.tones:
            follow = [j for j, x in enumerate(r.events) if x.start == end and _midi(tone) in map(_midi, x.tones)]
            follow.sort(key=lambda j: r.events[j].layer != e.layer)
            if follow:
                found = True
                lengths[(k, _midi(tone))] += lengths[(follow[0], _midi(tone))]
                silent.add((follow[0], _midi(tone)))
        if not found:
            print(f"LilyPond: open tie in bar {bar_of(e.start)[0]}", file=sys.stderr)

    def known_at(k):
        start = r.events[k].start
        n = bar_of(start)[0]
        known = dict.fromkeys(next(v for at, v in reversed(r.keys) if at <= start), -1)
        for x in r.events:
            if bar_of(x.start)[0] == n and x.start <= start:
                known.update({_LETTERS[p % 7]: a for p, a in x.tones})
        return known

    def neighbours(k, kind, main):
        n, place = bar_of(r.events[k].start)
        known = known_at(k)
        names = (ornaments or {}).get((n, _number(place), kind))
        result = names or (_name(_neighbour(main, 1, known)), _name(_neighbour(main, -1, known)))
        staff.ornaments.append((n, _number(place), kind, _name(main), result[0], result[1] if kind == "turn" else ""))
        return result

    lines, half = {"v1": [], "v2": []}, Fraction(1, 2)
    seen = set()
    for k, e in enumerate(r.events):
        highest = max(e.tones, key=_midi)
        for tone in sorted(e.tones, key=_midi, reverse=True):
            if (k, _midi(tone)) in silent or (e.start, _midi(tone)) in seen:
                continue
            seen.add((e.start, _midi(tone)))
            line = lines["v2" if e.layer else "v1"]
            start, duration, sign, slurred = e.start, lengths[(k, _midi(tone))], "." if e.staccato else "", e.slurred and not e.staccato
            if tone != highest or not (e.trill or e.prall or e.turn is not None):
                line.append([start, duration, _name(tone), sign, slurred, len(e.tones)])
                continue
            name = _name(tone)
            if e.trill:
                upper, _ = neighbours(k, "trill", tone)
                ending = sum((w for _, w in e.ending), Fraction(0))
                count = int((duration - ending) / half)
                for j in range(count):
                    line.append([start + j * half, half, name if j % 2 else upper, "", j > 0 or slurred, 1])
                at = start + duration - ending
                for tones, w in e.ending:
                    line.append([at, w, _name(tones[0]), "", True, 1])
                    at += w
            elif e.prall:
                upper, _ = neighbours(k, "prall", tone)
                line += [[start, half, name, "", slurred, 1], [start + half, half, upper, "", True, 1],
                         [start + 1, duration - 1, name, "", True, 1]]
            else:
                upper, lower = neighbours(k, "turn", tone)
                last = next(x for x in r.events if x.start <= e.turn < x.start + x.duration and x.layer == e.layer)
                part = half if last.duration >= 2 else Fraction(1, 4)
                at = start + duration - 4 * part
                line.append([start, at - start, name, "", slurred, 1])
                line += [[at + j * part, part, x, "", True, 1] for j, x in enumerate((upper, name, lower, name))]

    last_bar = bar_of(r.now - Fraction(1, 64))[0]
    staff.bars = {n: {"v1": [], "v2": [], "dyn": []} for n in range(1, last_bar + 1)}
    for voice, line in lines.items():
        line.sort(key=lambda x: x[0])
        ends = {x[0] + x[1] for x in line}
        for start, duration, tone, sign, slurred, _ in line:
            sign += "L" if slurred and start in ends else ""
            n, place = bar_of(start)
            entries = staff.bars[n][voice]
            entry = (_number(place), _number(duration), [tone], sign)
            same = next((x for x in entries if x[:2] == entry[:2] and x[3] == sign), None)
            if same:
                same[2].append(tone)
            else:
                entries.append(entry)
    for start, character in r.dynamics:
        n, place = bar_of(start)
        staff.bars[n]["dyn"].append((_number(place), character))
    staff.repeats = [(bar_of(a)[0], bar_of(b - 1)[0]) for a, b in r.repeats]
    staff.endings = [(bar_of(a)[0], bar_of(b - 1)[0]) for a, b in r.endings]
    return staff
