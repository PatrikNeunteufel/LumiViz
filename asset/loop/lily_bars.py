"""Reader for LilyPond parts of Mutopia (stage 36-11, S323): one part per file -> bars for `whole_piece.py`.

It reads the subset those files use: `\\relative` or absolute pitches (Dutch names), chords, ties, slurs, dots, `:16`,
`\\trill`, `\\grace`, `\\times`, dynamics, `R1`, `|`. Everything that is not known aborts instead of being skipped.

`read(text, ...)` returns {bar: {"v1": [...], "v2": [...], "dyn": [...]}}: `v1` is the highest tone of every chord, `v2`
the others; an entry is (start, duration, [tone names], signs) in sixteenths. Written out on the way:

- ties become one long note, also across the bar line;
- `:16` becomes measured sixteenths;
- a grace note takes a sixteenth from the note after it and is slurred to it;
- a trill becomes thirty-seconds that start on the upper neighbour of the key (or on the one named in `trills`);
- signs: "L" = slurred to the note before it in the same voice, "." = staccato.
"""

import re
import sys
from fractions import Fraction

_STEPS = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}
_LETTERS = "cdefgab"
_TOKEN = re.compile(
    r"\\once\s+\\override\s+\S+\s+#'\S+\s*=\s*\S+|\\repeat\s+volta\s+\d+\s*\{|\\relative\s+[a-g](?:is|es|s)?[',]*\s*\{|"
    r"\\times\s+\d+/\d+\s*\{|\\grace\s*\{|\\mark\s+\\default|\\barNumberCheck\s+#\d+|\\bar\s+\"[^\"]*\"|[_^]\"[^\"]*\"|"
    r"[_^]?\\[a-zA-Z]+|<|>|\{|\}|\||[_^]?~|[_^]?\(|\)|-\s*\.|"
    r"[a-g](?:isis|eses|is|es|s)?[!?]?[',]*[!?]?|[rR]|\d+\.*|:\d+|\S")
_NOTE = re.compile(r"^([a-g])(isis|eses|is|es|s)?[!?]?([',]*)[!?]?$")
_IGNORED = {"\\mbreak", "\\mpageBreak", "\\noBreak"}
_DYNAMICS = {"\\p": "p", "\\pp": "pp", "\\f": "f", "\\ff": "ff", "\\mf": "mf", "\\sf": "sfz", "\\roundF": "f", "\\roundP": "p"}
_ALTER = {None: 0, "is": 1, "es": -1, "s": -1, "isis": 2, "eses": -2}


