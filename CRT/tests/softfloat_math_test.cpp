#include <catch2/catch_test_macros.hpp>

#include <cstdint>

#include <math.h>

extern "C" int undos_test_math_domain_error(void);

namespace {

int math_error;

uint64_t bits(double value)
{
    union {
        double value;
        uint64_t bits;
    } representation{value};
    return representation.bits;
}

uint32_t bits(float value)
{
    union {
        float value;
        uint32_t bits;
    } representation{value};
    return representation.bits;
}

double from_bits(uint64_t value)
{
    union {
        double value;
        uint64_t bits;
    } representation{};
    representation.bits = value;
    return representation.value;
}

float from_bits(uint32_t value)
{
    union {
        float value;
        uint32_t bits;
    } representation{};
    representation.bits = value;
    return representation.value;
}

} // namespace

extern "C" int *__undos_errno()
{
    return &math_error;
}

TEST_CASE("software math absolute value and rounding preserve IEEE encodings")
{
    CHECK(bits(fabs(from_bits(UINT64_C(0x8000000000000000)))) == 0);
    CHECK(bits(fabs(from_bits(UINT64_C(0xfff8000000001234)))) ==
          UINT64_C(0x7ff8000000001234));
    CHECK(bits(fabsf(from_bits(UINT32_C(0x80000000)))) == 0);
    CHECK(bits(fabsf(from_bits(UINT32_C(0xffc01234)))) ==
          UINT32_C(0x7fc01234));

    CHECK(bits(floor(-1.25)) == bits(-2.0));
    CHECK(bits(ceil(1.25)) == bits(2.0));
    CHECK(bits(trunc(-1.75)) == bits(-1.0));
    CHECK(bits(round(0.5)) == bits(1.0));
    CHECK(bits(round(-0.5)) == bits(-1.0));
    CHECK(bits(round(1.5)) == bits(2.0));
    CHECK(bits(round(-1.5)) == bits(-2.0));
    CHECK(bits(trunc(from_bits(UINT64_C(0x8000000000000001)))) ==
          UINT64_C(0x8000000000000000));
    CHECK(bits(floor(from_bits(UINT64_C(0x8000000000000001)))) ==
          bits(-1.0));
    CHECK(bits(ceil(from_bits(UINT64_C(1)))) == bits(1.0));
    CHECK(bits(floor(from_bits(UINT64_C(0x7ff0000000000000)))) ==
          UINT64_C(0x7ff0000000000000));
    CHECK(bits(round(from_bits(UINT64_C(0xfff0000000000042)))) ==
          UINT64_C(0xfff8000000000042));
}

TEST_CASE("software square root handles finite values, subnormals and domain errors")
{
    CHECK(bits(sqrt(-0.0)) == UINT64_C(0x8000000000000000));
    CHECK(bits(sqrt(0.0)) == 0);
    CHECK(bits(sqrt(1.0)) == bits(1.0));
    CHECK(bits(sqrt(2.0)) == UINT64_C(0x3ff6a09e667f3bcd));
    CHECK(bits(sqrt(4.0)) == bits(2.0));
    CHECK(bits(sqrt(from_bits(UINT64_C(1)))) ==
          UINT64_C(0x1e60000000000000));
    CHECK(bits(sqrtf(2.0f)) == UINT32_C(0x3fb504f3));
    CHECK(bits(sqrt(from_bits(UINT64_C(0x7ff0000000000000)))) ==
          UINT64_C(0x7ff0000000000000));
    CHECK(bits(sqrt(from_bits(UINT64_C(0xfff0000000000001)))) ==
          UINT64_C(0xfff8000000000001));

    math_error = 0;
    const uint64_t negative_result = bits(sqrt(-1.0));
    CHECK(negative_result == UINT64_C(0x7ff8000000000000));
    CHECK(math_error == undos_test_math_domain_error());
    math_error = 0;
    CHECK(bits(sqrt(from_bits(UINT64_C(0xfff0000000000000)))) ==
          UINT64_C(0x7ff8000000000000));
    CHECK(math_error == undos_test_math_domain_error());
    CHECK(bits(sqrtf(-1.0f)) == UINT32_C(0x7fc00000));
}

TEST_CASE("software fmod preserves remainder sign and handles exceptional inputs")
{
    CHECK(bits(fmod(5.5, 2.0)) == bits(1.5));
    CHECK(bits(fmod(-5.5, 2.0)) == bits(-1.5));
    CHECK(bits(fmod(-0.0, 3.0)) == UINT64_C(0x8000000000000000));
    CHECK(bits(fmod(1.0, from_bits(UINT64_C(0x7ff0000000000000)))) ==
          bits(1.0));
    CHECK(bits(fmod(from_bits(UINT64_C(3)), from_bits(UINT64_C(2)))) == 1);
    CHECK(bits(fmod(1.0, from_bits(UINT64_C(1)))) == 0);
    CHECK(bits(fmod(from_bits(UINT64_C(0x733a5031820bb975)),
                    from_bits(UINT64_C(0x0040c32179709461)))) ==
          UINT64_C(0x000b7a89c85414e8));
    CHECK(bits(fmod(from_bits(UINT64_C(0x7ff8000000000042)), 1.0)) ==
          UINT64_C(0x7ff8000000000042));

    math_error = 0;
    CHECK(bits(fmod(from_bits(UINT64_C(0x7ff0000000000000)), 1.0)) ==
          UINT64_C(0x7ff8000000000000));
    CHECK(math_error == undos_test_math_domain_error());
    math_error = 0;
    CHECK(bits(fmod(1.0, 0.0)) == UINT64_C(0x7ff8000000000000));
    CHECK(math_error == undos_test_math_domain_error());
}
