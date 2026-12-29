/*
 * test_kat_parser.c
 * Self-contained conformance test for harness/kat_parser.c.
 *
 * Covers the contract every main_*.c runner depends on, plus the behaviour
 * on malformed input.  Every fixture and every expected value below is
 * written by hand, so the expectations are independent of kat_parser's own
 * writer code; the writer is then checked byte for byte against hand-written
 * literals and round-tripped back through the parser.
 *
 * No framework and no external data files:
 *     cc -O2 -std=c11 -Wall -Wextra -o test_kat_parser \
 *        harness/test_kat_parser.c harness/kat_parser.c
 *     ./test_kat_parser
 * Run it from any writable directory: it creates and removes a scratch
 * subdirectory.  Exit status is 0 only if every check passed.  Output is
 * TAP ("ok N - ..." / "not ok N - ..."), so a run can be consumed by any TAP
 * harness or simply grepped for "not ok".
 */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include "kat_parser.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char scratch[] = "kat-selftest.XXXXXX";

static int checks_run    = 0;
static int checks_failed = 0;

static void check(int ok, const char *what)
{
    checks_run++;
    if (ok) {
        printf("ok %d - %s\n", checks_run, what);
    } else {
        checks_failed++;
        printf("not ok %d - %s\n", checks_run, what);
    }
}

/* ---------- fixture helpers ---------- */

/* Path inside the scratch directory.  Callers must not hold two live results. */
static char *path_of(const char *name)
{
    static char buf[512];
    snprintf(buf, sizeof(buf), "%s/%s", scratch, name);
    return buf;
}

/* Write exact bytes (no newline translation) into the scratch directory. */
static int write_fixture(const char *name, const char *bytes, size_t len)
{
    char *p = path_of(name);
    FILE *fp = fopen(p, "wb");
    if (!fp) {
        fprintf(stderr, "cannot write %s: %s\n", p, strerror(errno));
        return -1;
    }
    if (len && fwrite(bytes, 1, len, fp) != len) {
        fclose(fp);
        return -1;
    }
    return fclose(fp);
}

static int write_str(const char *name, const char *s)
{
    return write_fixture(name, s, strlen(s));
}

static int read_whole(const char *name, char *out, size_t cap, size_t *len_out)
{
    char *p = path_of(name);
    FILE *fp = fopen(p, "rb");
    if (!fp) return -1;
    size_t n = fread(out, 1, cap - 1, fp);
    fclose(fp);
    out[n] = '\0';
    if (len_out) *len_out = n;
    return 0;
}

/* Open a fixture, read its first entry, close.  Returns kat_parser_next's rc. */
static int parse_first(const char *name, kat_entry_t *e)
{
    kat_parser_t p;
    memset(&p, 0, sizeof(p));
    if (kat_parser_open(&p, path_of(name)) != 0) return -2;
    int rc = kat_parser_next(&p, e);
    kat_parser_close(&p);
    return rc;
}

/* Structural equality of two entries: same fields, same values, same order. */
static int entries_equal(const kat_entry_t *a, const kat_entry_t *b)
{
    if (a->num_fields != b->num_fields) return 0;
    if (a->count != b->count) return 0;
    for (int i = 0; i < a->num_fields; i++) {
        const kat_field_t *fa = &a->fields[i];
        const kat_field_t *fb = &b->fields[i];
        if (strcmp(fa->name, fb->name) != 0) return 0;
        if (fa->is_int != fb->is_int) return 0;
        if (fa->is_int) {
            if (fa->ival != fb->ival) return 0;
        } else {
            if (fa->len != fb->len) return 0;
            if (fa->len && (fa->data == NULL || fb->data == NULL)) return 0;
            if (fa->len && memcmp(fa->data, fb->data, fa->len) != 0) return 0;
        }
    }
    return 1;
}

/* ---------- fixtures (hand-written, independent of the writer) ---------- */

/*
 * Two entries, LF.  Deliberately mixes field kinds:
 *   seed = 00112233   -- only decimal digits, so it exercises the
 *                        int-vs-hex classifier (see test_decimal_classification)
 *   k    = 00112233AA -- same prefix plus a letter, so it stays bytes
 */
