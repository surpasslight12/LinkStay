#ifndef LINKSTAY_NOTIFY_H
#define LINKSTAY_NOTIFY_H

/*
 * notify.h — required sd_notify channel: AF_UNIX transport and the
 * READY/STATUS/WATCHDOG/STOPPING protocol, including NOTIFY_SOCKET/WATCHDOG_*.
 */

#include "base.h"

#define LS_NOTIFY_STATUS_SIZE 240U

typedef struct {
  bool opened; /* ownership flag; false for a zero-initialized struct */
  int sockfd;
  uint64_t watchdog_usec;
  uint64_t last_status_ms;
  char last_status[LS_NOTIFY_STATUS_SIZE];
} ls_notify_t;

/* Connects to NOTIFY_SOCKET and reads WATCHDOG_USEC/WATCHDOG_PID; always
 * leaves the struct destroy-safe. */
[[nodiscard]] bool ls_notify_init(ls_notify_t *restrict notify,
                                  ls_err_t *restrict err);

/* Closes the channel; safe on zero-initialized or failed structs. */
void ls_notify_destroy(ls_notify_t *restrict notify);

[[nodiscard]] bool ls_notify_ready(ls_notify_t *restrict notify);
[[nodiscard]] [[gnu::format(printf, 2, 3)]] bool ls_notify_statusf(
    ls_notify_t *restrict notify, const char *restrict fmt, ...);
[[nodiscard]] bool ls_notify_stopping(ls_notify_t *restrict notify);
[[nodiscard]] bool ls_notify_watchdog(ls_notify_t *restrict notify);

/* Watchdog interval in ms: half of WATCHDOG_USEC, or 0 when disabled. */
[[nodiscard]] uint64_t
ls_notify_watchdog_interval_ms(const ls_notify_t *restrict notify);

#endif /* LINKSTAY_NOTIFY_H */
