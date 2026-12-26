// SPDX-License-Identifier: MIT
#include "src/still-lease.h"
#include "src/still-service.h"
#include <cassert>
#include <cstdio>

auto main() -> int {
    StillLease lease;
    assert(lease.Acquire() == 0);
    lease.SetVideoOnly(true);
    const auto first = lease.Acquire();
    assert(first && !lease.Acquire());
    assert(!lease.Current(first, 0));
    assert(!lease.Begin(0, 1));
    assert(lease.Begin(first, 1));
    assert(lease.Current(first, 1));
    assert(!lease.Begin(first, 1));
    assert(lease.Begin(first, 2));
    assert(!lease.Current(first, 1));
    assert(lease.Current(first, 2));
    lease.SetVideoOnly(false);
    assert(!lease.Owns(first));
    assert(!lease.Acquire());
    lease.SetVideoOnly(true);
    const auto second = lease.Acquire();
    assert(second && second != first);
    assert(!lease.Begin(first, 3));
    assert(lease.Begin(second, 1));
    lease.Revoke();
    assert(!lease.Current(second, 1));
    const auto third = lease.Acquire();
    assert(third && third != second);
    assert(!lease.Current(second, 1));
    VaapiStillRequest_v1_0 request;
    assert(request.size == sizeof(request) && !request.accepted && !request.token);
    return std::puts("VAAPIVIDEO_STILL_LEASE=PASS") < 0 ? 1 : 0;
}
