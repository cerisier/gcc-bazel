#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

/* ============================================================
 * Hard-coded values (formerly populated via `cat`)
 * ============================================================ */

static const char *HC_DATE            = "20260116";
static const char *HC_RELEASE         = "15";
static const char *HC_NS_VERSION      = "8";
static const char *HC_VISIBILITY      = "1";
static const char *HC_EXTERN_TEMPLATE = "1";
static const char *HC_DUAL_ABI        = "1";
static const char *HC_CXX11_ABI        = "1";
static const char *HC_ALLOCATOR_NEW   = "1";
static const char *HC_FLOAT128_LINE   = "define _GLIBCXX_USE_FLOAT128 1";

/* ============================================================
 * Helpers
 * ============================================================ */

static bool file_contains(FILE *f, const char *needle)
{
    char buf[4096];
    rewind(f);
    while (fgets(buf, sizeof buf, f)) {
        if (strstr(buf, needle))
            return true;
    }
    return false;
}

static void replace_define(char *line,
                           const char *key,
                           const char *replacement)
{
    char *p = strstr(line, key);
    if (!p)
        return;

    char tmp[8192];
    snprintf(tmp, sizeof tmp, "%.*s%s\n",
             (int)(p - line), line, replacement);
    strcpy(line, tmp);
}

/* ============================================================
 * main
 * ============================================================ */

int main(int argc, char **argv)
{
    if (argc < 3 || argc > 4) {
        fprintf(stderr,
            "usage: %s CONFIG_HEADER largefile-config.h [outfile]\n",
            argv[0]);
        return 1;
    }

    /* CONFIG_HEADER (autoconf-generated config.h) */
    FILE *config_header = fopen(argv[1], "r");
    if (!config_header) {
        perror("fopen CONFIG_HEADER");
        return 1;
    }

    /* largefile-config.h: dependency only, opened to match argv */
    FILE *largefile_cfg = fopen(argv[2], "r");
    if (!largefile_cfg) {
        perror("fopen largefile-config.h");
        return 1;
    }
    fclose(largefile_cfg);

    FILE *out = stdout;
    if (argc == 4) {
        out = fopen(argv[3], "w");
        if (!out) {
            perror("fopen outfile");
            return 1;
        }
    }

    /* ========================================================
     * Feature detection (grep equivalents on CONFIG_HEADER)
     * ======================================================== */

    bool have_ldbl_compat =
        file_contains(config_header,
            "#define _GLIBCXX_LONG_DOUBLE_COMPAT 1");

    bool have_ldbl_alt128_compat =
        file_contains(config_header,
            "#define _GLIBCXX_LONG_DOUBLE_ALT128_COMPAT 1");

    bool verbose_assert =
        file_contains(config_header,
            "#define _GLIBCXX_HOSTED __STDC_HOSTED__") &&
        file_contains(config_header,
            "#define _GLIBCXX_VERBOSE 1");

    rewind(config_header);

    /* ========================================================
     * PASS 1: stdin (glibcxx bits/c++config template)
     * ======================================================== */

    char line[8192];

    while (fgets(line, sizeof line, stdin)) {

        replace_define(line,
            "define __GLIBCXX__",
            "define __GLIBCXX__ 20260116");

        replace_define(line,
            "define _GLIBCXX_RELEASE",
            "define _GLIBCXX_RELEASE 15");

        replace_define(line,
            "define _GLIBCXX_INLINE_VERSION",
            "define _GLIBCXX_INLINE_VERSION 8");

        replace_define(line,
            "define _GLIBCXX_HAVE_ATTRIBUTE_VISIBILITY",
            "define _GLIBCXX_HAVE_ATTRIBUTE_VISIBILITY 1");

        replace_define(line,
            "define _GLIBCXX_EXTERN_TEMPLATE",
            "define _GLIBCXX_EXTERN_TEMPLATE 1");

        replace_define(line,
            "define _GLIBCXX_USE_DUAL_ABI",
            "define _GLIBCXX_USE_DUAL_ABI 1");

        replace_define(line,
            "define _GLIBCXX_USE_CXX11_ABI",
            "define _GLIBCXX_USE_CXX11_ABI 1");

        replace_define(line,
            "define _GLIBCXX_USE_ALLOCATOR_NEW",
            "define _GLIBCXX_USE_ALLOCATOR_NEW 1");

        replace_define(line,
            "define _GLIBCXX_USE_FLOAT128",
            HC_FLOAT128_LINE);

        if (have_ldbl_compat &&
            strstr(line, "#undef _GLIBCXX_LONG_DOUBLE_COMPAT")) {
            strcpy(line,
                "#define _GLIBCXX_LONG_DOUBLE_COMPAT 1\n");
        }

        if (have_ldbl_alt128_compat &&
            strstr(line, "#undef _GLIBCXX_LONG_DOUBLE_ALT128_COMPAT")) {
            strcpy(line,
                "#define _GLIBCXX_LONG_DOUBLE_ALT128_COMPAT 1\n");
        }

        if (verbose_assert &&
            strstr(line, "#undef _GLIBCXX_VERBOSE_ASSERT")) {
            strcpy(line,
                "#define _GLIBCXX_VERBOSE_ASSERT 1\n");
        }

        fputs(line, out);
    }

    /* ========================================================
     * PASS 2: CONFIG_HEADER append & transform
     * ======================================================== */

    while (fgets(line, sizeof line, config_header)) {

        if (strstr(line, "_GLIBCXX_LONG_DOUBLE_COMPAT") ||
            strstr(line, "_GLIBCXX_LONG_DOUBLE_ALT128_COMPAT"))
            continue;

        if (strstr(line, "STDC_HEADERS")) {
            fputs("// ", out);
            fputs(line, out);
            continue;
        }

        char *p;

        if ((p = strstr(line, "HAVE_"))) {
            memmove(p + 14, p + 5, strlen(p + 5) + 1);
            memcpy(p, "_GLIBCXX_HAVE_", 14);
        }

        if ((p = strstr(line, "WORDS_"))) {
            memmove(p + 15, p + 6, strlen(p + 6) + 1);
            memcpy(p, "_GLIBCXX_WORDS_", 15);
        }

        if ((p = strstr(line, "LT_OBJDIR"))) {
            memmove(p + 18, p + 9, strlen(p + 9) + 1);
            memcpy(p, "_GLIBCXX_LT_OBJDIR", 18);
        }

        fputs(line, out);
    }

    /* ========================================================
     * Footer
     * ======================================================== */

    fputs("\n#endif // _GLIBCXX_CXX_CONFIG_H\n", out);

    fclose(config_header);
    if (out != stdout)
        fclose(out);

    return 0;
}
