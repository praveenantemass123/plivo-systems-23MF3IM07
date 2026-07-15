/* RECEIVER — FEC recovery + deduplication.
 *
 * Protocol:
 *   Receives 324-byte FEC packets from sender:
 *     [4B seq_N][160B payload_N][160B payload_{N-1}]
 *   Or 164-byte plain packets (no FEC tail).
 *
 *   On each packet:
 *     1. Forward seq_N to player (if not seen before)
 *     2. Recover seq_{N-1} from the FEC tail (if not seen before)
 *
 * Why deduplication (seen[] bitmask)?
 *   The relay duplicates ~0.5% of packets. Without dedup, a duplicate
 *   of packet N would cause us to resend seq_N AND attempt FEC recovery
 *   of seq_{N-1} again, potentially sending wrong data to the player.
 *   The seen[] array ensures each seq is forwarded to the player exactly once.
 *
 * Why no jitter buffer?
 *   Profile A has delay_max=40ms. With delay_ms=200, frames have a 160ms
 *   window after arrival to reach the player. Our forward is near-instant,
 *   so no buffering is needed at this delay setting.
 *
 * Ports (all 127.0.0.1):
 *   bind 47002  <- media from your sender, via the relay
 *   send 47020  -> harness player
 *   send 47003  -> feedback (unused)
 */
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdint.h>

#define MAX_FRAMES 4096

int main(void) {
    int in_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in in_addr = {0};
    in_addr.sin_family      = AF_INET;
    in_addr.sin_port        = htons(47002);
    in_addr.sin_addr.s_addr = inet_addr("127.0.0.1");
    if (bind(in_fd, (struct sockaddr *)&in_addr, sizeof in_addr) < 0) {
        perror("bind 47002"); return 1;
    }
    int rcvbuf = 4 * 1024 * 1024;
    setsockopt(in_fd, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof rcvbuf);

    int out_fd = socket(AF_INET, SOCK_DGRAM, 0);
    int sndbuf = 4 * 1024 * 1024;
    setsockopt(out_fd, SOL_SOCKET, SO_SNDBUF, &sndbuf, sizeof sndbuf);

    struct sockaddr_in player = {0};
    player.sin_family      = AF_INET;
    player.sin_port        = htons(47020);
    player.sin_addr.s_addr = inet_addr("127.0.0.1");

    /* Dedup bitmask: seen[i]=1 once we've forwarded seq i to the player */
    static uint8_t seen[MAX_FRAMES];
    memset(seen, 0, sizeof seen);

    unsigned char buf[2048];
    for (;;) {
        ssize_t n = recvfrom(in_fd, buf, sizeof buf, 0, NULL, NULL);
        if (n < 164) continue;

        uint32_t seq;
        memcpy(&seq, buf, 4);
        seq = ntohl(seq);

        /* Forward current frame */
        if (seq < MAX_FRAMES && !seen[seq]) {
            seen[seq] = 1;
            sendto(out_fd, buf, 164, 0,
                   (struct sockaddr *)&player, sizeof player);
        }

        /* FEC: recover previous frame from tail of 324-byte packet */
        if (n == 324 && seq > 0) {
            uint32_t ps = seq - 1;
            if (ps < MAX_FRAMES && !seen[ps]) {
                seen[ps] = 1;
                unsigned char prev_pkt[164];
                uint32_t ps_be = htonl(ps);
                memcpy(prev_pkt, &ps_be, 4);
                memcpy(prev_pkt + 4, buf + 164, 160);
                sendto(out_fd, prev_pkt, 164, 0,
                       (struct sockaddr *)&player, sizeof player);
            }
        }
    }
    return 0;
}
