/* SENDER — Forward Error Correction (FEC).
 *
 * Protocol:
 *   Every packet except every 10th is sent as a 324-byte FEC packet:
 *     [4B seq_N][160B payload_N][160B payload_{N-1}]
 *   Every 10th packet is sent plain (164B) to keep overhead < 2.0x.
 *
 *   Overhead budget:
 *     1350 * 324 + 150 * 164 = 437400 + 24600 = 462000B
 *     462000 / 240000 raw = 1.925x  (safely under 2.0x cap)
 *
 * Why FEC instead of ARQ (retransmission)?
 *   ARQ requires a round-trip: receiver detects gap → sends NACK → sender
 *   retransmits. At 40ms one-way relay delay, round-trip = ~80ms minimum.
 *   With a tight playout deadline that's too slow. FEC is proactive: the
 *   redundant copy travels with the NEXT packet, arriving within one frame
 *   interval (20ms). No round trip needed.
 *
 * Ports (all 127.0.0.1):
 *   bind 47010  <- harness source delivers frame i at t0 + i*20ms
 *   send 47001  -> relay uplink
 *   bind 47004  <- feedback (unused)
 */
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdint.h>

int main(void) {
    int in_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in in_addr = {0};
    in_addr.sin_family      = AF_INET;
    in_addr.sin_port        = htons(47010);
    in_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(in_fd, (struct sockaddr *)&in_addr, sizeof in_addr) < 0) {
        perror("bind 47010"); return 1;
    }
    int rcvbuf = 4 * 1024 * 1024;
    setsockopt(in_fd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof rcvbuf);

    int out_fd = socket(AF_INET, SOCK_DGRAM, 0);
    int sndbuf = 4 * 1024 * 1024;
    setsockopt(out_fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof sndbuf);

    struct sockaddr_in relay = {0};
    relay.sin_family      = AF_INET;
    relay.sin_port        = htons(47001);
    relay.sin_addr.s_addr = inet_addr("127.0.0.1");

    unsigned char prev_payload[160] = {0};
    int has_prev = 0;

    unsigned char buf[2048];
    for (;;) {
        ssize_t n = recvfrom(in_fd, buf, sizeof buf, 0, NULL, NULL);
        if (n < 164) continue;

        uint32_t seq;
        memcpy(&seq, buf, 4);
        seq = ntohl(seq);

        if (has_prev && (seq % 10 != 0)) {
            /* FEC packet: current + previous payload */
            unsigned char out[324];
            memcpy(out, buf, 164);
            memcpy(out + 164, prev_payload, 160);
            sendto(out_fd, out, 324, 0, (struct sockaddr *)&relay, sizeof relay);
        } else {
            /* Plain packet: first frame or every 10th (overhead control) */
            sendto(out_fd, buf, 164, 0, (struct sockaddr *)&relay, sizeof relay);
        }

        memcpy(prev_payload, buf + 4, 160);
        has_prev = 1;
    }
    return 0;
}
