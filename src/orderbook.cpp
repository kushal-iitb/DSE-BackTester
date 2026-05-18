#include "orderbook.hpp"

namespace DSE::orderbook {

static inline Side infer_side(int32_t /*token*/, int32_t /*price*/) noexcept {
    return Side::Unknown;
}

void OrderBook::on_message(const fo::OrderMessage& m) noexcept {
    switch (m.msg_type) {
        case fo::MSG_NEW:    apply_new(m);    ++n_new_; break;
        case fo::MSG_MODIFY: apply_modify(m); ++n_mod_; break;
        case fo::MSG_CANCEL: apply_cancel(m); ++n_cxl_; break;
        case fo::MSG_TRADE:  apply_trade(m);  ++n_trd_; break;
        default: break;
    }
}

void OrderBook::apply_new(const fo::OrderMessage& m) noexcept {
    const uint64_t oid = static_cast<uint64_t>(m.order_id);
    OrderInfo oi{ oid, m.token, m.price, m.quantity, m.order_type, infer_side(m.token, m.price) };
    orders_[oid] = oi;
    if (oi.side != Side::Unknown) {
        add_to_ladder(books_[m.token], oi.side, m.price, m.quantity);
    }
}

void OrderBook::apply_modify(const fo::OrderMessage& m) noexcept {
    const uint64_t oid = static_cast<uint64_t>(m.order_id);
    auto it = orders_.find(oid);
    if (it == orders_.end()) [[unlikely]] {
        apply_new(m);
        return;
    }
    OrderInfo& oi = it->second;
    if (oi.side != Side::Unknown) {
        auto& tb = books_[oi.token];
        sub_from_ladder(tb, oi.side, oi.price, oi.quantity);
        add_to_ladder(tb,   oi.side, m.price,  m.quantity);
    }
    oi.price    = m.price;
    oi.quantity = m.quantity;
}

void OrderBook::apply_cancel(const fo::OrderMessage& m) noexcept {
    const uint64_t oid = static_cast<uint64_t>(m.order_id);
    auto it = orders_.find(oid);
    if (it == orders_.end()) [[unlikely]] return;
    const OrderInfo& oi = it->second;
    if (oi.side != Side::Unknown) {
        sub_from_ladder(books_[oi.token], oi.side, oi.price, oi.quantity);
    }
    orders_.erase(it);
}

void OrderBook::apply_trade(const fo::OrderMessage& m) noexcept {
    const uint64_t oid = static_cast<uint64_t>(m.order_id);
    auto it = orders_.find(oid);
    if (it == orders_.end()) return;
    OrderInfo& oi = it->second;
    const int32_t filled = (m.quantity < oi.quantity) ? m.quantity : oi.quantity;
    if (oi.side != Side::Unknown) {
        sub_from_ladder(books_[oi.token], oi.side, oi.price, filled);
    }
    oi.quantity -= filled;
    if (oi.quantity <= 0) orders_.erase(it);
}

void OrderBook::add_to_ladder(TokenBook& tb, Side side, int32_t price, int32_t qty) noexcept {
    if (side == Side::Bid) {
        auto [it, ins] = tb.bids.try_emplace(price, Level{price, 0, 0});
        it->second.total_qty   += qty;
        it->second.order_count += 1;
    } else if (side == Side::Ask) {
        auto [it, ins] = tb.asks.try_emplace(price, Level{price, 0, 0});
        it->second.total_qty   += qty;
        it->second.order_count += 1;
    }
}

void OrderBook::sub_from_ladder(TokenBook& tb, Side side, int32_t price, int32_t qty) noexcept {
    if (side == Side::Bid) {
        auto it = tb.bids.find(price);
        if (it == tb.bids.end()) return;
        it->second.total_qty   -= qty;
        it->second.order_count -= 1;
        if (it->second.order_count == 0 || it->second.total_qty <= 0) tb.bids.erase(it);
    } else if (side == Side::Ask) {
        auto it = tb.asks.find(price);
        if (it == tb.asks.end()) return;
        it->second.total_qty   -= qty;
        it->second.order_count -= 1;
        if (it->second.order_count == 0 || it->second.total_qty <= 0) tb.asks.erase(it);
    }
}

bool OrderBook::best_bid(int32_t token, Level& out) const noexcept {
    auto it = books_.find(token);
    if (it == books_.end() || it->second.bids.empty()) return false;
    out = it->second.bids.begin()->second;
    return true;
}

bool OrderBook::best_ask(int32_t token, Level& out) const noexcept {
    auto it = books_.find(token);
    if (it == books_.end() || it->second.asks.empty()) return false;
    out = it->second.asks.begin()->second;
    return true;
}

}
