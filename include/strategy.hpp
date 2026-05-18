#pragma once

#include <cstdint>

#include "nse_fo_structs.hpp"
#include "orderbook.hpp"

namespace DSE::backtest {

class Backtester;

enum class StratSide : uint8_t { Buy = 1, Sell = 2 };

struct PendingOrder {
    uint64_t  id;
    int32_t   token;
    StratSide side;
    int32_t   price;
    int32_t   qty;
    int64_t   submit_ns;
    bool      filled;
    int32_t   fill_price;
    int64_t   fill_ns;
};

class Strategy {
public:
    virtual ~Strategy() = default;

    virtual void on_start(int64_t /*first_ts_ns*/) {}
    virtual void on_message(const fo::OrderMessage&     m,
                            const orderbook::OrderBook& book,
                            Backtester&                 bt) = 0;
    virtual void on_fill(const PendingOrder& /*po*/) {}
    virtual void on_end(int64_t /*last_ts_ns*/) {}

    virtual const char* name() const = 0;
};

}