static const char BASIC[] =
    "# TESTALGO\n"
    "\n"
    "count = 0\n"
    "seed = 00112233\n"
    "mlen = 3\n"
    "msg = AABBCC\n"
    "k = 00112233AA\n"
    "\n"
    "count = 1\n"
    "seed = FF\n"
    "msg = 0A0B\n"
    "\n";

/* Same field values, CRLF line endings: must parse to an identical entry. */
static const char BASIC_CRLF[] =
    "# TESTALGO\r\n"
    "\r\n"
    "count = 0\r\n"
    "seed = 00112233\r\n"
    "mlen = 3\r\n"
    "msg = AABBCC\r\n"
    "k = 00112233AA\r\n"
    "\r\n"
    "count = 1\r\n"
    "seed = FF\r\n"
    "msg = 0A0B\r\n"
    "\r\n";

/* No blank line after the last entry: that entry must still be returned. */
static const char NO_TRAILING_BLANK[] =
    "# X\n"
    "\n"
    "count = 0\n"
    "seed = 0F\n";

static const char ODD_HEX[] =
    "# X\n"
    "\n"
    "count = 0\n"
    "seed = 0F0\n"
    "\n";

static const char BAD_HEX[] =
    "# X\n"
    "\n"
    "count = 0\n"
    "seed = ZZ\n"
    "\n";

/* A negative value is not decimal, falls through to the hex path and fails. */
static const char NEG_INT[] =
    "# X\n"
    "\n"
    "count = -5\n"
    "\n";

/* A line with no '=' and a comment line are both skipped silently. */
static const char NOISE[] =
    "# X\n"
    "\n"
    "this line has no equals sign\n"
    "count = 5\n"
    "# a comment between fields\n"
    "seed = AB\n"
    "\n";

/* Empty value: a zero-length, non-integer field. */
static const char EMPTY_VALUE[] =
    "# X\n"
    "\n"
    "count = 0\n"
    "msg = \n"
    "seed = AB\n"
    "\n";

/* Decimal-looking values around the int-vs-hex thresholds. */
static const char DIGITS[] =
    "# X\n"
    "\n"
    "a = 0123456789\n"
    "b = 0123456789012345678901234567890123456789\n"
    "c = 0011\n"
    "d = 012345678901234567\n"
    "e = 01234567890123456789\n"
    "\n";

/* Hand-written expected writer output, used by the write/round-trip checks. */
static const char EXPECT_WRITTEN[] =
    "# ALGO\n"
    "\n"
    "count = 7\n"
    "pk = ABCD00FF\n";

static const char *const FIXTURES[] = {
    "basic.rsp", "crlf.rsp", "noeol.rsp", "oddhex.rsp", "badhex.rsp",
    "negint.rsp", "noise.rsp", "empty.rsp", "digits.rsp",
    "toolongname.rsp", "manyfields.rsp", "written.rsp"
};

static void fixture_cleanup(void)
{
    for (size_t i = 0; i < sizeof(FIXTURES) / sizeof(FIXTURES[0]); i++)
        remove(path_of(FIXTURES[i]));
    rmdir(scratch);
}

/* ---------- checks ---------- */

