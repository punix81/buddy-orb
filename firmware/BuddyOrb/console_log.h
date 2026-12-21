#pragma once

// The NiceMCU production UART carries only Buddy NDJSON after the ROM banner.
#if defined(BUDDY_TARGET_NICEMCU) && !BUDDY_MEMORY_DIAG
#define BUDDY_LOG(...) ((void)0)
#else
#define BUDDY_LOG(...) Serial.__VA_ARGS__
#endif
