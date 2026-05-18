#pragma once

#include "strategy.hpp"
#include "backtester.hpp"
#include "logging_object.hpp"

namespace DSE::backtest {

class SimpleStrategy final : public Strategy {
public:
    SimpleStrategy(int32_t target_token, int32_t take_paise, int32_t stop_paise)
        : token_(target_token), take_(take_paise), stop_(stop_paise) {}

    const char* name() const override { return "simple_mean_revert"; }

    void on_start(int64_t ts) override {
        DSE_LOG_INFO("[{}] start ts={} token={} take={} stop={}",
                     name(), ts, token_, take_, stop_);
    }

    void on_message(const fo::OrderMessage&     m,
                    const orderbook::OrderBook& /*book*/,
                    Backtester&                 bt) override {
        if (m.token != token_) return;
        if (m.msg_type != fo::MSG_TRADE) return;

        if (!ema_initialized_) { ema_ = m.price; ema_initialized_ = true; }
        else                   { ema_ = ema_ * (1.0 - alpha_) + alpha_ * m.price; }

        if (inventory_ == 0 && trades_seen_ > warmup_) {
            const double delta = m.price - ema_;
            if (delta >  threshold_) {
                bt.submit(token_, StratSide::Sell, m.price, 1, m.timestamp_ns);
                inventory_ = -1; entry_px_ = m.price;
            } else if (delta < -threshold_) {
                bt.submit(token_, StratSide::Buy,  m.price, 1, m.timestamp_ns);
                inventory_ = 1;  entry_px_ = m.price;
            }
        } else if (inventory_ != 0) {
            const int32_t move = m.price - entry_px_;
            const bool tp_long  = (inventory_ > 0 && move >=  take_);
            const bool sl_long  = (inventory_ > 0 && move <= -stop_);
            const bool tp_short = (inventory_ < 0 && move <= -take_);
            const bool sl_short = (inventory_ < 0 && move >=  stop_);
            if (tp_long || sl_long) {
                bt.submit(token_, StratSide::Sell, m.price, 1, m.timestamp_ns);
                inventory_ = 0;
            } else if (tp_short || sl_short) {
                bt.submit(token_, StratSide::Buy,  m.price, 1, m.timestamp_ns);
                inventory_ = 0;
            }
        }
        ++trades_seen_;
    }

    void on_fill(const PendingOrder& po) override {
        DSE_LOG_INFO("[{}] FILL id={} side={} px={} qty={}",
                     name(), po.id,
                     (po.side == StratSide::Buy) ? 'B' : 'S',
                     po.fill_price, po.qty);
    }

private:
    int32_t  token_;
    int32_t  take_;
    int32_t  stop_;
    int32_t  inventory_ = 0;
    int32_t  entry_px_  = 0;
    double   ema_       = 0.0;
    bool     ema_initialized_ = false;
    double   alpha_     = 0.05;
    int32_t  threshold_ = 25;
    uint64_t trades_seen_ = 0;
    uint64_t warmup_ = 50;
};

}
