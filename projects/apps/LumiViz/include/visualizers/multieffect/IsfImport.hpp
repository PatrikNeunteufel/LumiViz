/**
 ****************************************************************************************
 * @file   IsfImport.hpp
 * @brief  Kopf-Leser für ISF-Dateien (Interactive Shader Format) — die pure
 *         Hälfte des `isfFilter`-Knotens (S72)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 2.0.0
 *
 * @details
 * ISF ist „Shadertoy für Filter" (Vidvox, isf.video): GLSL plus eine
 * JSON-Parameterdeklaration. Der `isfFilter`-Knoten führt solche Shader
 * **unverändert** aus — die ISF-Sprache (`IMG_*`-Makros, `RENDERSIZE`,
 * `TIME`, `isf_FragNormCoord` …) stellt der Wrapper als Makros und Uniforms
 * bereit. Dieses Modul liest deshalb nur den **Kopf** und reicht den Code
 * durch; es übersetzt nichts.
 *
 * > **Entscheid Patrik S72 — und warum die Vorfassung (1.0.0) anders aussah:**
 * > Zuerst sollte ISF auf den bestehenden `pixelFilter` abgebildet werden.
 * > Das erzwang, den Code auf `vec4 farbe(vec2, vec4)` umzuschreiben und den
 * > `.vs`-Begleiter in die Filterfunktion zu FALTEN — und damit Ablehnungen
 * > für alles, was nicht Bild-rein/Bild-raus ist. Mit einem eigenen Knoten,
 * > der beide Shader-Stufen hat, entfällt das ersatzlos: **nichts wird mehr
 * > abgelehnt und nichts mehr umgeschrieben.**
 *
 * **Format (gegen die Spec und den Korpus geprüft):** Das JSON steckt als
 * Blockkommentar `/*{ … }* /` am DATEIANFANG, es gibt KEINE Nachbardatei für
 * die Deklaration; Endung `.fs`, optional ein gleichnamiger `.vs`. Im ganzen
 * Vidvox-Korpus kommen nur diese beiden Shader-Endungen vor.
 *
 * **Es gibt keine Kategorien, nur unterschiedlich viele Bildquellen:**
 * | Bild-Eingänge | Sorte | typische Namen |
 * |---|---|---|
 * | 0 | Generator | — |
 * | 1 | Filter | `inputImage` |
 * | 2 | Übergang | `startImage`, `endImage` |
 *
 * Jede dieser Sorten darf zusätzlich einen `.vs` haben — `Rotate` ist ein
 * Übergang mit, `Life` ein Generator mit Vertex-Shader. Die Namen sind für
 * uns bloß Sampler-Bezeichner; welches Bild daran hängt, entscheidet die
 * Quellen-Liste im Knoten.
 *
 * Vertragsgrenze wie `PixelFilterWrapper`: Text → Text, kein GL, keine GUI —
 * voll unit-testbar.
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace lumi::isf {

/// Die INPUT-Typen der ISF-Spec. `Unbekannt` = etwas Neues, wird gemeldet.
enum class IsfType
{
    Event,
    Bool,
    Long,
    Float,
    Point2D,
    Color,
    Image,
    Audio,
    AudioFft,
    Unknown,
};

/// Ein deklarierter Regler des Shaders (`INPUTS[i]`).
struct IsfParam
{
    QString name;   ///< GLSL-Bezeichner (`NAME`) — so heisst das Uniform
    QString label;  ///< Klartext (`LABEL`), sonst `NAME`
    IsfType type = IsfType::Unknown;

    double number = 0.0;   ///< DEFAULT fuer float/long/event/bool (bool: 0/1)
    double min = 0.0;    ///< MIN — nur gueltig bei `hatBereich`
    double max = 1.0;    ///< MAX — nur gueltig bei `hatBereich`
    bool hasRange = false;

    std::array<double, 4> vector{{0.0, 0.0, 0.0, 0.0}};  ///< point2D (xy) / color (rgba)

    QStringList selectionLabels;  ///< `LABELS` eines `long` — Klartext im Dropdown
    QList<int> selectionValues;    ///< `VALUES` eines `long` — die echten Zahlen
};

/// Was der Import gefunden hat.
struct ImportResult
{
    bool ok = false;
    QString error;  ///< harter Fehler (kein ISF-Kopf, kaputtes JSON)

    QString fragCode;    ///< die `.fs` OHNE den JSON-Kopf, sonst unveraendert
    QString vertexCode;  ///< die `.vs`, unveraendert (leer = keine vorhanden)

    /// Bild-Eingaenge in DEKLARATIONS-Reihenfolge. Die Anzahl bestimmt die
    /// Sorte (s. `sortenName`), die Namen sind die Sampler im Shader.
    QStringList imageInputs;
    /// `audio`-Eingaenge: die **Waveform** (Zeitsignal). In ISF sind das
    /// GEWOEHNLICHE SAMPLER, die per `IMG_NORM_PIXEL` abgetastet werden — sie
    /// gehoeren deshalb in die Quellen-Liste, nicht in die Regler (Befund S72
    /// aus dem GL-Smoke: ohne ihre Sampler-Deklaration bricht der Shader mit
    /// „undeclared identifier" ab). Sie zaehlen NICHT zur Sorte: ein Filter
    /// mit Audio-Eingang ist ein Filter, kein Uebergang.
    QStringList audioWaveInputs;
    /// `audioFFT`-Eingaenge: das **Spektrum**. Getrennt gefuehrt, weil beide
    /// Sorten verschiedene Texturen bekommen — sie zusammenzuwerfen war der
    /// urspruengliche Fehler (s. `isffilter::kQuelleAudioWave`).
    QStringList audioFftInputs;

    /// Durchgaenge aus `PASSES` (leer = ein Durchgang). Ihre `TARGET`-Namen
    /// sind im Shader gewoehnliche Sampler.
    std::vector<lumi::multieffect::IsfPassTarget> passes;

    QList<IsfParam> parameter;
    lumi::multieffect::ImportOrigin origin;
    QStringList report;  ///< Grenzen/Hinweise, "ℹ "-Praefix (Import-Report-Stil)
};

/// Klartext der Sorte fuer die Info-Zeile im Panel (Wunsch Patrik S72).
/// Leitet sich AUS DER ANZAHL der Bildquellen ab — nicht aus ihrer Bindung:
/// eine Quelle auf „schwarz" ist ein Filter, der Schwarz filtert; KEINE
/// Quelle ist ein Generator.
[[nodiscard]] inline QString kindName(int sources)
{
    if (sources <= 0) return QStringLiteral("Generator (creates an image)");
    if (sources == 1) return QStringLiteral("Filter (one source image)");
    if (sources == 2) return QStringLiteral("Transition (two source images)");
    return QStringLiteral("Multi-source (%1 images)").arg(sources);
}

namespace detail {

[[nodiscard]] inline IsfType typeFromText(const QString& t)
{
    const QString k = t.trimmed().toLower();
    if (k == QLatin1String("event")) return IsfType::Event;
    if (k == QLatin1String("bool")) return IsfType::Bool;
    if (k == QLatin1String("long")) return IsfType::Long;
    if (k == QLatin1String("float")) return IsfType::Float;
    if (k == QLatin1String("point2d")) return IsfType::Point2D;
    if (k == QLatin1String("color")) return IsfType::Color;
    if (k == QLatin1String("image")) return IsfType::Image;
    if (k == QLatin1String("audio")) return IsfType::Audio;
    if (k == QLatin1String("audiofft")) return IsfType::AudioFft;
    return IsfType::Unknown;
}

/// GLSL-Zahlliteral, das IMMER ein float ist (`1` waere ein int und brichte
/// `float x = 1;` in strengen Treibern).
[[nodiscard]] inline QString glslFloat(double v)
{
    QString s = QString::number(v, 'g', 9);
    if (!s.contains(QLatin1Char('.')) && !s.contains(QLatin1Char('e')) &&
        !s.contains(QLatin1Char('E')))
        s += QStringLiteral(".0");
    return s;
}

/**
 * Winziger Rechner fuer die `WIDTH`/`HEIGHT`-Ausdruecke der PASSES.
 *
 * ISF erlaubt dort Ausdruecke ueber `$WIDTH`/`$HEIGHT` und die INPUT-Namen —
 * `"$WIDTH/16"` macht aus einem Pass eine Reduktionsstufe, und genau davon
 * haengt ab, ob ein Histogramm-Shader ueberhaupt funktioniert. Unterstuetzt
 * werden Zahlen, `$name`, die vier Grundrechenarten mit Vorrang, Klammern und
 * `floor`/`ceil`/`min`/`max`.
 *
 * Bewusst KEIN vollstaendiger Ausdrucks-Parser: was hier nicht aufgeht,
 * faellt auf die volle Bildgroesse zurueck — ein zu grosser Puffer rechnet
 * langsamer, aber richtig, waehrend ein geratener falscher stumm falsche
 * Bilder liefert.
 */
