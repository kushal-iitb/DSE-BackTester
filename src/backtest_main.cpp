#include "nse_fo_structs.hpp"
#include "pcap_reader.hpp"
#include "orderbook.hpp"
#include "backtester.hpp"
#include "logging_object.hpp"
#include "../strategies/simple_strategy.hpp"

#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
void usage(const char* p) {
    std::fprintf(stderr,
        "usage: %s <input.pcap> [token=0] [filter_port=30001] [take_paise=50] [stop_paise=100]\n"
        "  token=0 means: auto-pick the first token seen in the pcap\n", p);
}
}

int main(int argc, char** argv) {
    if (argc < 2) { usage(argv[0]); return 1; }

    const char* in_path     = argv[1];
    int32_t  target_token   = (argc > 2) ? static_cast<int32_t>(std::atoi(argv[2])) : 0;
    uint16_t filter_port    = (argc > 3) ? static_cast<uint16_t>(std::atoi(argv[3])) : 30001;
    int32_t  take_paise     = (argc > 4) ? static_cast<int32_t>(std::atoi(argv[4])) : 50;
    int32_t  stop_paise     = (argc > 5) ? static_cast<int32_t>(std::atoi(argv[5])) : 100;

    Logger::init("pcap_backtester", "logs", 2);

    DSE::pcap::PcapReader r;
    if (!r.open(in_path)) {
        DSE_LOG_ERROR("pcap open failed: {}", r.last_error());
        return 1;
    }

    if (target_token == 0) {
        DSE::pcap::Packet pk;
        while (r.next_udp(pk)) {
            if (pk.udp_dst_port != filter_port) continue;
            if (pk.payload_len < sizeof(DSE::fo::OrderMessage)) continue;
            const auto* m = reinterpret_cast<const DSE::fo::OrderMessage*>(pk.payload);
            target_token = m->token;
            DSE_LOG_INFO("auto-token: {}", target_token);
            break;
        }
        r.close();
        if (!r.open(in_path)) {
            DSE_LOG_ERROR("pcap reopen failed: {}", r.last_error());
            return 1;
        }
        if (target_token == 0) {
            DSE_LOG_ERROR("no OrderMessage on port {} in pcap", filter_port);
            return 2;
        }
    }

    DSE::orderbook::OrderBook    book;
    DSE::backtest::SimpleStrategy strat(target_token, take_paise, stop_paise);
    DSE::backtest::Backtester    engine(strat, book);

    DSE::pcap::Packet pk;
    bool started = false;
    int64_t first_ts = 0, last_ts = 0;
    uint64_t udp_pkts = 0, om_pkts = 0;

    while (r.next_udp(pk)) {
        if (pk.udp_dst_port != filter_port) continue;
        ++udp_pkts;
        if (pk.payload_len < sizeof(DSE::fo::OrderMessage)) continue;

        const auto* m = reinterpret_cast<const DSE::fo::OrderMessage*>(pk.payload);
        ++om_pkts;

        if (!started) {
            first_ts = m->timestamp_ns ? m->timestamp_ns : static_cast<int64_t>(pk.ts_ns);
            strat.on_start(first_ts);
            started = true;
        }
        last_ts = m->timestamp_ns ? m->timestamp_ns : static_cast<int64_t>(pk.ts_ns);

        engine.on_message(*m);
    }

    engine.flush(last_ts);

    const auto& s = engine.summary(target_token);
    DSE_LOG_INFO("backtest done: token={} orders={} fills={} inv={} pnl_paise={}",
                 target_token, s.orders_submitted, s.fills, s.inventory_qty, s.realized_pnl_paise);
    Logger::flush();

    std::fprintf(stdout,
        "=== backtest summary ===\n"
        "input            : %s\n"
        "udp_packets_seen : %lu\n"
        "order_msgs_seen  : %lu\n"
        "messages_replayed: %lu\n"
        "token            : %d\n"
        "orders_submitted : %lu\n"
        "fills            : %lu\n"
        "inventory_qty    : %ld\n"
        "last_price_paise : %d\n"
        "pnl_paise        : %" PRId64 "\n"
        "pnl_rupees       : %.2f\n"
        "ts_range_ns      : %ld .. %ld\n",
        in_path,
        static_cast<unsigned long>(udp_pkts),
        static_cast<unsigned long>(om_pkts),
        static_cast<unsigned long>(s.messages_replayed),
        target_token,
        static_cast<unsigned long>(s.orders_submitted),
        static_cast<unsigned long>(s.fills),
        static_cast<long>(s.inventory_qty),
        s.last_price,
        s.realized_pnl_paise,
        static_cast<double>(s.realized_pnl_paise) / 100.0,
        static_cast<long>(first_ts),
        static_cast<long>(last_ts));

    return 0;
}
