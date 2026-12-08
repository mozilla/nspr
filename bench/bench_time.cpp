/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Clocks and calendar time: NSS parses and formats certificate and HTTP
 * dates with these, and timeouts read the interval clock. */

#include <benchmark/benchmark.h>

#include "nspr.h"

/* 2024-03-15 12:34:56.789 UTC */
static const PRTime kSampleTime = PR_INT64(1710506096789000);

static void
BM_PR_Now(benchmark::State& state)
{
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_Now());
    }
}
BENCHMARK(BM_PR_Now);

static void
BM_PR_IntervalNow(benchmark::State& state)
{
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_IntervalNow());
    }
}
BENCHMARK(BM_PR_IntervalNow);

static void
BM_PR_ExplodeTime_GMT(benchmark::State& state)
{
    PRExplodedTime exploded;
    for (auto _ : state) {
        PR_ExplodeTime(kSampleTime, PR_GMTParameters, &exploded);
        benchmark::DoNotOptimize(exploded);
    }
}
BENCHMARK(BM_PR_ExplodeTime_GMT);

static void
BM_PR_ExplodeTime_Local(benchmark::State& state)
{
    PRExplodedTime exploded;
    for (auto _ : state) {
        PR_ExplodeTime(kSampleTime, PR_LocalTimeParameters, &exploded);
        benchmark::DoNotOptimize(exploded);
    }
}
BENCHMARK(BM_PR_ExplodeTime_Local);

static void
BM_PR_ImplodeTime(benchmark::State& state)
{
    PRExplodedTime exploded;
    PR_ExplodeTime(kSampleTime, PR_GMTParameters, &exploded);
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_ImplodeTime(&exploded));
    }
}
BENCHMARK(BM_PR_ImplodeTime);

static void
BM_PR_NormalizeTime(benchmark::State& state)
{
    PRExplodedTime base;
    PR_ExplodeTime(kSampleTime, PR_GMTParameters, &base);
    for (auto _ : state) {
        PRExplodedTime exploded = base;
        /* Push the fields out of range so that normalization carries. */
        exploded.tm_usec += 2500000;
        exploded.tm_min += 1500;
        exploded.tm_mday += 400;
        PR_NormalizeTime(&exploded, PR_GMTParameters);
        benchmark::DoNotOptimize(exploded);
    }
}
BENCHMARK(BM_PR_NormalizeTime);

static void
ParseTime(benchmark::State& state, const char* input)
{
    for (auto _ : state) {
        PRTime t;
        benchmark::DoNotOptimize(PR_ParseTimeString(input, PR_TRUE, &t));
        benchmark::DoNotOptimize(t);
    }
}
/* RFC 1123 (HTTP), RFC 850 and asctime() date formats, and a numeric one. */
BENCHMARK_CAPTURE(ParseTime, rfc1123, "Fri, 15 Mar 2024 12:34:56 GMT");
BENCHMARK_CAPTURE(ParseTime, rfc850, "Friday, 15-Mar-24 12:34:56 GMT");
BENCHMARK_CAPTURE(ParseTime, asctime, "Fri Mar 15 12:34:56 2024");
BENCHMARK_CAPTURE(ParseTime, numeric, "03/15/2024 12:34:56 -0700");

static void
BM_PR_FormatTime(benchmark::State& state)
{
    PRExplodedTime exploded;
    PR_ExplodeTime(kSampleTime, PR_GMTParameters, &exploded);
    char buf[128];
    for (auto _ : state) {
        benchmark::DoNotOptimize(
            PR_FormatTime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &exploded));
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_PR_FormatTime);

static void
BM_PR_FormatTimeUSEnglish(benchmark::State& state)
{
    PRExplodedTime exploded;
    PR_ExplodeTime(kSampleTime, PR_GMTParameters, &exploded);
    char buf[128];
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_FormatTimeUSEnglish(
            buf, sizeof(buf), "%a, %d %b %Y %H:%M:%S GMT", &exploded));
        benchmark::ClobberMemory();
    }
}
BENCHMARK(BM_PR_FormatTimeUSEnglish);
