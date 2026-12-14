#include "kiroku_internal.h"

#include <string.h>

static KirokuField field_init(const char *key, KirokuFieldType type)
{
    KirokuField f;

    memset(&f, 0, sizeof f);
    f.key = key;
    f.type = type;
    return f;
}

KirokuField kiroku_str(const char *key, const char *value)
{
    KirokuField f = field_init(key, KIROKU_FIELD_STR);

    f.v.str.p = value;
    f.v.str.terminated = 1;
    return f;
}

KirokuField kiroku_strn(const char *key, const char *value, size_t len)
{
    KirokuField f = field_init(key, KIROKU_FIELD_STR);

    f.v.str.p = value;
    f.v.str.n = len;
    f.v.str.terminated = 0;
    return f;
}

KirokuField kiroku_i64(const char *key, int64_t value)
{
    KirokuField f = field_init(key, KIROKU_FIELD_I64);

    f.v.i = value;
    return f;
}

KirokuField kiroku_u64(const char *key, uint64_t value)
{
    KirokuField f = field_init(key, KIROKU_FIELD_U64);

    f.v.u = value;
    return f;
}

KirokuField kiroku_f64(const char *key, double value)
{
    KirokuField f = field_init(key, KIROKU_FIELD_F64);

    f.v.f = value;
    return f;
}

KirokuField kiroku_bool(const char *key, int value)
{
    KirokuField f = field_init(key, KIROKU_FIELD_BOOL);

    f.v.b = value != 0;
    return f;
}

KirokuField kiroku_hex(const char *key, const void *bytes, size_t len)
{
    KirokuField f = field_init(key, KIROKU_FIELD_HEX);

    f.v.hex.p = bytes;
    f.v.hex.n = len;
    return f;
}

KirokuField kiroku_err(const char *key, int code)
{
    KirokuField f = field_init(key, KIROKU_FIELD_ERR);

    f.v.i = (int64_t)code;
    return f;
}
