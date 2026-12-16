// Exercise the real keyframe worker with an in-memory control sender.
#include "Limelight-internal.h"
#include <stdatomic.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "check failed at line %d: %s\n", __LINE__, #x); exit(1); } } while (0)

static atomic_uint requests;
static uint64_t sentAt[2];

static int sendControl(void* context, uint32_t type, uint32_t x, uint32_t y) {
    (void)context;
    CHECK(type == LI_SC_NATIVE_CONTROL_REQUEST_IDR && x == 0 && y == 0);
    unsigned index = atomic_load(&requests);
    CHECK(index < 2);
    sentAt[index] = PltGetMillis();
    // Queue the next request before the worker returns to its wait.
    LiRequestIdrFrame();
    atomic_store(&requests, index + 1);
    return 0;
}

int main(void) {
    CHECK(initializePlatform() == 0);
    LiSetPlankNativeControlSender(sendControl, NULL);
    CHECK(initializeControlStream() == 0);
    CHECK(startControlStream() == 0);
    const uint64_t start = PltGetMillis();
    PltSleepMs(10);
    LiRequestIdrFrame();
    while (atomic_load(&requests) < 2 && PltGetMillis() - start < 4000) {
        PltSleepMs(1);
    }
    CHECK(atomic_load(&requests) == 2);
    CHECK(sentAt[1] - sentAt[0] >= 1000);

    // The third request is pending. Stop inside its one-second rate limit.
    PltSleepMs(50);
    const uint64_t stoppingAt = PltGetMillis();
    CHECK(stopControlStream() == 0);
    const uint64_t stopMs = PltGetMillis() - stoppingAt;
    printf("request interval %llu ms, stop %llu ms\n",
           (unsigned long long)(sentAt[1] - sentAt[0]), (unsigned long long)stopMs);
    CHECK(stopMs < 500);
    CHECK(atomic_load(&requests) == 2);
    destroyControlStream();
    LiSetPlankNativeControlSender(NULL, NULL);
    cleanupPlatform();
    return 0;
}
