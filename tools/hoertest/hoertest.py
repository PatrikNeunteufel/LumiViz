"""Hoertest: blinde A/B-Vergleiche im Browser (LumiViz, S166, Wunsch Patrik).

Aufruf aus dem Projekt-Root:

    python -X utf8 -I tools/hoertest/hoertest.py <ordner> [--port 8765]
    python -X utf8 -I tools/hoertest/hoertest.py <ordner> --auswertung

<ordner> enthaelt hoertest.json und die Klaenge, die es nennt (geschrieben von einem Werkzeug der Unit-Tests,
etwa LUMIVIZ_PV1_WAV in test_LoopSalamanderHoerproben.cpp):

    {"titel": "...",
     "fragen":     [{"id", "text", "links", "rechts"}, ...],      je Klang auf 1-5
     "klaenge":    [{"id", "datei", "taste", "name", "staerke", "fassung", "sekunden"}, ...],
     "vergleiche": [{"id", "a", "b", "kontrolle"}, ...]}          a, b: ids aus klaenge

Der Server laeuft nur auf 127.0.0.1 und liefert die Seite index.html neben diesem Skript. Die Seite stellt die
Vergleiche in zufaelliger Reihenfolge, legt A und B je Vergleich zufaellig fest und zeigt nie, welcher Klang welcher
ist. Jede Antwort wird sofort als eine Zeile an <ordner>/antworten.jsonl angehaengt; beantwortete Vergleiche kommen
beim naechsten Start nicht wieder (eine spaetere Antwort auf denselben Vergleich gilt). --auswertung liest die
Antworten, ordnet A und B den Fassungen zu und schreibt <ordner>/auswertung.txt. Nur Standardbibliothek.
"""

import argparse
import json
import statistics
import sys
from datetime import datetime
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

PAGE = Path(__file__).resolve().parent / "index.html"
ANSWERS = "antworten.jsonl"


def read_test(ordner: Path) -> dict:
    return json.loads((ordner / "hoertest.json").read_text(encoding="utf-8"))


def read_answers(ordner: Path) -> dict:
    """Die Antworten je Vergleich; die letzte Zeile zu einem Vergleich gilt."""
    responses = {}
    file_path = ordner / ANSWERS
    if not file_path.exists():
        return responses
    for row in file_path.read_text(encoding="utf-8").splitlines():
        if row.strip():
            entry = json.loads(row)
            responses[entry["id"]] = entry
    return responses


