#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/mlv/mcraw/cJSON.h"

static size_t allocation_count;
static size_t free_count;
static size_t fail_after;

static void *fixture_malloc(size_t size)
{
    void *allocation;

    if (allocation_count >= fail_after)
    {
        return NULL;
    }

    allocation = malloc(size);
    if (allocation != NULL)
    {
        allocation_count++;
    }
    return allocation;
}

static void fixture_free(void *pointer)
{
    if (pointer != NULL)
    {
        free_count++;
    }
    free(pointer);
}

static void expect_parse_failure(const char *json)
{
    const char *parse_end = NULL;
    cJSON *item = cJSON_ParseWithLengthOpts(json, strlen(json), &parse_end, 0);

    assert(item == NULL);
    assert(parse_end >= json);
    assert(parse_end <= json + strlen(json));
}

static void test_malformed_inputs(void)
{
    static const char *const malformed[] = {
        "\"unterminated",
        "\"bad\\q\"",
        "\"bad\nstring\"",
        "\"\\uD800\"",
        "01",
        "1.",
        "1e",
        "-",
        "[1,]",
        "{\"x\":}",
        "{\"x\" 1}",
        "{\"x\":1",
        "["
    };
    size_t index;

    for (index = 0; index < sizeof(malformed) / sizeof(malformed[0]); index++)
    {
        expect_parse_failure(malformed[index]);
    }
}

static void test_error_pointer_without_error(void)
{
    cJSON *item = cJSON_Parse("null");

    assert(item != NULL);
    cJSON_Delete(item);
    assert(cJSON_GetErrorPtr() == NULL);
    assert(cJSON_Parse(NULL) == NULL);
    assert(cJSON_GetErrorPtr() == NULL);
}

static void test_bounded_input(void)
{
    static const char json[] = "{\"width\":4,\"height\":2}";
    cJSON *item = cJSON_ParseWithLength(json, sizeof(json) - 1);

    assert(item != NULL);
    assert(cJSON_GetObjectItemCaseSensitive(item, "width")->valueint == 4);
    cJSON_Delete(item);
}

static void test_depth_limit(void)
{
    const size_t depth = (size_t)CJSON_NESTING_LIMIT + 1;
    const size_t length = depth * 2;
    char *json = (char *)malloc(length + 1);
    cJSON *item;
    size_t index;

    assert(json != NULL);
    for (index = 0; index < depth; index++)
    {
        json[index] = '[';
        json[depth + index] = ']';
    }
    json[length] = '\0';

    item = cJSON_ParseWithLength(json, length);
    assert(item == NULL);
    free(json);
}

static void test_duplicate_keys_remain_deterministic(void)
{
    cJSON *item = cJSON_Parse("{\"value\":1,\"value\":2}");
    cJSON *value;

    assert(item != NULL);
    assert(cJSON_GetArraySize(item) == 2);
    value = cJSON_GetObjectItemCaseSensitive(item, "value");
    assert(value != NULL);
    assert(value->valueint == 1);
    cJSON_Delete(item);
}

static void test_allocation_failure_cleanup(void)
{
    static const char json[] =
        "{\"outer\":[1,2,{\"name\":\"camera\",\"values\":[true,false,null]}]}";
    cJSON_Hooks hooks = { fixture_malloc, fixture_free };
    size_t failure_point;

    for (failure_point = 0; failure_point < 32; failure_point++)
    {
        allocation_count = 0;
        free_count = 0;
        fail_after = failure_point;
        cJSON_InitHooks(&hooks);
        cJSON_Delete(cJSON_ParseWithLength(json, sizeof(json) - 1));
        cJSON_InitHooks(NULL);
        assert(allocation_count == free_count);
    }

    allocation_count = 0;
    free_count = 0;
    fail_after = SIZE_MAX;
    cJSON_InitHooks(&hooks);
    cJSON_Delete(cJSON_ParseWithLength(json, sizeof(json) - 1));
    cJSON_InitHooks(NULL);
    assert(allocation_count > 0);
    assert(allocation_count == free_count);
}

static void test_string_printing(void)
{
    static const char value[] = { 'a', 1, 'b', '\0' };
    cJSON *item = cJSON_CreateString(value);
    char *printed;

    assert(item != NULL);
    printed = cJSON_PrintUnformatted(item);
    assert(printed != NULL);
    assert(strcmp(printed, "\"a\\u0001b\"") == 0);
    cJSON_free(printed);
    cJSON_Delete(item);
}

int main(void)
{
    test_malformed_inputs();
    test_error_pointer_without_error();
    test_bounded_input();
    test_depth_limit();
    test_duplicate_keys_remain_deterministic();
    test_allocation_failure_cleanup();
    test_string_printing();
    puts("cJSON parser safety checks passed");
    return 0;
}
