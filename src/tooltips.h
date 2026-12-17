// SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once


#define TIPS_DURATION_MS                  5000
#define TIPS_NORMAL_POLYNOMIAL           tr( \
    "msbit-first, the most significant bit represents the coefficient of x^{n-1} and the least significant bit represents the coefficient of x^{0}.The least significant bit of which is always 1")
#define TIPS_REVERSED_POLYNOMIAL          tr( \
    "lsbit-first, the most significant bit represents the coefficient of x^{0} and the least significant bit represents the coefficient of x^{n-1}.The most significant bit of which is always 1")
#define TIPS_RECIPROCAL_POLYNOMIAL        tr( \
    "assigning the x^{i} through x^{0} coefficients of one polynomial to the x^{0} through x^{i} coefficients of a new polynomial")
#define TIPS_KOOPMAN_POLYNOMIAL           tr( \
    "msbit-first, the most significant bit represents the coefficient of x^{n} and the least significant bit represents the coefficient of x^{1}")
