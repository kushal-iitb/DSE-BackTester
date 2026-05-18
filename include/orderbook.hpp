#pragma once

#include <cstdint>
#include <map>
#include <unordered_map>

#include "nse_fo_structs.hpp"

namespace DSE::orderbook {

enum class Side : uint8_t { Unknown = 0, Bid = 1, Ask = 2 };

struct OrderInfo {
    uint64_t order_id;
    int32_t  token;
    int32_t  price;
    int32_t  quantity;
    char     order_type;
    Side     side;
};

struct Level {
    int32_t  price;
    int64_t  total_qty;
    uint32_t order_count;
};

class OrderBook {
public:
    OrderBook() { orders_.reserve(1u << 20); }

    void on_message(const fo::OrderMessage& m) noexcept;

    bool   best_bid(int32_t token, Level& out) const noexcept;
    bool   best_ask(int32_t token, Level& out) const noexcept;
    size_t order_count() const noexcept { return orders_.size(); }

    uint64_t new_count()    const noexcept { return n_new_; }
    uint64_t modify_count() const noexcept { return n_mod_; }
    uint64_t cancel_count() const noexcept { return n_cxl_; }
    uint64_t trade_count()  const noexcept { return n_trd_; }

private:
    struct BookKey {
        int32_t token;
        Side    side;
        bool operator==(const BookKey& o) const noexcept {
            return token == o.token && side == o.side;
        }
    };
    struct BookKeyHash {
        size_t operator()(const BookKey& k) const noexcept {
            return (static_cast<size_t>(k.token) << 2) ^ static_cast<size_t>(k.side);
        }
    };

    using LadderBid = std::map<int32_t, Level, std::greater<int32_t>>;
    using LadderAsk = std::map<int32_t, Level, std::less<int32_t>>;

    struct TokenBook {
        LadderBid bids;
        LadderAsk asks;
    };

    std::unordered_map<uint64_t,   OrderInfo> orders_;
    std::unordered_map<int32_t,    TokenBook> books_;

    uint64_t n_new_ = 0, n_mod_ = 0, n_cxl_ = 0, n_trd_ = 0;

    void apply_new(const fo::OrderMessage& m) noexcept;
    void apply_modify(const fo::OrderMessage& m) noexcept;
    void apply_cancel(const fo::OrderMessage& m) noexcept;
    void apply_trade(const fo::OrderMessage& m) noexcept;

    void add_to_ladder(TokenBook& tb, Side side, int32_t price, int32_t qty) noexcept;
    void sub_from_ladder(TokenBook& tb, Side side, int32_t price, int32_t qty) noexcept;
};

}
