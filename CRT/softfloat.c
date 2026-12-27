#include <stdint.h>

struct fp_format {
    unsigned fraction_bits;
    unsigned exponent_bits;
    int bias;
};

struct fp_value {
    uint64_t significand;
    int exponent;
    unsigned sign;
    unsigned exponent_field;
    uint64_t fraction;
};

struct wide_value {
    uint64_t low;
    uint64_t high;
};

static const struct fp_format fp32 = {23, 8, 127};
static const struct fp_format fp64 = {52, 11, 1023};

static uint64_t bit_mask(unsigned bits)
{
    return (UINT64_C(1) << bits) - 1;
}

static uint64_t shift_right_jam(uint64_t value, unsigned distance)
{
    if (distance == 0)
        return value;
    if (distance < 64)
        return (value >> distance) | ((value << (64 - distance)) != 0);
    return value != 0;
}

static struct fp_value unpack(const struct fp_format *format, uint64_t bits)
{
    struct fp_value value;
    unsigned sign_position = format->fraction_bits + format->exponent_bits;
    uint64_t fraction_mask = bit_mask(format->fraction_bits);
    uint64_t exponent_mask = bit_mask(format->exponent_bits);

    value.sign = (unsigned)(bits >> sign_position);
    value.exponent_field = (unsigned)((bits >> format->fraction_bits) & exponent_mask);
    value.fraction = bits & fraction_mask;
    value.exponent = (int)value.exponent_field - format->bias;
    value.significand = value.fraction;
    if (value.exponent_field != 0)
        value.significand |= UINT64_C(1) << format->fraction_bits;
    else
        value.exponent = 1 - format->bias;
    return value;
}

static uint64_t infinity_bits(const struct fp_format *format, unsigned sign)
{
    uint64_t exponent_mask = bit_mask(format->exponent_bits);
    return ((uint64_t)sign << (format->fraction_bits + format->exponent_bits)) |
           (exponent_mask << format->fraction_bits);
}

static uint64_t quiet_nan_bits(const struct fp_format *format, unsigned sign,
                               uint64_t payload)
{
    uint64_t fraction_mask = bit_mask(format->fraction_bits);
    uint64_t quiet_bit = UINT64_C(1) << (format->fraction_bits - 1);
    payload = (payload & fraction_mask) | quiet_bit;
    return infinity_bits(format, sign) | payload;
}

static uint64_t round_pack(const struct fp_format *format, unsigned sign,
                           int exponent, uint64_t significand)
{
    unsigned fraction_bits = format->fraction_bits;
    int minimum_exponent = 1 - format->bias;
    int maximum_exponent = (int)bit_mask(format->exponent_bits) - 1 -
                           format->bias;
    uint64_t hidden_bit = UINT64_C(1) << fraction_bits;
    uint64_t sign_bits = (uint64_t)sign <<
                         (fraction_bits + format->exponent_bits);
    uint64_t rounded;
    unsigned round_bits;

    if (significand == 0)
        return sign_bits;

    if (exponent < minimum_exponent) {
        significand = shift_right_jam(
            significand, (unsigned)(minimum_exponent - exponent));
        exponent = minimum_exponent;
    }

    if (significand >= (hidden_bit << 4)) {
        significand = shift_right_jam(significand, 1);
        ++exponent;
    }
    while (significand < (hidden_bit << 3) && exponent > minimum_exponent) {
        significand <<= 1;
        --exponent;
    }

    round_bits = (unsigned)(significand & 7);
    rounded = significand >> 3;
    if (round_bits > 4 || (round_bits == 4 && (rounded & 1)))
        ++rounded;
    if (rounded >= (hidden_bit << 1)) {
        rounded >>= 1;
        ++exponent;
    }
    if (exponent > maximum_exponent)
        return infinity_bits(format, sign);

    if (exponent == minimum_exponent && rounded < hidden_bit)
        return sign_bits | rounded;
    return sign_bits |
           ((uint64_t)(exponent + format->bias) << fraction_bits) |
           (rounded & bit_mask(fraction_bits));
}

