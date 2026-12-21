#ifndef MLV_ATOMIC_OUTPUT_H
#define MLV_ATOMIC_OUTPUT_H

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif

typedef struct {
    const void *data;
    size_t size;
} output_part_t;

#ifdef _WIN32
static int atomic_output_is_reparse_point(const char *path)
{
    const DWORD attributes = GetFileAttributesA(path);
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}
#endif

static int write_atomic_output(const char *path, const output_part_t *parts, size_t count)
{
    size_t capacity = strlen(path) + 48;
    char *temporary = malloc(capacity);
    if (!temporary) return 1;
    int descriptor = -1;
#ifdef _WIN32
    if (atomic_output_is_reparse_point(path))
    {
        free(temporary);
        return 1;
    }
    unsigned long process = GetCurrentProcessId();
#else
    unsigned long process = (unsigned long)getpid();
    struct stat existing;
    int replacing = lstat(path, &existing) == 0;
    if (replacing && !S_ISREG(existing.st_mode))
    {
        free(temporary);
        return 1;
    }
#endif
    for (unsigned attempt = 0; attempt < 16; ++attempt)
    {
        snprintf(temporary, capacity, "%s.tmp-%lu-%u", path, process, attempt);
#ifdef _WIN32
        descriptor = _open(temporary, _O_CREAT | _O_EXCL | _O_WRONLY | _O_BINARY | _O_NOINHERIT, _S_IREAD | _S_IWRITE);
#else
        descriptor = open(temporary, O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, replacing ? existing.st_mode & 0777 : 0666);
#endif
        if (descriptor >= 0 || errno != EEXIST) break;
    }
    if (descriptor < 0)
    {
        free(temporary);
        return 1;
    }
#ifdef _WIN32
    FILE *stream = _fdopen(descriptor, "wb");
    if (!stream) _close(descriptor);
#else
    FILE *stream = fdopen(descriptor, "wb");
    if (!stream) close(descriptor);
#endif
    int failed = !stream;
    for (size_t index = 0; !failed && index < count; ++index)
    {
        if (parts[index].size)
            failed = !parts[index].data || fwrite(parts[index].data, 1, parts[index].size, stream) != parts[index].size;
    }
    if (stream && fclose(stream)) failed = 1;
    if (!failed)
    {
#ifdef _WIN32
        failed = !MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING);
#else
        failed = rename(temporary, path) != 0;
#endif
    }
    if (failed) remove(temporary);
    free(temporary);
    return failed;
}

#endif
