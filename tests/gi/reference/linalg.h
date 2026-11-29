// THE GENERATOR's TWO DENSE SOLVES, IN PLAIN C++ (GATHER-TRUTH-1 stage 0; the lead's ruling (a), 2026-11-29: no new
// third-party for a generator that is never a row). Both matrices are small (the kernel nth x nth, nth = 96; the pair's
// N = 3 n, n = 96), so the textbook methods are enough and their error is stated:
//   symmetricEigen - CYCLIC JACOBI: sweeps of plane rotations over every (p, q), p < q, each zeroing A(p, q) (the
//       stable form of Golub & Van Loan 8.5: t = sgn(theta) / (|theta| + sqrt(theta^2 + 1)), theta = (A_qq - A_pp) / 2 A_pq),
//       until the off-diagonal Frobenius norm is under kJacobiTol x the matrix's own; at most kMaxSweeps sweeps (Jacobi
//       converges quadratically: a symmetric 96 x 96 kernel takes ~8-10). Not converged in the bound: a NAMED refusal.
//   solve - Gaussian elimination with PARTIAL PIVOTING (the largest |entry| of the column below the diagonal), back
//       substitution; a pivot under kSingular x the matrix's largest |entry| is a NAMED refusal (the system is singular).
// Both refusals print their name and exit(3): a reference that cannot be computed is no reference.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace linalg {

constexpr double kJacobiTol = 1e-15;   // the off-diagonal norm's bar, relative to the matrix's Frobenius norm
constexpr int kMaxSweeps = 50;         // the sweep bound (the convergence is quadratic: ~10 are used)
constexpr double kSingular = 1e-14;    // a pivot under this x max |A| is singular in double
// THE PROOF's FLIPPED ARMS (lobe_reference --flip sweeps1 | pivot), never a production setting: the sweep bound 1 (the
// eigenpairs unconverged: a NAMED refusal) and the pivot row's sign flipped in the right-hand side's elimination (a wrong
// solve that still runs: the reproduction must catch it)
inline int gSweeps = kMaxSweeps;
inline int gPivotSign = 1;

/// A dense row-major matrix, A(i, j).
struct Matrix {
    int n = 0;
    std::vector<double> a;
    explicit Matrix(int size = 0, double diag = 0.0) : n(size), a(size_t(size) * size, 0.0)
    {
        for (int i = 0; i < n; ++i) a[size_t(i) * n + i] = diag;
    }
    double &operator()(int i, int j) { return a[size_t(i) * n + j]; }
    double operator()(int i, int j) const { return a[size_t(i) * n + j]; }
};

/// A dense vector, v(i).
struct Vector {
    std::vector<double> v;
    explicit Vector(int size = 0) : v(size_t(size), 0.0) {}
    double &operator()(int i) { return v[size_t(i)]; }
    double operator()(int i) const { return v[size_t(i)]; }
};

/// The eigenpairs of the symmetric A: values(s), vectors(a, s) = component a of the s-th unit eigenvector (unordered).
/// Returns the sweeps used (the bound gSweeps: kMaxSweeps but in the proof's flipped arm).
inline int symmetricEigen(Matrix A, Vector &values, Matrix &vectors, int sweeps = gSweeps)
{
    const int n = A.n;
    vectors = Matrix(n, 1.0);
    double norm = 0.0;
    for (double x : A.a) norm += x * x;
    norm = std::sqrt(norm);
    int used = 0;
    for (;;) {
        double off = 0.0;
        for (int p = 0; p < n; ++p)
            for (int q = p + 1; q < n; ++q) off += 2.0 * A(p, q) * A(p, q);
        if (!(std::sqrt(off) > kJacobiTol * norm)) break;
        if (used >= sweeps) {
            std::fprintf(stderr, "linalg::symmetricEigen: NOT CONVERGED - the off-diagonal norm %.3e of %.3e after %d sweeps "
                         "(the bound)\n", std::sqrt(off), norm, used);
            std::exit(3);
        }
        ++used;
        for (int p = 0; p < n; ++p)
            for (int q = p + 1; q < n; ++q) {
                const double apq = A(p, q);
                if (apq == 0.0) continue;
                const double theta = (A(q, q) - A(p, p)) / (2.0 * apq);
                const double t = (theta >= 0.0 ? 1.0 : -1.0) / (std::fabs(theta) + std::sqrt(theta * theta + 1.0));
                const double c = 1.0 / std::sqrt(t * t + 1.0), s = t * c;
                for (int k = 0; k < n; ++k) {   // A <- A J (columns p, q)
                    const double akp = A(k, p), akq = A(k, q);
                    A(k, p) = c * akp - s * akq;
                    A(k, q) = s * akp + c * akq;
                }
                for (int k = 0; k < n; ++k) {   // A <- J^T A (rows p, q)
                    const double apk = A(p, k), aqk = A(q, k);
                    A(p, k) = c * apk - s * aqk;
                    A(q, k) = s * apk + c * aqk;
                }
                A(p, q) = A(q, p) = 0.0;
                for (int k = 0; k < n; ++k) {   // V <- V J
                    const double vkp = vectors(k, p), vkq = vectors(k, q);
                    vectors(k, p) = c * vkp - s * vkq;
                    vectors(k, q) = s * vkp + c * vkq;
                }
            }
    }
    values = Vector(n);
    for (int i = 0; i < n; ++i) values(i) = A(i, i);
    return used;
}

/// x with A x = b, Gaussian elimination with partial pivoting (pivotSign -1: the proof's flipped arm, gPivotSign: the
/// pivot row's sign flipped in b's elimination).
inline Vector solve(Matrix A, Vector b, int pivotSign = gPivotSign)
{
    const int n = A.n;
    double big = 0.0;
    for (double x : A.a) big = std::fmax(big, std::fabs(x));
    for (int k = 0; k < n; ++k) {
        int piv = k;
        for (int i = k + 1; i < n; ++i)
            if (std::fabs(A(i, k)) > std::fabs(A(piv, k))) piv = i;
        if (!(std::fabs(A(piv, k)) > kSingular * big)) {
            std::fprintf(stderr, "linalg::solve: SINGULAR PIVOT - column %d's largest |entry| %.3e under %.0e x max |A| %.3e\n",
                         k, std::fabs(A(piv, k)), kSingular, big);
            std::exit(3);
        }
        if (piv != k) {
            for (int j = 0; j < n; ++j) std::swap(A(k, j), A(piv, j));
            std::swap(b(k), b(piv));
        }
        for (int i = k + 1; i < n; ++i) {
            const double f = A(i, k) / A(k, k);
            if (f == 0.0) continue;
            for (int j = k; j < n; ++j) A(i, j) -= f * A(k, j);
            b(i) -= double(pivotSign) * f * b(k);
        }
    }
    Vector x(n);
    for (int i = n - 1; i >= 0; --i) {
        double s = b(i);
        for (int j = i + 1; j < n; ++j) s -= A(i, j) * x(j);
        x(i) = s / A(i, i);
    }
    return x;
}

}   // namespace linalg