static uint64_t add_bits(const struct fp_format *format, uint64_t left_bits,
                         uint64_t right_bits, unsigned subtract)
{
    struct fp_value left = unpack(format, left_bits);
    struct fp_value right = unpack(format, right_bits);
    unsigned maximum_exponent_field =
        (unsigned)bit_mask(format->exponent_bits);
    uint64_t quiet_bit = UINT64_C(1) << (format->fraction_bits - 1);
    uint64_t sign_mask = UINT64_C(1) <<
                         (format->fraction_bits + format->exponent_bits);

    right.sign ^= subtract;
    right_bits ^= subtract ? sign_mask : 0;

    if (left.exponent_field == maximum_exponent_field && left.fraction != 0)
        return quiet_nan_bits(format, left.sign, left.fraction);
    if (right.exponent_field == maximum_exponent_field && right.fraction != 0)
        return quiet_nan_bits(format, right.sign, right.fraction);
    if (left.exponent_field == maximum_exponent_field) {
        if (right.exponent_field == maximum_exponent_field &&
            right.fraction == 0 && left.sign != right.sign)
            return quiet_nan_bits(format, 0, quiet_bit);
        return infinity_bits(format, left.sign);
    }
    if (right.exponent_field == maximum_exponent_field) {
        return infinity_bits(format, right.sign);
    }

    if (left.significand == 0 && right.significand == 0)
        return (uint64_t)(left.sign & right.sign) <<
               (format->fraction_bits + format->exponent_bits);
    if (left.significand == 0)
        return right_bits;
    if (right.significand == 0)
        return left_bits;

    if (left.exponent < right.exponent) {
        struct fp_value swap_value = left;
        uint64_t swap_bits = left_bits;
        left = right;
        right = swap_value;
        left_bits = right_bits;
        right_bits = swap_bits;
    }

    {
        unsigned distance = (unsigned)(left.exponent - right.exponent);
        uint64_t left_extended = left.significand << 3;
        uint64_t right_extended =
            shift_right_jam(right.significand << 3, distance);
        uint64_t result;
        unsigned sign = left.sign;

        if (left.sign == right.sign) {
            result = left_extended + right_extended;
        } else if (left_extended >= right_extended) {
            result = left_extended - right_extended;
        } else {
            result = right_extended - left_extended;
            sign = right.sign;
        }
        if (result == 0 && left.sign != right.sign)
            sign = 0;
        return round_pack(format, sign, left.exponent, result);
    }
}

static unsigned highest_bit(uint64_t value)
{
    unsigned bit = 0;
    while (value >>= 1)
        ++bit;
    return bit;
}

static void normalize(const struct fp_format *format, struct fp_value *value)
{
    unsigned top;
    if (value->significand == 0)
        return;
    top = highest_bit(value->significand);
    if (top < format->fraction_bits) {
        unsigned distance = format->fraction_bits - top;
        value->significand <<= distance;
        value->exponent -= (int)distance;
    }
}

static struct wide_value multiply_wide(uint64_t left, uint64_t right)
{
    uint64_t left_low = (uint32_t)left;
    uint64_t left_high = left >> 32;
    uint64_t right_low = (uint32_t)right;
    uint64_t right_high = right >> 32;
    uint64_t low_product = left_low * right_low;
    uint64_t cross_left = left_low * right_high;
    uint64_t cross_right = left_high * right_low;
    struct wide_value result;
    uint64_t previous;
    uint64_t high = left_high * right_high;

    result.low = low_product;
    previous = result.low;
    result.low += cross_left << 32;
    high += (cross_left >> 32) + (result.low < previous);
    previous = result.low;
    result.low += cross_right << 32;
    high += (cross_right >> 32) + (result.low < previous);
    result.high = high;
    return result;
}

