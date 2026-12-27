#include <xboxkrnl/xboxkrnl.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>

#include "global.h" // for seed var
#include "util/output.h"
#include "util/misc.h"
#include "util/string_extra.h"
#include "assertions/defines.h"
#include "assertions/common.h"

TEST_FUNC(RtlUpcaseUnicodeChar)
{
    TEST_BEGIN();

    InitializeCaseTransformationsTables();
    for (uint32_t i = 0; i <= 0xFFFF; i++) {
        WCHAR input = (WCHAR)i;
        WCHAR result = RtlUpcaseUnicodeChar(input);
        WCHAR expected_char = expected_uppercase_transformations[input] ? expected_uppercase_transformations[input] : input;
        if (input == expected_char) {
            GEN_CHECK_ARRAY_DIRECT(result, ==, input, "no_conversion", i);
            continue;
        }

        GEN_CHECK_ARRAY_DIRECT(result, ==, expected_char, "upcase", i);
    }

    TEST_END();
}

static WCHAR expected_upcase(WCHAR c)
{
    return expected_uppercase_transformations[c] ? expected_uppercase_transformations[c] : c;
}

TEST_FUNC(RtlUpcaseUnicodeString)
{
    TEST_BEGIN();

    InitializeCaseTransformationsTables();

    typedef struct _upcase_string_test {
        WCHAR* const input;
        const USHORT maximum_length; // 0: AllocateDestinationString
        const NTSTATUS expected_return;
        const USHORT expected_length;
        const USHORT expected_maximum_length;
        // Expected output; 0xCCCC marks a character left untouched.
        WCHAR* const expected_output;
        // call's results
        NTSTATUS result_return;
        USHORT result_length;
        USHORT result_maximum_length;
        WCHAR result_output[8];
    } upcase_string_test;

    // Length characters are converted, no NUL is written. An allocated buffer holds exactly Length bytes.
    // A caller's buffer smaller than the source fails and is left as it was.
    upcase_string_test upcase_string_tests[] = {
        // Test #1: The buffer is larger than the source
        { .input = L"xbox", .maximum_length = 16, .expected_return = STATUS_SUCCESS,
          .expected_length = 8, .expected_maximum_length = 16, .expected_output = L"XBOX\xCCCC" },
        // Test #2: The buffer holds exactly the source
        { .input = L"XbOx1", .maximum_length = 10, .expected_return = STATUS_SUCCESS,
          .expected_length = 10, .expected_maximum_length = 10, .expected_output = L"XBOX1\xCCCC" },
        // Test #3: The buffer is too small
        { .input = L"xbox", .maximum_length = 6, .expected_return = STATUS_BUFFER_OVERFLOW,
          .expected_length = 0, .expected_maximum_length = 6, .expected_output = L"\xCCCC" },
        // Test #4: The destination is allocated
        { .input = L"hello", .maximum_length = 0, .expected_return = STATUS_SUCCESS,
          .expected_length = 10, .expected_maximum_length = 10, .expected_output = L"HELLO" },
    };
    enum { upcase_string_tests_size = ARRAY_SIZE(upcase_string_tests) };

    for (unsigned i = 0; i < upcase_string_tests_size; i++) {
        upcase_string_test* t = &upcase_string_tests[i];
        UNICODE_STRING src_str;
        UNICODE_STRING dest_str = { .Length = 0, .MaximumLength = t->maximum_length, .Buffer = t->result_output };
        BOOLEAN allocate = t->maximum_length == 0;
        RtlInitUnicodeString(&src_str, t->input);
        memset(t->result_output, 0xCC, sizeof(t->result_output));
        if (allocate) {
            dest_str.Buffer = NULL;
        }
        t->result_return = RtlUpcaseUnicodeString(&dest_str, &src_str, allocate);
        t->result_length = dest_str.Length;
        t->result_maximum_length = dest_str.MaximumLength;
        if (allocate && NT_SUCCESS(t->result_return)) {
            memcpy(t->result_output, dest_str.Buffer, dest_str.Length);
            RtlFreeUnicodeString(&dest_str);
        }
    }
    for (unsigned i = 0; i < upcase_string_tests_size; i++) {
        upcase_string_test* t = &upcase_string_tests[i];
        GEN_CHECK_ARRAY_MEMBER_INDEX(upcase_string_tests, result_return, ==, expected_return, "upcase_string_tests", i);
        GEN_CHECK_ARRAY_MEMBER_INDEX(upcase_string_tests, result_length, ==, expected_length, "upcase_string_tests", i);
        GEN_CHECK_ARRAY_MEMBER_INDEX(upcase_string_tests, result_maximum_length, ==, expected_maximum_length, "upcase_string_tests", i);
        unsigned check_length = t->expected_length / sizeof(WCHAR) + (t->maximum_length != 0);
        for (unsigned c = 0; c < check_length; c++) {
            GEN_CHECK_ARRAY_MEMBER_ARRAY_DIRECT(t->result_output[c], ==, t->expected_output[c], "upcase_string_tests", i, "result_output", c);
        }
    }

    // One string per script, each character checked against the transformation table
    WCHAR* const script_strings[] = {
        STANDARD_ASCII_WSTR,
        EXTENDED_LATIN_WSTR,
        LATIN_EXTENDED_A_WSTR,
        LATIN_EXTENDED_B_WSTR,
        GREEK_ALPHA_TOXIKO_WSTR,
        GREEK_STANDARD_SPECTRUM_WSTR,
        COPTIC_WSTR,
        CYRILLIC_MAIN_ALPHABET_WSTR,
        CYRILLIC_EXTENSION_ALPHABET_WSTR,
        CYRILLIC_HISTORIC__OCS_WSTR,
        CYRILLIC_EXTENSION_WSTR,
        CYRILLIC_EXTENDED_WSTR,
        ARMENIAN_WSTR,
        LATIN_EXTENDED_ADDITIONAL_WSTR,
        GREEK_EXTENDED_WSTR,
        ROMAN_NUMERALS_WSTR,
        ENCLOSED_ALPHANUMERICS_CIRCLE_LETTER_WSTR,
        FULLWIDTH_ANOMALY_WSTR,
    };
    WCHAR dest_buf[256];

    for (unsigned i = 0; i < ARRAY_SIZE(script_strings); i++) {
        UNICODE_STRING src_str;
        RtlInitUnicodeString(&src_str, script_strings[i]);
        const unsigned chars = src_str.Length / sizeof(WCHAR);

        // Test #5: Each script into the caller's buffer
        UNICODE_STRING dest_str = { .Length = 0, .MaximumLength = sizeof(dest_buf), .Buffer = dest_buf };
        NTSTATUS status = RtlUpcaseUnicodeString(&dest_str, &src_str, FALSE);
        GEN_CHECK_ARRAY_MEMBER_DIRECT(status, ==, STATUS_SUCCESS, "script_strings", i, "status");
        GEN_CHECK_ARRAY_MEMBER_DIRECT(dest_str.Length, ==, src_str.Length, "script_strings", i, "Length");
        GEN_CHECK_ARRAY_MEMBER_DIRECT(dest_str.MaximumLength, ==, sizeof(dest_buf), "script_strings", i, "MaximumLength");
        if (NT_SUCCESS(status)) {
            for (unsigned c = 0; c < chars; c++) {
                GEN_CHECK_ARRAY_MEMBER_ARRAY_DIRECT(dest_buf[c], ==, expected_upcase(src_str.Buffer[c]), "script_strings", i, "Buffer", c);
            }
        }

        // Test #6: Each script into an allocated buffer
        UNICODE_STRING alloc_str = { 0 };
        status = RtlUpcaseUnicodeString(&alloc_str, &src_str, TRUE);
        GEN_CHECK_ARRAY_MEMBER_DIRECT(status, ==, STATUS_SUCCESS, "script_strings_allocated", i, "status");
        if (NT_SUCCESS(status)) {
            GEN_CHECK_ARRAY_MEMBER_DIRECT(alloc_str.Length, ==, src_str.Length, "script_strings_allocated", i, "Length");
            GEN_CHECK_ARRAY_MEMBER_DIRECT(alloc_str.MaximumLength, ==, src_str.Length, "script_strings_allocated", i, "MaximumLength");
            for (unsigned c = 0; c < chars; c++) {
                GEN_CHECK_ARRAY_MEMBER_ARRAY_DIRECT(alloc_str.Buffer[c], ==, expected_upcase(src_str.Buffer[c]), "script_strings_allocated", i, "Buffer", c);
            }
            RtlFreeUnicodeString(&alloc_str);
        }
    }

    // Test #7: The allocation fails while all available memory is in use.
    // The 64 KB source makes the kernel need new pages, not space left in a pool page.
    static WCHAR big_buf[0x7FFF];
    for (unsigned c = 0; c < ARRAY_SIZE(big_buf); c++) {
        big_buf[c] = L'a';
    }
    UNICODE_STRING big_str = { .Length = sizeof(big_buf), .MaximumLength = sizeof(big_buf), .Buffer = big_buf };
    MM_STATISTICS stats = { .Length = sizeof(MM_STATISTICS) };
    NTSTATUS stats_status = MmQueryStatistics(&stats);
    GEN_CHECK(stats_status, ==, STATUS_SUCCESS, "MmQueryStatistics");
    // Take blocks until none is left, halving the size after each failure. Each block holds the previous one's address.
    void* blocks = NULL;
    SIZE_T block_size = stats.AvailablePages * PAGE_SIZE;
    while (block_size >= PAGE_SIZE) {
        void** block = malloc(block_size);
        if (!block) {
            block_size /= 2;
            continue;
        }
        *block = blocks;
        blocks = block;
    }
    UNICODE_STRING alloc_str = { 0 };
    NTSTATUS status = RtlUpcaseUnicodeString(&alloc_str, &big_str, TRUE);
    if (NT_SUCCESS(status)) {
        RtlFreeUnicodeString(&alloc_str);
    }
    while (blocks) {
        void* next = *(void**)blocks;
        free(blocks);
        blocks = next;
    }
    GEN_CHECK(status, ==, STATUS_NO_MEMORY, "out_of_memory_status");

    TEST_END();
}