class DimensionCalculator
{
public:
    DimensionCalculator(const QString& text, double width, double height,
                const QList<IsfParam>& params)
        : m_t(text), m_w(width), m_h(height), m_p(params)
    {
    }

    /// Wert des Ausdrucks; `ok` bleibt false, wenn etwas nicht aufging.
    [[nodiscard]] double compute(bool& ok)
    {
        m_i = 0;
        const double v = expression();
        skipSpace();
        ok = m_ok && m_i >= m_t.size();
        return v;
    }

private:
    void skipSpace()
    {
        while (m_i < m_t.size() && m_t.at(m_i).isSpace()) ++m_i;
    }
    [[nodiscard]] bool consume(QChar c)
    {
        skipSpace();
        if (m_i < m_t.size() && m_t.at(m_i) == c)
        {
            ++m_i;
            return true;
        }
        return false;
    }
    double expression()
    {
        double v = term();
        for (;;)
        {
            if (consume(QLatin1Char('+'))) v += term();
            else if (consume(QLatin1Char('-'))) v -= term();
            else return v;
        }
    }
    double term()
    {
        double v = factor();
        for (;;)
        {
            if (consume(QLatin1Char('*'))) v *= factor();
            else if (consume(QLatin1Char('/')))
            {
                const double d = factor();
                // Teilen durch 0 waere ein Puffer der Groesse unendlich —
                // lieber als Fehler melden und auf Vollbild zurueckfallen.
                if (d == 0.0) { m_ok = false; return v; }
                v /= d;
            }
            else return v;
        }
    }
    double factor()
    {
        skipSpace();
        if (consume(QLatin1Char('(')))
        {
            const double v = expression();
            if (!consume(QLatin1Char(')'))) m_ok = false;
            return v;
        }
        if (consume(QLatin1Char('-'))) return -factor();
        if (m_i < m_t.size() && m_t.at(m_i) == QLatin1Char('$'))
        {
            ++m_i;
            return size(identifier());
        }
        if (m_i < m_t.size() && (m_t.at(m_i).isDigit() || m_t.at(m_i) == QLatin1Char('.')))
        {
            const int a = m_i;
            while (m_i < m_t.size() &&
                   (m_t.at(m_i).isDigit() || m_t.at(m_i) == QLatin1Char('.')))
                ++m_i;
            bool numberOk = false;
            const double v = m_t.mid(a, m_i - a).toDouble(&numberOk);
            if (!numberOk) m_ok = false;
            return v;
        }
        const QString name = identifier();
        if (name.isEmpty()) { m_ok = false; return 0.0; }
        // Funktionsaufruf?
        if (consume(QLatin1Char('(')))
        {
            const double a = expression();
            double b = 0.0;
            const bool two = consume(QLatin1Char(','));
            if (two) b = expression();
            if (!consume(QLatin1Char(')'))) m_ok = false;
            if (name == QLatin1String("floor")) return std::floor(a);
            if (name == QLatin1String("ceil")) return std::ceil(a);
            if (name == QLatin1String("min")) return std::min(a, b);
            if (name == QLatin1String("max")) return std::max(a, b);
            m_ok = false;
            return a;
        }
        return size(name);
    }
    [[nodiscard]] QString identifier()
    {
        skipSpace();
        const int a = m_i;
        while (m_i < m_t.size() &&
               (m_t.at(m_i).isLetterOrNumber() || m_t.at(m_i) == QLatin1Char('_')))
            ++m_i;
        return m_t.mid(a, m_i - a);
    }
    /// `$WIDTH`/`$HEIGHT` sowie die Vorgabewerte der INPUTS — mehr kann ein
    /// Groessen-Ausdruck sinnvoll brauchen.
    [[nodiscard]] double size(const QString& name)
    {
        if (name.compare(QLatin1String("WIDTH"), Qt::CaseInsensitive) == 0)
            return m_w;
        if (name.compare(QLatin1String("HEIGHT"), Qt::CaseInsensitive) == 0)
            return m_h;
        for (const IsfParam& p : m_p)
        {
            if (p.name == name) return p.number;
        }
        m_ok = false;
        return 0.0;
    }

