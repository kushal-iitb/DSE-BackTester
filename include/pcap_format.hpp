#pragma once

#include <cstdint>

namespace DSE::pcap {

#pragma pack(push, 1)

struct GlobalHeader {
    uint32_t magic_number;
    uint16_t version_major;
    uint16_t version_minor;
    int32_t  thiszone;
    uint32_t sigfigs;
    uint32_t snaplen;
    uint32_t network;
};
static_assert(sizeof(GlobalHeader) == 24);

struct RecordHeader {
    uint32_t ts_sec;
    uint32_t ts_usec;
    uint32_t incl_len;
    uint32_t orig_len;
};
static_assert(sizeof(RecordHeader) == 16);

struct EthHeader {
    uint8_t  dst_mac[6];
    uint8_t  src_mac[6];
    uint16_t ethertype;
};
static_assert(sizeof(EthHeader) == 14);

struct Ipv4Header {
    uint8_t  ver_ihl;
    uint8_t  tos;
    uint16_t total_length;
    uint16_t identification;
    uint16_t flags_fragment;
    uint8_t  ttl;
    uint8_t  protocol;
    uint16_t checksum;
    uint32_t src_addr;
    uint32_t dst_addr;
};
static_assert(sizeof(Ipv4Header) == 20);

struct UdpHeader {
    uint16_t src_port;
    uint16_t dst_port;
    uint16_t length;
    uint16_t checksum;
};
static_assert(sizeof(UdpHeader) == 8);

#pragma pack(pop)

constexpr uint32_t PCAP_MAGIC_US = 0xa1b2c3d4;
constexpr uint16_t ETHERTYPE_IPV4 = 0x0800;
constexpr uint8_t  IP_PROTO_UDP   = 17;
constexpr uint32_t LINKTYPE_ETHERNET = 1;
constexpr uint32_t SNAPLEN        = 65535;

constexpr size_t FRAME_HEADERS = sizeof(EthHeader) + sizeof(Ipv4Header) + sizeof(UdpHeader);

}