static unsigned wide_highest_bit(struct wide_value value)
{
    if (value.high != 0)
        return 64 + highest_bit(value.high);
    return highest_bit(value.low);
}

static uint64_t wide_shift_right_jam(struct wide_value value, unsigned distance)
{
    uint64_t result;
    int discarded;

    if (distance == 0) {
        result = value.low;
        discarded = value.high != 0;
    } else if (distance < 64) {
        result = (value.low >> distance) | (value.high << (64 - distance));
        discarded = (value.low << (64 - distance)) != 0;
    } else if (distance == 64) {
        result = value.high;
        discarded = value.low != 0;
    } else if (distance < 128) {
        unsigned high_distance = distance - 64;
        result = value.high >> high_distance;
        discarded = value.low != 0 ||
                    (value.high << (64 - high_distance)) != 0;
    } else {
        result = 0;
        discarded = value.low != 0 || value.high != 0;
    }
    return result | (discarded != 0);
}

static uint64_t multiply_bits(const struct fp_format *format, uint64_t left_bits,
                              uint64_t right_bits)
{
    struct fp_value left = unpack(format, left_bits);
    struct fp_value right = unpack(format, right_bits);
    unsigned sign = left.sign ^ right.sign;
    unsigned maximum_exponent_field =
        (unsigned)bit_mask(format->exponent_bits);
    uint64_t quiet_bit = UINT64_C(1) << (format->fraction_bits - 1);
    struct wide_value product;
    unsigned product_top;
    unsigned target_top = format->fraction_bits + 3;
    int exponent;

    if ((left.exponent_field == maximum_exponent_field && left.fraction != 0) ||
        (right.exponent_field == maximum_exponent_field && right.fraction != 0))
        return quiet_nan_bits(format,
                              left.exponent_field == maximum_exponent_field &&
                                      left.fraction != 0
                                  ? left.sign
                                  : right.sign,
                              left.exponent_field == maximum_exponent_field &&
                                      left.fraction != 0
                                  ? left.fraction
                                  : right.fraction);

    if ((left.exponent_field == maximum_exponent_field &&
         right.significand == 0) ||
        (right.exponent_field == maximum_exponent_field &&
         left.significand == 0))
        return quiet_nan_bits(format, sign, quiet_bit);
    if (left.exponent_field == maximum_exponent_field ||
        right.exponent_field == maximum_exponent_field)
        return infinity_bits(format, sign);
    if (left.significand == 0 || right.significand == 0)
        return (uint64_t)sign <<
               (format->fraction_bits + format->exponent_bits);

    normalize(format, &left);
    normalize(format, &right);
    product = multiply_wide(left.significand, right.significand);
    product_top = wide_highest_bit(product);
    exponent = left.exponent + right.exponent +
               (int)product_top - 2 * (int)format->fraction_bits;
    return round_pack(format, sign, exponent,
                      wide_shift_right_jam(product, product_top - target_top));
}

