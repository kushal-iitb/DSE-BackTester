#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace DSE::pcap {

class PcapWriter {
public:
    PcapWriter() = default;
    ~PcapWriter() { close(); }

    PcapWriter(const PcapWriter&)            = delete;
    PcapWriter& operator=(const PcapWriter&) = delete;

    bool open(const char* path);
    void close();

    bool write_udp(const void*   payload,
                   uint16_t      payload_bytes,
                   uint32_t      src_ip,
                   uint16_t      src_port,
                   uint32_t      dst_ip,
                   uint16_t      dst_port,
                   uint64_t      ts_ns) noexcept;

private:
    FILE*    fp_ = nullptr;
    uint16_t ip_id_ = 0;
    alignas(64) uint8_t frame_buf_[2048];
};

}
