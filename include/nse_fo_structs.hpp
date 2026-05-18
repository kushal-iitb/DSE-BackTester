#pragma once

#include <cstdint>

namespace DSE::fo {

#pragma pack(push, 1)

struct TBT_Header {
    uint16_t msg_len;
    uint16_t stream_id;
    uint32_t seq_no;
};
static_assert(sizeof(TBT_Header) == 8);

struct OrderMessage {
    TBT_Header header;
    char        msg_type;
    int64_t     timestamp_ns;
    double      order_id;
    int32_t     token;
    char        order_type;
    int32_t     price;
    int32_t     quantity;
};
static_assert(sizeof(OrderMessage) == 38);

struct TradeMessage {
    TBT_Header header;
    char        msg_type;
    int64_t     timestamp_ns;
    double      buy_order_id;
    double      sell_order_id;
    int32_t     token;
    int32_t     trade_price;
    int32_t     trade_quantity;
};

#pragma pack(pop)

constexpr char MSG_NEW    = 'N';
constexpr char MSG_MODIFY = 'M';
constexpr char MSG_CANCEL = 'C';
constexpr char MSG_TRADE  = 'T';

constexpr char ORD_LIMIT  = 'L';
constexpr char ORD_MARKET = 'M';

}