    QString m_t;
    int m_i = 0;
    double m_w = 0.0;
    double m_h = 0.0;
    QList<IsfParam> m_p;
    bool m_ok = true;
};

}  // namespace detail

/**
 * @brief Trennt den ISF-JSON-Kopf vom Shader-Code
 * @param inhalt kompletter Dateiinhalt
 * @param rumpf  bekommt alles NACH dem Kopfkommentar
 * @return der JSON-Text (ohne die Kommentarzeichen), leer wenn kein Kopf da ist
 *
 * Der Kopf MUSS das Erste in der Datei sein (Spec) — davor sind nur
 * Leerzeichen/Zeilenumbrueche erlaubt.
 */
[[nodiscard]] inline QString splitHeader(const QString& content, QString& codeBody)
{
    int i = 0;
    while (i < content.size() && content.at(i).isSpace()) ++i;
    if (i + 1 >= content.size() || content.at(i) != QLatin1Char('/') ||
        content.at(i + 1) != QLatin1Char('*'))
    {
        codeBody = content;
        return {};
    }
    const int zu = content.indexOf(QStringLiteral("*/"), i + 2);
    if (zu < 0)
    {
        codeBody = content;
        return {};
    }
    codeBody = content.mid(zu + 2);
    return content.mid(i + 2, zu - (i + 2)).trimmed();
}