static void test_valid_two_entries(void)
{
    kat_parser_t p;
    kat_entry_t e;
    uint8_t buf[64];
    long v = -1;

    check(write_str("basic.rsp", BASIC) == 0, "fixture basic.rsp written");

    memset(&p, 0, sizeof(p));
    memset(&e, 0, sizeof(e));
    check(kat_parser_open(&p, path_of("basic.rsp")) == 0, "open basic.rsp succeeds");
    check(strcmp(p.algo_name, "TESTALGO") == 0,
          "algo_name is taken from the leading '# TESTALGO' comment");

    check(kat_parser_next(&p, &e) == 0, "basic.rsp entry 0 parses (rc 0)");
    check(e.num_fields == 5, "basic.rsp entry 0 has 5 fields");
    check(e.count == 0, "entry 0 count convenience field == 0");
    check(kat_get_long(&e, "count", &v) == 0 && v == 0, "entry 0 count reads back as integer 0");
    check(kat_get_long(&e, "mlen", &v) == 0 && v == 3, "entry 0 mlen reads back as integer 3");
    check(kat_get_long(&e, "msg", &v) == -1, "kat_get_long on a byte field returns -1");
    check(kat_get_bytes(&e, "count", buf, 0) == -1,
          "kat_get_bytes on an integer field returns -1");
    check(kat_get_bytes(&e, "msg", buf, 4) == -1,
          "kat_get_bytes with the wrong expected length returns -1");
    check(kat_get_bytes(&e, "absent", buf, 0) == -1,
          "kat_get_bytes on a missing field returns -1");
    check(kat_get_bytes(&e, "msg", buf, 3) == 0 && buf[0] == 0xAA && buf[1] == 0xBB &&
              buf[2] == 0xCC,
          "entry 0 msg is 3 bytes AA BB CC");
    check(kat_get_bytes(&e, "k", buf, 5) == 0 && buf[0] == 0x00 && buf[1] == 0x11 &&
              buf[2] == 0x22 && buf[3] == 0x33 && buf[4] == 0xAA,
          "entry 0 k is 5 bytes 00 11 22 33 AA");
    kat_entry_free(&e);

    check(kat_parser_next(&p, &e) == 0, "basic.rsp entry 1 parses (rc 0)");
    check(e.count == 1, "basic.rsp entry 1 count convenience field == 1");
    check(kat_get_bytes(&e, "seed", buf, 1) == 0 && buf[0] == 0xFF,
          "entry 1 seed is the single byte 0xFF");
    check(kat_get_bytes(&e, "msg", buf, 2) == 0 && buf[0] == 0x0A && buf[1] == 0x0B,
          "entry 1 msg is 2 bytes 0A 0B");
    kat_entry_free(&e);

    check(kat_parser_next(&p, &e) == 1, "basic.rsp reports end of file with rc 1");
    kat_parser_close(&p);
}

static void test_crlf_matches_lf(void)
{
    kat_parser_t plf, pcrlf;
    kat_entry_t elf, ecrlf;

    check(write_str("crlf.rsp", BASIC_CRLF) == 0, "fixture crlf.rsp written");

    memset(&plf, 0, sizeof(plf));
    memset(&pcrlf, 0, sizeof(pcrlf));
    check(kat_parser_open(&plf, path_of("basic.rsp")) == 0, "reopen the LF fixture");
    check(kat_parser_open(&pcrlf, path_of("crlf.rsp")) == 0, "open crlf.rsp succeeds");
    check(strcmp(pcrlf.algo_name, "TESTALGO") == 0, "CRLF: algo_name has no trailing CR");

    memset(&elf, 0, sizeof(elf));
    memset(&ecrlf, 0, sizeof(ecrlf));
    check(kat_parser_next(&plf, &elf) == 0 && kat_parser_next(&pcrlf, &ecrlf) == 0,
          "CRLF entry 0 parses like LF entry 0");
    check(entries_equal(&elf, &ecrlf),
          "CRLF entry 0 is identical to the LF entry field by field and byte for byte");
    kat_entry_free(&elf);
    kat_entry_free(&ecrlf);

    memset(&elf, 0, sizeof(elf));
    memset(&ecrlf, 0, sizeof(ecrlf));
    check(kat_parser_next(&plf, &elf) == 0 && kat_parser_next(&pcrlf, &ecrlf) == 0,
          "CRLF entry 1 parses like LF entry 1");
    check(entries_equal(&elf, &ecrlf),
          "CRLF entry 1 is identical to the LF entry field by field and byte for byte");
    kat_entry_free(&elf);
    kat_entry_free(&ecrlf);

    kat_parser_close(&plf);
    kat_parser_close(&pcrlf);
}

static void test_eof_without_trailing_blank(void)
{
    kat_parser_t p;
    kat_entry_t e;
    uint8_t buf[8];

    check(write_str("noeol.rsp", NO_TRAILING_BLANK) == 0, "fixture noeol.rsp written");
    memset(&p, 0, sizeof(p));
    memset(&e, 0, sizeof(e));
    check(kat_parser_open(&p, path_of("noeol.rsp")) == 0, "open noeol.rsp succeeds");
    check(kat_parser_next(&p, &e) == 0,
          "the last entry parses even without a trailing blank line");
    check(kat_get_bytes(&e, "seed", buf, 1) == 0 && buf[0] == 0x0F,
          "noeol entry seed is 0x0F");
    kat_entry_free(&e);
    check(kat_parser_next(&p, &e) == 1, "noeol.rsp then reports end of file (rc 1)");
    kat_parser_close(&p);
}

