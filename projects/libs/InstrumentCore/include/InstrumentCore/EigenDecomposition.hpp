/**
 * @file Eigenzerlegung.hpp
 * @brief InstrumentCore: Eigenwerte und Eigenvektoren kleiner komplexer Matrizen (Stufe 31d-7, P6 a), mit Meldung
 *        entarteter Eigenwerte (IC Lehre L11)
 *
 * Uebernommen aus IC `rechnung/gemeinsam/Eigenzerlegung.hpp` (`bb7e6d6`), die reichere Fassung der LumiViz-Datei
 * `include/loop/Eigenzerlegung.hpp` (bis S174); nur Namensraum und dieser Kopf geaendert (Instrumente_IC_Konzept.md
 * IK2-2 a, KN2 a; Uebernahme-Journal).
 *
 * Abweichung von der LumiViz-Fassung: `kleinsterAbstand` und `entartet` melden, wenn zwei Eigenwerte so nah liegen, dass das
 * Nachschaerfen ausfaellt (Abstand unter 10⁻⁸ der Groesse der Matrix) — dann sind die Eigenvektoren des Paars
 * beliebig und Ableitungen nach den Parametern rauschen (L11, Taste 84 in S163). Der Aufrufer vermeidet das durch
 * Grenzen (etwa δ ≥ 0,01 Cent).
 *
 * Fuer die Moden der Hammer-Saite je Teilton: hoechstens zwei Ebenen je Saite und drei
 * Saiten, also bis 6 × 6, allgemein komplex. Hessenberg-Form, QR mit Verschiebung nach
 * Wilkinson zur Schur-Form, die Eigenvektoren daraus, isolierte durch einen Schritt
 * inverser Iteration nachgeschaerft; die linken als Inverse der rechten. Eine schon
 * diagonale Matrix wird unveraendert uebernommen (Werte = Diagonale, Vektoren = Einheit).
 *
 * Gegen Eigen geprueft (`test_LoopKleinEigen`); in IC dazu gegen geschlossene 2 × 2-Faelle und A·v = λv.
 * Kein Qt, kein `windows.h` (IK1). Derselbe Aufruf ergibt dieselben Werte.
 *
 * Dazu `zerlegeSymmetrisch` fuer reelle symmetrische Matrizen beliebiger Groesse: zyklische Jacobi-Drehungen, bis die
 * Nebendiagonale unter 10⁻¹⁴ der Diagonale liegt (in der Summe der Quadrate 10⁻²⁸), hoechstens 100 Runden — langsam,
 * aber genau und deterministisch, bis rund 300 Zeilen. Uebernommen aus IC `rechnung/gemeinsam/Balken.hpp`/`.cpp`
 * (`bb7e6d6`) wortgleich (Instrumente_IC_Konzept.md ME2 a, Journal J23); dort tragen ihn der Balken (Klassen 4, 10),
 * die Membran (Klasse 5) und ESPRIT in der Messung (B6).
 */
#pragma once

#include <complex>
#include <cstddef>
#include <vector>

namespace lumi::core_models
{

/// So gross darf eine Matrix hoechstens sein.
/// Bis S174 in LumiViz 16; 32, damit der Luftraum mit bis zu 15 Kolben (2·(15 + 1) Zustaende) hineinpasst.
inline constexpr int kSmallMatrixMax = 32;

/// Eine kleine quadratische Matrix, zeilenweise.
struct SmallMatrix
{
    int n = 0;
    std::vector<std::complex<double>> values;

    SmallMatrix() = default;
    explicit SmallMatrix(int size) : n(size), values(static_cast<std::size_t>(size) * static_cast<std::size_t>(size)) {}

    [[nodiscard]] std::complex<double>& operator()(int row, int column)
    {
        return values[static_cast<std::size_t>(row) * static_cast<std::size_t>(n) + static_cast<std::size_t>(column)];
    }
    [[nodiscard]] const std::complex<double>& operator()(int row, int column) const
    {
        return values[static_cast<std::size_t>(row) * static_cast<std::size_t>(n) + static_cast<std::size_t>(column)];
    }
};

/// A = rechts · diag(werte) · links.
struct EigenDecomposition
{
    std::vector<std::complex<double>> values;
    /// Spalte m: der Eigenvektor zu `werte[m]`, euklidisch auf 1 gebracht.
    SmallMatrix right;
    /// Zeile m: der linke Eigenvektor, so dass `links · rechts` die Einheit ist (die Inverse von `rechts`).
    SmallMatrix left;
    /// Falsch, wenn die QR-Iteration nicht zusammenlief oder `rechts` nicht umkehrbar war (eine
    /// defekte Matrix) — die Werte sind dann nur genaehert.
    bool complete = true;
    /// Der kleinste Abstand zweier Eigenwerte, bezogen auf die Groesse der Matrix (Frobenius-Norm); unendlich bei
    /// einer diagonalen oder 1 × 1-Matrix.
    double smallestDistance = 0.0;
    /// Wahr, wenn ein Eigenwert so nah an einem anderen liegt, dass das Nachschaerfen ausfiel (L11).
    bool degenerate = false;
};

/// Unter diesem Abstand (gegen die Groesse der Matrix) gelten zwei Eigenwerte als entartet (wie im Vorbild:
/// dort faellt das Nachschaerfen aus).
inline constexpr double kDegenerateDistance = 1e-8;

/// Die Eigenzerlegung von `a` (1 … `kKleineMatrixMax`). Eine leere Matrix gibt eine leere Zerlegung.
[[nodiscard]] EigenDecomposition decomposeSmall(const SmallMatrix& a);

/// Die Eigenzerlegung einer reellen symmetrischen Matrix (n × n, zeilenweise): Werte aufsteigend, Spalte j von
/// `vektoren` (zeilenweise n × n) gehoert zu `werte[j]`, euklidisch auf 1.
struct SymmetricDecomposition
{
    std::vector<double> values;
    std::vector<double> vectors;
    bool complete = true;
};
[[nodiscard]] SymmetricDecomposition decomposeSymmetric(int n, std::vector<double> a);

}  // namespace lumi::kern
