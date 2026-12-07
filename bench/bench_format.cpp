/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Formatted output and number conversion: PR_*printf, PR_sscanf and the
 * dtoa-based floating-point conversions. */

#include <benchmark/benchmark.h>

#include "nspr.h"

static void
BM_PR_snprintf_Integers(benchmark::State& state)
{
    char buf[128];
    PRInt32 i = -123456;
    PRUint32 u = 0xdeadbeef;
    PRInt64 ll = PR_INT64(9876543210123);
    for (auto _ : state) {
        benchmark::DoNotOptimize(
            PR_snprintf(buf, sizeof(buf), "%d %u %x %lld %08X", i, u, u, ll, u));
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_PR_snprintf_Integers);

static void
BM_PR_snprintf_Strings(benchmark::State& state)
{
    char buf[256];
    for (auto _ : state) {
        benchmark::DoNotOptimize(
            PR_snprintf(buf, sizeof(buf), "%s: %-12s|%12s|%.4s", "header",
                        "left", "right", "truncated"));
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_PR_snprintf_Strings);

static void
BM_PR_snprintf_Double(benchmark::State& state)
{
    char buf[128];
    double d = 3.14159265358979;
    for (auto _ : state) {
        benchmark::DoNotOptimize(
            PR_snprintf(buf, sizeof(buf), "%f %.3e %g", d, d * 1e10, d / 7));
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_PR_snprintf_Double);

static void
BM_PR_smprintf(benchmark::State& state)
{
    for (auto _ : state) {
        char* s = PR_smprintf("%s=%d; path=%s; max-age=%u", "session", 42,
                              "/some/longer/path/for/the/cookie", 86400u);
        benchmark::DoNotOptimize(s);
        PR_smprintf_free(s);
    }
}
BENCHMARK(BM_PR_smprintf);

static void
BM_PR_sprintf_append(benchmark::State& state)
{
    for (auto _ : state) {
        char* s = nullptr;
        for (int i = 0; i < 32; i++) {
            s = PR_sprintf_append(s, "%d,", i);
        }
        benchmark::DoNotOptimize(s);
        PR_smprintf_free(s);
    }
}
BENCHMARK(BM_PR_sprintf_append);

static void
BM_PR_sscanf(benchmark::State& state)
{
    for (auto _ : state) {
        PRInt32 a, b;
        PRUint32 c;
        char word[32];
        double d;
        benchmark::DoNotOptimize(PR_sscanf("123 -456 deadbeef token 2.5e3",
                                           "%d %d %x %31s %lf", &a, &b, &c, word,
                                           &d));
        benchmark::DoNotOptimize(a + b + c + d);
    }
}
BENCHMARK(BM_PR_sscanf);

static void
Strtod(benchmark::State& state, const char* input)
{
    for (auto _ : state) {
        char* end;
        benchmark::DoNotOptimize(PR_strtod(input, &end));
        benchmark::DoNotOptimize(end);
    }
}
BENCHMARK_CAPTURE(Strtod, integer, "1234567");
BENCHMARK_CAPTURE(Strtod, short_decimal, "3.25");
BENCHMARK_CAPTURE(Strtod, long_decimal, "2.718281828459045235360287");
BENCHMARK_CAPTURE(Strtod, exponent, "6.02214076e23");
BENCHMARK_CAPTURE(Strtod, denormal, "4.9406564584124654e-324");

static void
Dtoa(benchmark::State& state, double value)
{
    char buf[64];
    for (auto _ : state) {
        PRIntn decpt, sign;
        char* rve;
        /* Mode 0: the shortest string that rounds back to the same double. */
        benchmark::DoNotOptimize(
            PR_dtoa(value, 0, 0, &decpt, &sign, &rve, buf, sizeof(buf)));
        benchmark::ClobberMemory();
    }
}
BENCHMARK_CAPTURE(Dtoa, integer, 1234567.0);
BENCHMARK_CAPTURE(Dtoa, pi, 3.141592653589793);
BENCHMARK_CAPTURE(Dtoa, large, 6.02214076e23);
BENCHMARK_CAPTURE(Dtoa, tiny, 1.602176634e-19);

static void
BM_PR_cnvtf(benchmark::State& state)
{
    char buf[64];
    for (auto _ : state) {
        PR_cnvtf(buf, sizeof(buf), 17, 0.1 + 0.2);
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_PR_cnvtf);