static void test_malformed_input(void)
{
    kat_entry_t e;

    check(write_str("oddhex.rsp", ODD_HEX) == 0, "fixture oddhex.rsp written");
    memset(&e, 0, sizeof(e));
    check(parse_first("oddhex.rsp", &e) == -1,
          "an odd-length hex value is rejected (rc -1)");

    check(write_str("badhex.rsp", BAD_HEX) == 0, "fixture badhex.rsp written");
    memset(&e, 0, sizeof(e));
    check(parse_first("badhex.rsp", &e) == -1,
          "a non-hex character inside a value is rejected (rc -1)");

    check(write_str("negint.rsp", NEG_INT) == 0, "fixture negint.rsp written");
    memset(&e, 0, sizeof(e));
    check(parse_first("negint.rsp", &e) == -1,
          "a negative integer value is rejected (rc -1)");
}

static void test_lenient_lines(void)
{
    kat_entry_t e;
    uint8_t buf[8];

    check(write_str("noise.rsp", NOISE) == 0, "fixture noise.rsp written");
    memset(&e, 0, sizeof(e));
    check(parse_first("noise.rsp", &e) == 0, "an entry with a no-'=' line still parses");
    check(e.num_fields == 2,
          "the no-'=' line and the mid-entry comment contribute no fields");
    check(e.count == 5, "count is still read with noise before and between fields");
    check(kat_get_bytes(&e, "seed", buf, 1) == 0 && buf[0] == 0xAB,
          "seed after a mid-entry comment is 0xAB");
    kat_entry_free(&e);
}

static void test_empty_value(void)
{
    kat_entry_t e;
    uint8_t buf[8];
    kat_field_t *f;

    check(write_str("empty.rsp", EMPTY_VALUE) == 0, "fixture empty.rsp written");
    memset(&e, 0, sizeof(e));
    check(parse_first("empty.rsp", &e) == 0, "an entry with an empty value parses");
    f = kat_entry_get(&e, "msg");
    check(f != NULL, "the empty-valued field is present");
    check(f && f->is_int == 0, "an empty value is not classified as an integer");
    check(f && f->len == 0, "an empty value has length 0");
    check(kat_get_bytes(&e, "msg", buf, 1) == -1,
          "kat_get_bytes on an empty-valued field rejects a non-zero length");
    kat_entry_free(&e);
}

/*
 * Documented behaviour of the int-vs-hex classifier: a value made only of
 * decimal digits and no longer than 18 characters is stored as an integer,
 * everything else is hex-decoded.  These checks pin the current behaviour so
 * that any change is noticed. Short all-digit byte fields are ambiguous.
 */
static void test_decimal_classification(void)
{
    kat_entry_t e;
    kat_field_t *fa, *fb, *fc, *fd, *fe;

    check(write_str("digits.rsp", DIGITS) == 0, "fixture digits.rsp written");
    memset(&e, 0, sizeof(e));
    check(parse_first("digits.rsp", &e) == 0, "an entry of decimal-looking values parses");

    fa = kat_entry_get(&e, "a");
    fb = kat_entry_get(&e, "b");
    fc = kat_entry_get(&e, "c");
    fd = kat_entry_get(&e, "d");
    fe = kat_entry_get(&e, "e");
    check(fa && fa->is_int == 1 && fa->ival == 123456789L,
          "10 decimal digits are read as an integer, not as 5 bytes");
    const long max_decimal = LONG_MAX < 12345678901234567LL ? LONG_MAX : 12345678901234567LL;
    check(fd && fd->is_int == 1 && fd->ival == max_decimal,
          "18 decimal digits are still read as an integer (boundary)");
    check(fe && fe->is_int == 0 && fe->len == 10,
          "19 decimal digits exceed the limit and are read as 10 bytes (boundary)");
    check(fb && fb->is_int == 0 && fb->len == 20,
          "40 decimal digits are read as 20 bytes");
    check(fc && fc->is_int == 1 && fc->ival == 11L,
          "'0011' is read as integer 11, not as the bytes 00 11 (pinned hazard)");
    kat_entry_free(&e);
}