TEST_FUNC(RtlUpcaseUnicodeToMultiByteN)
{
    TEST_BEGIN();

    typedef struct _upcase_to_multi_test {
        WCHAR* const input;
        const ULONG input_bytes;
        const ULONG max_output_bytes;
        const ULONG expected_bytes;
        // Expected output; 'X' marks a byte left untouched.
        CHAR* const expected_output;
        // call's results
        NTSTATUS result_return;
        ULONG result_bytes;
        CHAR result_output[8];
    } upcase_to_multi_test;

    // As RtlUnicodeToMultiByteN, upper-cased: cut to fit, still STATUS_SUCCESS, no NUL.
    upcase_to_multi_test upcase_to_multi_tests[] = {
        // Test #1: All characters fit
        { .input = L"xbox", .input_bytes = 8, .max_output_bytes = 8, .expected_bytes = 4, .expected_output = "XBOXX" },
        // Test #2: The output is cut to fit
        { .input = L"xbox", .input_bytes = 8, .max_output_bytes = 2, .expected_bytes = 2, .expected_output = "XBX" },
        // Test #3: Digits and symbols are kept
        { .input = L"xB1$", .input_bytes = 8, .max_output_bytes = 8, .expected_bytes = 4, .expected_output = "XB1$X" },
        // Test #4: Latin-1 letters as RtlUpperChar maps them; U+00FF and U+0101 upcase to characters outside it
        { .input = L"\x00E9\x00FF\x0101", .input_bytes = 6, .max_output_bytes = 8, .expected_bytes = 3, .expected_output = "\xC9??X" },
    };
    enum { upcase_to_multi_tests_size = ARRAY_SIZE(upcase_to_multi_tests) };

    for (unsigned i = 0; i < upcase_to_multi_tests_size; i++) {
        upcase_to_multi_test* t = &upcase_to_multi_tests[i];
        memset(t->result_output, 'X', sizeof(t->result_output));
        t->result_bytes = 0xCCCCCCCC;
        t->result_return = RtlUpcaseUnicodeToMultiByteN(t->result_output, t->max_output_bytes, &t->result_bytes, t->input, t->input_bytes);
    }
    for (unsigned i = 0; i < upcase_to_multi_tests_size; i++) {
        upcase_to_multi_test* t = &upcase_to_multi_tests[i];
        GEN_CHECK_ARRAY_MEMBER_DIRECT(t->result_return, ==, STATUS_SUCCESS, "upcase_to_multi_tests", i, "result_return");
        GEN_CHECK_ARRAY_MEMBER_INDEX(upcase_to_multi_tests, result_bytes, ==, expected_bytes, "upcase_to_multi_tests", i);
        for (unsigned c = 0; c <= t->expected_bytes; c++) {
            GEN_CHECK_ARRAY_MEMBER_ARRAY_DIRECT(t->result_output[c], ==, t->expected_output[c], "upcase_to_multi_tests", i, "result_output", c);
        }
    }

    TEST_END();
}

