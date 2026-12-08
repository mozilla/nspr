/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Network addresses and socket I/O, directly and through an I/O layer as
 * NSS's SSL layer sits on top of the NSPR socket. */

#include <benchmark/benchmark.h>

#include <vector>

#include "nspr.h"

static void
StringToNetAddr(benchmark::State& state, const char* input)
{
    PRNetAddr addr;
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_StringToNetAddr(input, &addr));
        benchmark::DoNotOptimize(addr);
    }
}
BENCHMARK_CAPTURE(StringToNetAddr, ipv4, "192.168.100.200");
BENCHMARK_CAPTURE(StringToNetAddr, ipv6, "2001:db8:85a3::8a2e:370:7334");

static void
NetAddrToString(benchmark::State& state, const char* input)
{
    PRNetAddr addr;
    PR_StringToNetAddr(input, &addr);
    char buf[128];
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_NetAddrToString(&addr, buf, sizeof(buf)));
        benchmark::ClobberMemory();
    }
}
BENCHMARK_CAPTURE(NetAddrToString, ipv4, "192.168.100.200");
BENCHMARK_CAPTURE(NetAddrToString, ipv6, "2001:db8:85a3::8a2e:370:7334");

static void
BM_PR_NewCloseTCPSocket(benchmark::State& state)
{
    for (auto _ : state) {
        PRFileDesc* fd = PR_OpenTCPSocket(PR_AF_INET);
        benchmark::DoNotOptimize(fd);
        PR_Close(fd);
    }
}
BENCHMARK(BM_PR_NewCloseTCPSocket);

/* Writes a buffer to one end of a loopback TCP pair and reads it back from
 * the other. With layered set, a pass-through I/O layer sits on both ends. */
static void
SocketPairRoundTrip(benchmark::State& state, bool layered)
{
    const PRInt32 size = state.range(0);
    PRFileDesc* fds[2];
    if (PR_NewTCPSocketPair(fds) != PR_SUCCESS) {
        state.SkipWithError("PR_NewTCPSocketPair failed");
        return;
    }
    if (layered) {
        static PRDescIdentity id = PR_GetUniqueIdentity("bench-layer");
        for (PRFileDesc* fd : fds) {
            /* The default methods forward every call to the layer below. */
            PRFileDesc* layer = PR_CreateIOLayerStub(id, PR_GetDefaultIOMethods());
            PR_PushIOLayer(fd, PR_TOP_IO_LAYER, layer);
        }
    }
    std::vector<char> out(size, 'x');
    std::vector<char> in(size);
    for (auto _ : state) {
        PRInt32 written = 0;
        PRInt32 received = 0;
        /* Alternate so the socket buffers never fill up for large sizes. */
        while (received < size) {
            if (written < size) {
                PRInt32 n = PR_Write(fds[0], out.data() + written, size - written);
                if (n <= 0) {
                    state.SkipWithError("PR_Write failed");
                    break;
                }
                written += n;
            }
            PRInt32 n = PR_Recv(fds[1], in.data() + received, size - received, 0,
                                PR_INTERVAL_NO_TIMEOUT);
            if (n <= 0) {
                state.SkipWithError("PR_Recv failed");
                break;
            }
            received += n;
        }
        benchmark::ClobberMemory();
    }
    state.SetBytesProcessed(state.iterations() * size);
    PR_Close(fds[0]);
    PR_Close(fds[1]);
}
BENCHMARK_CAPTURE(SocketPairRoundTrip, plain, false)->Arg(64)->Arg(16384);
BENCHMARK_CAPTURE(SocketPairRoundTrip, layered, true)->Arg(64)->Arg(16384);

static void
BM_PR_Poll(benchmark::State& state)
{
    PRFileDesc* fds[2];
    if (PR_NewTCPSocketPair(fds) != PR_SUCCESS) {
        state.SkipWithError("PR_NewTCPSocketPair failed");
        return;
    }
    /* One readable socket, one writable socket. */
    PR_Write(fds[0], "x", 1);
    PRPollDesc pds[2] = { { fds[1], PR_POLL_READ, 0 }, { fds[0], PR_POLL_WRITE, 0 } };
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_Poll(pds, 2, PR_INTERVAL_NO_WAIT));
    }
    PR_Close(fds[0]);
    PR_Close(fds[1]);
}
BENCHMARK(BM_PR_Poll);
