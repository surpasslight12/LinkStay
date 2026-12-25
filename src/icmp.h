#ifndef LINKSTAY_ICMP_H
#define LINKSTAY_ICMP_H

/*
 * icmp.h — raw-socket ICMP transport: echo construction, reply matching, and
 * optional BPF filtering. Packet buffers are embedded in ls_icmp_t.
 */

#include "base.h"

#include <netinet/ip_icmp.h>
#include <sys/socket.h>

#define LS_ICMP_SEND_BUFFER_SIZE 256U
#define LS_ICMP_RECV_BUFFER_SIZE 1500U

typedef enum {
  LS_ICMP_RECV_NO_MORE = -1, /* socket drained (EAGAIN) */
  LS_ICMP_RECV_IGNORED = 0,  /* packet received but not our reply */
  LS_ICMP_RECV_MATCHED = 1,  /* matching echo reply */
  LS_ICMP_RECV_ERROR = 2,    /* recvfrom failed */
} ls_icmp_recv_status_t;

typedef enum {
  LS_ICMP_SEND_OK = 0,          /* echo request handed to the kernel */
  LS_ICMP_SEND_UNREACHABLE = 1, /* routing/link/buffer condition: this probe
                                   failed, but the socket stays usable */
  LS_ICMP_SEND_ERROR = 2,       /* socket-level failure; fatal to the caller */
} ls_icmp_send_status_t;

/* app.c may read sockfd/bpf_errno/sequence and set sockfd = -1 before open;
 * other fields are private to icmp.c. `opened` makes close zero-init safe. */
typedef struct {
  int sockfd;
  bool opened; /* internal: false for a zero-initialized struct */
  int family;  /* AF_INET or AF_INET6 */
  uint16_t sequence;
  int bpf_errno; /* 0 when attached; otherwise the non-fatal attach failure */

  /* Reused buffers: 4-byte alignment for ICMP headers, 16 for IP headers. */
  alignas(4) uint8_t send_buf[LS_ICMP_SEND_BUFFER_SIZE];
  alignas(16) uint8_t recv_buf[LS_ICMP_RECV_BUFFER_SIZE];
} ls_icmp_t;

static_assert(sizeof(struct icmphdr) >= 8,
              "ICMP header must be at least 8 bytes");

/* Opens the raw socket (requires root or CAP_NET_RAW) and attempts to
 * attach the family-specific BPF filter (non-fatal on failure). */
[[nodiscard]] bool ls_icmp_open(ls_icmp_t *restrict icmp, int family,
                                ls_err_t *restrict err);
void ls_icmp_close(ls_icmp_t *restrict icmp);

/* Sends one echo request; advances sequence (1..65535, never 0).
 * LS_ICMP_SEND_UNREACHABLE covers routing/link/buffer errors counted as a
 * failed probe; LS_ICMP_SEND_ERROR is fatal. */
[[nodiscard]] ls_icmp_send_status_t ls_icmp_send_echo(
    ls_icmp_t *restrict icmp, const struct sockaddr_storage *restrict dest,
    socklen_t dest_len, uint16_t identifier, size_t packet_len,
    ls_err_t *restrict err);

/* Receives one packet and matches it against the expected reply. */
[[nodiscard]] ls_icmp_recv_status_t ls_icmp_recv(
    ls_icmp_t *restrict icmp, const struct sockaddr_storage *restrict dest,
    uint16_t identifier, uint16_t expected_sequence, ls_err_t *restrict err);

#endif /* LINKSTAY_ICMP_H */
