#include "nse_fo_structs.hpp"
#include "pcap_writer.hpp"
#include "logging_object.hpp"

#include <arpa/inet.h>
#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

namespace {
std::atomic<bool> g_stop{false};
void on_sigint(int) noexcept { g_stop.store(true, std::memory_order_relaxed); }

uint64_t now_ns() noexcept {
    timespec ts{};
    clock_gettime(CLOCK_REALTIME, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1'000'000'000ULL + ts.tv_nsec;
}

void usage(const char* p) {
    std::fprintf(stderr,
        "usage: %s <output.pcap> [group=239.1.1.1] [port=30001] [iface_ip=0.0.0.0] [seconds=0]\n"
        "  seconds=0 records until SIGINT\n", p);
}
}

int main(int argc, char** argv) {
    if (argc < 2) { usage(argv[0]); return 1; }

    const char* out_path = argv[1];
    const char* group    = (argc > 2) ? argv[2] : "239.1.1.1";
    const uint16_t port  = (argc > 3) ? static_cast<uint16_t>(std::atoi(argv[3])) : 30001;
    const char* iface_ip = (argc > 4) ? argv[4] : "0.0.0.0";
    const uint32_t seconds = (argc > 5) ? static_cast<uint32_t>(std::atoi(argv[5])) : 0;

    Logger::init("pcap_recorder", "logs", 2);
    std::signal(SIGINT,  on_sigint);
    std::signal(SIGTERM, on_sigint);

    int sock = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { DSE_LOG_ERROR("socket() failed errno={}", errno); return 1; }

    int reuse = 1;
    ::setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
#ifdef SO_REUSEPORT
    ::setsockopt(sock, SOL_SOCKET, SO_REUSEPORT, &reuse, sizeof(reuse));
#endif

    int rcvbuf = 16 * 1024 * 1024;
    ::setsockopt(sock, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof(rcvbuf));

    sockaddr_in bind_addr{};
    bind_addr.sin_family      = AF_INET;
    bind_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    bind_addr.sin_port        = htons(port);
    if (::bind(sock, reinterpret_cast<sockaddr*>(&bind_addr), sizeof(bind_addr)) < 0) {
        DSE_LOG_ERROR("bind() failed errno={}", errno); ::close(sock); return 1;
    }

    ip_mreq mreq{};
    if (::inet_pton(AF_INET, group, &mreq.imr_multiaddr) != 1) {
        DSE_LOG_ERROR("bad multicast group {}", group); ::close(sock); return 1;
    }
    if (::inet_pton(AF_INET, iface_ip, &mreq.imr_interface) != 1) {
        DSE_LOG_ERROR("bad interface ip {}", iface_ip); ::close(sock); return 1;
    }
    if (::setsockopt(sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq)) < 0) {
        DSE_LOG_ERROR("IP_ADD_MEMBERSHIP failed errno={}", errno); ::close(sock); return 1;
    }

    DSE::pcap::PcapWriter w;
    if (!w.open(out_path)) {
        DSE_LOG_ERROR("pcap open failed for {}", out_path); ::close(sock); return 1;
    }

    const uint64_t deadline_ns = seconds ? now_ns() + 1'000'000'000ULL * seconds : 0;
    const uint32_t group_be = mreq.imr_multiaddr.s_addr;
    const uint32_t src_ip_be = inet_addr("127.0.0.1");

    alignas(64) uint8_t buf[2048];
    sockaddr_in from{};
    socklen_t   from_len = sizeof(from);

    uint64_t packets = 0, bytes = 0;
    DSE_LOG_INFO("recording {}:{} -> {}", group, port, out_path);

    while (!g_stop.load(std::memory_order_relaxed)) {
        ssize_t n = ::recvfrom(sock, buf, sizeof(buf), 0,
                               reinterpret_cast<sockaddr*>(&from), &from_len);
        if (n <= 0) {
            if (errno == EINTR) continue;
            continue;
        }
        const uint64_t ts = now_ns();
        w.write_udp(buf, static_cast<uint16_t>(n),
                    from.sin_addr.s_addr ? from.sin_addr.s_addr : src_ip_be,
                    ntohs(from.sin_port) ? ntohs(from.sin_port) : 49152,
                    group_be, port, ts);
        ++packets;
        bytes += static_cast<uint64_t>(n);

        if (deadline_ns && ts >= deadline_ns) break;
    }

    w.close();
    ::setsockopt(sock, IPPROTO_IP, IP_DROP_MEMBERSHIP, &mreq, sizeof(mreq));
    ::close(sock);

    DSE_LOG_INFO("captured {} packets ({} bytes) -> {}", packets, bytes, out_path);
    Logger::flush();
    return 0;
}
