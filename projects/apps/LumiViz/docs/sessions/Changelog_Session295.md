# Changelog Session 295 (2026-12-20)

> Posaune, Trompete und Alphorn binden jetzt Töne: *Legato*, *Slide* und *Soft tongue* klingen in einem durchgehenden Ton statt mit neuem Anstoß.
> Im Instrument-Editor lassen sie sich am Blech noch nicht setzen; das kommt mit dem nächsten Schritt.

## Neu

- **Gebundene Noten am Blech** (34m-10h-1 bis -3). *Legato* wechselt ohne Zunge, die Posaune stößt dabei leicht an, wo ihr Zug läuft. *Soft tongue* (neu) bindet
  mit weichem Stoß. *Slide* gleitet an der Posaune über den Zug, an Trompete und Alphorn über die Lippe.
- Jede Note einer Kette behält Anschlagstärke, Growl und Streuung der Intonation; Lunge und Linien laufen über die Kette. Pausen ab einem Schritt,
  Atemzeichen, *Fall* und *Doit* beenden sie.
- Sechs neue Werte der drei Instrumente: *valve time*, *slide acceleration*, *soft tongue depth* / *width*, *legato tongue* am Zug, *glissando time*.
- Loop-Dateien in Fassung 24 (*Soft tongue* an der Note); ältere Dateien lesen sich wie bisher.

## Geändert

- Die Loops `alphorn`, `trombone`, `trumpet`, `alphorn_demo` und `alphorn_breath_demo` klingen gebunden: sie trugen *Legato* schon, es blieb am Blech stumm.
- *Breathe from notes* setzt Atemzeichen lieber nicht in eine Bindung; `alphorn_breath_demo` hat dadurch im ersten Muster zwei statt drei Zeichen.
- Eingefrorene Clips gelten als veraltet (Klangfassung 7).
- Ein laufender Zug der Posaune kostet 4,8 statt rund 11 % der Echtzeit.

## Bekannte Abweichungen

- *Slide* am Alphorn hinab unter den 6. Naturton reißt ab; auf den 2. Naturton steht der Ton auch nach 2,5 s noch nicht.
- Die Posaune liegt bei stets laufendem Zug mit 4,8–4,9 % der Echtzeit über der Grenze von 4,6 %.

## Befund

- Die Spur *Expression* erreicht Blech und Zungeninstrumente nur als Lautstärke, nicht als Blasdruck oder Wind. Der Entscheid steht aus.

## Bibliotheken

- `InstrumentCore` 0.23.0 (`KettenNote::stufe`, `Bindung::Weich`), `InstrumentModels` 0.59.0, `InstrumentMeasure` 0.31.0 (Messkette `Bindung`).
