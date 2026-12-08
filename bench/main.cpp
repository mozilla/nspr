/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#include <stdlib.h>
#include <time.h>

#include <benchmark/benchmark.h>

#include "nspr.h"

int
main(int argc, char** argv)
{
    /* Local-time benchmarks (PR_LocalTimeParameters, PR_ParseTimeString
     * without a zone, PR_FormatTime) depend on the time zone. Pin it so that
     * results do not change with the runner's TZ. A POSIX TZ string needs no
     * tzdata file, so it behaves the same on every machine. */
    setenv("TZ", "UTC0", 1);
    tzset();

    /* Initialize explicitly, so that no benchmark pays for the implicit
     * initialization that the first NSPR call would otherwise trigger. */
    PR_Init(PR_USER_THREAD, PR_PRIORITY_NORMAL, 0);

    benchmark::Initialize(&argc, argv);
    if (benchmark::ReportUnrecognizedArguments(argc, argv)) {
        return 1;
    }
    benchmark::RunSpecifiedBenchmarks();
    benchmark::Shutdown();

    PR_Cleanup();
    return 0;
}