static uint64_t divide_bits(const struct fp_format *format, uint64_t left_bits,
                            uint64_t right_bits)
{
    struct fp_value left = unpack(format, left_bits);
    struct fp_value right = unpack(format, right_bits);
    unsigned sign = left.sign ^ right.sign;
    unsigned maximum_exponent_field =
        (unsigned)bit_mask(format->exponent_bits);
    uint64_t quiet_bit = UINT64_C(1) << (format->fraction_bits - 1);
    uint64_t remainder;
    uint64_t quotient = 1;
    int exponent;
    unsigned index;

    if ((left.exponent_field == maximum_exponent_field && left.fraction != 0) ||
        (right.exponent_field == maximum_exponent_field && right.fraction != 0))
        return quiet_nan_bits(format,
                              left.exponent_field == maximum_exponent_field &&
                                      left.fraction != 0
                                  ? left.sign
                                  : right.sign,
                              left.exponent_field == maximum_exponent_field &&
                                      left.fraction != 0
                                  ? left.fraction
                                  : right.fraction);

    if ((left.exponent_field == maximum_exponent_field &&
         right.exponent_field == maximum_exponent_field) ||
        (left.significand == 0 && right.significand == 0))
        return quiet_nan_bits(format, 0, quiet_bit);
    if (left.exponent_field == maximum_exponent_field)
        return infinity_bits(format, sign);
    if (right.exponent_field == maximum_exponent_field)
        return (uint64_t)sign <<
               (format->fraction_bits + format->exponent_bits);
    if (right.significand == 0)
        return infinity_bits(format, sign);
    if (left.significand == 0)
        return (uint64_t)sign <<
               (format->fraction_bits + format->exponent_bits);

    normalize(format, &left);
    normalize(format, &right);
    exponent = left.exponent - right.exponent;
    if (left.significand < right.significand) {
        left.significand <<= 1;
        --exponent;
    }
    remainder = left.significand - right.significand;
    for (index = 0; index < format->fraction_bits + 3; ++index) {
        remainder <<= 1;
        quotient <<= 1;
        if (remainder >= right.significand) {
            remainder -= right.significand;
            quotient |= 1;
        }
    }
    if (remainder != 0)
        quotient |= 1;
    return round_pack(format, sign, exponent, quotient);
}

static int compare_bits(const struct fp_format *format, uint64_t left_bits,
                        uint64_t right_bits, int *unordered)
{
    struct fp_value left = unpack(format, left_bits);
    struct fp_value right = unpack(format, right_bits);
    uint64_t sign_mask = UINT64_C(1) <<
                         (format->fraction_bits + format->exponent_bits);
    uint64_t magnitude_left = left_bits & ~sign_mask;
    uint64_t magnitude_right = right_bits & ~sign_mask;

    *unordered = 0;
    if ((left.exponent_field == bit_mask(format->exponent_bits) &&
         left.fraction != 0) ||
        (right.exponent_field == bit_mask(format->exponent_bits) &&
         right.fraction != 0)) {
        *unordered = 1;
        return 0;
    }
    if (magnitude_left == 0 && magnitude_right == 0)
        return 0;
    if (left.sign != right.sign)
        return left.sign ? -1 : 1;
    if (magnitude_left == magnitude_right)
        return 0;
    if (left.sign)
        return magnitude_left > magnitude_right ? -1 : 1;
    return magnitude_left < magnitude_right ? -1 : 1;
}

static uint64_t integer_to_fp(const struct fp_format *format, uint64_t magnitude,
                              unsigned sign)
{
    unsigned top;
    unsigned target_top = format->fraction_bits + 3;
    uint64_t extended;

    if (magnitude == 0)
        return (uint64_t)sign <<
               (format->fraction_bits + format->exponent_bits);
    top = highest_bit(magnitude);
    extended = top > target_top
                   ? shift_right_jam(magnitude, top - target_top)
                   : magnitude << (target_top - top);
    return round_pack(format, sign, (int)top, extended);
}

static uint64_t fp_to_integer(const struct fp_format *format, uint64_t bits,
                              unsigned result_bits, unsigned is_unsigned)
{
    struct fp_value value = unpack(format, bits);
    uint64_t maximum = bit_mask(result_bits);
    uint64_t magnitude;
    int shift;

    if (value.exponent_field == bit_mask(format->exponent_bits) ||
        value.significand == 0)
        return 0;
    if (value.exponent < 0)
        return 0;
    shift = (int)format->fraction_bits - value.exponent;
    if (shift >= 64)
        magnitude = 0;
    else if (shift > 0)
        magnitude = value.significand >> shift;
    else if (-shift >= 64)
        magnitude = maximum + (value.sign != 0);
    else
        magnitude = value.significand << (unsigned)-shift;

    if (is_unsigned) {
        if (value.sign)
            return 0;
        return magnitude > maximum ? maximum : magnitude;
    }
    if (value.sign) {
        uint64_t negative_limit = UINT64_C(1) << (result_bits - 1);
        if (magnitude >= negative_limit)
            return negative_limit;
        return (UINT64_C(0) - magnitude) & maximum;
    }
    {
        uint64_t positive_limit = (UINT64_C(1) << (result_bits - 1)) - 1;
        return magnitude > positive_limit ? positive_limit : magnitude;
    }
}

