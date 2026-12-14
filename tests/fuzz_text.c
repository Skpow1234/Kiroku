/*
 * Opt-in fuzz harness for the text formatter and the escape layer (configure with
 * -DKIROKU_BUILD_FUZZ=ON; it is NOT part of the default ctest run).
 *
 * The entry point is kiroku_fuzz_one(data, size): it carves the input into a buffer size, a level,
 * a message and typed fields, logs one record into an exact-size heap buffer (so AddressSanitizer
 * sees any overflow) and aborts when a record invariant is violated (see record_check.h).
 *
 * By default this file builds a plain driver: `fuzz_text [N]` runs N deterministic pseudo-random
 * inputs (default 100000), `fuzz_text file...` replays corpus files. With -DKIROKU_FUZZ_LIBFUZZER
 * (and a compiler whose fuzzer driver supplies main) the same function is exported as the
 * conventional entry point LLVMFuzzerTestOneInput instead.
 */
#include "record_check.h"
#include "test_util.h"

#include <stdlib.h>

static KirokuTime g_now = {KT_T0, 123456789u, 0};

static char *dup_exact(const uint8_t *p, size_t n, int nul_free)
{
    char *s = (char *)malloc(n + 1u);
    size_t i;

    if (s == NULL) {
        abort();
    }
    for (i = 0; i < n; i++) {
        s[i] = (char)p[i];
        if (nul_free && s[i] == '\0') {
            s[i] = '\x01';
        }
    }
    s[n] = '\0';
    return s;
}

static void fail(const uint8_t *data, size_t size, const char *why, int code)
{
    size_t i;

    fprintf(stderr, "fuzz_text: violation (%s, code %d), input of %zu bytes:", why, code, size);
    for (i = 0; i < size; i++) {
        fprintf(stderr, " %02x", data[i]);
    }
    fputc('\n', stderr);
    abort();
}

int kiroku_fuzz_one(const uint8_t *data, size_t size);

int kiroku_fuzz_one(const uint8_t *data, size_t size)
{
    KtCapture *cap = (KtCapture *)calloc(1, sizeof *cap);
    KirokuSink sink;
    KirokuConfig cfg;
    KirokuLogger lg;
    KirokuField fields[KIROKU_MAX_FIELDS];
    char *owned[2 * KIROKU_MAX_FIELDS + 1];
    size_t nowned = 0;
    size_t nfields;
    size_t bufsz;
    size_t pos = 4;
    size_t i;
    char *buf;
    char *msg;
    size_t mlen;
    int rc;

    if (cap == NULL) {
        abort();
    }
    if (size < 4u) {
        free(cap);
        return 0;
    }
    bufsz = KIROKU_MIN_BUF_SIZE + (((size_t)data[1] | ((size_t)data[2] << 8)) % 1200u);
    nfields = data[3] % 12u;
    buf = (char *)malloc(bufsz); /* exact size */
    if (buf == NULL) {
        abort();
    }

    for (i = 0; i < nfields && pos < size; i++) {
        unsigned sel = data[pos++];
        size_t want = pos < size ? data[pos++] % 40u : 0u;
        size_t take = want < size - pos ? want : size - pos;
        const uint8_t *chunk = data + pos;
        char *key = dup_exact(chunk, take / 2u, 1);
        char *val = dup_exact(chunk + take / 2u, take - take / 2u, 0);
        const char *k;

        owned[nowned++] = key;
        owned[nowned++] = val;
        pos += take;
        k = key[0] != '\0' ? key : "k"; /* a valid key: invalid keys are covered by unit tests */
        switch (sel % 8u) {
        case 0:
            fields[i] = kiroku_str(k, val);
            break;
        case 1:
            fields[i] = kiroku_strn(k, val, strlen(val));
            break;
        case 2:
            fields[i] = kiroku_i64(k, (int64_t)((uint64_t)sel * (uint64_t)take * 0x9E3779B97F4A7C15ull));
            break;
        case 3:
            fields[i] = kiroku_u64(k, ((uint64_t)sel << 56) | (uint64_t)take);
            break;
        case 4: {
            double d = 0.0;
            if (take >= sizeof d) {
                memcpy(&d, chunk, sizeof d); /* any bit pattern, including NaN and denormals */
            }
            fields[i] = kiroku_f64(k, d);
            break;
        }
        case 5:
            fields[i] = kiroku_bool(k, (int)sel);
            break;
        case 6:
            fields[i] = kiroku_hex(k, val, strlen(val));
            break;
        default:
            fields[i] = kiroku_err(k, (int)sel - 128);
            break;
        }
    }
    nfields = i;

    mlen = size - pos;
    msg = dup_exact(data + pos, mlen, 1);

    sink = kiroku_sink_callback(kt_capture_write, cap);
    memset(&cfg, 0, sizeof cfg);
    cfg.level = KIROKU_LEVEL_TRACE;
    cfg.sink = &sink;
    cfg.clock = kt_fixed_clock;
    cfg.clock_ctx = &g_now;
    cfg.buf = buf;
    cfg.buf_size = bufsz;
    if (kiroku_logger_init(&lg, &cfg) != 0) {
        fail(data, size, "init", 0);
    }
    g_now.nsec = (uint32_t)(data[0]) * 3921569u; /* also exercises the timestamp path */
    rc = kiroku_log(&lg, (KirokuLevel)(data[0] % 6u), NULL, 0, msg, fields, nfields);
    if (rc != 0) {
        fail(data, size, "kiroku_log returned an error for valid input", rc);
    }
    if (cap->calls != 1) {
        fail(data, size, "sink not called exactly once", cap->calls);
    }
    rc = kt_record_violation(cap->last, cap->last_len, bufsz);
    if (rc != 0 && cap->last_len < sizeof cap->last - 1u) {
        fail(data, size, "record invariant", rc);
    }
    if (cap->last_len >= bufsz) {
        fail(data, size, "record longer than the buffer", 0);
    }

    for (i = 0; i < nowned; i++) {
        free(owned[i]);
    }
    free(msg);
    free(buf);
    free(cap);
    return 0;
}

