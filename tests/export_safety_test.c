#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L

#include "../src/mlv/atomic_output.h"

#include <assert.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void path_join(char *output, size_t capacity, const char *directory, const char *name)
{
    assert(snprintf(output, capacity, "%s/%s", directory, name) < (int)capacity);
}

static void write_text(const char *path, const char *text)
{
    FILE *stream = fopen(path, "wb");
    assert(stream);
    assert(fwrite(text, 1, strlen(text), stream) == strlen(text));
    assert(fclose(stream) == 0);
}

static void read_text(const char *path, char *output, size_t capacity)
{
    FILE *stream = fopen(path, "rb");
    assert(stream);
    const size_t size = fread(output, 1, capacity - 1, stream);
    assert(!ferror(stream));
    output[size] = '\0';
    assert(fclose(stream) == 0);
}

static int has_temporary_files(const char *directory)
{
    DIR *stream = opendir(directory);
    assert(stream);
    struct dirent *entry;
    int found = 0;
    while ((entry = readdir(stream)))
        if (strstr(entry->d_name, ".tmp-") != NULL) found = 1;
    assert(closedir(stream) == 0);
    return found;
}

int main(void)
{
    char directory_template[] = "/tmp/mlv-export-safety-XXXXXX";
    char *directory = mkdtemp(directory_template);
    assert(directory);

    char fresh[PATH_MAX], existing[PATH_MAX], link_source[PATH_MAX], hard_link[PATH_MAX], failure[PATH_MAX];
    path_join(fresh, sizeof(fresh), directory, "fresh.bin");
    path_join(existing, sizeof(existing), directory, "existing.bin");
    path_join(link_source, sizeof(link_source), directory, "link-source.bin");
    path_join(hard_link, sizeof(hard_link), directory, "hard-link.bin");
    path_join(failure, sizeof(failure), directory, "failure.bin");

    const char replacement[] = "replacement";
    const output_part_t replacement_part = { replacement, sizeof(replacement) - 1 };
    assert(write_atomic_output(fresh, &replacement_part, 1) == 0);
    char contents[64];
    read_text(fresh, contents, sizeof(contents));
    assert(strcmp(contents, replacement) == 0);

    write_text(existing, "original");
    assert(write_atomic_output(existing, &replacement_part, 1) == 0);
    read_text(existing, contents, sizeof(contents));
    assert(strcmp(contents, replacement) == 0);

    write_text(link_source, "source");
    assert(symlink(link_source, hard_link) == 0);
    assert(write_atomic_output(hard_link, &replacement_part, 1) == 1);
    read_text(link_source, contents, sizeof(contents));
    assert(strcmp(contents, "source") == 0);

    write_text(link_source, "source");
    unlink(hard_link);
    assert(link(link_source, hard_link) == 0);
    assert(write_atomic_output(hard_link, &replacement_part, 1) == 0);
    read_text(link_source, contents, sizeof(contents));
    assert(strcmp(contents, "source") == 0);
    read_text(hard_link, contents, sizeof(contents));
    assert(strcmp(contents, replacement) == 0);

    write_text(failure, "preserve");
    const output_part_t failure_part = { NULL, 1 };
    assert(write_atomic_output(failure, &failure_part, 1) == 1);
    read_text(failure, contents, sizeof(contents));
    assert(strcmp(contents, "preserve") == 0);
    assert(!has_temporary_files(directory));

    unlink(fresh);
    unlink(existing);
    unlink(link_source);
    unlink(hard_link);
    unlink(failure);
    assert(rmdir(directory) == 0);
    return 0;
}

#else

int main(void)
{
    return 0;
}

#endif