/**
 * @brief Ist das eine ISF-Datei? (SSOT der Formaterkennung)
 *
 * Streng: der Kopf muss da sein UND ein gueltiges JSON-Objekt enthalten. Der
 * Import-Dialog benutzt dieselbe Antwort wie der Importeur — sonst warnt der
 * eine vor einer Datei, die der andere gar nicht annimmt.
 */
[[nodiscard]] inline bool isIsf(const QString& content)
{
    QString codeBody;
    const QString header = splitHeader(content, codeBody);
    if (header.isEmpty() || !header.startsWith(QLatin1Char('{'))) return false;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(header.toUtf8(), &err);
    return err.error == QJsonParseError::NoError && doc.isObject();
}

/**
 * @brief Eine ISF-Datei einlesen — Kopf auswerten, Code durchreichen
 * @param inhalt       kompletter Dateiinhalt der `.fs`
 * @param dateiName    Dateiname ohne Endung — ISF kennt kein Titelfeld, der
 *                     Dateiname IST der Titel (Konvention der Bibliothek)
 * @param vertexInhalt Inhalt der gleichnamigen `.vs`, falls vorhanden. Sie
 *                     wird NICHT eingefaltet, sondern als eigener
 *                     Vertex-Shader weitergereicht — der `isfFilter`-Knoten
 *                     hat dafuer ein eigenes Feld.
 *
 * Abgelehnt wird nur, was gar keine ISF-Datei ist. Sorte, Geometrie und Zahl
 * der Bildquellen sind Eigenschaften, keine Ausschlussgruende.
 */
