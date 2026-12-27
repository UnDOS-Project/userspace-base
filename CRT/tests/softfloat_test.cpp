#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>

extern "C" {
float __addsf3(float, float);
float __subsf3(float, float);
float __mulsf3(float, float);
float __divsf3(float, float);
double __adddf3(double, double);
double __subdf3(double, double);
double __muldf3(double, double);
double __divdf3(double, double);
int __eqsf2(float, float);
int __nesf2(float, float);
int __gtsf2(float, float);
int __ltsf2(float, float);
int __gesf2(float, float);
int __lesf2(float, float);
int __unordsf2(float, float);
int __eqdf2(double, double);
int __nedf2(double, double);
int __gtdf2(double, double);
int __ltdf2(double, double);
int __gedf2(double, double);
int __ledf2(double, double);
int __unorddf2(double, double);
int32_t __fixsfsi(float);
int32_t __fixdfsi(double);
uint32_t __fixunssfsi(float);
uint32_t __fixunsdfsi(double);
float __floatsisf(int32_t);
double __floatsidf(int32_t);
float __floatunsisf(uint32_t);
double __floatunsidf(uint32_t);
double __extendsfdf2(float);
float __truncdfsf2(double);
}

namespace {

uint32_t bits(float value)
{
    union {
        float value;
        uint32_t bits;
    } result{value};
    return result.bits;
}

uint64_t bits(double value)
{
    union {
        double value;
        uint64_t bits;
    } result{value};
    return result.bits;
}

float from_bits(uint32_t value)
{
    union {
        float value;
        uint32_t bits;
    } result{};
    result.bits = value;
    return result.value;
}

double from_bits(uint64_t value)
{
    union {
        double value;
        uint64_t bits;
    } result{};
    result.bits = value;
    return result.value;
}

bool same(float actual, float expected)
{
    return std::isnan(expected) ? std::isnan(actual) : bits(actual) == bits(expected);
}

bool same(double actual, double expected)
{
    return std::isnan(expected) ? std::isnan(actual) : bits(actual) == bits(expected);
}

uint64_t next_random(uint64_t &state)
{
    state ^= state << 13;
    state ^= state >> 7;
    state ^= state << 17;
    return state;
}

template<typename Float>
void check_order(Float left, Float right, int (*equal)(Float, Float),
                 int (*not_equal)(Float, Float), int (*greater)(Float, Float),
                 int (*less)(Float, Float), int (*greater_equal)(Float, Float),
                 int (*less_equal)(Float, Float), int (*unordered)(Float, Float))
{
    if (std::isnan(left) || std::isnan(right)) {
        REQUIRE(equal(left, right) != 0);
        REQUIRE(not_equal(left, right) != 0);
        REQUIRE(greater(left, right) < 0);
        REQUIRE(less(left, right) > 0);
        REQUIRE(greater_equal(left, right) < 0);
        REQUIRE(less_equal(left, right) > 0);
        REQUIRE(unordered(left, right) == 1);
        return;
    }
    REQUIRE((equal(left, right) == 0) == (left == right));
    REQUIRE((not_equal(left, right) != 0) == (left != right));
    REQUIRE((greater(left, right) > 0) == (left > right));
    REQUIRE((less(left, right) < 0) == (left < right));
    REQUIRE((greater_equal(left, right) >= 0) == (left >= right));
    REQUIRE((less_equal(left, right) <= 0) == (left <= right));
    REQUIRE(unordered(left, right) == 0);
}

} // namespace