#ifdef KIROKU_FUZZ_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    return kiroku_fuzz_one(data, size);
}
#else

static uint64_t g_rng = 0x2545F4914F6CDD1Dull;

static uint32_t rnd(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 7;
    g_rng ^= g_rng << 17;
    return (uint32_t)(g_rng >> 16);
}

/* Bytes that matter to the escape layer are over-represented. */
static uint8_t interesting_byte(void)
{
    static const uint8_t pool[] = {0x00, 0x0a, 0x0d, 0x1b, 0x22, 0x5c, 0x3d, 0x20, 0x7f, 0x80,
                                   0x9b, 0xc2, 0xc3, 0xe2, 0xed, 0xf0, 0xf4, 0xff, 0xa0, 0xae};
    uint32_t r = rnd();

    return (r % 3u == 0u) ? pool[(r >> 8) % sizeof pool] : (uint8_t)(r >> 4);
}

int main(int argc, char **argv)
{
    unsigned long runs = 100000ul;
    uint8_t data[1024];
    unsigned long i;
    int a;

    if (argc > 1 && argv[1][0] >= '0' && argv[1][0] <= '9') {
        runs = strtoul(argv[1], NULL, 10);
    } else if (argc > 1) {
        for (a = 1; a < argc; a++) {
            FILE *fp = fopen(argv[a], "rb");
            size_t n;
            if (fp == NULL) {
                fprintf(stderr, "fuzz_text: cannot open %s\n", argv[a]);
                return 2;
            }
            n = fread(data, 1, sizeof data, fp);
            fclose(fp);
            kiroku_fuzz_one(data, n);
        }
        printf("fuzz_text: replayed %d corpus file(s), no violation\n", argc - 1);
        return 0;
    }

    for (i = 0; i < runs; i++) {
        size_t n = rnd() % 700u;
        size_t k;
        for (k = 0; k < n; k++) {
            data[k] = interesting_byte();
        }
        kiroku_fuzz_one(data, n);
    }
    printf("fuzz_text: %lu inputs, no violation\n", runs);
    return 0;
}
#endif
