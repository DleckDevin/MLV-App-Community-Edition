/* Generates an Info.plist file for the app. */

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define DEFAULT_OUTPUT "info.plist"
#define DEFAULT_VERSION "1.16.0"
#define BUNDLE_IDENTIFIER "org.magiclantern.mlvapp"
#define ICON_FILE "MLVAPP.icns"
#define MINIMUM_SYSTEM_VERSION "10.10"

static int write_text(FILE *stream, const char *text)
{
    return fputs(text, stream) != EOF;
}

static int write_xml_text(FILE *stream, const char *text)
{
    const unsigned char *cursor = (const unsigned char *)text;

    while (*cursor != '\0')
    {
        const char *replacement = NULL;

        switch (*cursor)
        {
            case '&': replacement = "&amp;"; break;
            case '<': replacement = "&lt;"; break;
            case '>': replacement = "&gt;"; break;
            case '"': replacement = "&quot;"; break;
            case '\'': replacement = "&apos;"; break;
            case '\t':
            case '\n':
            case '\r':
                break;
            default:
                if (*cursor < 0x20)
                {
                    return 0;
                }
                break;
        }

        if (replacement != NULL)
        {
            if (!write_text(stream, replacement))
            {
                return 0;
            }
        }
        else if (fputc(*cursor, stream) == EOF)
        {
            return 0;
        }

        ++cursor;
    }

    return 1;
}

static int write_string_property(FILE *stream, const char *key, const char *value)
{
    return write_text(stream, "    <key>") &&
           write_text(stream, key) &&
           write_text(stream, "</key>\n    <string>") &&
           write_xml_text(stream, value) &&
           write_text(stream, "</string>\n");
}

static int write_boolean_property(FILE *stream, const char *key, int value)
{
    return write_text(stream, "    <key>") &&
           write_text(stream, key) &&
           write_text(stream, "</key>\n    <") &&
           write_text(stream, value ? "true" : "false") &&
           write_text(stream, "/>\n");
}

static int write_plist(FILE *stream, const char *app_name, const char *version, const char *build_version)
{
    if (!write_text(stream,
                    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                    "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
                    "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
                    "<plist version=\"1.0\">\n"
                    "<dict>\n") ||
        !write_string_property(stream, "CFBundleDisplayName", app_name) ||
        !write_string_property(stream, "CFBundleExecutable", app_name) ||
        !write_string_property(stream, "CFBundleIdentifier", BUNDLE_IDENTIFIER) ||
        !write_string_property(stream, "CFBundleInfoDictionaryVersion", "6.0") ||
        !write_string_property(stream, "CFBundleName", app_name) ||
        !write_string_property(stream, "CFBundlePackageType", "APPL") ||
        !write_string_property(stream, "CFBundleShortVersionString", version) ||
        !write_string_property(stream, "CFBundleVersion", build_version) ||
        !write_string_property(stream, "LSMinimumSystemVersion", MINIMUM_SYSTEM_VERSION) ||
        !write_string_property(stream, "CFBundleIconFile", ICON_FILE) ||
        !write_boolean_property(stream, "LSUIElement", 0) ||
        !write_boolean_property(stream, "NSHighResolutionCapable", 1) ||
        !write_string_property(stream,
                               "NSHumanReadableCopyright",
                               "© 2017 Creators Of MLV App") ||
        !write_text(stream,
                    "    <key>CFBundleDocumentTypes</key>\n"
                    "    <array>\n"
                    "        <dict>\n"
                    "            <key>CFBundleTypeExtensions</key>\n"
                    "            <array>\n"
                    "                <string>mlv</string>\n"
                    "                <string>MLV</string>\n"
                    "            </array>\n"
                    "            <key>CFBundleTypeIconFile</key>\n"
                    "            <string>MLVAPP.icns</string>\n"
                    "            <key>CFBundleTypeName</key>\n"
                    "            <string>Magic Lantern Video</string>\n"
                    "            <key>CFBundleTypeRole</key>\n"
                    "            <string>Viewer</string>\n"
                    "        </dict>\n"
                    "    </array>\n"
                    "</dict>\n"
                    "</plist>\n"))
    {
        return 0;
    }

    return ferror(stream) == 0;
}

