#!/usr/bin/env bash
# Environment configuration, validation, and systemd-only startup tests.
# Sourced by run_tests.sh; uses helpers from lib.sh.

section "Environment defaults"

expect_debug_contains "default target" "Target: 1.1.1.1" \
  env LINKSTAY_LOG_LEVEL=debug "$BIN"
expect_debug_contains "default interval" "Interval: 10s" \
  env LINKSTAY_LOG_LEVEL=debug "$BIN"
expect_debug_contains "default threshold" "Threshold: 5" \
  env LINKSTAY_LOG_LEVEL=debug "$BIN"
expect_debug_contains "default poweroff" "Poweroff: false" \
  env LINKSTAY_LOG_LEVEL=debug "$BIN"
expect_debug_contains "default log level" "Log Level: DEBUG" \
  env LINKSTAY_LOG_LEVEL=debug "$BIN"

section "Environment overrides"

expect_debug_contains "target override" "Target: 8.8.8.8" \
  env LINKSTAY_TARGET=8.8.8.8 LINKSTAY_LOG_LEVEL=debug "$BIN"
expect_debug_contains "interval override" "Interval: 6s" \
  env LINKSTAY_INTERVAL=6s LINKSTAY_LOG_LEVEL=debug "$BIN"
expect_debug_contains "threshold override" "Threshold: 3" \
  env LINKSTAY_THRESHOLD=3 LINKSTAY_LOG_LEVEL=debug "$BIN"
if (( SYSTEMD_RUNTIME )); then
  expect_debug_contains "poweroff override" "Poweroff: true" \
    env LINKSTAY_POWEROFF=true LINKSTAY_LOG_LEVEL=debug "$BIN"
else
  skip "poweroff override" "requires a systemd runtime"
fi
expect_debug_contains "log-level debug enables the dump" "Log Level: DEBUG" \
  env LINKSTAY_LOG_LEVEL=debug "$BIN"

section "Removed parameters"

expect_accept "removed timeout/start-delay env vars are ignored" \
  env LINKSTAY_TIMEOUT=1s LINKSTAY_START_DELAY=30s \
  LINKSTAY_LOG_LEVEL=silent "$BIN"

section "Systemd-only startup"

expect_reject "NOTIFY_SOCKET is required" "NOTIFY_SOCKET" \
  env -u NOTIFY_SOCKET "$BIN"
expect_reject "unusable NOTIFY_SOCKET is fatal" "NOTIFY_SOCKET" \
  env NOTIFY_SOCKET="$TMP/absent-notify.sock" "$BIN"

section "Target validation"

expect_reject "hostname rejected (DNS disabled)" "valid IPv4 or IPv6" \
  env LINKSTAY_TARGET=example.com "$BIN"
expect_reject "malformed IPv4 rejected" "valid IPv4 or IPv6" \
  env LINKSTAY_TARGET=999.999.999.999 "$BIN"
expect_reject "malformed IPv6 rejected" "valid IPv4 or IPv6" \
  env LINKSTAY_TARGET='::g' "$BIN"
expect_reject "empty target rejected" "Target host cannot be empty" \
  env LINKSTAY_TARGET= "$BIN"

section "Numeric validation"

expect_reject "interval zero rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=0s "$BIN"
expect_reject "interval below 5s rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=4s "$BIN"
expect_reject "interval 4999ms rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=4999ms "$BIN"
expect_accept "interval 5s accepted" \
  env LINKSTAY_INTERVAL=5s LINKSTAY_LOG_LEVEL=silent "$BIN"
expect_accept "interval 5000ms accepted" \
  env LINKSTAY_INTERVAL=5000ms LINKSTAY_LOG_LEVEL=silent "$BIN"
expect_reject "negative interval rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=-1s "$BIN"
expect_reject "bare interval rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=2 "$BIN"
expect_reject "leading plus rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=+5s "$BIN"
expect_reject "uppercase suffix rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=5S "$BIN"
expect_reject "interval fraction rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=5.5s "$BIN"
expect_reject "interval unknown unit rejected" "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=1m "$BIN"
expect_reject "threshold zero rejected" "Invalid value for LINKSTAY_THRESHOLD" \
  env LINKSTAY_THRESHOLD=0 "$BIN"
expect_reject "threshold junk rejected" "Invalid value for LINKSTAY_THRESHOLD" \
  env LINKSTAY_THRESHOLD=xyz "$BIN"
expect_reject "boolean alias rejected" "Invalid value for LINKSTAY_POWEROFF" \
  env LINKSTAY_POWEROFF=1 "$BIN"
expect_reject "log-level junk rejected" "Invalid value for LINKSTAY_LOG_LEVEL" \
  env LINKSTAY_LOG_LEVEL=bogus "$BIN"

section "Bounds and overflow validation"

expect_accept "interval INT_MAX accepted" \
  env LINKSTAY_INTERVAL=2147483647s LINKSTAY_LOG_LEVEL=silent "$BIN"
expect_reject "interval INT_MAX+1 rejected" \
  "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=2147483648s "$BIN"
expect_reject "interval seconds overflow rejected" \
  "Invalid value for LINKSTAY_INTERVAL" \
  env LINKSTAY_INTERVAL=999999999999999999999s "$BIN"

section "Poweroff runtime validation"

if (( SYSTEMD_RUNTIME )); then
  expect_accept "poweroff=true accepted on systemd host" \
    env LINKSTAY_POWEROFF=true LINKSTAY_LOG_LEVEL=silent "$BIN"
else
  expect_reject "poweroff=true rejected without systemd" \
    "poweroff requires a systemd host" \
    env LINKSTAY_POWEROFF=true "$BIN"
fi