static uint32_t float_bits(float value)
{
    union {
        float f;
        uint32_t u;
    } bits;
    bits.f = value;
    return bits.u;
}

static uint64_t double_bits(double value)
{
    union {
        double f;
        uint64_t u;
    } bits;
    bits.f = value;
    return bits.u;
}

static float float_from_bits(uint32_t value)
{
    union {
        float f;
        uint32_t u;
    } bits;
    bits.u = value;
    return bits.f;
}

static double double_from_bits(uint64_t value)
{
    union {
        double f;
        uint64_t u;
    } bits;
    bits.u = value;
    return bits.f;
}

float __addsf3(float left, float right)
{
    return float_from_bits((uint32_t)add_bits(&fp32, float_bits(left),
                                               float_bits(right), 0));
}

float __subsf3(float left, float right)
{
    return float_from_bits((uint32_t)add_bits(&fp32, float_bits(left),
                                               float_bits(right), 1));
}

float __mulsf3(float left, float right)
{
    return float_from_bits((uint32_t)multiply_bits(&fp32, float_bits(left),
                                                    float_bits(right)));
}

float __divsf3(float left, float right)
{
    return float_from_bits((uint32_t)divide_bits(&fp32, float_bits(left),
                                                  float_bits(right)));
}

double __adddf3(double left, double right)
{
    return double_from_bits(add_bits(&fp64, double_bits(left), double_bits(right), 0));
}

double __subdf3(double left, double right)
{
    return double_from_bits(add_bits(&fp64, double_bits(left), double_bits(right), 1));
}

double __muldf3(double left, double right)
{
    return double_from_bits(multiply_bits(&fp64, double_bits(left), double_bits(right)));
}

double __divdf3(double left, double right)
{
    return double_from_bits(divide_bits(&fp64, double_bits(left), double_bits(right)));
}

static int comparison_result(const struct fp_format *format, uint64_t left,
                             uint64_t right, int unordered_value)
{
    int unordered;
    int result = compare_bits(format, left, right, &unordered);
    return unordered ? (int)unordered_value : result;
}

int __eqsf2(float left, float right)
{
    return comparison_result(&fp32, float_bits(left), float_bits(right), 1);
}

int __nesf2(float left, float right)
{
    int result = comparison_result(&fp32, float_bits(left), float_bits(right), 1);
    return result == 0 ? 0 : 1;
}

int __gtsf2(float left, float right)
{
    return comparison_result(&fp32, float_bits(left), float_bits(right), -1);
}

int __ltsf2(float left, float right)
{
    return comparison_result(&fp32, float_bits(left), float_bits(right), 1);
}

int __gesf2(float left, float right)
{
    return comparison_result(&fp32, float_bits(left), float_bits(right), -1);
}

int __lesf2(float left, float right)
{
    return comparison_result(&fp32, float_bits(left), float_bits(right), 1);
}

int __cmpsf2(float left, float right)
{
    return comparison_result(&fp32, float_bits(left), float_bits(right), 1);
}

int __unordsf2(float left, float right)
{
    int unordered;
    (void)compare_bits(&fp32, float_bits(left), float_bits(right), &unordered);
    return unordered;
}

int __eqdf2(double left, double right)
{
    return comparison_result(&fp64, double_bits(left), double_bits(right), 1);
}

int __nedf2(double left, double right)
{
    int result = comparison_result(&fp64, double_bits(left), double_bits(right), 1);
    return result == 0 ? 0 : 1;
}

int __gtdf2(double left, double right)
{
    return comparison_result(&fp64, double_bits(left), double_bits(right), -1);
}

