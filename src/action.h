#ifndef LINKSTAY_ACTION_H
#define LINKSTAY_ACTION_H

/*
 * action.h — threshold action: dry-run reporting and shutdown execution.
 */

#include "base.h"
#include "log.h"

typedef enum {
  LS_ACTION_SIMULATED = 0,
  LS_ACTION_TRIGGERED = 1,
  LS_ACTION_FAILED = 2,
} ls_action_result_t;

/* Runs the configured threshold action: dry-run when poweroff is false,
 * otherwise `/usr/bin/systemctl --no-block poweroff`. */
[[nodiscard]] ls_action_result_t
ls_action_run(bool poweroff, const ls_log_t *restrict log);

#endif /* LINKSTAY_ACTION_H */
