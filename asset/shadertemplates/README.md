# Shader-Vorlagen (mitgeliefert)

Startpunkte für die Shader-Felder der Effektkette. Ausgewählt werden sie im
**großen Editor** (⤢) über die Zeile „Template:“, nicht im Panel. Die Wahl ersetzt
den Editor-Inhalt; Strg+Z nimmt sie zurück.

> **Diese Datei ist der Anker der Verzeichnissuche.** `ShaderTemplates` sucht vom
> Programmordner aufwärts nach `asset/shadertemplates/README.md`. Wird sie entfernt,
> findet die App die mitgelieferten Vorlagen nicht mehr („Empty“ gibt es trotzdem —
> es kommt aus dem Code).

## Aufbau

```
asset/shadertemplates/<schlüssel>/<Name>.<endung>
```

| Schlüssel | Feld | Einstieg | Endung |
|---|---|---|---|
| `shadertoy` | Shadertoy, Image und Buffer A–D | `void mainImage(out vec4 fragColor, in vec2 fragCoord)` | `.glsl` |
| `meshwarp` | Mesh Warp | `vec2 warp(vec2 uv)` | `.glsl` |
| `pixelfilter` | Pixel Filter | `vec4 color(vec2 uv, vec4 src)` | `.glsl` |
| `gpuparticles` | GPU-Partikel, Kraftfeld | `vec2 force(vec2 pos, vec2 vel, float alter)` | `.glsl` |
| `isffilter` | ISF-Filter, Fragment | `void main()` | `.fs` |
| `isffilter/vs` | ISF-Filter, Vertex | `void main()` mit `isf_vertShaderInit()` | `.vs` |
| `milkdrop/warp` | MilkDrop Warp-Shader | `shader_body { … }` (HLSL) | `.hlsl` |
| `milkdrop/comp` | MilkDrop Comp-Shader | `shader_body { … }` (HLSL) | `.hlsl` |

Der Name der Datei ohne Endung ist der Anzeigename.

**ISF-Vorlagen sind Generatoren ohne Bildquelle.** Bildquellen und Regler eines
ISF-Shaders stehen in seinem JSON-Kopf und kommen über „ISF-Datei importieren…“ in
den Knoten — eine Vorlage ersetzt nur den Code, und ein frischer Knoten hat kein
`inputImage`.

Namen und Kommentare der Vorlagen sind **englisch** (wie die Oberfläche).

Eigene Vorlagen („Save as template…“) landen **nicht** hier, sondern im
Benutzerordner `<AppData>/LumiViz/shadertemplates/<schlüssel>/`. Bei gleichem Namen
gewinnt die eigene Datei.

## Prüfung

`test_ShaderTemplates` hält fest: jede Vorlage nennt ihren Einstieg, jede GLSL-Vorlage
kompiliert im echten Knoten, jede HLSL-Vorlage übersetzt der HlslTranspiler.