static void test_field_limits(void)
{
    kat_entry_t e;
    char big[2048];
    size_t n;

    /* A 70-character field name is at or over KAT_NAME_MAX and is skipped. */
    n = (size_t)snprintf(big, sizeof(big), "# X\n\ncount = 4\n");
    for (int i = 0; i < 70; i++) big[n++] = 'n';
    n += (size_t)snprintf(big + n, sizeof(big) - n, " = AB\nseed = CD\n\n");
    check(write_fixture("toolongname.rsp", big, n) == 0,
          "fixture toolongname.rsp written");
    memset(&e, 0, sizeof(e));
    check(parse_first("toolongname.rsp", &e) == 0,
          "an over-long field name does not fail the whole entry");
    check(e.num_fields == 2,
          "the over-long field name is skipped and the other fields still parse");
    kat_entry_free(&e);

    /* KAT_MAX_FIELDS is 32, so 33 fields is an error. */
    n = (size_t)snprintf(big, sizeof(big), "# X\n\n");
    for (int i = 0; i < 33; i++)
        n += (size_t)snprintf(big + n, sizeof(big) - n, "f%02d = AB\n", i);
    check(write_fixture("manyfields.rsp", big, n) == 0, "fixture manyfields.rsp written");
    memset(&e, 0, sizeof(e));
    check(parse_first("manyfields.rsp", &e) == -1,
          "more than KAT_MAX_FIELDS (32) fields is rejected (rc -1)");
}

static void test_open_failures(void)
{
    kat_parser_t p;

    memset(&p, 0, sizeof(p));
    check(kat_parser_open(&p, path_of("does_not_exist.rsp")) == -1,
          "opening a missing file returns -1");
    check(p.fp == NULL, "a failed open leaves no file handle behind");
}

static void test_writer_bytes_and_roundtrip(void)
{
    char got[256];
    size_t got_len = 0;
    const uint8_t pk[4] = { 0xAB, 0xCD, 0x00, 0xFF };
    kat_entry_t e;
    uint8_t buf[16];
    long v = 0;
    char *target = path_of("written.rsp");
    FILE *fp = fopen(target, "wb");

    check(fp != NULL, "writer fixture opened for writing");
    if (!fp) return;
    kat_fprint_comment(fp, "ALGO");
    kat_fprint_int(fp, "count", 7);
    kat_fprint_hex(fp, "pk", pk, 4);
    fclose(fp);

    check(read_whole("written.rsp", got, sizeof(got), &got_len) == 0,
          "writer fixture read back");
    check(got_len == strlen(EXPECT_WRITTEN) &&
              memcmp(got, EXPECT_WRITTEN, got_len) == 0,
          "writer output matches the hand-written expected bytes exactly");

    memset(&e, 0, sizeof(e));
    check(parse_first("written.rsp", &e) == 0, "writer output parses back (round trip)");
    check(kat_get_long(&e, "count", &v) == 0 && v == 7,
          "round trip: an integer field survives write and read");
    check(kat_get_bytes(&e, "pk", buf, 4) == 0 && memcmp(buf, pk, 4) == 0,
          "round trip: a byte field survives write and read byte for byte");
    kat_entry_free(&e);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    if (mkdtemp(scratch) == NULL) {
        fprintf(stderr, "cannot create scratch directory: %s\n", strerror(errno));
        return 2;
    }

    test_valid_two_entries();
    test_crlf_matches_lf();
    test_eof_without_trailing_blank();
    test_malformed_input();
    test_lenient_lines();
    test_empty_value();
    test_decimal_classification();
    test_field_limits();
    test_open_failures();
    test_writer_bytes_and_roundtrip();

    fixture_cleanup();

    printf("1..%d\n", checks_run);
    printf("# kat_parser selftest: %d checks, %d failed\n", checks_run, checks_failed);
    return checks_failed == 0 ? 0 : 1;
}
