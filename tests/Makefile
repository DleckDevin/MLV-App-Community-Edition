CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra
CPPFLAGS += -I../src -I../src/mlv -I../src/processing

.PHONY: all test clean

all: audio_mlv_test lj92_boundary_test matrix_safety_test cjson_parser_safety_test

audio_mlv_test: audio_mlv_test.c ../src/mlv/audio_mlv.c
	$(CC) $(CFLAGS) $(CPPFLAGS) audio_mlv_test.c ../src/mlv/audio_mlv.c -pthread -o $@

lj92_boundary_test: lj92_boundary_test.c ../src/mlv/liblj92/lj92.c ../src/mlv/liblj92/lj92.h
	$(CC) $(CFLAGS) $(CPPFLAGS) lj92_boundary_test.c ../src/mlv/liblj92/lj92.c -o $@

matrix_safety_test: matrix_safety_test.c ../src/matrix/matrix.c ../src/matrix/matrix.h
	$(CC) $(CFLAGS) $(CPPFLAGS) matrix_safety_test.c ../src/matrix/matrix.c -lm -o $@

cjson_parser_safety_test: cjson_parser_safety_test.c ../src/mlv/mcraw/cJSON.c ../src/mlv/mcraw/cJSON.h
	$(CC) $(CFLAGS) $(CPPFLAGS) cjson_parser_safety_test.c ../src/mlv/mcraw/cJSON.c -lm -o $@

test: all
	./audio_mlv_test
	./lj92_boundary_test
	./matrix_safety_test
	./cjson_parser_safety_test

clean:
	rm -f audio_mlv_test lj92_boundary_test matrix_safety_test cjson_parser_safety_test