[[nodiscard]] inline ImportResult importIsf(const QString& content,
                                                  const QString& fileName = {},
                                                  const QString& vertexContent = {})
{
    ImportResult r;

    QString codeBody;
    const QString headerText = splitHeader(content, codeBody);
    if (headerText.isEmpty() || !headerText.startsWith(QLatin1Char('{')))
    {
        r.error = QStringLiteral(
            "Not an ISF shader: the JSON header `/*{ … }*/` at the start "
            "of the file is missing.");
        return r;
    }
    QJsonParseError perr{};
    const QJsonDocument doc = QJsonDocument::fromJson(headerText.toUtf8(), &perr);
    if (perr.error != QJsonParseError::NoError || !doc.isObject())
    {
        r.error = QStringLiteral("ISF header is not valid JSON: %1")
                      .arg(perr.errorString());
        return r;
    }
    const QJsonObject header = doc.object();

    // --- INPUTS einlesen -----------------------------------------------------
    for (const QJsonValue& v : header.value(QStringLiteral("INPUTS")).toArray())
    {
        if (!v.isObject()) continue;
        const QJsonObject in = v.toObject();
        IsfParam p;
        p.name = in.value(QStringLiteral("NAME")).toString();
        if (p.name.isEmpty()) continue;
        p.type = detail::typeFromText(in.value(QStringLiteral("TYPE")).toString());
        p.label = in.value(QStringLiteral("LABEL")).toString();
        if (p.label.isEmpty()) p.label = p.name;

        if (p.type == IsfType::Image)
        {
            // Bild-Eingaenge sind keine Regler, sondern Quellen. Reihenfolge
            // bleibt erhalten — sie ist die einzige Zuordnung, die der
            // Nutzer im Panel wiedererkennt.
            r.imageInputs << p.name;
            continue;
        }

        const QJsonValue def = in.value(QStringLiteral("DEFAULT"));
        const QJsonValue mn = in.value(QStringLiteral("MIN"));
        const QJsonValue mx = in.value(QStringLiteral("MAX"));
        if (mn.isDouble() && mx.isDouble())
        {
            p.min = mn.toDouble();
            p.max = mx.toDouble();
            p.hasRange = true;
        }
        if (def.isArray())
        {
            const QJsonArray a = def.toArray();
            for (int i = 0; i < 4 && i < a.size(); ++i)
                p.vector[static_cast<std::size_t>(i)] = a.at(i).toDouble();
        }
        else if (def.isBool())
        {
            p.number = def.toBool() ? 1.0 : 0.0;
        }
        else
        {
            p.number = def.toDouble();
        }
        for (const QJsonValue& l : in.value(QStringLiteral("LABELS")).toArray())
            p.selectionLabels << l.toString();
        for (const QJsonValue& w : in.value(QStringLiteral("VALUES")).toArray())
            p.selectionValues << w.toInt();

        if (p.type == IsfType::Audio)
        {
            r.audioWaveInputs << p.name;  // Sampler, kein Regler
            continue;
        }
        if (p.type == IsfType::AudioFft)
        {
            r.audioFftInputs << p.name;
            continue;
        }
        if (p.type == IsfType::Unknown)
        {
            r.report << QStringLiteral("ℹ Unknown INPUT type for '%1' — "
                                       "skipped.")
                            .arg(p.name);
            continue;
        }
        r.parameter << p;
    }

    // --- Herkunft (Lizenz-Pflicht S72) ---------------------------------------
    r.origin.name = fileName.trimmed().toStdString();
    // CREDIT steht in der Bibliothek meist als „by <Name>". Das Panel setzt
    // selbst ein „von" davor — ohne diesen Schnitt laese sich „von by Carter
    // Rosenberg" (Sichttest Patrik S72).
    QString credit = header.value(QStringLiteral("CREDIT")).toString().trimmed();
    if (credit.startsWith(QStringLiteral("by "), Qt::CaseInsensitive))
        credit = credit.mid(3).trimmed();
    r.origin.author = credit.toStdString();
    r.origin.license =
        header.value(QStringLiteral("LICENSE")).toString().trimmed().toStdString();
    // KEINE Report-Zeile fuer eine fehlende Lizenz (Entscheid Patrik S72:
    // "message wegen Lizenz kann in einem Lizenz-Feld angezeigt werden") —
    // das Herkunfts-Feld im Panel zeigt sie ohnehin als „Lizenz: unbekannt".
    // Eine zweite Meldung im Dialog waere nur Laerm.

    // --- PASSES: die Durchgaenge eines Multipass-Shaders ---------------------
    for (const QJsonValue& v : header.value(QStringLiteral("PASSES")).toArray())
    {
        if (!v.isObject()) continue;
        const QJsonObject pj = v.toObject();
        lumi::multieffect::IsfPassTarget pz;
        pz.target = pj.value(QStringLiteral("TARGET")).toString().toStdString();
        // WIDTH/HEIGHT sind AUSDRUECKE, keine Zahlen — die Reduktionsstufen
        // eines Histogramms haengen genau daran (`$WIDTH/16`). Zahl wie Text
        // annehmen, damit `"WIDTH": 16` nicht durchfaellt.
        const auto dimension = [&pj](const char* key) {
            const QJsonValue w = pj.value(QLatin1String(key));
            if (w.isString()) return w.toString().trimmed().toStdString();
            if (w.isDouble())
                return QString::number(w.toDouble(), 'g', 9).toStdString();
            return std::string();
        };
        pz.width = dimension("WIDTH");
        pz.height = dimension("HEIGHT");
        pz.floatingPoint = pj.value(QStringLiteral("FLOAT")).toBool();
        pz.persistent = pj.value(QStringLiteral("PERSISTENT")).toBool();
        r.passes.push_back(std::move(pz));
    }
    if (header.contains(QStringLiteral("IMPORTED")))
    {
        r.report << QStringLiteral(
            "ℹ IMPORTED textures are not loaded — the affected "
            "samples return black.");
    }
    // Ebenso KEINE Zeile fuer die Sorte — die steht als Info-Zeile im Panel
    // (`sortenName`) und aendert sich dort mit, wenn Quellen dazukommen.
    // Der Report bleibt damit dem vorbehalten, was der Nutzer SONST nicht
    // sieht: Multipass, IMPORTED-Texturen, unbekannte INPUT-Typen. Hat eine
    // Datei nichts davon, erscheint gar kein Dialog.

    // --- Code: unveraendert durchreichen -------------------------------------
    // Kein Umschreiben, kein Falten: die ISF-Sprache liefert der Wrapper.
    r.fragCode = codeBody.trimmed();
    // Auch der `.vs` kann einen Kopf tragen (selten, aber die Spec erlaubt es).
    if (!vertexContent.isEmpty())
    {
        QString vsBody;
        splitHeader(vertexContent, vsBody);
        r.vertexCode = vsBody.trimmed();
    }
    r.ok = true;
    return r;
}

