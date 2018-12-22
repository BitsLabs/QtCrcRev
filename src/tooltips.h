#ifndef TOOLTIPS_H
#define TOOLTIPS_H

#define TIPS_DURATION_MS                  5000
#define TIPS_IGNORE_WS_YES_BUTTON         tr("Ignore all white spaces, including tab spaces in the text")
#define TIPS_IGNORE_WS_NO_BUTTON          tr("Keep all white spaces, including tab spaces untouched in the text")
#define TIPS_VIEW_HEX_ASCII_YES_BUTTON    tr("Show text in both HEX and ASCII format")
#define TIPS_VIEW_HEX_ASCII_NO_BUTTON     tr("Show text in original format")
#define TIPS_NORMAL_POLYNOMIMAL           tr( \
    "msbit-first, the most significant bit represents the coefficient of x^{n-1} and the least significant bit represents the coefficient of x^{0}.The least significant bit of which is always 1")
#define TIPS_REVERSED_POLYNOMIAL          tr( \
    "lsbit-first, the most significant bit represents the coefficient of x^{0} and the least significant bit represents the coefficient of x^{n-1}.The most significant bit of which is always 1")
#define TIPS_RECIPROCAL_POLYNOMIAL        tr( \
    "assigning the x^{i} through x^{0} coefficients of one polynomial to the x^{0} through x^{i} coefficients of a new polynomial")
#define TIPS_KOOPMAN_POLYNOMIAL           tr( \
    "msbit-first, the most significant bit represents the coefficient of x^{n} and the least significant bit represents the coefficient of x^{1}")

#endif // TOOLTIPS_H
