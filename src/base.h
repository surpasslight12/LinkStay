#ifndef LINKSTAY_BASE_H
#define LINKSTAY_BASE_H

/*
 * base.h — dependency-free foundation: identity, errors, monotonic clock,
 * saturating math, and formatting.
 */

/* C23 keywords and <stdckdint.h> are required; 202000L covers supported
 * compilers' C23 mode. */
#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202000L
#error "linkstay requires C23; build with -std=c23 (see the Makefile)"
#endif

#include <stddef.h>
#include <stdint.h>

#define LS_VERSION "1.0"
#define LS_PROGRAM_NAME "linkstay"

/* Fixed shutdown command path; validated by config.c and used by action.c. */
#define LS_SYSTEMCTL_PATH "/usr/bin/systemctl"

/* Integer time-unit conversions; float conversions derive from these. */
#define LS_NS_PER_MS UINT64_C(1000000)  /* nanoseconds per millisecond */
#define LS_NS_PER_SEC UINT64_C(1000000000) /* nanoseconds per second */
#define LS_US_PER_MS UINT64_C(1000)     /* microseconds per millisecond */
#define LS_MS_PER_SEC UINT64_C(1000)    /* milliseconds per second */

/* Process exit codes: everything fatal maps to LS_EXIT_FAILURE. */
#define LS_EXIT_SUCCESS 0
#define LS_EXIT_FAILURE 1

#define LS_ARRAY_LEN(arr) (sizeof(arr) / sizeof((arr)[0]))

/* GCC/Clang branch hints. */
#define LS_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define LS_LIKELY(x) __builtin_expect(!!(x), 1)

static_assert(sizeof(uint64_t) == 8, "uint64_t must be 8 bytes");

/* ---- Unified error type ---- */

typedef struct {
  char msg[256];
} ls_err_t;

[[gnu::format(printf, 2, 3)]] bool ls_err_set(ls_err_t *err, const char *fmt,
                                              ...);

/* ---- Monotonic clock ---- */

[[nodiscard]] uint64_t ls_now_ms(void);
[[nodiscard]] uint64_t ls_now_ns(void);

[[nodiscard]] static inline uint64_t ls_add_sat(uint64_t a, uint64_t b) {
  return b > UINT64_MAX - a ? UINT64_MAX : a + b;
}

/* Saturating multiplication. */
[[nodiscard]] static inline uint64_t ls_mul_sat(uint64_t a, uint64_t b) {
  return b != 0 && a > UINT64_MAX / b ? UINT64_MAX : a * b;
}

/* ---- Duration formatting ---- */

/* Formats milliseconds as "<n>s" for whole seconds, otherwise "<n>ms". */
void ls_format_duration(uint64_t ms, char *buf, size_t size);

/* Formats latency with sub-millisecond detail; negative/NaN clamp to zero. */
void ls_format_latency(double ms, char *buf, size_t size);

/* Formats seconds as the shortest exact d/h/m/s form. */
void ls_format_uptime(uint64_t seconds, char *buf, size_t size);

#endif /* LINKSTAY_BASE_H */
