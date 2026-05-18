#pragma once

#include <cstdint>
#include <string>

namespace DSE::pcap {

struct Packet {
    uint64_t    ts_ns;
    uint16_t    udp_src_port;
    uint16_t    udp_dst_port;
    uint32_t    src_addr;
    uint32_t    dst_addr;
    const uint8_t* payload;
    uint16_t    payload_len;
};

class PcapReader {
public:
    PcapReader() = default;
    ~PcapReader() { close(); }

    PcapReader(const PcapReader&)            = delete;
    PcapReader& operator=(const PcapReader&) = delete;

    bool open(const char* path);
    void close();

    bool next_udp(Packet& out) noexcept;

    const std::string& last_error() const { return error_; }

private:
    int           fd_       = -1;
    const uint8_t* base_    = nullptr;
    size_t        size_     = 0;
    size_t        cursor_   = 0;
    std::string   error_;
};

}
