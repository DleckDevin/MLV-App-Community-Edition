#ifndef _matrix_h_
#define _matrix_h_

#include <stdint.h>

/* Matrix functions for 3x3
 * Useless for most things */

enum matrix_status
{
    MATRIX_STATUS_OK = 0,
    MATRIX_STATUS_INVALID_ARGUMENT = -1,
    MATRIX_STATUS_DIVISION_BY_ZERO = -2,
    MATRIX_STATUS_SINGULAR = -3,
    MATRIX_STATUS_NONFINITE = -4
};

typedef enum matrix_status matrix_status_t;

/* The pointer arguments below must reference these fixed-size buffers. */
#define MATRIX_SIZE 9
#define MATRIX_VECTOR_SIZE 3
#define MATRIX_DIVIDER_INPUT_SIZE 18

/* Removes the 10000 dividers from Magic Lantern matrices by dividing 
 * returns doubles to outputMatrix, input to be 18 long and output 9.
 * On failure, outputMatrix is left unchanged. */
matrix_status_t matrixRemoveDividers(const int32_t * inputMatrix, double * outputMatrix);

/* Multiply 3x3 matrices - A and B. Input/output aliasing is supported.
 * On failure, outputMatrix is left unchanged. */
matrix_status_t multiplyMatrices(const double * A, const double * B, double * outputMatrix);

/* Invert a 3x3 matrix. Input/output aliasing is supported.
 * On failure, outputMatrix is left unchanged. */
matrix_status_t invertMatrix(const double * inputMatrix, double * outputMatrix);

/* Prints a matrix! */
matrix_status_t printMatrix(const double * matrix);

/* SLOW!!! V is vector, M is matrix. Aliasing is supported. */
matrix_status_t applyMatrix(double * V, const double * M);

#endif
