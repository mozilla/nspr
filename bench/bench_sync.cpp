/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Threads and synchronization: locks, monitors, condition variables,
 * atomics and thread-private data, which NSS and Firefox use on most calls. */

#include <benchmark/benchmark.h>

#include "nspr.h"

static void
BM_PR_LockUnlock(benchmark::State& state)
{
    PRLock* lock = PR_NewLock();
    for (auto _ : state) {
        PR_Lock(lock);
        PR_Unlock(lock);
    }
    PR_DestroyLock(lock);
}
BENCHMARK(BM_PR_LockUnlock);

static void
BM_PR_NewDestroyLock(benchmark::State& state)
{
    for (auto _ : state) {
        PRLock* lock = PR_NewLock();
        benchmark::DoNotOptimize(lock);
        PR_DestroyLock(lock);
    }
}
BENCHMARK(BM_PR_NewDestroyLock);

/* Nested entry exercises the reentrancy path of monitors. */
static void
BM_PR_EnterExitMonitor(benchmark::State& state)
{
    PRMonitor* mon = PR_NewMonitor();
    for (auto _ : state) {
        PR_EnterMonitor(mon);
        PR_EnterMonitor(mon);
        PR_ExitMonitor(mon);
        PR_ExitMonitor(mon);
    }
    PR_DestroyMonitor(mon);
}
BENCHMARK(BM_PR_EnterExitMonitor);

/* Cached monitors map any address to a monitor through a hash table. */
static void
BM_PR_CEnterExitMonitor(benchmark::State& state)
{
    static int objects[16];
    for (auto _ : state) {
        for (int& object : objects) {
            PR_CEnterMonitor(&object);
            PR_CExitMonitor(&object);
        }
    }
}
BENCHMARK(BM_PR_CEnterExitMonitor);

static void
BM_PR_RWLock_ReadUnlock(benchmark::State& state)
{
    PRRWLock* rwlock = PR_NewRWLock(PR_RWLOCK_RANK_NONE, "bench");
    for (auto _ : state) {
        PR_RWLock_Rlock(rwlock);
        PR_RWLock_Unlock(rwlock);
    }
    PR_DestroyRWLock(rwlock);
}
BENCHMARK(BM_PR_RWLock_ReadUnlock);

static void
BM_PR_NotifyCondVar_NoWaiter(benchmark::State& state)
{
    PRLock* lock = PR_NewLock();
    PRCondVar* cv = PR_NewCondVar(lock);
    for (auto _ : state) {
        PR_Lock(lock);
        PR_NotifyCondVar(cv);
        PR_Unlock(lock);
    }
    PR_DestroyCondVar(cv);
    PR_DestroyLock(lock);
}
BENCHMARK(BM_PR_NotifyCondVar_NoWaiter);

static void
BM_PR_AtomicIncrement(benchmark::State& state)
{
    PRInt32 counter = 0;
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_AtomicIncrement(&counter));
    }
}
BENCHMARK(BM_PR_AtomicIncrement);

static void
BM_PR_GetCurrentThread(benchmark::State& state)
{
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_GetCurrentThread());
    }
}
BENCHMARK(BM_PR_GetCurrentThread);

static void
BM_PR_SetGetThreadPrivate(benchmark::State& state)
{
    PRUintn index;
    PR_NewThreadPrivateIndex(&index, nullptr);
    int value = 42;
    for (auto _ : state) {
        PR_SetThreadPrivate(index, &value);
        benchmark::DoNotOptimize(PR_GetThreadPrivate(index));
    }
    PR_SetThreadPrivate(index, nullptr);
}
BENCHMARK(BM_PR_SetGetThreadPrivate);

static PRStatus
OnceFn(void)
{
    return PR_SUCCESS;
}

/* The common case: the function already ran. */
static void
BM_PR_CallOnce_AlreadyDone(benchmark::State& state)
{
    static PRCallOnceType once;
    PR_CallOnce(&once, OnceFn);
    for (auto _ : state) {
        benchmark::DoNotOptimize(PR_CallOnce(&once, OnceFn));
    }
}
BENCHMARK(BM_PR_CallOnce_AlreadyDone);

static void
ThreadNoop(void*)
{
}

static void
BM_PR_CreateJoinThread(benchmark::State& state)
{
    for (auto _ : state) {
        PRThread* t = PR_CreateThread(PR_USER_THREAD, ThreadNoop, nullptr,
                                      PR_PRIORITY_NORMAL, PR_GLOBAL_THREAD,
                                      PR_JOINABLE_THREAD, 0);
        if (!t) {
            state.SkipWithError("PR_CreateThread failed");
            break;
        }
        PR_JoinThread(t);
    }
}
BENCHMARK(BM_PR_CreateJoinThread);

/* Two threads hand a token back and forth through a condition variable:
 * the latency of waking a waiting thread. */
namespace
{
struct PingPong {
    PRLock* lock;
    PRCondVar* cv;
    int turn; /* 0: main thread, 1: partner thread, -1: stop */
};
} // namespace

static void
PingPongPartner(void* arg)
{
    auto* pp = static_cast<PingPong*>(arg);
    PR_Lock(pp->lock);
    for (;;) {
        while (pp->turn == 0) {
            PR_WaitCondVar(pp->cv, PR_INTERVAL_NO_TIMEOUT);
        }
        if (pp->turn < 0) {
            break;
        }
        pp->turn = 0;
        PR_NotifyCondVar(pp->cv);
    }
    PR_Unlock(pp->lock);
}

static void
BM_PR_CondVarPingPong(benchmark::State& state)
{
    PingPong pp;
    pp.lock = PR_NewLock();
    pp.cv = PR_NewCondVar(pp.lock);
    pp.turn = 0;
    PRThread* t = PR_CreateThread(PR_USER_THREAD, PingPongPartner, &pp,
                                  PR_PRIORITY_NORMAL, PR_GLOBAL_THREAD,
                                  PR_JOINABLE_THREAD, 0);
    if (!t) {
        state.SkipWithError("PR_CreateThread failed");
        PR_DestroyCondVar(pp.cv);
        PR_DestroyLock(pp.lock);
        return;
    }
    for (auto _ : state) {
        PR_Lock(pp.lock);
        pp.turn = 1;
        PR_NotifyCondVar(pp.cv);
        while (pp.turn == 1) {
            PR_WaitCondVar(pp.cv, PR_INTERVAL_NO_TIMEOUT);
        }
        PR_Unlock(pp.lock);
    }
    PR_Lock(pp.lock);
    pp.turn = -1;
    PR_NotifyCondVar(pp.cv);
    PR_Unlock(pp.lock);
    PR_JoinThread(t);
    PR_DestroyCondVar(pp.cv);
    PR_DestroyLock(pp.lock);
}
BENCHMARK(BM_PR_CondVarPingPong);
