#ifndef LINKSTAY_ADDR_H
#define LINKSTAY_ADDR_H

/*
 * addr.h — IPv4/IPv6 literal parsing.
 *
 * Single owner of the "target must be an IP literal; DNS is intentionally
 * unsupported" rule. config.c parses the target once into its resolved
 * sockaddr; app.c and icmp.c consume that address without re-parsing.
 */

#include "base.h"

#include <sys/socket.h>

/* Parses text into addr/addr_len (family and length set on success). On
 * failure returns false with err set, including a hint when the text looks
 * like a mangled literal. */
[[nodiscard]] bool ls_addr_parse(const char *restrict text,
                                 struct sockaddr_storage *restrict addr,
                                 socklen_t *restrict addr_len,
                                 ls_err_t *restrict err);

#endif /* LINKSTAY_ADDR_H */