TEST_CASE("i386 software-float arithmetic matches IEEE host arithmetic")
{
    const uint32_t edge_float_bits[] = {
        0, 0x80000000u, 1, 0x007fffffu, 0x00800000u, 0x3f800000u,
        0x7f7fffffu, 0x7f800000u, 0xff800000u, 0x7fc00001u,
    };
    const uint64_t edge_double_bits[] = {
        0, 0x8000000000000000ull, 1, 0x000fffffffffffffull,
        0x0010000000000000ull, 0x3ff0000000000000ull,
        0x7fefffffffffffffull, 0x7ff0000000000000ull,
        0xfff0000000000000ull, 0x7ff8000000000001ull,
    };
    uint64_t state = 0x9e3779b97f4a7c15ull;

    CHECK(bits(__addsf3(1.0f, -1.0f)) == bits(0.0f));
    CHECK(bits(__addsf3(-1.0f, 1.0f)) == bits(0.0f));
    CHECK(bits(__subsf3(-1.0f, -1.0f)) == bits(0.0f));
    CHECK(bits(__adddf3(1.0, -1.0)) == bits(0.0));
    CHECK(bits(__adddf3(-1.0, 1.0)) == bits(0.0));
    CHECK(bits(__subdf3(-1.0, -1.0)) == bits(0.0));

    for (unsigned index = 0; index < 12000; ++index) {
        uint32_t left_bits = index < 10
                                 ? edge_float_bits[index]
                                 : static_cast<uint32_t>(next_random(state));
        uint32_t right_bits = index < 10
                                  ? edge_float_bits[(index * 7 + 3) % 10]
                                  : static_cast<uint32_t>(next_random(state));
        float left = from_bits(left_bits);
        float right = from_bits(right_bits);
        CHECK(same(__addsf3(left, right), left + right));
        CHECK(same(__subsf3(left, right), left - right));
        CHECK(same(__mulsf3(left, right), left * right));
        CHECK(same(__divsf3(left, right), left / right));
        check_order(left, right, __eqsf2, __nesf2, __gtsf2, __ltsf2,
                    __gesf2, __lesf2, __unordsf2);
    }

    for (unsigned index = 0; index < 12000; ++index) {
        uint64_t left_bits = index < 10
                                 ? edge_double_bits[index]
                                 : next_random(state);
        uint64_t right_bits = index < 10
                                  ? edge_double_bits[(index * 7 + 3) % 10]
                                  : next_random(state);
        double left = from_bits(left_bits);
        double right = from_bits(right_bits);
        CHECK(same(__adddf3(left, right), left + right));
        CHECK(same(__subdf3(left, right), left - right));
        CHECK(same(__muldf3(left, right), left * right));
        CHECK(same(__divdf3(left, right), left / right));
        check_order(left, right, __eqdf2, __nedf2, __gtdf2, __ltdf2,
                    __gedf2, __ledf2, __unorddf2);
    }
}

TEST_CASE("i386 software-float conversions preserve values and rounding")
{
    for (int32_t value : {INT32_MIN, -16777217, -1, 0, 1, 16777217, INT32_MAX}) {
        CHECK(bits(__floatsisf(value)) == bits(static_cast<float>(value)));
        CHECK(bits(__floatsidf(value)) == bits(static_cast<double>(value)));
    }
    for (uint32_t value : {0u, 1u, 16777217u, 2147483648u, UINT32_MAX}) {
        CHECK(bits(__floatunsisf(value)) == bits(static_cast<float>(value)));
        CHECK(bits(__floatunsidf(value)) == bits(static_cast<double>(value)));
    }
    for (double value : {-2147483648.0, -123.75, -0.75, 0.0, 123.75, 2147483647.0}) {
        CHECK(__fixdfsi(value) == static_cast<int32_t>(value));
    }
    for (float value : {-123.75f, -0.75f, 0.0f, 123.75f, 2147483520.0f}) {
        CHECK(__fixsfsi(value) == static_cast<int32_t>(value));
    }
    for (double value : {0.0, 0.75, 123.75, 4294967040.0}) {
        CHECK(__fixunsdfsi(value) == static_cast<uint32_t>(value));
    }
    for (float value : {0.0f, 0.75f, 123.75f, 4294967040.0f}) {
        CHECK(__fixunssfsi(value) == static_cast<uint32_t>(value));
    }
    for (float value : {std::numeric_limits<float>::denorm_min(),
                        std::numeric_limits<float>::min(), -1.5f,
                        std::numeric_limits<float>::max(),
                        std::numeric_limits<float>::infinity()}) {
        CHECK(bits(__extendsfdf2(value)) == bits(static_cast<double>(value)));
    }
    for (double value : {std::numeric_limits<double>::denorm_min(),
                         static_cast<double>(std::numeric_limits<float>::denorm_min()),
                         static_cast<double>(std::numeric_limits<float>::min()), -1.5,
                         static_cast<double>(std::numeric_limits<float>::max()),
                         std::numeric_limits<double>::infinity()}) {
        CHECK(same(__truncdfsf2(value), static_cast<float>(value)));
    }
}