def handler_for(ordner: Path):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, format, *args):  # nur Fehler ausgeben
            pass

        def send(self, content: bytes, art: str, status=HTTPStatus.OK):
            self.send_response(status)
            self.send_header("Content-Type", art)
            self.send_header("Content-Length", str(len(content)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(content)

        def do_GET(self):
            file_path = self.path.split("?", 1)[0]
            if file_path == "/":
                self.send(PAGE.read_bytes(), "text/html; charset=utf-8")
            elif file_path == "/hoertest.json":
                self.send((ordner / "hoertest.json").read_bytes(), "application/json; charset=utf-8")
            elif file_path == "/antworten":
                ids = sorted(read_answers(ordner).keys())
                self.send(json.dumps(ids).encode("utf-8"), "application/json; charset=utf-8")
            elif file_path.startswith("/k/"):
                file = (ordner / file_path[3:]).resolve()
                if not file.is_relative_to(ordner) or not file.is_file() or file.suffix.lower() != ".wav":
                    self.send(b"nicht gefunden", "text/plain", HTTPStatus.NOT_FOUND)
                    return
                self.send(file.read_bytes(), "audio/wav")
            else:
                self.send(b"nicht gefunden", "text/plain", HTTPStatus.NOT_FOUND)

        def do_POST(self):
            if self.path != "/antwort":
                self.send(b"nicht gefunden", "text/plain", HTTPStatus.NOT_FOUND)
                return
            length = int(self.headers.get("Content-Length", "0"))
            try:
                entry = json.loads(self.rfile.read(length).decode("utf-8"))
                if not isinstance(entry, dict) or "id" not in entry:
                    raise ValueError("without id")
            except ValueError as error_text:
                self.send(str(error_text).encode("utf-8"), "text/plain", HTTPStatus.BAD_REQUEST)
                return
            entry["zeit"] = datetime.now().isoformat(timespec="seconds")
            with (ordner / ANSWERS).open("a", encoding="utf-8") as result:
                result.write(json.dumps(entry, ensure_ascii=False) + "\n")
            print(f"Answer {entry['id']}", flush=True)
            self.send(b"ok", "text/plain")

    return Handler


def average(value_list):
    value_list = [w for w in value_list if w is not None]
    return f"{statistics.mean(value_list):.1f}" if value_list else "-"


def auswertung(ordner: Path) -> str:
    test = read_test(ordner)
    sounds = {k["id"]: k for k in test["klaenge"]}
    compare = {v["id"]: v for v in test["vergleiche"]}
    prompts = [f["id"] for f in test["fragen"]]
    responses = read_answers(ordner)
    rows = [f"Auswertung {test.get('titel', '')}: {len(responses)} von {len(compare)} Vergleichen beantwortet",
              "Werte 1-5 je Frage (" + ", ".join(f"{f['id']} = {f['links']} .. {f['rechts']}" for f in test["fragen"]) + ")", ""]

    per_version = {}  # (taste, fassung) -> frage -> [werte]
    control = []   # |A - B| bei gleichem Klang
    preference = {}      # paar -> {fassung: zahl}
    rows.append("Je Vergleich (Fassung: Werte in der Reihenfolge der Fragen; Vorzug = klingt mehr nach echtem Fluegel)")
    for vid in sorted(responses, key=lambda i: list(compare).index(i) if i in compare else 999):
        a = responses[vid]
        v = compare.get(vid)
        if v is None:
            continue
        ka, kb = sounds[a["a"]], sounds[a["b"]]
        value_list = a.get("werte", {})
        for side_name, k in (("A", ka), ("B", kb)):
            target_path = per_version.setdefault((k["name"], k["fassung"]), {f: [] for f in prompts})
            for f in prompts:
                target_path[f].append(value_list.get(side_name, {}).get(f))
        if v.get("kontrolle"):
            for f in prompts:
                wa, wb = value_list.get("A", {}).get(f), value_list.get("B", {}).get(f)
                if wa is not None and wb is not None:
                    control.append(abs(wa - wb))
        choice = a.get("vorzug")
        winner = ka["fassung"] if choice == "A" else kb["fassung"] if choice == "B" else "gleich"
        pair = " / ".join(sorted({ka["fassung"], kb["fassung"]}))
        preference.setdefault(pair, {}).setdefault(winner, 0)
        preference[pair][winner] += 1
        text = lambda side_name, k: k["fassung"] + " " + " ".join(str(value_list.get(side_name, {}).get(f) or "?") for f in prompts)
        rows.append(f"  {ka['name']} {ka['staerke']:>2}: A {text('A', ka)} | B {text('B', kb)} | Vorzug {winner}"
                      + (" (Kontrolle)" if v.get("kontrolle") else "")
                      + (f" | {a['bemerkung']}" if a.get("bemerkung") else ""))

    rows += ["", "Mittel je Taste und Fassung: " + " ".join(prompts)]
    for (name, revision) in sorted(per_version):
        value_list = per_version[(name, revision)]
        rows.append(f"  {name} {revision:<10} " + " ".join(f"{average(value_list[f]):>4}" for f in prompts))
    rows += ["", "Vorzug je Paar (Anzahl Vergleiche)"]
    for pair, numbers in sorted(preference.items()):
        rows.append(f"  {pair}: " + ", ".join(f"{s} {n}" for s, n in sorted(numbers.items())))
    rows += ["", "Kontrolle (zweimal derselbe Klang): mittlerer Abstand A-B "
               + (f"{statistics.mean(control):.2f} Stufen ueber {len(control)} Werte" if control else "- (keine)")]
    return "\n".join(rows) + "\n"


def main():
    p = argparse.ArgumentParser(description="Blind A/B listening comparisons in the browser")
    p.add_argument("ordner", type=Path, help="folder with hoertest.json and the sounds")
    p.add_argument("--port", type=int, default=8765)
    p.add_argument("--auswertung", action="store_true", help="evaluate the answers instead of starting the server")
    args = p.parse_args()
    ordner = args.ordner.resolve()
    if not (ordner / "hoertest.json").is_file():
        sys.exit(f"hoertest.json is missing in {ordner}")
    if args.auswertung:
        text = auswertung(ordner)
        (ordner / "auswertung.txt").write_text(text, encoding="utf-8")
        print(text, end="")
        return
    server = ThreadingHTTPServer(("127.0.0.1", args.port), handler_for(ordner))
    print(f"Listening test: http://127.0.0.1:{args.port}/  (folder {ordner}; quit with Ctrl+C)", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
