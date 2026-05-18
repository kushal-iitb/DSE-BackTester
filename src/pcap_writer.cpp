#include "pcap_writer.hpp"
#include "pcap_format.hpp"

#include <arpa/inet.h>
#include <cstring>

namespace DSE::pcap {

static inline uint16_t ip_checksum(const void* data, size_t bytes) noexcept {
    const uint16_t* p = static_cast<const uint16_t*>(data);
    uint32_t sum = 0;
    while (bytes > 1) { sum += *p++; bytes -= 2; }
    if (bytes) sum += *reinterpret_cast<const uint8_t*>(p);
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return static_cast<uint16_t>(~sum);
}

bool PcapWriter::open(const char* path) {
    fp_ = std::fopen(path, "wb");
    if (!fp_) return false;

    GlobalHeader gh{};
    gh.magic_number  = PCAP_MAGIC_US;
    gh.version_major = 2;
    gh.version_minor = 4;
    gh.thiszone      = 0;
    gh.sigfigs       = 0;
    gh.snaplen       = SNAPLEN;
    gh.network       = LINKTYPE_ETHERNET;
    if (std::fwrite(&gh, sizeof(gh), 1, fp_) != 1) {
        std::fclose(fp_);
        fp_ = nullptr;
        return false;
    }
    std::setvbuf(fp_, nullptr, _IOFBF, 1 << 20);
    return true;
}

void PcapWriter::close() {
    if (fp_) { std::fclose(fp_); fp_ = nullptr; }
}

bool PcapWriter::write_udp(const void* payload,
                           uint16_t    payload_bytes,
                           uint32_t    src_ip,
                           uint16_t    src_port,
                           uint32_t    dst_ip,
                           uint16_t    dst_port,
                           uint64_t    ts_ns) noexcept {
    if (!fp_) [[unlikely]] return false;

    const uint32_t frame_len = static_cast<uint32_t>(FRAME_HEADERS) + payload_bytes;

    RecordHeader rh{};
    rh.ts_sec   = static_cast<uint32_t>(ts_ns / 1'000'000'000ULL);
    rh.ts_usec  = static_cast<uint32_t>((ts_ns % 1'000'000'000ULL) / 1000ULL);
    rh.incl_len = frame_len;
    rh.orig_len = frame_len;

    auto* eth = reinterpret_cast<EthHeader*>(frame_buf_);
    std::memset(eth->dst_mac, 0x01, 6);
    std::memset(eth->src_mac, 0x02, 6);
    eth->ethertype = htons(ETHERTYPE_IPV4);

    auto* ip = reinterpret_cast<Ipv4Header*>(frame_buf_ + sizeof(EthHeader));
    ip->ver_ihl        = 0x45;
    ip->tos            = 0;
    ip->total_length   = htons(static_cast<uint16_t>(sizeof(Ipv4Header) + sizeof(UdpHeader) + payload_bytes));
    ip->identification = htons(ip_id_++);
    ip->flags_fragment = 0;
    ip->ttl            = 4;
    ip->protocol       = IP_PROTO_UDP;
    ip->checksum       = 0;
    ip->src_addr       = src_ip;
    ip->dst_addr       = dst_ip;
    ip->checksum       = ip_checksum(ip, sizeof(Ipv4Header));

    auto* udp = reinterpret_cast<UdpHeader*>(frame_buf_ + sizeof(EthHeader) + sizeof(Ipv4Header));
    udp->src_port = htons(src_port);
    udp->dst_port = htons(dst_port);
    udp->length   = htons(static_cast<uint16_t>(sizeof(UdpHeader) + payload_bytes));
    udp->checksum = 0;

    std::memcpy(frame_buf_ + FRAME_HEADERS, payload, payload_bytes);

    if (std::fwrite(&rh, sizeof(rh), 1, fp_) != 1) return false;
    if (std::fwrite(frame_buf_, frame_len, 1, fp_) != 1) return false;
    return true;
}

}
