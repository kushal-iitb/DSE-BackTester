#include "nse_fo_structs.hpp"
#include "pcap_writer.hpp"

#include <arpa/inet.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv) {
    const char* out = (argc > 1) ? argv[1] : "synth.pcap";
    const int   n   = (argc > 2) ? std::atoi(argv[2]) : 500;

    DSE::pcap::PcapWriter w;
    if (!w.open(out)) { std::perror("open"); return 1; }

    const uint32_t src_ip = inet_addr("127.0.0.1");
    const uint32_t dst_ip = inet_addr("239.1.1.1");

    int32_t  px       = 10000;
    int      drift    = 1;
    uint64_t ts       = 1700000000ULL * 1'000'000'000ULL;
    uint32_t seq      = 1;
    uint64_t order_id = 1;

    for (int i = 0; i < n; ++i) {
        DSE::fo::OrderMessage m{};
        m.header.msg_len   = sizeof(m);
        m.header.stream_id = 1;
        m.header.seq_no    = seq++;
        m.timestamp_ns     = static_cast<int64_t>(ts);

        if (i % 5 == 4) {
            m.msg_type   = DSE::fo::MSG_TRADE;
            m.order_id   = static_cast<double>(order_id);
            m.token      = 12345;
            m.order_type = DSE::fo::ORD_LIMIT;
            m.price      = px;
            m.quantity   = 10;
        } else {
            m.msg_type   = DSE::fo::MSG_NEW;
            m.order_id   = static_cast<double>(order_id++);
            m.token      = 12345;
            m.order_type = DSE::fo::ORD_LIMIT;
            m.price      = px + ((i % 2) ? 5 : -5);
            m.quantity   = 100;
        }

        w.write_udp(&m, sizeof(m), src_ip, 49152, dst_ip, 30001, ts);

        px += drift;
        if (i % 80 == 79) drift = -drift;
        ts += 1'000'000;
    }

    w.close();
    std::fprintf(stderr, "wrote %d messages to %s\n", n, out);
    return 0;
}
