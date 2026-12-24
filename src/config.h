#ifndef LINKSTAY_CONFIG_H
#define LINKSTAY_CONFIG_H

/*
 * config.h — environment-resolved service configuration.
 *
 * The systemd unit (and optional /etc/linkstay.conf) supplies LINKSTAY_*
 * environment variables. Defaults are applied first, then every present
 * variable, then target parsing and cross-field validation.
 *
 * The probe timeout is fixed at 3 s and the probe interval must be at least
 * 5 s; the first probe after startup is discarded.
 */

#include "base.h"
#include "log.h"

#include <sys/socket.h>

#define LS_PROBE_TIMEOUT_MS UINT64_C(3000)
#define LS_MIN_INTERVAL_MS UINT64_C(5000)

typedef struct {
  /* Network */
  char target[64];      /* IPv4/IPv6 literal only; DNS intentionally rejected */
  struct sockaddr_storage target_addr; /* parsed once by ls_config_resolve() */
  socklen_t target_addr_len;
  uint64_t interval_ms; /* probe interval in milliseconds (>= 5000) */
  int fail_threshold;   /* consecutive failures before shutdown */
  /* Shutdown */
  bool poweroff; /* false = simulate only (dry-run) */
  /* Logging */
  ls_log_level_t log_level;
} ls_config_t;

/* Resolves defaults and environment, then validates. On failure returns false
 * with err set. */
[[nodiscard]] bool ls_config_resolve(ls_config_t *restrict config,
                                     ls_err_t *restrict err);

/* Dumps the resolved configuration at debug level. */
void ls_config_dump(const ls_config_t *restrict config,
                    const ls_log_t *restrict log);

#endif /* LINKSTAY_CONFIG_H */