/**
 * @brief Die ISF-Regler in die generische Ablage überführen
 *
 * `IsfParam` ist die Sicht des Importeurs, `ParamGruppe` die des Knotens und
 * des Parameter-Baums. Bewusst zwei Typen: die Ablage ist NICHT ISF-spezifisch
 * (Vorgabe Patrik S71) und trägt später die Parameter jedes Moduls.
 */
[[nodiscard]] inline lumi::multieffect::ParamGroup asParamGroup(
    const QList<IsfParam>& params)
{
    using lumi::multieffect::ParamType;
    lumi::multieffect::ParamGroup g;
    for (const IsfParam& p : params)
    {
        lumi::multieffect::ParamValue w;
        w.key = p.name.toStdString();
        w.label = p.label.toStdString();
        w.min = p.min;
        w.max = p.max;
        w.hasRange = p.hasRange;
        switch (p.type)
        {
            case IsfType::Bool:
            case IsfType::Event:
                w.type = ParamType::Bool;
                w.ja = p.number != 0.0;
                w.hasRange = false;
                break;
            case IsfType::Long:
                // Mit LABELS/VALUES wird daraus ein KLARTEXT-Dropdown, sonst
                // ein gewoehnlicher Ganzzahl-Zaehler.
                w.type = p.selectionLabels.isEmpty() ? ParamType::Integer
                                                  : ParamType::Selection;
                w.number = p.number;
                for (const QString& l : p.selectionLabels)
                    w.selectionLabels.push_back(l.toStdString());
                for (int v : p.selectionValues) w.selectionValues.push_back(v);
                break;
            case IsfType::Point2D:
                w.type = ParamType::Point2D;
                w.vector = p.vector;
                break;
            case IsfType::Color:
                w.type = ParamType::Color;
                w.vector = p.vector;
                break;
            default:
                w.type = ParamType::Number;
                w.number = p.number;
                break;
        }
        g.values.push_back(std::move(w));
    }
    return g;
}

