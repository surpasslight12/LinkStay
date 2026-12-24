/*
 * unit.c — unit tests for base, addr, log, loop, stats, and the config
 * resolver.
 *
 * Built and run by `make unit-test`. No framework, no allocation: a failing
 * check prints its source location and the process exits non-zero.
 */

#include "addr.h"
#include "base.h"
#include "config.h"
#include "log.h"
#include "loop.h"
#include "stats.h"

#include <arpa/inet.h>
#include <math.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

static int checks;
static int failures;

#define CHECK(cond)                                                            \
  do {                                                                         \
    checks++;                                                                  \
    if (!(cond)) {                                                             \
      (void)fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__,   \
                    #cond);                                                    \
      failures++;                                                              \
    }                                                                          \
  } while (0)

#define CHECK_STR(actual, expected)                                            \
  do {                                                                         \
    checks++;                                                                  \
    if (strcmp((actual), (expected)) != 0) {                                   \
      (void)fprintf(stderr, "%s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__,   \
                    (actual), (expected));                                     \
      failures++;                                                              \
    }                                                                          \
  } while (0)

static void test_error_type(void) {
  ls_err_t err = {};
  CHECK(!ls_err_set(&err, "code %d", 7));
  CHECK_STR(err.msg, "code 7");
  CHECK(!ls_err_set(nullptr, "ignored"));

  char long_text[300];
  memset(long_text, 'x', sizeof(long_text));
  long_text[sizeof(long_text) - 1] = '\0';
  CHECK(!ls_err_set(&err, "%s", long_text));
  CHECK(strlen(err.msg) == sizeof(err.msg) - 1);
}

static void test_saturating_math(void) {
  CHECK(ls_add_sat(1, 2) == 3);
  CHECK(ls_add_sat(UINT64_MAX - 1, 1) == UINT64_MAX);
  CHECK(ls_add_sat(UINT64_MAX, 1) == UINT64_MAX);

  CHECK(ls_mul_sat(3, 4) == 12);
  CHECK(ls_mul_sat(UINT64_MAX, 0) == 0);
  CHECK(ls_mul_sat(UINT64_MAX, 2) == UINT64_MAX);
  CHECK(ls_mul_sat(UINT64_MAX / 2 + 1, 2) == UINT64_MAX);
}

static void test_duration_format(void) {
  char buf[64];
  ls_format_duration(0, buf, sizeof(buf));
  CHECK_STR(buf, "0ms");
  ls_format_duration(999, buf, sizeof(buf));
  CHECK_STR(buf, "999ms");
  ls_format_duration(1000, buf, sizeof(buf));
  CHECK_STR(buf, "1s");
  ls_format_duration(1500, buf, sizeof(buf));
  CHECK_STR(buf, "1500ms");
  ls_format_duration(60000, buf, sizeof(buf));
  CHECK_STR(buf, "60s");
}

static void test_latency_format(void) {
  char buf[64];
  ls_format_latency(-1.0, buf, sizeof(buf));
  CHECK_STR(buf, "0.000ms");
  ls_format_latency(0.004, buf, sizeof(buf));
  CHECK_STR(buf, "0.004ms");
  ls_format_latency(1.0, buf, sizeof(buf));
  CHECK_STR(buf, "1.00ms");
  ls_format_latency(42.5, buf, sizeof(buf));
  CHECK_STR(buf, "42.50ms");
  ls_format_latency(100.0, buf, sizeof(buf));
  CHECK_STR(buf, "100.0ms");
  ls_format_latency(150.5, buf, sizeof(buf));
  CHECK_STR(buf, "150.5ms");
  ls_format_latency(NAN, buf, sizeof(buf));
  CHECK_STR(buf, "0.000ms");
}

static void test_uptime_format(void) {
  char buf[64];
  ls_format_uptime(0, buf, sizeof(buf));
  CHECK_STR(buf, "0s");
  ls_format_uptime(59, buf, sizeof(buf));
  CHECK_STR(buf, "59s");
  ls_format_uptime(60, buf, sizeof(buf));
  CHECK_STR(buf, "1m0s");
  ls_format_uptime(3599, buf, sizeof(buf));
  CHECK_STR(buf, "59m59s");
  ls_format_uptime(3600, buf, sizeof(buf));
  CHECK_STR(buf, "1h0m0s");
  ls_format_uptime(86400, buf, sizeof(buf));
  CHECK_STR(buf, "1d0h0m0s");
  ls_format_uptime(90061, buf, sizeof(buf));
  CHECK_STR(buf, "1d1h1m1s");
  ls_format_uptime(UINT64_MAX, buf, sizeof(buf));
  CHECK_STR(buf, "213503982334601d7h0m15s");

  char small[5];
  ls_format_uptime(3661, small, sizeof(small));
  CHECK_STR(small, "1h1m");
}

static void test_addr_parse(void) {
  struct sockaddr_storage addr = {};
  socklen_t len = 0;
  ls_err_t err = {};

  CHECK(ls_addr_parse("127.0.0.1", &addr, &len, &err));
  CHECK((int)addr.ss_family == AF_INET);
  CHECK(len == (socklen_t)sizeof(struct sockaddr_in));
  const struct sockaddr_in *addr4 = (const struct sockaddr_in *)&addr;
  CHECK(addr4->sin_addr.s_addr == htonl(INADDR_LOOPBACK));

  memset(&addr, 0, sizeof(addr));
  len = 0;
  err = (ls_err_t){};
  CHECK(ls_addr_parse("::1", &addr, &len, &err));
  CHECK((int)addr.ss_family == AF_INET6);
  CHECK(len == (socklen_t)sizeof(struct sockaddr_in6));
  const struct sockaddr_in6 *addr6 = (const struct sockaddr_in6 *)&addr;
  CHECK(IN6_IS_ADDR_LOOPBACK(&addr6->sin6_addr));

  err = (ls_err_t){};
  CHECK(!ls_addr_parse("example.com", &addr, &len, &err));
  CHECK(strstr(err.msg, "DNS disabled") != nullptr);
  CHECK(strstr(err.msg, "IPv4 literal") != nullptr);

  err = (ls_err_t){};
  CHECK(!ls_addr_parse("::g", &addr, &len, &err));
  CHECK(strstr(err.msg, "IPv6 literal") != nullptr);

  err = (ls_err_t){};
  CHECK(!ls_addr_parse(nullptr, &addr, &len, &err));
  CHECK_STR(err.msg, "Invalid address parse arguments");
}

static void test_timer_helpers(void) {
  ls_timer_t timer = {.deadline_ms = UINT64_MAX};
  CHECK(!ls_timer_armed(&timer));

  ls_timer_arm_after(&timer, 1000, 500);
  CHECK(timer.deadline_ms == 1500);
  CHECK(ls_timer_armed(&timer));

  ls_timer_step(&timer, 500, 1400);
  CHECK(timer.deadline_ms == 2000);

  ls_timer_step(&timer, 500, 3000);
  CHECK(timer.deadline_ms == 3500);

  ls_timer_step(&timer, 0, 4000);
  CHECK(!ls_timer_armed(&timer));

  ls_timer_disarm(&timer);
  ls_timer_step(&timer, 100, 500);
  CHECK(timer.deadline_ms == 600);

  ls_timer_arm_after(&timer, UINT64_MAX - 2, 10);
  CHECK(timer.deadline_ms == UINT64_MAX);
}

static const char *const CONFIG_ENV_NAMES[] = {
    "LINKSTAY_TARGET", "LINKSTAY_INTERVAL", "LINKSTAY_THRESHOLD",
    "LINKSTAY_POWEROFF", "LINKSTAY_LOG_LEVEL",
};

/* Parameters removed by the configuration shrink must stay ignored. */
static const char *const REMOVED_ENV_NAMES[] = {
    "LINKSTAY_TIMEOUT",
    "LINKSTAY_START_DELAY",
};

static void reset_config_env(void) {
  for (size_t i = 0; i < LS_ARRAY_LEN(CONFIG_ENV_NAMES); i++) {
    (void)unsetenv(CONFIG_ENV_NAMES[i]);
  }
  for (size_t i = 0; i < LS_ARRAY_LEN(REMOVED_ENV_NAMES); i++) {
    (void)unsetenv(REMOVED_ENV_NAMES[i]);
  }
}

static void set_config_env(const char *name, const char *value) {
  (void)setenv(name, value, 1);
}

static bool resolve_config(ls_config_t *config, ls_err_t *err) {
  *config = (ls_config_t){};
  *err = (ls_err_t){};
  return ls_config_resolve(config, err);
}

static bool host_has_systemd(void) {
  struct stat runtime;
  return access("/usr/bin/systemctl", X_OK) == 0 &&
         stat("/run/systemd/system", &runtime) == 0 &&
         S_ISDIR(runtime.st_mode);
}

static void expect_config_reject(const char *needle) {
  ls_config_t config;
  ls_err_t err = {};
  CHECK(!resolve_config(&config, &err));
  CHECK(strstr(err.msg, needle) != nullptr);
}

static void test_config_defaults(void) {
  reset_config_env();
  ls_config_t config;
  ls_err_t err = {};

  CHECK(resolve_config(&config, &err));
  CHECK_STR(config.target, "1.1.1.1");
  CHECK(config.target_addr.ss_family == AF_INET);
  CHECK(config.target_addr_len == (socklen_t)sizeof(struct sockaddr_in));
  CHECK(config.interval_ms == UINT64_C(10000));
  CHECK(config.fail_threshold == 5);
  CHECK(!config.poweroff);
  CHECK(config.log_level == LS_LOG_INFO);
}

static void test_config_env(void) {
  reset_config_env();
  set_config_env("LINKSTAY_TARGET", "8.8.8.8");
  set_config_env("LINKSTAY_INTERVAL", "6s");
  set_config_env("LINKSTAY_THRESHOLD", "4");
  set_config_env("LINKSTAY_POWEROFF", "false");
  set_config_env("LINKSTAY_LOG_LEVEL", "warn");

  ls_config_t config;
  ls_err_t err = {};

  CHECK(resolve_config(&config, &err));
  CHECK_STR(config.target, "8.8.8.8");
  CHECK(config.target_addr.ss_family == AF_INET);
  CHECK(config.target_addr_len == (socklen_t)sizeof(struct sockaddr_in));
  CHECK(config.interval_ms == UINT64_C(6000));
  CHECK(config.fail_threshold == 4);
  CHECK(!config.poweroff);
  CHECK(config.log_level == LS_LOG_WARN);
}

static void test_config_removed_parameters(void) {
  reset_config_env();
  set_config_env("LINKSTAY_TIMEOUT", "1s");
  set_config_env("LINKSTAY_START_DELAY", "30s");

  ls_config_t config;
  ls_err_t err = {};

  CHECK(resolve_config(&config, &err));
  CHECK(config.interval_ms == UINT64_C(10000));
}

static void test_config_ipv6_target(void) {
  reset_config_env();
  set_config_env("LINKSTAY_TARGET", "::1");
  ls_config_t config;
  ls_err_t err = {};

  CHECK(resolve_config(&config, &err));
  CHECK(config.target_addr.ss_family == AF_INET6);
  CHECK(config.target_addr_len == (socklen_t)sizeof(struct sockaddr_in6));
  const struct sockaddr_in6 *addr6 =
      (const struct sockaddr_in6 *)&config.target_addr;
  CHECK(IN6_IS_ADDR_LOOPBACK(&addr6->sin6_addr));
}

static void test_config_duration_suffixes(void) {
  reset_config_env();
  set_config_env("LINKSTAY_INTERVAL", "5500ms");

  ls_config_t config;
  ls_err_t err = {};
  CHECK(resolve_config(&config, &err));
  CHECK(config.interval_ms == UINT64_C(5500));

  reset_config_env();
  set_config_env("LINKSTAY_INTERVAL", "5s");
  CHECK(resolve_config(&config, &err));
  CHECK(config.interval_ms == UINT64_C(5000));

  reset_config_env();
  set_config_env("LINKSTAY_INTERVAL", "2");
  expect_config_reject("Invalid value for LINKSTAY_INTERVAL");

  reset_config_env();
  set_config_env("LINKSTAY_INTERVAL", "+5s");
  expect_config_reject("Invalid value for LINKSTAY_INTERVAL");
}

static void test_config_invalid_values(void) {
  static const struct {
    const char *name;
    const char *value;
    const char *needle;
  } cases[] = {
      {"LINKSTAY_INTERVAL", "5S", "Invalid value for LINKSTAY_INTERVAL"},
      {"LINKSTAY_INTERVAL", "1m", "Invalid value for LINKSTAY_INTERVAL"},
      {"LINKSTAY_INTERVAL", "4s", "Invalid value for LINKSTAY_INTERVAL"},
      {"LINKSTAY_INTERVAL", "4999ms", "Invalid value for LINKSTAY_INTERVAL"},
      {"LINKSTAY_THRESHOLD", "0", "Invalid value for LINKSTAY_THRESHOLD"},
      {"LINKSTAY_THRESHOLD", "xyz", "Invalid value for LINKSTAY_THRESHOLD"},
      {"LINKSTAY_POWEROFF", "1", "Invalid value for LINKSTAY_POWEROFF"},
      {"LINKSTAY_LOG_LEVEL", "bogus", "Invalid value for LINKSTAY_LOG_LEVEL"},
      {"LINKSTAY_TARGET", "example.com", "valid IPv4 or IPv6"},
      {"LINKSTAY_TARGET", "", "Target host cannot be empty"},
  };

  for (size_t i = 0; i < LS_ARRAY_LEN(cases); i++) {
    reset_config_env();
    set_config_env(cases[i].name, cases[i].value);
    expect_config_reject(cases[i].needle);
  }
}

static void test_config_interval_bounds(void) {
  reset_config_env();
  set_config_env("LINKSTAY_INTERVAL", "4s");
  expect_config_reject("range 5000..");

  reset_config_env();
  set_config_env("LINKSTAY_INTERVAL", "4999ms");
  expect_config_reject("range 5000..");

  reset_config_env();
  set_config_env("LINKSTAY_INTERVAL", "5s");
  ls_config_t config;
  ls_err_t err = {};
  CHECK(resolve_config(&config, &err));
  CHECK(config.interval_ms == UINT64_C(5000));

  reset_config_env();
  set_config_env("LINKSTAY_INTERVAL", "5000ms");
  CHECK(resolve_config(&config, &err));
  CHECK(config.interval_ms == UINT64_C(5000));
}

static void test_config_poweroff_runtime(void) {
  reset_config_env();
  set_config_env("LINKSTAY_POWEROFF", "true");

  ls_config_t config;
  ls_err_t err = {};
  bool resolved = resolve_config(&config, &err);
  if (host_has_systemd()) {
    CHECK(resolved);
    CHECK(config.poweroff);
  } else {
    CHECK(!resolved);
    CHECK(strstr(err.msg, "poweroff requires") != nullptr);
  }
}

static void test_stats(void) {
  ls_stats_t stats;
  ls_stats_init(&stats);
  CHECK(ls_stats_total(&stats) == 0);
  CHECK(stats.ok == 0);
  CHECK(stats.failed == 0);
  CHECK(ls_stats_success_rate(&stats) == 0.0);
  CHECK(ls_stats_avg_latency_ms(&stats) == 0.0);
  CHECK(ls_stats_min_latency_ms(&stats) == 0.0);
  CHECK(ls_stats_max_latency_ms(&stats) == 0.0);

  ls_stats_add_ok(&stats, 10.0);
  ls_stats_add_ok(&stats, 20.0);
  CHECK(ls_stats_total(&stats) == 2);
  CHECK(stats.ok == 2);
  CHECK(stats.failed == 0);
  CHECK(ls_stats_success_rate(&stats) == 100.0);
  CHECK(ls_stats_avg_latency_ms(&stats) == 15.0);
  CHECK(ls_stats_min_latency_ms(&stats) == 10.0);
  CHECK(ls_stats_max_latency_ms(&stats) == 20.0);

  ls_stats_add_fail(&stats);
  CHECK(ls_stats_total(&stats) == 3);
  CHECK(stats.failed == 1);
  double rate = ls_stats_success_rate(&stats);
  CHECK(rate > 66.66 && rate < 66.67);

  ls_stats_add_ok(&stats, -5.0);
  CHECK(stats.latency_min_us == 0);
  CHECK(ls_stats_min_latency_ms(&stats) == 0.0);

  ls_stats_t nan_stats;
  ls_stats_init(&nan_stats);
  ls_stats_add_ok(&nan_stats, NAN);
  CHECK(nan_stats.ok == 1);
  CHECK(nan_stats.latency_min_us == 0);
  CHECK(nan_stats.latency_max_us == 0);

  ls_stats_t huge;
  ls_stats_init(&huge);
  ls_stats_add_ok(&huge, 1e30);
  CHECK(huge.latency_sum_us == UINT64_MAX);
  CHECK(huge.latency_min_us == UINT64_MAX);
  CHECK(huge.latency_max_us == UINT64_MAX);
  CHECK(ls_stats_min_latency_ms(&huge) == (double)UINT64_MAX / 1000.0);

  ls_stats_t saturated = {
      .ok = UINT64_MAX,
      .failed = UINT64_MAX,
      .latency_sum_us = UINT64_MAX,
      .latency_min_us = 0,
      .latency_max_us = UINT64_MAX,
      .started_at_ms = 0,
  };
  ls_stats_add_ok(&saturated, 1.0);
  CHECK(ls_stats_total(&saturated) == UINT64_MAX);
  CHECK(saturated.ok == UINT64_MAX);
  CHECK(saturated.latency_sum_us == UINT64_MAX);
  ls_stats_add_fail(&saturated);
  CHECK(saturated.failed == UINT64_MAX);

  ls_stats_t uptime = {.started_at_ms = UINT64_MAX};
  CHECK(ls_stats_uptime_sec(&uptime) == 0);
  uptime.started_at_ms = 0;
  CHECK(ls_stats_uptime_sec(&uptime) > 0);
}

static void test_log_level_names(void) {
  CHECK_STR(ls_log_level_name(LS_LOG_SILENT), "SILENT");
  CHECK_STR(ls_log_level_name(LS_LOG_ERROR), "ERROR");
  CHECK_STR(ls_log_level_name(LS_LOG_WARN), "WARN");
  CHECK_STR(ls_log_level_name(LS_LOG_INFO), "INFO");
  CHECK_STR(ls_log_level_name(LS_LOG_DEBUG), "DEBUG");
  CHECK_STR(ls_log_level_name((ls_log_level_t)99), "UNKNOWN");
}

int main(void) {
  test_error_type();
  test_saturating_math();
  test_duration_format();
  test_latency_format();
  test_uptime_format();
  test_addr_parse();
  test_timer_helpers();
  test_config_defaults();
  test_config_env();
  test_config_removed_parameters();
  test_config_ipv6_target();
  test_config_duration_suffixes();
  test_config_invalid_values();
  test_config_interval_bounds();
  test_config_poweroff_runtime();
  test_stats();
  test_log_level_names();

  if (failures != 0) {
    (void)fprintf(stderr, "unit: %d of %d checks failed\n", failures, checks);
    return 1;
  }
  (void)printf("unit: %d checks passed\n", checks);
  return 0;
}