TEST_FUNC(RtlUpperChar)
{
    TEST_BEGIN();

    // These results are taken from running inputs 0 through 255 on a NTSC Xbox
    CHAR expected_outputs[] = {
        0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,
        0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F,
        0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,
        0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F,
        0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x5F,
        0x60, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D, 0x4E, 0x4F,
        0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x7B, 0x7C, 0x7D, 0x7E, 0x7F,
        0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0x8E, 0x8F,
        0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F,
        0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF,
        0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF,
        0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF,
        0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0xDF,
        0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xCB, 0xCC, 0xCD, 0xCE, 0xCF,
        0xD0, 0xD1, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xF7, 0xD8, 0xD9, 0xDA, 0xDB, 0xDC, 0xDD, 0xDE, 0x3F,
    };
    enum { expected_length = ARRAY_SIZE(expected_outputs) };
    CHAR results[expected_length];

    for (unsigned i = 0; i < expected_length; i++) {
        results[i] = RtlUpperChar((CHAR)i);
    }
    GEN_CHECK_ARRAY(results, ==, expected_outputs, expected_length, "results");

    TEST_END();
}

TEST_FUNC(RtlUpperString)
{
    TEST_BEGIN();

    char rnd_letter;
    char rnd_letters[101];
    char rnd_letters_upper[101];

    srand(seed);
    for (int k = 0; k < 100; k++) {
        rnd_letter = "abcdefghijklmnopqrstuvwxyz"[rand() % 26];
        rnd_letters[k] = rnd_letter;
        rnd_letters_upper[k] = toupper(rnd_letter);
    }
    rnd_letters[100] = '\0';
    rnd_letters_upper[100] = '\0';

    ANSI_STRING src_str;
    ANSI_STRING res_str;
    char res_buf[256];

    /* Initialize res_buf so RtlInitAnsiString works correctly */
    for (int i = 0; i < 255; i++)
        res_buf[i] = '0';
    res_buf[255] = 0;

    RtlInitAnsiString(&res_str, res_buf);

    /* Empty String Test */
    RtlInitAnsiString(&src_str, "");
    RtlUpperString(&res_str, &src_str);
    GEN_CHECK(strncmp(res_str.Buffer, "", res_str.Length), ==, 0, "empty");

    /* Lowercase String Test */
    RtlInitAnsiString(&src_str, "xbox");
    RtlUpperString(&res_str, &src_str);
    GEN_CHECK(strncmp(res_str.Buffer, "XBOX", res_str.Length), ==, 0, "compare");

    /* Lowercase Single Character Test */
    RtlInitAnsiString(&src_str, "x");
    RtlUpperString(&res_str, &src_str);
    GEN_CHECK(strncmp(res_str.Buffer, "X", res_str.Length), ==, 0, "compare");

    /* Uppercase Single Character Test */
    RtlInitAnsiString(&src_str, "X");
    RtlUpperString(&res_str, &src_str);
    GEN_CHECK(strncmp(res_str.Buffer, "X", res_str.Length), ==, 0, "compare");

    /* 100 Lowercase Characters Test */
    RtlInitAnsiString(&src_str, rnd_letters);
    RtlUpperString(&res_str, &src_str);
    GEN_CHECK_ARRAY(res_str.Buffer, ==, rnd_letters_upper, ARRAY_SIZE(rnd_letters_upper) - 1, "compare");

    /* Uppercase String Test */
    RtlInitAnsiString(&src_str, "XBOX");
    RtlUpperString(&res_str, &src_str);
    GEN_CHECK(strncmp(res_str.Buffer, "XBOX", res_str.Length), ==, 0, "compare");

    TEST_END();
}
