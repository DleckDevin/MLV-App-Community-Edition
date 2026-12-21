CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra
CPPFLAGS += -I../src -I../src/mlv -I../src/processing

.PHONY: all test clean

all: audio_mlv_test

audio_mlv_test: audio_mlv_test.c ../src/mlv/audio_mlv.c
	$(CC) $(CFLAGS) $(CPPFLAGS) audio_mlv_test.c ../src/mlv/audio_mlv.c -pthread -o $@

test: audio_mlv_test
	./audio_mlv_test

clean:
	rm -f audio_mlv_test
