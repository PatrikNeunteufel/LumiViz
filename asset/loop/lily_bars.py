"""Reader for LilyPond parts of Mutopia (stage 36-11, S323): one part per file -> bars for `whole_piece.py`.

It reads the subset those files use: `\\relative` or absolute pitches (Dutch names), chords, ties, slurs, dots, `:16`,
`\\trill`, `\\turn`, `\\grace`, `\\times`, `\\key`, dynamics, `R1`, `|`. Everything that is not known aborts instead of
being skipped. Repeats and endings are read in the order of the file (`\\alternative`: both endings one after the other).

`read(text, ...)` returns {bar: {"v1": [...], "v2": [...], "dyn": [...]}}: `v1` is the highest tone of every chord, `v2`
the others; an entry is (start, duration, [tone names], signs) in sixteenths. Written out on the way:

- ties become one long note, also across the bar line;
- `:16` becomes measured sixteenths;
- a grace note takes its written value from the note after it (at most half of that) and the note is slurred to it;
- a trill becomes thirty-seconds that start on the upper neighbour of the key (or on the one named in `trills`);
- a turn becomes three thirty-seconds on the beat - upper neighbour, main note, lower neighbour - and the main note for the rest;
  the neighbours follow the key and the accidentals of the bar, an augmented second is narrowed to a tone (or `turns` names them);
- signs: "L" = slurred to the note before it in the same voice, "." = staccato.
"""

import re
import sys
from fractions import Fraction

_STEPS = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}
_LETTERS = "cdefgab"
_TOKEN = re.compile(
    r"[_^]?\\markup\s*\{[^}]*\}|\\key\s+[a-g](?:is|es|s)?\s+\\major|\\partial\s+\d+|\*\d+(?:/\d+)?|\\once\s+\\override\s+\S+\s+#'\S+\s*=\s*\S+|\\repeat\s+volta\s+\d+\s*\{|\\relative\s+[a-g](?:is|es|s)?[',]*\s*\{|"
    r"\\times\s+\d+/\d+\s*\{|\\grace\s*\{|\\mark\s+\\default|\\barNumberCheck\s+#\d+|\\bar\s+\"[^\"]*\"|[_^]\"[^\"]*\"|"
    r"[_^]?\\[a-zA-Z]+|<|>|\{|\}|\||[_^]?~|[_^]?\(|\)|-\s*\.|"
    r"[a-g](?:isis|eses|is|es|s)?[!?]?[',]*[!?]?|[rR]|\d+\.*|:\d+|\S")
_NOTE = re.compile(r"^([a-g])(isis|eses|is|es|s)?[!?]?([',]*)[!?]?$")
_IGNORED = {"\\mbreak", "\\mpageBreak", "\\noBreak", "\\noBeam", "\\alternative", "\\fine", "\\mdc", "\\trio", "[", "]",
            "\\tinyN", "\\tinyF"}
_TURNS = {"\\turn", "\\reverseturn", "\\altTurn"}
_KEYS = {"c": ("", ""), "g": ("f", ""), "d": ("fc", ""), "es": ("", "bea"), "ees": ("", "bea")}  # major key -> letters raised, lowered
_DYNAMICS = {"\\p": "p", "\\pp": "pp", "\\f": "f", "\\ff": "ff", "\\mf": "mf", "\\sf": "sfz", "\\roundF": "f", "\\roundP": "p",
             "\\fp": "sfp"}
_WORDS = {"cresc.": "cresc.", "dim.": "dim.", "sotto voce": "p"}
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
        self.staccato = self.trill = self.turn = False
        self.tied = set()