static int make_bundle_version(const char *version, char *output, size_t output_size)
{
    size_t version_length = strcspn(version, "-+");
    size_t component_count = 1;
    size_t component_length = 0;
    size_t index;

    if (version_length == 0 || version_length >= output_size)
    {
        return 0;
    }

    for (index = 0; index < version_length; ++index)
    {
        if (version[index] == '.')
        {
            if (component_length == 0 || component_count == 3)
            {
                return 0;
            }
            ++component_count;
            component_length = 0;
        }
        else if (version[index] >= '0' && version[index] <= '9')
        {
            ++component_length;
            if (component_length > 4)
            {
                return 0;
            }
        }
        else
        {
            return 0;
        }
    }

    if (component_length == 0)
    {
        return 0;
    }

    memcpy(output, version, version_length);
    output[version_length] = '\0';
    return 1;
}

static void print_usage(const char *program)
{
    fprintf(stderr, "usage: %s APP_NAME [VERSION] [OUTPUT]\n", program);
}

int main(int argc, char *argv[])
{
    const char *app_name;
    const char *version;
    const char *output_path;
    const char *environment_version;
    const char *environment_build_version;
    char build_version[64];
    size_t temporary_path_length;
    char *temporary_path;
    FILE *info_plist;
    int close_status;

    if (argc < 2 || argc > 4 || argv[1][0] == '\0')
    {
        print_usage(argv[0]);
        return EXIT_FAILURE;
    }

    app_name = argv[1];
    environment_version = getenv("MLVAPP_VERSION");
    version = argc >= 3 ? argv[2] : environment_version;
    if (version == NULL || version[0] == '\0')
    {
        version = DEFAULT_VERSION;
    }
    environment_build_version = getenv("MLVAPP_BUILD_VERSION");
    if (environment_build_version != NULL && environment_build_version[0] != '\0')
    {
        if (!make_bundle_version(environment_build_version, build_version, sizeof(build_version)))
        {
            fprintf(stderr, "%s: invalid MLVAPP_BUILD_VERSION: %s\n", argv[0], environment_build_version);
            return EXIT_FAILURE;
        }
    }
    else if (!make_bundle_version(version, build_version, sizeof(build_version)))
    {
        fprintf(stderr, "%s: invalid version for CFBundleVersion: %s\n", argv[0], version);
        return EXIT_FAILURE;
    }

    output_path = argc >= 4 ? argv[3] : DEFAULT_OUTPUT;

    if (output_path[0] == '\0')
    {
        fprintf(stderr, "%s: output path must not be empty\n", argv[0]);
        return EXIT_FAILURE;
    }

    temporary_path_length = strlen(output_path) + 32;
    temporary_path = malloc(temporary_path_length);
    if (temporary_path == NULL)
    {
        fprintf(stderr, "%s: could not allocate output path: %s\n", argv[0], strerror(errno));
        return EXIT_FAILURE;
    }

    if (snprintf(temporary_path,
                 temporary_path_length,
                 "%s.tmp.%ld",
                 output_path,
                 (long)getpid()) < 0)
    {
        fprintf(stderr, "%s: could not create temporary output path\n", argv[0]);
        free(temporary_path);
        return EXIT_FAILURE;
    }

    info_plist = fopen(temporary_path, "wb");
    if (info_plist == NULL)
    {
        fprintf(stderr, "%s: could not open %s: %s\n", argv[0], temporary_path, strerror(errno));
        free(temporary_path);
        return EXIT_FAILURE;
    }

    if (!write_plist(info_plist, app_name, version, build_version))
    {
        fprintf(stderr, "%s: could not write %s\n", argv[0], temporary_path);
        fclose(info_plist);
        remove(temporary_path);
        free(temporary_path);
        return EXIT_FAILURE;
    }

    close_status = fclose(info_plist);
    if (close_status != 0)
    {
        fprintf(stderr, "%s: could not close %s: %s\n", argv[0], temporary_path, strerror(errno));
        remove(temporary_path);
        free(temporary_path);
        return EXIT_FAILURE;
    }

    if (rename(temporary_path, output_path) != 0)
    {
        fprintf(stderr,
                "%s: could not replace %s: %s\n",
                argv[0],
                output_path,
                strerror(errno));
        remove(temporary_path);
        free(temporary_path);
        return EXIT_FAILURE;
    }

    free(temporary_path);
    return EXIT_SUCCESS;
}
