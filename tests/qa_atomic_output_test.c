#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/mlv/atomic_output.h"

static void write_file(const char *path, const char *data)
{
    FILE *file = fopen(path, "wb");
    assert(file);
    assert(fwrite(data, 1, strlen(data), file) == strlen(data));
    assert(!fclose(file));
}

static void read_file(const char *path, char *data, size_t size)
{
    FILE *file = fopen(path, "rb");
    assert(file);
    size_t used = fread(data, 1, size - 1, file);
    assert(!ferror(file));
    data[used] = '\0';
    assert(!fclose(file));
}

int main(void)
{
    char directory[] = "/tmp/mlvapp-atomic-XXXXXX";
    assert(mkdtemp(directory));

    char output[4096];
    assert(snprintf(output, sizeof(output), "%s/output.bin", directory) > 0);
    write_file(output, "old");

    const char prefix[] = "new";
    const char suffix[] = " output";
    output_part_t parts[] = {
        { prefix, sizeof(prefix) - 1 },
        { suffix, sizeof(suffix) - 1 }
    };
    assert(write_atomic_output(output, parts, 2) == 0);

    char contents[64];
    read_file(output, contents, sizeof(contents));
    assert(!strcmp(contents, "new output"));

    const char replacement[] = "preserved";
    output_part_t failing[] = {
        { replacement, sizeof(replacement) - 1 },
        { NULL, 1 }
    };
    assert(write_atomic_output(output, failing, 2) != 0);
    read_file(output, contents, sizeof(contents));
    assert(!strcmp(contents, "new output"));

    char directory_target[4096];
    assert(snprintf(directory_target, sizeof(directory_target), "%s/directory", directory) > 0);
    assert(!mkdir(directory_target, 0700));
    assert(write_atomic_output(directory_target, parts, 2) != 0);

    char symlink_target[4096];
    char symlink_path[4096];
    assert(snprintf(symlink_target, sizeof(symlink_target), "%s/real.bin", directory) > 0);
    assert(snprintf(symlink_path, sizeof(symlink_path), "%s/link.bin", directory) > 0);
    write_file(symlink_target, "link target");
    assert(!symlink(symlink_target, symlink_path));
    assert(write_atomic_output(symlink_path, parts, 2) != 0);
    read_file(symlink_target, contents, sizeof(contents));
    assert(!strcmp(contents, "link target"));

    assert(!unlink(symlink_path));
    assert(!unlink(symlink_target));
    assert(!unlink(output));
    assert(!rmdir(directory_target));
    assert(!rmdir(directory));
    return 0;
}
