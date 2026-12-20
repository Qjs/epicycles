#ifndef EPI_CORE_FOURIER_H
#define EPI_CORE_FOURIER_H

#include "core/types.h"

/* One epicycle: spins k turns per loop, radius r, start angle phase (radians). */
typedef struct { short k; float radius; float phase; } EpiCircle;

/* In-place radix-2 FFT; n must be a power of two. inverse scales by 1/n. */
void epi_fft(float *re, float *im, int n, bool inverse);

/* c_k = (1/S) sum_j z_j e^{-2 pi i k j / S}, k in [-S/2, S/2-1]. out has S entries,
 * sorted by radius descending (ties: smaller |k| first). S must be a power of two. */
EpiStatus epi_fourier_circles(const EpiVec2 *samples, int S, EpiCircle *out);

/* z(t) = sum_{i<n} r_i e^{i(2 pi k_i t + phase_i)}. centers (n+1 entries, may be NULL)
 * receives the chain: centers[0] = 0, centers[i+1] = centers[i] + arm i. n < 0 acts as 0. */
EpiVec2 epi_fourier_eval(const EpiCircle *c, int n, float t, EpiVec2 *centers);

#endif
