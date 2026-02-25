#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define LINE_MAX_LEN 8192

typedef enum {
    MODE_GTHR,
    MODE_GTHR_SINGLE,
    MODE_GTHR_POSIX,
    MODE_GTHR_DEFAULT
} mode_t;

/* ---------- helpers ---------- */

static int is_upper_ident_char(int c) {
    return (c >= 'A' && c <= 'Z') || c == '_';
}

static void replace_token_prefix(char *line,
                                 const char *prefix,
                                 const char *replacement)
{
    char buf[LINE_MAX_LEN];
    char *src = line;
    char *dst = buf;

    size_t plen = strlen(prefix);

    while (*src) {
        if (strncmp(src, prefix, plen) == 0 &&
            is_upper_ident_char(src[plen])) {

            strcpy(dst, replacement);
            dst += strlen(replacement);
            src += plen;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = 0;
    strcpy(line, buf);
}

static void replace_all(char *line,
                        const char *from,
                        const char *to)
{
    char buf[LINE_MAX_LEN];
    char *dst = buf;
    char *src = line;
    size_t flen = strlen(from);

    while (*src) {
        if (strncmp(src, from, flen) == 0) {
            strcpy(dst, to);
            dst += strlen(to);
            src += flen;
        } else {
            *dst++ = *src++;
        }
    }
    *dst = 0;
    strcpy(line, buf);
}

static void rewrite_include_bits(char *line)
{
    if (strncmp(line, "#include \"", 10) != 0)
        return;

    char buf[LINE_MAX_LEN];
    const char *p = line + 10;
    char *dst = buf;

    strcpy(dst, "#include <bits/");
    dst += strlen(dst);

    while (*p && *p != '"')
        *dst++ = *p++;

    strcpy(dst, ">\n");
    strcpy(line, buf);
}

/* ---------- per-mode transforms ---------- */

static void transform_line(mode_t mode, char *line)
{
    /* gthr: skip pragma lines */
    if (mode == MODE_GTHR && strncmp(line, "#pragma", 8) == 0)
        return;

    /* COMMON */
    replace_all(line, "SUPPORTS_WEAK", "__GXX_WEAK__");

    switch (mode) {

    case MODE_GTHR:
        /* ^# replace uppercase macros */
        if (line[0] == '#') {
            replace_token_prefix(line, "#", "#_GLIBCXX_");
        }
        replace_all(line, "_GLIBCXX_SUPPORTS_WEAK", "__GXX_WEAK__");
        replace_all(line, "_GLIBCXX___MINGW32_GLIBCXX___", "__MINGW32__");
        rewrite_include_bits(line);
        break;

    case MODE_GTHR_SINGLE:
        replace_all(line, "UNUSED", "_GLIBCXX_UNUSED");
        replace_token_prefix(line, "GCC", "_GLIBCXX_GCC");
        break;

    case MODE_GTHR_POSIX:
        replace_all(line, "UNUSED", "_GLIBCXX_UNUSED");
        replace_token_prefix(line, "GCC", "_GLIBCXX_GCC");
        replace_token_prefix(line, "USE_WEAK", "_GLIBCXX_USE_WEAK");
        break;

    case MODE_GTHR_DEFAULT:
        replace_all(line, "UNUSED", "_GLIBCXX_UNUSED");
        replace_token_prefix(line, "GCC", "_GLIBCXX_GCC");
        replace_token_prefix(line, "USE_WEAK", "_GLIBCXX_USE_WEAK");
        rewrite_include_bits(line);
        break;
    }
}

/* ---------- main ---------- */

static mode_t parse_mode(const char *s)
{
    if (!strcmp(s, "gthr")) return MODE_GTHR;
    if (!strcmp(s, "gthr-single")) return MODE_GTHR_SINGLE;
    if (!strcmp(s, "gthr-posix")) return MODE_GTHR_POSIX;
    if (!strcmp(s, "gthr-default")) return MODE_GTHR_DEFAULT;

    fprintf(stderr, "Unknown mode: %s\n", s);
    exit(1);
}

int main(int argc, char **argv)
{
    if (argc != 3 && argc != 4) {
        fprintf(stderr,
            "usage: %s MODE input-file [output-file]\n"
            "modes: gthr | gthr-single | gthr-posix | gthr-default\n",
            argv[0]);
        return 1;
    }

    mode_t mode = parse_mode(argv[1]);
    FILE *f = fopen(argv[2], "r");
    if (!f) {
        perror(argv[2]);
        return 1;
    }

    FILE *out = stdout;
    if (argc == 4) {
        out = fopen(argv[3], "w");
        if (!out) {
            perror(argv[3]);
            fclose(f);
            return 1;
        }
    }

    char line[LINE_MAX_LEN];

    while (fgets(line, sizeof(line), f)) {
        transform_line(mode, line);
        fputs(line, out);
    }

    fclose(f);
    if (out != stdout)
        fclose(out);
    return 0;
}
