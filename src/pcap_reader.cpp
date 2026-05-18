#include "pcap_reader.hpp"
#include "pcap_format.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace DSE::pcap {

bool PcapReader::open(const char* path) {
    fd_ = ::open(path, O_RDONLY);
    if (fd_ < 0) { error_ = "open failed"; return false; }

    struct stat st{};
    if (::fstat(fd_, &st) != 0) { error_ = "fstat failed"; close(); return false; }
    size_ = static_cast<size_t>(st.st_size);
    if (size_ < sizeof(GlobalHeader)) { error_ = "file too small"; close(); return false; }

    void* p = ::mmap(nullptr, size_, PROT_READ, MAP_PRIVATE, fd_, 0);
    if (p == MAP_FAILED) { error_ = "mmap failed"; close(); return false; }
    base_ = static_cast<const uint8_t*>(p);
    ::madvise(p, size_, MADV_SEQUENTIAL);

    const auto* gh = reinterpret_cast<const GlobalHeader*>(base_);
    if (gh->magic_number != PCAP_MAGIC_US) {
        error_ = "unsupported pcap magic (expected microsecond little-endian)";
        close();
        return false;
    }
    if (gh->network != LINKTYPE_ETHERNET) {
        error_ = "unsupported linktype (expected Ethernet)";
        close();
        return false;
    }

    cursor_ = sizeof(GlobalHeader);
    return true;
}

void PcapReader::close() {
    if (base_) { ::munmap(const_cast<uint8_t*>(base_), size_); base_ = nullptr; }
    if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
    size_   = 0;
    cursor_ = 0;
}

bool PcapReader::next_udp(Packet& out) noexcept {
    while (cursor_ + sizeof(RecordHeader) <= size_) {
        const auto* rh = reinterpret_cast<const RecordHeader*>(base_ + cursor_);
        const size_t next = cursor_ + sizeof(RecordHeader) + rh->incl_len;
        if (next > size_) [[unlikely]] return false;

        const uint8_t* frame = base_ + cursor_ + sizeof(RecordHeader);
        cursor_ = next;

        if (rh->incl_len < FRAME_HEADERS) continue;

        const auto* eth = reinterpret_cast<const EthHeader*>(frame);
        if (ntohs(eth->ethertype) != ETHERTYPE_IPV4) continue;

        const auto* ip = reinterpret_cast<const Ipv4Header*>(frame + sizeof(EthHeader));
        const uint8_t  ihl_bytes = (ip->ver_ihl & 0x0F) * 4;
        if (ihl_bytes < sizeof(Ipv4Header)) continue;
        if (ip->protocol != IP_PROTO_UDP)   continue;

        const size_t udp_off = sizeof(EthHeader) + ihl_bytes;
        if (udp_off + sizeof(UdpHeader) > rh->incl_len) continue;

        const auto* udp = reinterpret_cast<const UdpHeader*>(frame + udp_off);
        const uint16_t udp_len = ntohs(udp->length);
        if (udp_len < sizeof(UdpHeader)) continue;
        const uint16_t payload_len = udp_len - sizeof(UdpHeader);
        const size_t payload_off = udp_off + sizeof(UdpHeader);
        if (payload_off + payload_len > rh->incl_len) continue;

        out.ts_ns        = static_cast<uint64_t>(rh->ts_sec) * 1'000'000'000ULL
                         + static_cast<uint64_t>(rh->ts_usec) * 1000ULL;
        out.udp_src_port = ntohs(udp->src_port);
        out.udp_dst_port = ntohs(udp->dst_port);
        out.src_addr     = ip->src_addr;
        out.dst_addr     = ip->dst_addr;
        out.payload      = frame + payload_off;
        out.payload_len  = payload_len;
        return true;
    }
    return false;
}

}