int __ltdf2(double left, double right)
{
    return comparison_result(&fp64, double_bits(left), double_bits(right), 1);
}

int __gedf2(double left, double right)
{
    return comparison_result(&fp64, double_bits(left), double_bits(right), -1);
}

int __ledf2(double left, double right)
{
    return comparison_result(&fp64, double_bits(left), double_bits(right), 1);
}

int __cmpdf2(double left, double right)
{
    return comparison_result(&fp64, double_bits(left), double_bits(right), 1);
}

int __unorddf2(double left, double right)
{
    int unordered;
    (void)compare_bits(&fp64, double_bits(left), double_bits(right), &unordered);
    return unordered;
}

int32_t __fixsfsi(float value)
{
    return (int32_t)fp_to_integer(&fp32, float_bits(value), 32, 0);
}

int32_t __fixdfsi(double value)
{
    return (int32_t)fp_to_integer(&fp64, double_bits(value), 32, 0);
}

uint32_t __fixunssfsi(float value)
{
    return (uint32_t)fp_to_integer(&fp32, float_bits(value), 32, 1);
}

uint32_t __fixunsdfsi(double value)
{
    return (uint32_t)fp_to_integer(&fp64, double_bits(value), 32, 1);
}

float __floatsisf(int32_t value)
{
    uint32_t bits = (uint32_t)value;
    unsigned sign = value < 0;
    uint32_t magnitude = sign ? (uint32_t)(0 - bits) : bits;
    return float_from_bits((uint32_t)integer_to_fp(&fp32, magnitude, sign));
}

double __floatsidf(int32_t value)
{
    uint32_t bits = (uint32_t)value;
    unsigned sign = value < 0;
    uint32_t magnitude = sign ? (uint32_t)(0 - bits) : bits;
    return double_from_bits(integer_to_fp(&fp64, magnitude, sign));
}

float __floatunsisf(uint32_t value)
{
    return float_from_bits((uint32_t)integer_to_fp(&fp32, value, 0));
}

double __floatunsidf(uint32_t value)
{
    return double_from_bits(integer_to_fp(&fp64, value, 0));
}

double __extendsfdf2(float value)
{
    uint32_t source_bits = float_bits(value);
    struct fp_value source = unpack(&fp32, source_bits);
    uint32_t maximum_source_exponent = (uint32_t)bit_mask(fp32.exponent_bits);
    uint64_t sign = (uint64_t)source.sign << 63;

    if (source.exponent_field == maximum_source_exponent) {
        uint64_t payload = (uint64_t)source.fraction <<
                           (fp64.fraction_bits - fp32.fraction_bits);
        if (source.fraction != 0)
            return double_from_bits(quiet_nan_bits(&fp64, source.sign, payload));
        return double_from_bits(infinity_bits(&fp64, source.sign));
    }
    if (source.significand == 0)
        return double_from_bits(sign);
    return double_from_bits(round_pack(
        &fp64, source.sign, source.exponent,
        source.significand << (fp64.fraction_bits - fp32.fraction_bits + 3)));
}

float __truncdfsf2(double value)
{
    struct fp_value source = unpack(&fp64, double_bits(value));
    uint32_t maximum_source_exponent = (uint32_t)bit_mask(fp64.exponent_bits);

    if (source.exponent_field == maximum_source_exponent) {
        uint64_t payload = source.fraction >>
                           (fp64.fraction_bits - fp32.fraction_bits);
        if (source.fraction != 0)
            return float_from_bits((uint32_t)quiet_nan_bits(
                &fp32, source.sign, payload));
        return float_from_bits((uint32_t)infinity_bits(&fp32, source.sign));
    }
    if (source.significand == 0)
        return float_from_bits((uint32_t)source.sign << 31);
    return float_from_bits((uint32_t)round_pack(
        &fp32, source.sign, source.exponent,
        shift_right_jam(source.significand << 3,
                        fp64.fraction_bits - fp32.fraction_bits)));
}
