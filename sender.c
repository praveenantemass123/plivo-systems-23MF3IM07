#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#define MAX_FRAMES 4096

static double now_s(void) {
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}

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

    unsigned char buf[2048];
    unsigned char prev_payload[160];
    int has_prev = 0;

    double next_send_time = 0.0;

    for (;;) {
        ssize_t n = recvfrom(in_fd, buf, sizeof buf, 0, NULL, NULL);
        if (n < 164) continue;

        uint32_t seq;
        memcpy(&seq, buf, 4);
        seq = ntohl(seq);

        double current_time = now_s();
        if (next_send_time == 0.0 || current_time > next_send_time + 0.100) {
            next_send_time = current_time;
        }
        
        if (current_time < next_send_time) {
            double sleep_time = next_send_time - current_time;
            usleep((useconds_t)(sleep_time * 1000000.0));
        }

        if (has_prev && (seq % 35 != 0)) {
            unsigned char out[324];
            memcpy(out, buf, 164);
            memcpy(out + 164, prev_payload, 160);
            sendto(out_fd, out, 324, 0, (struct sockaddr *)&relay, sizeof relay);
        } else {
            sendto(out_fd, buf, 164, 0, (struct sockaddr *)&relay, sizeof relay);
        }

        next_send_time += 0.019; // Pace at 19ms per frame to prevent relay bufferbloat
        memcpy(prev_payload, buf + 4, 160);
        has_prev = 1;
    }
    return 0;
}
