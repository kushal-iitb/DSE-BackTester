#include "backtester.hpp"

namespace DSE::backtest {

void Backtester::on_message(const fo::OrderMessage& m) noexcept {
    ++n_msgs_;
    book_.on_message(m);
    if (m.msg_type == fo::MSG_TRADE) try_match_against_trade(m);
    strat_.on_message(m, book_, *this);
}

uint64_t Backtester::submit(int32_t token, StratSide side, int32_t price, int32_t qty,
                            int64_t now_ns) noexcept {
    const uint64_t id = next_id_++;
    pending_.push_back(PendingOrder{
        id, token, side, price, qty, now_ns, false, 0, 0
    });
    auto& s = per_token_[token];
    s.orders_submitted += 1;
    return id;
}

void Backtester::try_match_against_trade(const fo::OrderMessage& m) noexcept {
    const int32_t tp = m.price;
    for (auto& po : pending_) {
        if (po.filled || po.token != m.token) continue;
        const bool hits = (po.side == StratSide::Buy)  ? (tp <= po.price)
                                                       : (tp >= po.price);
        if (!hits) continue;
        po.filled     = true;
        po.fill_price = tp;
        po.fill_ns    = m.timestamp_ns;
        account_fill(po);
        strat_.on_fill(po);
    }
}

void Backtester::account_fill(PendingOrder& po) noexcept {
    auto& s = per_token_[po.token];
    const int64_t signed_qty = (po.side == StratSide::Buy) ? po.qty : -po.qty;
    const int64_t cash       = -static_cast<int64_t>(po.fill_price) * signed_qty;
    s.realized_pnl_paise += cash;
    s.inventory_qty      += signed_qty;
    s.last_price          = po.fill_price;
    s.fills              += 1;
}

void Backtester::flush(int64_t end_ts_ns) noexcept {
    strat_.on_end(end_ts_ns);
    for (auto& kv : per_token_) kv.second.messages_replayed = n_msgs_;
}

const PnlSummary& Backtester::summary(int32_t token) noexcept {
    auto it = per_token_.find(token);
    if (it == per_token_.end()) {
        tmp_summary_ = PnlSummary{};
        tmp_summary_.messages_replayed = n_msgs_;
        return tmp_summary_;
    }
    int64_t mtm = 0;
    if (it->second.inventory_qty != 0) {
        mtm = static_cast<int64_t>(it->second.last_price) * it->second.inventory_qty;
    }
    tmp_summary_ = it->second;
    tmp_summary_.realized_pnl_paise += mtm;
    return tmp_summary_;
}

}
