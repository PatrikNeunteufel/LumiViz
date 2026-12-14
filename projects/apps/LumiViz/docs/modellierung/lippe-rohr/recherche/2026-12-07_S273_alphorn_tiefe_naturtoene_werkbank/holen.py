"""Roh laden und ablegen: python holen.py <url> <dateiname> [--text]
Legt unter abrufe/ ab, ergaenzt abrufe/INDEX.md (Datei, URL, Zeit, Groesse, SHA-256).
Mit --text: bei HTML den sichtbaren Text nach <datei>.txt, bei PDF pdftotext nach <datei>.txt."""
import hashlib, sys, os, re, subprocess, datetime, urllib.request, html

BASIS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "abrufe")
os.makedirs(BASIS, exist_ok=True)

def main():
    url, name = sys.argv[1], sys.argv[2]
    text = "--text" in sys.argv
    ziel = os.path.join(BASIS, name)
    req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0 (research client)",
                                               "Accept": "*/*"})
    try:
        with urllib.request.urlopen(req, timeout=60) as r:
            daten = r.read(20 * 1024 * 1024 + 1)
            ctype = r.headers.get("Content-Type", "")
    except Exception as e:
        print("FEHLER", e)
        sys.exit(2)
    if len(daten) > 20 * 1024 * 1024:
        print("zu gross, nicht abgelegt")
        sys.exit(3)
    with open(ziel, "wb") as f:
        f.write(daten)
    sha = hashlib.sha256(daten).hexdigest()
    zeit = datetime.datetime.now().isoformat(timespec="seconds")
    idx = os.path.join(BASIS, "INDEX.md")
    neu = not os.path.exists(idx)
    with open(idx, "a", encoding="utf-8") as f:
        if neu:
            f.write("| Datei | URL | Abrufzeit | Bytes | SHA-256 |\n|---|---|---|---|---|\n")
        f.write(f"| {name} | {url} | {zeit} | {len(daten)} | {sha} |\n")
    print(f"abgelegt {ziel} {len(daten)} B {ctype}")
    if text:
        txt = ziel + ".txt"
        if daten[:4] == b"%PDF":
            subprocess.run(["pdftotext", "-layout", ziel, txt])
            subprocess.run(["pdfinfo", ziel])
        else:
            s = daten.decode("utf-8", errors="replace")
            s = re.sub(r"(?is)<(script|style).*?</\1>", " ", s)
            s = re.sub(r"(?s)<br\s*/?>|</p>|</tr>|</h\d>|</li>|</div>", "\n", s)
            s = re.sub(r"(?s)<[^>]+>", " ", s)
            s = html.unescape(s)
            s = re.sub(r"[ \t]+", " ", s)
            s = re.sub(r"\n\s*\n+", "\n", s)
            with open(txt, "w", encoding="utf-8") as f:
                f.write(s)
        print("text", txt, os.path.getsize(txt))

main()
