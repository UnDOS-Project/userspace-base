#include <errno.h>
#include <math.h>
#include <stdint.h>

struct math_format {
    unsigned fraction_bits;
    unsigned exponent_bits;
    int bias;
};

struct math_value {
    uint64_t significand;
    int exponent;
    unsigned sign;
    unsigned exponent_field;
    uint64_t fraction;
};

static const struct math_format format32 = {23, 8, 127};
static const struct math_format format64 = {52, 11, 1023};

static uint64_t fraction_mask(const struct math_format *format)
{
    return (UINT64_C(1) << format->fraction_bits) - 1;
}

static uint64_t exponent_mask(const struct math_format *format)
{
    return (UINT64_C(1) << format->exponent_bits) - 1;
}

static uint64_t sign_mask(const struct math_format *format)
{
    return UINT64_C(1) << (format->fraction_bits + format->exponent_bits);
}

static uint64_t quiet_nan(const struct math_format *format, uint64_t bits)
{
    return bits | (UINT64_C(1) << (format->fraction_bits - 1));
}

static uint64_t invalid_nan(const struct math_format *format)
{
    return (exponent_mask(format) << format->fraction_bits) |
           (UINT64_C(1) << (format->fraction_bits - 1));
}

static struct math_value unpack(const struct math_format *format, uint64_t bits)
{
    struct math_value value;
    value.sign = (unsigned)(bits >> (format->fraction_bits +
                                     format->exponent_bits));
    value.exponent_field =
        (unsigned)((bits >> format->fraction_bits) & exponent_mask(format));
    value.fraction = bits & fraction_mask(format);
    value.significand = value.fraction;
    if (value.exponent_field != 0) {
        value.exponent = (int)value.exponent_field - format->bias;
        value.significand |= UINT64_C(1) << format->fraction_bits;
    } else {
        value.exponent = 1 - format->bias;
    }
    return value;
}

static uint64_t normalize_significand(const struct math_format *format,
                                      struct math_value *value)
{
    const uint64_t hidden = UINT64_C(1) << format->fraction_bits;
    while (value->significand < hidden) {
        value->significand <<= 1;
        --value->exponent;
    }
    return value->significand;
}

static uint64_t get_wide_bit(uint64_t low, uint64_t high, unsigned bit)
{
    return bit < 64 ? (low >> bit) & 1 : (high >> (bit - 64)) & 1;
}

static uint64_t sqrt_bits(const struct math_format *format, uint64_t bits)
{
    struct math_value value = unpack(format, bits);
    const uint64_t all_exponents = exponent_mask(format);
    const uint64_t hidden = UINT64_C(1) << format->fraction_bits;
    uint64_t significand;
    uint64_t low;
    uint64_t high;
    uint64_t root = 0;
    uint64_t remainder = 0;
    int exponent;
    int result_exponent;

    if (value.exponent_field == all_exponents) {
        if (value.fraction != 0)
            return quiet_nan(format, bits);
        if (value.sign != 0) {
            errno = EDOM;
            return invalid_nan(format);
        }
        return bits;
    }
    if (value.significand == 0)
        return bits;
    if (value.sign != 0) {
        errno = EDOM;
        return invalid_nan(format);
    }

    significand = normalize_significand(format, &value);
    exponent = value.exponent;
    if (exponent % 2 != 0) {
        significand <<= 1;
        --exponent;
    }

    low = significand << format->fraction_bits;
    high = significand >> (64 - format->fraction_bits);
    for (unsigned pair = format->fraction_bits + 1; pair-- > 0;) {
        const unsigned bit = pair * 2;
        const uint64_t digit = (get_wide_bit(low, high, bit + 1) << 1) |
                               get_wide_bit(low, high, bit);
        uint64_t trial;
        remainder = (remainder << 2) | digit;
        root <<= 1;
        trial = (root << 1) | 1;
        if (remainder >= trial) {
            remainder -= trial;
            ++root;
        }
    }

    if (remainder > root)
        ++root;
    result_exponent = exponent / 2;
    if (root == (hidden << 1)) {
        root >>= 1;
        ++result_exponent;
    }
    return ((uint64_t)(result_exponent + format->bias) <<
            format->fraction_bits) |
           (root & fraction_mask(format));
}

