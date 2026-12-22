/* Basic matrix functions for 3x3 matrices */
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "matrix.h"

/* Very uzeful diagonal flip feature */
static uint8_t diagonal_flip[9] = { 0, 3, 6, 1, 4, 7, 2, 5, 8 };
/* Makes it like a function */
#define diag_flip(X) diagonal_flip[(X)]

static int matrix_value_is_finite(double value)
{
#if DBL_MANT_DIG == 53 && DBL_MAX_EXP == 1024
    uint64_t bits;
    memcpy(&bits, &value, sizeof(bits));
    return (bits & UINT64_C(0x7ff0000000000000)) != UINT64_C(0x7ff0000000000000);
#else
    return isfinite(value) != 0;
#endif
}

static int matrix_is_finite(const double * values, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        if (!matrix_value_is_finite(values[i])) return 0;
    }

    return 1;
}

/* Removes the 10000 dividers from ML matrices - returns doubles */
matrix_status_t matrixRemoveDividers(const int32_t * inputMatrix, double * outputMatrix)
{
    if (inputMatrix == NULL || outputMatrix == NULL)
        return MATRIX_STATUS_INVALID_ARGUMENT;

    double result[MATRIX_SIZE];
    for (size_t i = 0; i < MATRIX_DIVIDER_INPUT_SIZE / 2; ++i) /* Divide term by the following term */
    {
        int32_t denominator = inputMatrix[2 * i + 1];
        if (denominator == 0) return MATRIX_STATUS_DIVISION_BY_ZERO;
        result[i] = (double)inputMatrix[2 * i] / (double)denominator;
    }

    memmove(outputMatrix, result, sizeof(result));
    return MATRIX_STATUS_OK;
}

/* Multiplies matrices A and B to outputMatrix */
matrix_status_t multiplyMatrices(const double * A, const double * B, double * outputMatrix)
{
    if (A == NULL || B == NULL || outputMatrix == NULL)
        return MATRIX_STATUS_INVALID_ARGUMENT;
    if (!matrix_is_finite(A, MATRIX_SIZE) || !matrix_is_finite(B, MATRIX_SIZE))
        return MATRIX_STATUS_NONFINITE;

    double result[MATRIX_SIZE] = {
        A[0] * B[0] + A[1] * B[3] + A[2] * B[6],
        A[0] * B[1] + A[1] * B[4] + A[2] * B[7],
        A[0] * B[2] + A[1] * B[5] + A[2] * B[8],
        A[3] * B[0] + A[4] * B[3] + A[5] * B[6],
        A[3] * B[1] + A[4] * B[4] + A[5] * B[7],
        A[3] * B[2] + A[4] * B[5] + A[5] * B[8],
        A[6] * B[0] + A[7] * B[3] + A[8] * B[6],
        A[6] * B[1] + A[7] * B[4] + A[8] * B[7],
        A[6] * B[2] + A[7] * B[5] + A[8] * B[8]
    };

    if (!matrix_is_finite(result, MATRIX_SIZE))
        return MATRIX_STATUS_NONFINITE;

    memmove(outputMatrix, result, sizeof(result));
    return MATRIX_STATUS_OK;
}

matrix_status_t invertMatrix(const double * inputMatrix, double * outputMatrix)
{
    if (inputMatrix == NULL || outputMatrix == NULL)
        return MATRIX_STATUS_INVALID_ARGUMENT;
    if (!matrix_is_finite(inputMatrix, MATRIX_SIZE))
        return MATRIX_STATUS_NONFINITE;

    double result[MATRIX_SIZE];
    for (int y = 0; y < MATRIX_VECTOR_SIZE; ++y)
    {
        for (int x = 0; x < MATRIX_VECTOR_SIZE; ++x)
        {
            /* Determenant locations for 2 x 2 */
            int dX[2] = { (x + 1) % MATRIX_VECTOR_SIZE, (x + 2) % MATRIX_VECTOR_SIZE };
            int dY[2] = {
                MATRIX_VECTOR_SIZE * ((y + 1) % MATRIX_VECTOR_SIZE),
                MATRIX_VECTOR_SIZE * ((y + 2) % MATRIX_VECTOR_SIZE)
            };

            result[diag_flip(y * MATRIX_VECTOR_SIZE + x)] =
            (   /* Determinant caluclation 2 x 2 */
                  inputMatrix[dY[0] + dX[0]] 
                * inputMatrix[dY[1] + dX[1]]
                - inputMatrix[dY[0] + dX[1]] 
                * inputMatrix[dY[1] + dX[0]]
            );
        }
    }

    if (!matrix_is_finite(result, MATRIX_SIZE))
        return MATRIX_STATUS_NONFINITE;

    /* Calculate whole matrix determinant */
    double raw_determinant =
          inputMatrix[0] * ( inputMatrix[8] * inputMatrix[4] - inputMatrix[7] * inputMatrix[5] )
        - inputMatrix[3] * ( inputMatrix[8] * inputMatrix[1] - inputMatrix[7] * inputMatrix[2] )
        + inputMatrix[6] * ( inputMatrix[5] * inputMatrix[1] - inputMatrix[4] * inputMatrix[2] );

    if (!matrix_value_is_finite(raw_determinant)) return MATRIX_STATUS_NONFINITE;
    if (raw_determinant == 0.0) return MATRIX_STATUS_SINGULAR;

    double determinant = 1.0 / raw_determinant;
    if (!matrix_value_is_finite(determinant)) return MATRIX_STATUS_NONFINITE;

    /* Multiply all elements by the determinant */
    for (size_t i = 0; i < MATRIX_SIZE; ++i) result[i] *= determinant;
    if (!matrix_is_finite(result, MATRIX_SIZE))
        return MATRIX_STATUS_NONFINITE;

    memmove(outputMatrix, result, sizeof(result));
    return MATRIX_STATUS_OK;
}

matrix_status_t printMatrix(const double * matrix)
{
    if (matrix == NULL) return MATRIX_STATUS_INVALID_ARGUMENT;

#ifndef STDOUT_SILENT
    for (int i = 0; i < MATRIX_SIZE; i += MATRIX_VECTOR_SIZE)
        printf("[ %.4f, %.4f, %.4f ]\n", matrix[i], matrix[i+1], matrix[i+2]);
#else
    (void)matrix; //hide warning
#endif

    return MATRIX_STATUS_OK;
}

/* SLOW, V is vector, M is matrix */
matrix_status_t applyMatrix(double * V, const double * M)
{
    if (V == NULL || M == NULL)
        return MATRIX_STATUS_INVALID_ARGUMENT;
    if (!matrix_is_finite(V, MATRIX_VECTOR_SIZE) || !matrix_is_finite(M, MATRIX_SIZE))
        return MATRIX_STATUS_NONFINITE;

    double matrix[MATRIX_SIZE];
    double result[MATRIX_VECTOR_SIZE];
    memmove(matrix, M, sizeof(matrix));

    double V0 = V[0], V1 = V[1], V2 = V[2];
    result[0] = matrix[0] * V0 + matrix[1] * V1 + matrix[2] * V2;
    result[1] = matrix[3] * V0 + matrix[4] * V1 + matrix[5] * V2;
    result[2] = matrix[6] * V0 + matrix[7] * V1 + matrix[8] * V2;
    if (!matrix_is_finite(result, MATRIX_VECTOR_SIZE))
        return MATRIX_STATUS_NONFINITE;

    memmove(V, result, sizeof(result));
    return MATRIX_STATUS_OK;
}
