/* Every CMake target builds the 8086-SSE specialization, so these results are the same bits on x86_64, arm64 and wasm:
 * the default NaN has the sign bit set, a NaN operand A wins over operand B, invalid conversions return the
 * x86 integer values, and tininess is detected after rounding. */
#include <softfloat.h>

#include <stdint.h>
#include <stdio.h>

static int failures = 0;

static void expect_u32(uint32_t got, uint32_t want, const char* what)
{
    if (got != want) {
        fprintf(stderr, "FAIL: %s: got 0x%08x, want 0x%08x\n", what, (unsigned) got, (unsigned) want);
        ++failures;
    }
}

static void expect_u64(uint64_t got, uint64_t want, const char* what)
{
    if (got != want) {
        fprintf(stderr, "FAIL: %s: got 0x%016llx, want 0x%016llx\n", what, (unsigned long long) got,
                (unsigned long long) want);
        ++failures;
    }
}

static softfloat32_t f32(uint32_t v)
{
    softfloat32_t r = {v};
    return r;
}

static softfloat64_t f64(uint64_t v)
{
    softfloat64_t r = {v};
    return r;
}

static void default_nan(void)
{
    expect_u32(f32_div(f32(0), f32(0)).v, 0xFFC00000u, "f32 0/0");
    expect_u32(f32_sub(f32(0x7F800000u), f32(0x7F800000u)).v, 0xFFC00000u, "f32 inf-inf");
    expect_u32(f32_mul(f32(0), f32(0x7F800000u)).v, 0xFFC00000u, "f32 0*inf");
    expect_u32(f32_sqrt(f32(0xBF800000u)).v, 0xFFC00000u, "f32 sqrt(-1)");

    expect_u64(f64_div(f64(0), f64(0)).v, UINT64_C(0xFFF8000000000000), "f64 0/0");
    expect_u64(f64_sub(f64(UINT64_C(0x7FF0000000000000)), f64(UINT64_C(0x7FF0000000000000))).v,
               UINT64_C(0xFFF8000000000000), "f64 inf-inf");
    expect_u64(f64_mul(f64(0), f64(UINT64_C(0x7FF0000000000000))).v, UINT64_C(0xFFF8000000000000), "f64 0*inf");
    expect_u64(f64_sqrt(f64(UINT64_C(0xBFF0000000000000))).v, UINT64_C(0xFFF8000000000000), "f64 sqrt(-1)");

    const softfloat128_t zero = {{0, 0}};
    const softfloat128_t nan = f128_div(zero, zero);
    expect_u64(nan.v[1], UINT64_C(0xFFFF800000000000), "f128 0/0 high word");
    expect_u64(nan.v[0], 0, "f128 0/0 low word");
}

static void nan_propagation(void)
{
    expect_u32(f32_add(f32(0x7FC00001u), f32(0x7F800002u)).v, 0x7FC00001u, "f32 quiet A + signalling B");
    expect_u32(f32_mul(f32(0xFFC00005u), f32(0x7F800003u)).v, 0xFFC00005u, "f32 quiet A * signalling B");
    expect_u32(f32_add(f32(0x7F800001u), f32(0x7FC00002u)).v, 0x7FC00001u, "f32 signalling A + quiet B");
    expect_u32(f32_add(f32(0x3F800000u), f32(0x7F800002u)).v, 0x7FC00002u, "f32 1 + signalling B");

    expect_u64(f64_add(f64(UINT64_C(0x7FF8000000000001)), f64(UINT64_C(0x7FF0000000000002))).v,
               UINT64_C(0x7FF8000000000001), "f64 quiet A + signalling B");
    expect_u64(f64_mul(f64(UINT64_C(0xFFF8000000000005)), f64(UINT64_C(0x7FF0000000000003))).v,
               UINT64_C(0xFFF8000000000005), "f64 quiet A * signalling B");
    expect_u64(f64_add(f64(UINT64_C(0x7FF0000000000001)), f64(UINT64_C(0x7FF8000000000002))).v,
               UINT64_C(0x7FF8000000000001), "f64 signalling A + quiet B");
    expect_u64(f64_add(f64(UINT64_C(0x3FF0000000000000)), f64(UINT64_C(0x7FF0000000000002))).v,
               UINT64_C(0x7FF8000000000002), "f64 1 + signalling B");
}

static void nan_conversion(void)
{
    expect_u64(f32_to_f64(f32(0x7F800001u)).v, UINT64_C(0x7FF8000020000000), "f32->f64 signalling NaN");
    expect_u64(f32_to_f64(f32(0xFF800005u)).v, UINT64_C(0xFFF80000A0000000), "f32->f64 negative signalling NaN");
    expect_u32(f64_to_f32(f64(UINT64_C(0xFFF0000020000000))).v, 0xFFC00001u, "f64->f32 signalling NaN");
    expect_u32(f64_to_f32(f64(UINT64_C(0x7FF0000000000001))).v, 0x7FC00000u, "f64->f32 signalling NaN, low payload");
}

static void invalid_integer_conversion(void)
{
    expect_u32((uint32_t) f32_to_i32(f32(0x7FC00000u), softfloat_round_near_even, false), 0x80000000u,
               "f32 NaN -> i32");
    expect_u32((uint32_t) f32_to_ui32(f32(0x7FC00000u), softfloat_round_near_even, false), 0xFFFFFFFFu,
               "f32 NaN -> ui32");
    expect_u64((uint64_t) f64_to_i64(f64(UINT64_C(0x7FF0000000000000)), softfloat_round_near_even, false),
               UINT64_C(0x8000000000000000), "f64 +inf -> i64");
    expect_u64((uint64_t) f64_to_ui64(f64(UINT64_C(0xFFF0000000000000)), softfloat_round_near_even, false),
               UINT64_C(0xFFFFFFFFFFFFFFFF), "f64 -inf -> ui64");
}

static void tininess_after_rounding(void)
{
    /* (1 + 2^-13) * (1 - 2^-13) * 2^-126 rounds up to the smallest normal, so it is inexact but not tiny. */
    softfloat_exceptionFlags = 0;
    expect_u32(f32_mul(f32(0x3F800400u), f32(0x007FFC00u)).v, 0x00800000u, "f32 product rounding to min normal");
    expect_u32(softfloat_exceptionFlags, softfloat_flag_inexact, "f32 product rounding to min normal: flags");
    softfloat_exceptionFlags = 0;
}

int main(void)
{
    default_nan();
    nan_propagation();
    nan_conversion();
    invalid_integer_conversion();
    tininess_after_rounding();
    return failures == 0 ? 0 : 1;
}