static uint64_t integral_bits(const struct math_format *format, uint64_t bits,
                              unsigned operation)
{
    struct math_value value = unpack(format, bits);
    const uint64_t all_exponents = exponent_mask(format);
    const uint64_t sign = bits & sign_mask(format);
    int exponent;
    unsigned discarded;
    uint64_t discarded_mask;
    uint64_t remainder;
    uint64_t truncated;
    int increment = 0;

    if (value.exponent_field == all_exponents) {
        if (value.fraction != 0)
            return quiet_nan(format, bits);
        return bits;
    }
    if (value.significand == 0)
        return bits;
    exponent = value.exponent_field == 0
                   ? 1 - format->bias
                   : (int)value.exponent_field - format->bias;
    if (exponent >= (int)format->fraction_bits)
        return bits;

    if (exponent < 0) {
        if (operation == 0)
            return sign;
        if (operation == 1 && value.sign != 0)
            return sign | ((uint64_t)format->bias << format->fraction_bits);
        if (operation == 2 && value.sign == 0)
            return (uint64_t)format->bias << format->fraction_bits;
        if (operation == 3 &&
            (exponent == -1 && value.significand >=
                                   (UINT64_C(1) << format->fraction_bits)))
            return sign | ((uint64_t)format->bias << format->fraction_bits);
        return sign;
    }

    discarded = format->fraction_bits - (unsigned)exponent;
    discarded_mask = (UINT64_C(1) << discarded) - 1;
    remainder = bits & discarded_mask;
    truncated = bits & ~discarded_mask;
    if (operation == 1)
        increment = value.sign != 0 && remainder != 0;
    else if (operation == 2)
        increment = value.sign == 0 && remainder != 0;
    else if (operation == 3)
        increment = remainder >= (UINT64_C(1) << (discarded - 1));
    if (increment)
        truncated += UINT64_C(1) << discarded;
    return sign | (truncated & ~sign_mask(format));
}

static uint64_t fmod_bits(const struct math_format *format, uint64_t x_bits,
                         uint64_t y_bits)
{
    struct math_value x = unpack(format, x_bits);
    struct math_value y = unpack(format, y_bits);
    const uint64_t all_exponents = exponent_mask(format);
    const uint64_t sign = x_bits & sign_mask(format);
    uint64_t remainder;
    int exponent_difference;

    if (x.exponent_field == all_exponents && x.fraction != 0)
        return quiet_nan(format, x_bits);
    if (y.exponent_field == all_exponents && y.fraction != 0)
        return quiet_nan(format, y_bits);
    if ((x.exponent_field == all_exponents && x.fraction == 0) ||
        y.significand == 0) {
        errno = EDOM;
        return invalid_nan(format);
    }
    if (y.exponent_field == all_exponents)
        return x_bits;
    if (x.significand == 0)
        return x_bits;

    normalize_significand(format, &x);
    normalize_significand(format, &y);
    if (x.exponent < y.exponent)
        return x_bits;

    remainder = x.significand;
    if (remainder >= y.significand)
        remainder -= y.significand;
    exponent_difference = x.exponent - y.exponent;
    while (exponent_difference-- > 0) {
        remainder <<= 1;
        if (remainder >= y.significand)
            remainder -= y.significand;
    }
    if (remainder == 0)
        return sign;

    {
        unsigned top = 0;
        uint64_t normalized = remainder;
        int result_exponent;
        while (normalized >>= 1)
            ++top;
        result_exponent = y.exponent - (int)format->fraction_bits +
                          (int)top;
        if (result_exponent >= 1 - format->bias) {
            uint64_t result_significand =
                remainder << (format->fraction_bits - top);
            return sign |
                   ((uint64_t)(result_exponent + format->bias) <<
                    format->fraction_bits) |
                   (result_significand & fraction_mask(format));
        }
        {
            const int scale = y.exponent - (1 - format->bias);
            uint64_t subnormal;
            if (scale >= 0)
                subnormal = (unsigned)scale < 64 ? remainder << scale : 0;
            else
                subnormal = (unsigned)-scale < 64
                                ? remainder >> (unsigned)-scale
                                : 0;
            return sign | subnormal;
        }
    }
}

static uint32_t float_to_bits(float value)
{
    union {
        float value;
        uint32_t bits;
    } representation;
    representation.value = value;
    return representation.bits;
}

static float bits_to_float(uint32_t bits)
{
    union {
        float value;
        uint32_t bits;
    } representation;
    representation.bits = bits;
    return representation.value;
}

static uint64_t double_to_bits(double value)
{
    union {
        double value;
        uint64_t bits;
    } representation;
    representation.value = value;
    return representation.bits;
}

static double bits_to_double(uint64_t bits)
{
    union {
        double value;
        uint64_t bits;
    } representation;
    representation.bits = bits;
    return representation.value;
}

double fabs(double value)
{
    return bits_to_double(double_to_bits(value) & ~sign_mask(&format64));
}

float fabsf(float value)
{
    return bits_to_float(float_to_bits(value) & ~(uint32_t)sign_mask(&format32));
}

double sqrt(double value)
{
    return bits_to_double(sqrt_bits(&format64, double_to_bits(value)));
}

float sqrtf(float value)
{
    return bits_to_float((uint32_t)sqrt_bits(&format32, float_to_bits(value)));
}

double floor(double value)
{
    return bits_to_double(integral_bits(&format64, double_to_bits(value), 1));
}

double ceil(double value)
{
    return bits_to_double(integral_bits(&format64, double_to_bits(value), 2));
}

double trunc(double value)
{
    return bits_to_double(integral_bits(&format64, double_to_bits(value), 0));
}

double round(double value)
{
    return bits_to_double(integral_bits(&format64, double_to_bits(value), 3));
}

double fmod(double x, double y)
{
    return bits_to_double(
        fmod_bits(&format64, double_to_bits(x), double_to_bits(y)));
}
