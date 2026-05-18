#pragma once

#include <cstdint>
#include <vector>
#include <unordered_map>

#include "orderbook.hpp"
#include "strategy.hpp"

namespace DSE::backtest {

struct PnlSummary {
    int64_t  realized_pnl_paise;
    int64_t  inventory_qty;
    int32_t  last_price;
    uint64_t fills;
    uint64_t orders_submitted;
    uint64_t messages_replayed;
};

class Backtester {
public:
    Backtester(Strategy& strat, orderbook::OrderBook& book) noexcept
        : strat_(strat), book_(book) {}

    void on_message(const fo::OrderMessage& m) noexcept;
    void flush(int64_t end_ts_ns) noexcept;

    uint64_t submit(int32_t token, StratSide side, int32_t price, int32_t qty,
                    int64_t now_ns) noexcept;

    const PnlSummary& summary(int32_t token) noexcept;

    uint64_t messages_replayed() const noexcept { return n_msgs_; }

private:
    Strategy&              strat_;
    orderbook::OrderBook&  book_;

    std::vector<PendingOrder> pending_;
    uint64_t                  next_id_ = 1;
    uint64_t                  n_msgs_  = 0;

    std::unordered_map<int32_t, PnlSummary> per_token_;
    PnlSummary  tmp_summary_{};

    void try_match_against_trade(const fo::OrderMessage& m) noexcept;
    void account_fill(PendingOrder& po) noexcept;
};

}
