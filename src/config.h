#ifndef LINKSTAY_CONFIG_H
#define LINKSTAY_CONFIG_H

/*
 * config.h — environment-resolved configuration and validation. The probe
 * timeout is fixed at 3s; the interval must be at least 5s; the first probe is
 * discarded.
 */

#include "base.h"
#include "log.h"

#include <sys/socket.h>

#define LS_PROBE_TIMEOUT_MS UINT64_C(3000)
#define LS_MIN_INTERVAL_MS UINT64_C(5000)

typedef struct {
  char target[64];                     /* IP literal only */
  struct sockaddr_storage target_addr; /* resolved by ls_config_resolve() */
  socklen_t target_addr_len;
  uint64_t interval_ms;                /* >= LS_MIN_INTERVAL_MS */
  int fail_threshold;
  bool poweroff;                       /* false = dry-run */
  ls_log_level_t log_level;
} ls_config_t;

/* Resolves defaults and environment, then validates. */
[[nodiscard]] bool ls_config_resolve(ls_config_t *restrict config,
                                     ls_err_t *restrict err);

/* Dumps the resolved configuration at debug level. */
void ls_config_dump(const ls_config_t *restrict config,
                    const ls_log_t *restrict log);

#endif /* LINKSTAY_CONFIG_H */