def _name(tone):
    """(letter index + 7 * octave, alteration) -> "F#5"."""
    place, alter = tone
    return _LETTERS[place % 7].upper() + ("#" * alter if alter > 0 else "b" * -alter) + str(place // 7)


def _midi(tone):
    place, alter = tone
    return 12 * (place // 7 + 1) + _STEPS[_LETTERS[place % 7]] + alter


class _Event:
    def __init__(self, start, duration, tones, slurred=False):
        self.start, self.duration, self.tones, self.slurred = start, duration, tones, slurred
        self.staccato = self.trill = False
        self.tied = set()


class _Reader:
    def __init__(self, text):
        self.tokens = _TOKEN.findall(re.sub(r"%[^\n]*", "", text))
        self.at = 0
        self.events, self.dynamics, self.checks = [], [], []
        self.now, self.scale, self.unit = Fraction(0), Fraction(1), Fraction(4)
        self.relative, self.reference = False, 0
        self.graces, self.grace_now, self.slur_open = [], False, False
        self.last = Fraction(0)  # where the note (or chord, or tremolo) read last begins

    def take(self, pattern):
        """The next token if it matches."""
        if self.at < len(self.tokens) and re.fullmatch(pattern, self.tokens[self.at]):
            self.at += 1
            return self.tokens[self.at - 1]
        return None

    def tone(self, token, against):
        letter, alter, marks = _NOTE.match(token).groups()
        index, octaves = _LETTERS.index(letter), marks.count("'") - marks.count(",")
        place = index + 7 * round((against - index) / 7) if self.relative else index + 21
        return place + 7 * octaves, _ALTER[alter]

    def length(self):
        token = self.take(r"\d+\.*")
        if token:
            number = token.rstrip(".")
            self.unit = Fraction(16, int(number)) * (2 - Fraction(1, 2 ** (len(token) - len(number))))
        return self.unit * self.scale

    def add(self, tones):
        duration = self.length()
        tremolo = self.take(r":\d+")
        if self.grace_now:
            self.graces.append(tones)
            return
        start, slurred = self.now, self.slur_open
        self.now += duration
        self.last = start
        for g in self.graces:  # each takes a sixteenth from the main note
            self.events.append(_Event(start, Fraction(1), g, slurred))
            start, duration, slurred = start + 1, duration - 1, True
        self.graces = []
        self.events.append(_Event(start, duration, tones, slurred))
        if tremolo:
            self.split(tremolo)

    def split(self, tremolo):
        part, e = Fraction(16, int(tremolo[1:])), self.events.pop()
        self.events += [_Event(e.start + j * part, part, list(e.tones)) for j in range(int(e.duration / part))]

    def run(self):
        braces = []
        while self.at < len(self.tokens):
            t = self.tokens[self.at]
            self.at += 1
            bare = t.lstrip("_^")
            if t.startswith("\\relative"):
                root = re.search(r"\s([a-g](?:is|es|s)?[',]*)\s*\{", t).group(1)
                self.reference = self.tone(root, 0)[0]
                self.relative = True
                braces.append(None)
            elif t.startswith("\\repeat") or t == "{":
                braces.append(None)
            elif t.startswith("\\times"):
                braces.append(self.scale)
                self.scale *= Fraction(re.search(r"\d+/\d+", t).group(0))
            elif t.startswith("\\grace"):
                braces.append(("grace", self.unit))
                self.grace_now = True
            elif t == "}":
                before = braces.pop()
                if isinstance(before, tuple):
                    self.grace_now, self.unit = False, before[1]
                elif before is not None:
                    self.scale = before
            elif t.startswith(("\\once", "\\mark", "\\barNumberCheck", "\\bar")) or t in _IGNORED:
                pass
            elif t == "|":
                self.checks.append(self.now)
            elif t in ("r", "R"):
                self.now += self.length()
            elif t == "<":
                tones, against, ties = [], self.reference, set()
                while (x := self.tokens[self.at]) != ">":
                    if x.endswith("~"):
                        ties.add(_midi(tones[-1]))
                    else:
                        tones.append(self.tone(x, against))
                        against = tones[-1][0]
                    self.at += 1
                self.at += 1
                self.reference = tones[0][0]
                self.add(tones)
                self.events[-1].tied |= ties
            elif _NOTE.match(t):
                tone = self.tone(t, self.reference)
                self.reference = tone[0]
                self.add([tone])
            elif bare == "~":
                self.events[-1].tied |= {_midi(x) for x in self.events[-1].tones}
            elif bare == "(":
                self.slur_open = self.slur_open or not self.grace_now
            elif t == ")":
                self.slur_open = False
            elif re.fullmatch(r"-\s*\.", t):
                self.events[-1].staccato = True
            elif bare == "\\trill":
                self.events[-1].trill = True
            elif bare in _DYNAMICS:
                self.dynamics.append((self.last, _DYNAMICS[bare]))
            elif bare == '"cresc."':
                self.dynamics.append((self.last, "cresc."))
                tremolo = self.take(r":\d+")  # `e4 _"cresc." :16`
                if tremolo:
                    self.split(tremolo)
            else:
                raise ValueError(f"LilyPond: {t!r} near {' '.join(self.tokens[max(0, self.at - 7):self.at + 3])}")
        return self


def _number(x):
    return int(x) if x == int(x) else round(float(x), 6)


def read(text, bar=16, sharps="f", flats="", trills=None, first=1, pickup=0):
    """`sharps` / `flats`: the letters the key alters; `trills` = {bar: tone name of the upper neighbour} where the print puts
    an accidental above the sign; `first` the number of the first full bar, `pickup` the length of an incomplete one before
    it (it gets the number `first` − 1 and lies at the end of that bar)."""
    r = _Reader(text).run()
    offset = bar - pickup if pickup else 0  # the pickup lies at the end of its bar
    zero = first - 1 if pickup else first
    for place in r.checks:
        if (place + offset) % bar:
            raise ValueError(f"LilyPond: bar line at {float(place)} sixteenths")

    def bar_of(place):
        n = (place + offset) // bar
        return int(zero + n), place + offset - n * bar

    # ties: the tone goes on in the event that starts where this one ends
    lengths, silent = {}, set()  # (event, midi)
    for k, e in enumerate(r.events):
        for m in map(_midi, e.tones):
            if (k, m) in silent:
                continue
            duration, j = e.duration, k
            while m in r.events[j].tied:
                if j + 1 >= len(r.events) or m not in map(_midi, r.events[j + 1].tones):
                    print(f"LilyPond: open tie in bar {bar_of(r.events[j].start)[0]}, the tone ends there", file=sys.stderr)
                    break
                j += 1
                silent.add((j, m))
                duration += r.events[j].duration
            lengths[(k, m)] = duration

    altered = {**dict.fromkeys(sharps, 1), **dict.fromkeys(flats, -1)}
    voices = {"v1": [], "v2": []}
    for k, e in enumerate(r.events):
        highest = max(e.tones, key=_midi)
        for tone in sorted(e.tones, key=_midi, reverse=True):
            if (k, _midi(tone)) in silent:
                continue
            voice, duration = "v1" if tone == highest else "v2", lengths[(k, _midi(tone))]
            if e.trill and voice == "v1":
                above = (tone[0] + 1, altered.get(_LETTERS[(tone[0] + 1) % 7], 0))
                upper = (trills or {}).get(bar_of(e.start)[0], _name(above))
                voices[voice] += [[e.start + Fraction(j, 2), Fraction(1, 2), _name(tone) if j % 2 else upper, "", j > 0 or e.slurred]
                                  for j in range(int(duration * 2))]
            else:
                voices[voice].append([e.start, duration, _name(tone), "." if e.staccato else "", e.slurred])

    last_bar = bar_of(r.now - Fraction(1, 64))[0]
    bars = {n: {"v1": [], "v2": [], "dyn": []} for n in range(zero, last_bar + 1)}
    for voice, line in voices.items():
        ends = set()
        for start, duration, tone, sign, slurred in line:
            # slurred means: from the note that ends here in the same voice
            sign += "L" if slurred and start in ends else ""
            ends.add(start + duration)
            n, place = bar_of(start)
            entries = bars[n][voice]
            entry = (_number(place), _number(duration), [tone], sign)
            if entries and entries[-1][:2] == entry[:2] and entries[-1][3] == sign:
                entries[-1][2].append(tone)
            else:
                entries.append(entry)
    for start, character in r.dynamics:
        n, place = bar_of(start)
        bars[n]["dyn"].append((_number(place), character))
    return bars