class _Reader:
    def __init__(self, text):
        self.tokens = _TOKEN.findall(re.sub(r"%[^\n]*", "", text))
        self.at = 0
        self.events, self.dynamics, self.checks = [], [], []
        self.now, self.scale, self.unit = Fraction(0), Fraction(1), Fraction(4)
        self.relative, self.reference = False, 0
        self.graces, self.grace_now, self.slur_open = [], False, False
        self.last = Fraction(0)  # where the note (or chord, tremolo, rest) read last begins
        self.keys = []  # (place, letters raised, letters lowered)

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
            self.graces.append((tones, duration))
            if self.grace_now == "one":
                self.grace_now, self.unit = False, self.unit_before
            return
        start, slurred = self.now, self.slur_open
        self.now += duration
        self.last = start
        for g, value in self.graces:  # each takes its value from the main note
            value = min(value, duration / 2)
            self.events.append(_Event(start, value, g, slurred))
            start, duration, slurred = start + value, duration - value, True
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
            elif t.startswith("\\grace") and t.endswith("{"):
                braces.append(("grace", self.unit))
                self.grace_now = True
            elif bare == "\\grace":  # one note without braces
                self.grace_now, self.unit_before = "one", self.unit
            elif t.startswith("\\key"):
                self.keys.append((self.now, *_KEYS[t.split()[1]]))
            elif t.startswith("\\partial"):
                pass
            elif t == "}":
                before = braces.pop()
                if isinstance(before, tuple):
                    self.grace_now, self.unit = False, before[1]
                elif before is not None:
                    self.scale = before
            elif t.startswith(("\\once", "\\mark", "\\barNumberCheck", "\\bar")) or bare in _IGNORED:
                pass
            elif t == "|":
                self.checks.append(self.now)
            elif t in ("r", "R"):
                self.last, duration = self.now, self.length()
                times = self.take(r"\*\d+(?:/\d+)?")
                self.now += duration * Fraction(times[1:]) if times else duration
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
            elif bare in _TURNS:
                self.events[-1].turn = True
            elif bare.startswith("\\markup"):
                self.dynamics.append((self.last, _WORDS[re.search(r'"([^"]*)"', bare).group(1)]))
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


def _neighbours(tone, known):
    """Upper and lower neighbour of a turn; `known` = letter -> alteration (key and accidentals of the bar)."""
    out = []
    for step in (1, -1):
        place = tone[0] + step
        alter = known.get(_LETTERS[place % 7], 0)
        if abs(_midi((place, alter)) - _midi(tone)) > 2:
            alter -= step
        out.append(_name((place, alter)))
    return out


def read(text, bar=16, sharps="f", flats="", trills=None, first=1, pickup=0, turns=None):
    """`sharps` / `flats`: the letters the key alters (until a `\\key` in the text); `turns` = {(bar, start): (upper, lower)};
    `trills` = {bar: tone name of the upper neighbour} where the print puts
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

    def key_at(place):
        up, down = next(((u, d) for at, u, d in reversed(r.keys) if at <= place), (sharps, flats))
        return {**dict.fromkeys(up, 1), **dict.fromkeys(down, -1)}

    voices = {"v1": [], "v2": []}
    for k, e in enumerate(r.events):
        highest, altered = max(e.tones, key=_midi), key_at(e.start)
        for tone in sorted(e.tones, key=_midi, reverse=True):
            if (k, _midi(tone)) in silent:
                continue
            voice, duration = "v1" if tone == highest else "v2", lengths[(k, _midi(tone))]
            if e.trill and voice == "v1":
                above = (tone[0] + 1, altered.get(_LETTERS[(tone[0] + 1) % 7], 0))
                upper = (trills or {}).get(bar_of(e.start)[0], _name(above))
                voices[voice] += [[e.start + Fraction(j, 2), Fraction(1, 2), _name(tone) if j % 2 else upper, "", j > 0 or e.slurred]
                                  for j in range(int(duration * 2))]
            elif e.turn and voice == "v1":
                n, place = bar_of(e.start)
                known = {**altered, **{_LETTERS[p % 7]: a for x in r.events[:k + 1] if bar_of(x.start)[0] == n for p, a in x.tones}}
                upper, lower = (turns or {}).get((n, place), _neighbours(tone, known))
                for j, name in enumerate((upper, _name(tone), lower, _name(tone))):
                    voices[voice].append([e.start + Fraction(j, 2), Fraction(1, 2) if j < 3 else duration - Fraction(3, 2), name, "",
                                          j > 0 or e.slurred])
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