/**
 * @brief Bild-Eingänge in Quellen-Zeilen des Knotens überführen
 *
 * Vorgabe je Zeile ist das **Ketten-Bild** — AVS-Konvention: nichts
 * ausgewählt heißt normale Pipeline (Entscheid Patrik S72).
 */
[[nodiscard]] inline std::vector<lumi::multieffect::IsfImageSource> asImageSources(
    const QStringList& image, const QStringList& audioWave = {},
    const QStringList& audioFft = {})
{
    namespace ic = lumi::multieffect::isffilter;
    std::vector<lumi::multieffect::IsfImageSource> out;
    const auto appendInputs = [&out](const QStringList& names, int binding) {
        for (const QString& n : names)
        {
            lumi::multieffect::IsfImageSource q;
            q.name = n.toStdString();
            q.binding = binding;
            out.push_back(std::move(q));
        }
    };
    appendInputs(image, ic::kSourceChain);
    // Audio-Eingaenge sind ebenfalls Sampler — dieselbe Liste, aber je nach
    // ISF-Typ die Waveform- oder die Spektrum-Textur.
    appendInputs(audioWave, ic::kSourceAudioWave);
    appendInputs(audioFft, ic::kSourceAudioFft);
    return out;
}

/**
 * @brief Größe eines Pass-Ziels in Pixeln
 * @param ausdruck  `WIDTH`/`HEIGHT` der Pass-Deklaration (leer = Vollbild)
 * @param vollbild  die Kantenlänge des Kettenbilds in dieser Richtung
 *
 * Geht der Ausdruck nicht auf, kommt die **volle Bildgröße** zurück: ein zu
 * großer Puffer rechnet langsamer, aber richtig — ein geratener falscher
 * lieferte stumm falsche Bilder.
 */
[[nodiscard]] inline int passSize(const std::string& expression, int fullSize,
                                     int width, int height,
                                     const QList<IsfParam>& params = {})
{
    if (expression.empty()) return fullSize;
    detail::DimensionCalculator calculator(QString::fromStdString(expression), width, height,
                                params);
    bool ok = false;
    const double v = calculator.compute(ok);
    if (!ok || !(v >= 1.0)) return fullSize;
    // Nach oben klemmen: ein Ausdruck wie `$WIDTH*100` wuerde sonst den
    // Grafikspeicher sprengen.
    return static_cast<int>(std::min(v, 8192.0));
}

}  // namespace lumi::isf
