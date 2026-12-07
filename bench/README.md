# NSPR benchmarks

Microbenchmarks of the NSPR APIs that NSS and Firefox call most, written with
[Google Benchmark](https://github.com/google/benchmark) through
[CodSpeed's compatibility layer](https://codspeed.io/docs/benchmarks/cpp).
The [CodSpeed workflow](../.github/workflows/codspeed.yml) runs them on every
pull request and on `main`, and reports changes on the pull request.

| File               | What it measures                                                           |
| ------------------ | -------------------------------------------------------------------------- |
| `bench_sync.cpp`   | Locks, monitors, condition variables, atomics, thread-private data, threads |
| `bench_time.cpp`   | `PR_Now`, interval clock, explode/implode/normalize, date parsing, formatting |
| `bench_format.cpp` | `PR_snprintf` and friends, `PR_sscanf`, `PR_strtod`, `PR_dtoa`, `PR_cnvtf`   |
| `bench_ds.cpp`     | `PLHashTable`, arena pools, base64, string helpers (libplds, libplc)        |
| `bench_io.cpp`     | Network address conversion, socket creation, TCP round trips, `PR_Poll`    |

## Building

The CMake project configures and builds NSPR from this checkout (optimized,
with debug symbols) in `bench/build/nspr`, fetches the benchmark library, and
links the benchmarks against the NSPR shared libraries. Rebuilding picks up
changes to the NSPR sources.

```sh
cmake -S bench -B bench/build
cmake --build bench/build -j
bench/build/nspr_bench
```

`bench/build/nspr_bench --benchmark_filter=ParseTime` runs a subset.

## Running with CodSpeed

Build with the CodSpeed mode you want to measure, then run under the
[CodSpeed CLI](https://codspeed.io/docs/cli):

```sh
cmake -S bench -B bench/build -DCODSPEED_MODE=simulation # or walltime
cmake --build bench/build -j
codspeed run -m simulation -- bench/build/nspr_bench
```

Simulation counts CPU work and leaves out time spent in system calls, so the
I/O and threading benchmarks mostly show NSPR's own overhead there. The
walltime run, on a dedicated CodSpeed machine in CI, includes the kernel time.
