#include <assert.h>
#include <float.h>
#include <math.h>
#include <string.h>

#include "../src/matrix/matrix.h"

static void assert_matrix_close(const double * actual, const double * expected, double tolerance)
{
    for (int i = 0; i < MATRIX_SIZE; ++i)
        assert(fabs(actual[i] - expected[i]) <= tolerance);
}

static void assert_vector_close(const double * actual, const double * expected, double tolerance)
{
    for (int i = 0; i < MATRIX_VECTOR_SIZE; ++i)
        assert(fabs(actual[i] - expected[i]) <= tolerance);
}

static void assert_matrix_unchanged(const double * actual, const double * expected)
{
    assert(memcmp(actual, expected, MATRIX_SIZE * sizeof(double)) == 0);
}

int main(void)
{
    double matrix_output[MATRIX_SIZE] = { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0 };
    int32_t divider_input[MATRIX_DIVIDER_INPUT_SIZE] = {
        1, 1, 2, 1, 3, 1, 4, 1, 5, 1, 6, 1, 7, 1, 8, 1, 9, 1
    };
    double divider_output[MATRIX_SIZE];

    assert(matrixRemoveDividers(NULL, divider_output) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(matrixRemoveDividers(divider_input, NULL) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(matrixRemoveDividers(divider_input, divider_output) == MATRIX_STATUS_OK);
    for (int i = 0; i < MATRIX_SIZE; ++i) assert(divider_output[i] == (double)i + 1.0);

    double divider_sentinel[MATRIX_SIZE];
    memcpy(divider_sentinel, divider_output, sizeof(divider_sentinel));
    divider_input[5] = 0;
    assert(matrixRemoveDividers(divider_input, divider_output) == MATRIX_STATUS_DIVISION_BY_ZERO);
    assert_matrix_unchanged(divider_output, divider_sentinel);
    divider_input[5] = 1;

    const double identity[MATRIX_SIZE] = {
        1.0, 0.0, 0.0,
        0.0, 1.0, 0.0,
        0.0, 0.0, 1.0
    };
    const double source[MATRIX_SIZE] = {
        4.0, 7.0, 2.0,
        3.0, 6.0, 1.0,
        2.0, 5.0, 1.0
    };
    double product[MATRIX_SIZE];

    assert(multiplyMatrices(NULL, identity, product) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(multiplyMatrices(identity, NULL, product) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(multiplyMatrices(identity, identity, NULL) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(multiplyMatrices(source, identity, product) == MATRIX_STATUS_OK);
    assert_matrix_close(product, source, 0.0);

    double multiply_alias[MATRIX_SIZE];
    memcpy(multiply_alias, source, sizeof(multiply_alias));
    assert(multiplyMatrices(multiply_alias, identity, multiply_alias) == MATRIX_STATUS_OK);
    assert_matrix_close(multiply_alias, source, 0.0);
    memcpy(multiply_alias, source, sizeof(multiply_alias));
    assert(multiplyMatrices(identity, multiply_alias, multiply_alias) == MATRIX_STATUS_OK);
    assert_matrix_close(multiply_alias, source, 0.0);

    double nonfinite_matrix[MATRIX_SIZE];
    memcpy(nonfinite_matrix, source, sizeof(nonfinite_matrix));
    nonfinite_matrix[4] = NAN;
    memcpy(matrix_output, source, sizeof(matrix_output));
    assert(multiplyMatrices(nonfinite_matrix, identity, matrix_output) == MATRIX_STATUS_NONFINITE);
    assert_matrix_unchanged(matrix_output, source);

    double overflowing_matrix[MATRIX_SIZE] = { 0.0 };
    overflowing_matrix[0] = DBL_MAX;
    double overflow_factor[MATRIX_SIZE] = { 0.0 };
    overflow_factor[0] = 2.0;
    memcpy(matrix_output, source, sizeof(matrix_output));
    assert(multiplyMatrices(overflowing_matrix, overflow_factor, matrix_output) == MATRIX_STATUS_NONFINITE);
    assert_matrix_unchanged(matrix_output, source);

    double inverse[MATRIX_SIZE];
    assert(invertMatrix(NULL, inverse) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(invertMatrix(source, NULL) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(invertMatrix(identity, inverse) == MATRIX_STATUS_OK);
    assert_matrix_close(inverse, identity, 0.0);

    double inverse_alias[MATRIX_SIZE];
    memcpy(inverse_alias, source, sizeof(inverse_alias));
    assert(invertMatrix(inverse_alias, inverse_alias) == MATRIX_STATUS_OK);
    assert(multiplyMatrices(source, inverse_alias, product) == MATRIX_STATUS_OK);
    assert_matrix_close(product, identity, 1e-12);

    const double singular[MATRIX_SIZE] = {
        1.0, 2.0, 3.0,
        2.0, 4.0, 6.0,
        7.0, 8.0, 9.0
    };
    memcpy(matrix_output, source, sizeof(matrix_output));
    assert(invertMatrix(singular, matrix_output) == MATRIX_STATUS_SINGULAR);
    assert_matrix_unchanged(matrix_output, source);

    memcpy(matrix_output, source, sizeof(matrix_output));
    assert(invertMatrix(nonfinite_matrix, matrix_output) == MATRIX_STATUS_NONFINITE);
    assert_matrix_unchanged(matrix_output, source);

    double vector_and_matrix[MATRIX_SIZE] = {
        1.0, 2.0, 3.0,
        4.0, 5.0, 6.0,
        7.0, 8.0, 9.0
    };
    const double expected_vector[MATRIX_VECTOR_SIZE] = { 14.0, 32.0, 50.0 };
    assert(applyMatrix(NULL, identity) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(applyMatrix(vector_and_matrix, NULL) == MATRIX_STATUS_INVALID_ARGUMENT);
    assert(applyMatrix(vector_and_matrix, vector_and_matrix) == MATRIX_STATUS_OK);
    assert_vector_close(vector_and_matrix, expected_vector, 0.0);
    assert(vector_and_matrix[3] == 4.0);
    assert(vector_and_matrix[8] == 9.0);
    assert(printMatrix(NULL) == MATRIX_STATUS_INVALID_ARGUMENT);

    return 0;
}
