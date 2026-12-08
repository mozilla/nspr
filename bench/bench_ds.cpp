/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* libplds and libplc: hash tables, arena pools, base64 and strings. */

#include <benchmark/benchmark.h>

#include <string>
#include <vector>

#include "nspr.h"
#include "plarena.h"
#include "plbase64.h"
#include "plhash.h"
#include "plstr.h"

static std::vector<std::string>
MakeKeys(int n)
{
    std::vector<std::string> keys;
    keys.reserve(n);
    for (int i = 0; i < n; i++) {
        keys.push_back("key/" + std::to_string(i * 7919) + "/suffix");
    }
    return keys;
}

static PLHashTable*
NewStringTable()
{
    return PL_NewHashTable(16, PL_HashString, PL_CompareStrings,
                           PL_CompareValues, nullptr, nullptr);
}

/* Each key is its own value. The keys must outlive the table entries. */
static void
AddKeys(PLHashTable* table, const std::vector<std::string>& keys)
{
    for (const std::string& key : keys) {
        PL_HashTableAdd(table, key.c_str(), (void*)key.c_str());
    }
}

static void
BM_PL_HashTableAdd(benchmark::State& state)
{
    std::vector<std::string> keys = MakeKeys(state.range(0));
    for (auto _ : state) {
        PLHashTable* table = NewStringTable();
        AddKeys(table, keys);
        benchmark::DoNotOptimize(table);
        PL_HashTableDestroy(table);
    }
}
BENCHMARK(BM_PL_HashTableAdd)->Arg(64)->Arg(1024);

static void
BM_PL_HashTableLookup(benchmark::State& state)
{
    std::vector<std::string> keys = MakeKeys(state.range(0));
    PLHashTable* table = NewStringTable();
    AddKeys(table, keys);
    for (auto _ : state) {
        for (const std::string& key : keys) {
            benchmark::DoNotOptimize(PL_HashTableLookup(table, key.c_str()));
        }
    }
    PL_HashTableDestroy(table);
}
BENCHMARK(BM_PL_HashTableLookup)->Arg(64)->Arg(1024);

static void
BM_PL_HashTableRemove(benchmark::State& state)
{
    std::vector<std::string> keys = MakeKeys(state.range(0));
    for (auto _ : state) {
        state.PauseTiming();
        PLHashTable* table = NewStringTable();
        AddKeys(table, keys);
        state.ResumeTiming();
        for (const std::string& key : keys) {
            PL_HashTableRemove(table, key.c_str());
        }
        state.PauseTiming();
        PL_HashTableDestroy(table);
        state.ResumeTiming();
    }
}
BENCHMARK(BM_PL_HashTableRemove)->Arg(1024);

/* Many small allocations from a pool, then release, as NSS does with its
 * arena-backed ASN.1 decoding. */
static void
BM_PL_ArenaAllocate(benchmark::State& state)
{
    const int count = state.range(0);
    for (auto _ : state) {
        PLArenaPool pool;
        PL_InitArenaPool(&pool, "bench", 2048, sizeof(double));
        for (int i = 0; i < count; i++) {
            void* p;
            PL_ARENA_ALLOCATE(p, &pool, 8 + (i % 7) * 8);
            benchmark::DoNotOptimize(p);
        }
        PL_FinishArenaPool(&pool);
    }
}
BENCHMARK(BM_PL_ArenaAllocate)->Arg(1000);

/* Deterministic binary input: 31 is odd, so every byte value appears once in
 * each run of 256 bytes. */
static std::string
MakeBinaryData(PRUint32 len)
{
    std::string data(len, '\0');
    for (PRUint32 i = 0; i < len; i++) {
        data[i] = static_cast<char>(i * 31 + 7);
    }
    return data;
}

static void
BM_PL_Base64Encode(benchmark::State& state)
{
    const PRUint32 len = state.range(0);
    const std::string src = MakeBinaryData(len);
    std::string dest(((len + 2) / 3) * 4, '\0');
    for (auto _ : state) {
        benchmark::DoNotOptimize(PL_Base64Encode(src.data(), len, &dest[0]));
        benchmark::ClobberMemory();
    }
    state.SetBytesProcessed(state.iterations() * len);
}
BENCHMARK(BM_PL_Base64Encode)->Arg(48)->Arg(16384);

static void
BM_PL_Base64Decode(benchmark::State& state)
{
    const PRUint32 len = state.range(0);
    const std::string raw = MakeBinaryData(len);
    char* encoded = PL_Base64Encode(raw.data(), len, nullptr);
    PRUint32 encoded_len = PL_strlen(encoded);
    std::string dest(len + 3, '\0');
    for (auto _ : state) {
        benchmark::DoNotOptimize(PL_Base64Decode(encoded, encoded_len, &dest[0]));
        benchmark::ClobberMemory();
    }
    state.SetBytesProcessed(state.iterations() * encoded_len);
    PR_Free(encoded);
}
BENCHMARK(BM_PL_Base64Decode)->Arg(48)->Arg(16384);

static void
BM_PL_strcasecmp(benchmark::State& state)
{
    const char* a = "Content-Security-Policy-Report-Only";
    const char* b = "content-security-policy-report-only";
    for (auto _ : state) {
        benchmark::DoNotOptimize(PL_strcasecmp(a, b));
    }
}
BENCHMARK(BM_PL_strcasecmp);

static void
BM_PL_strdup(benchmark::State& state)
{
    const char* s = "a moderately long string that gets duplicated on the heap";
    for (auto _ : state) {
        char* copy = PL_strdup(s);
        benchmark::DoNotOptimize(copy);
        PL_strfree(copy);
    }
}
BENCHMARK(BM_PL_strdup);
