#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "harness/unity.h"
#include "../src/lab.h"

// ANSI Color Formatting Escape Codes
#define RED     "\x1b[31m"
#define GREEN   "\x1b[32m"
#define YELLOW  "\x1b[33m"
#define BLUE    "\x1b[34m"
#define MAGENTA "\x1b[35m"
#define CYAN    "\x1b[36m"

//Bold Color Variants
#define BOLD_RED     "\033[1;31m"
#define BOLD_GREEN   "\033[1;32m"
#define BOLD_YELLOW  "\033[1;33m"
#define BOLD_BLUE    "\033[1;34m"
#define BOLD_MAGENTA "\033[1;35m"
#define BOLD_CYAN    "\033[1;36m"

//Reset Color and Text Attributes
#define RESET   "\x1b[0m"

/* =========================================================================
 * Test Helpers
 * ========================================================================= */

static void write_be16(uint8_t *dst, uint16_t val)
{
    dst[0] = (uint8_t)(val >> 8);
    dst[1] = (uint8_t)(val & 0xffu);
}

static void write_be32(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)(val >> 24);
    dst[1] = (uint8_t)((val >> 16) & 0xffu);
    dst[2] = (uint8_t)((val >> 8) & 0xffu);
    dst[3] = (uint8_t)(val & 0xffu);
}

static void write_le32(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)(val & 0xffu);
    dst[1] = (uint8_t)((val >> 8) & 0xffu);
    dst[2] = (uint8_t)((val >> 16) & 0xffu);
    dst[3] = (uint8_t)(val >> 24);
}

static void set_little_pcap_header(uint8_t *data)
{
    memset(data, 0, 24);
    data[0] = 0xd4;
    data[1] = 0xc3;
    data[2] = 0xb2;
    data[3] = 0xa1;
    data[4] = 2;
    data[6] = 4;
    write_le32(data + 16, 65535u);
    write_le32(data + 20, 1u);
}

static void set_big_pcap_header(uint8_t *data)
{
    memset(data, 0, 24);
    data[0] = 0xa1;
    data[1] = 0xb2;
    data[2] = 0xc3;
    data[3] = 0xd4;
    data[4] = 0;
    data[5] = 2;
    data[6] = 0;
    data[7] = 4;
    write_be32(data + 16, 65535u);
    write_be32(data + 20, 1u);
}

static uint16_t compute_transport_checksum(uint32_t src_ip, uint32_t dst_ip,
                                           uint8_t proto, uint16_t len,
                                           const uint8_t *segment, size_t seg_len)
{
    uint8_t *buf = (uint8_t *)malloc(12u + seg_len);
    TEST_ASSERT_NOT_NULL(buf);
    write_be32(buf, src_ip);
    write_be32(buf + 4, dst_ip);
    buf[8] = 0;
    buf[9] = proto;
    write_be16(buf + 10, len);
    memcpy(buf + 12, segment, seg_len);
    uint16_t cksum = internet_checksum(buf, 12u + seg_len);
    free(buf);
    return cksum;
}

static void init_ipv4_packet(uint8_t *ip, uint8_t ihl, uint16_t total_len,
                             uint8_t proto, uint32_t src, uint32_t dst)
{
    memset(ip, 0, (size_t)ihl * 4u);
    ip[0] = (uint8_t)(0x40u | (ihl & 0x0fu));
    write_be16(ip + 2, total_len);
    ip[8] = 64;
    ip[9] = proto;
    write_be32(ip + 12, src);
    write_be32(ip + 16, dst);
    uint16_t cksum = internet_checksum(ip, (size_t)ihl * 4u);
    write_be16(ip + 10, cksum);
}

static size_t build_eth_ipv4_tcp(uint8_t *frame, uint8_t ihl, uint16_t ip_total,
                                 uint32_t src_ip, uint16_t src_port,
                                 uint32_t dst_ip, uint16_t dst_port,
                                 uint8_t tcp_flags, bool valid_cksum)
{
    size_t ihl_bytes = (size_t)ihl * 4u;
    size_t frame_len = 14u + ip_total;
    memset(frame, 0, frame_len);
    write_be16(frame + 12, 0x0800u);
    uint8_t *ip = frame + 14;
    init_ipv4_packet(ip, ihl, ip_total, 6, src_ip, dst_ip);
    uint8_t *tcp = ip + ihl_bytes;
    write_be16(tcp, src_port);
    write_be16(tcp + 2, dst_port);
    write_be32(tcp + 4, 100u);
    write_be32(tcp + 8, 200u);
    tcp[12] = 0x50;
    tcp[13] = tcp_flags;
    write_be16(tcp + 14, 1024u);
    size_t seg_len = (size_t)ip_total - ihl_bytes;
    uint16_t cksum = compute_transport_checksum(src_ip, dst_ip, 6, (uint16_t)seg_len,
                                                tcp, seg_len);
    if (!valid_cksum) {
        cksum ^= 0x0001u;
    }
    write_be16(tcp + 16, cksum);
    return frame_len;
}

static size_t build_eth_ipv4_udp(uint8_t *frame, uint8_t ihl, uint16_t udp_len,
                                 uint32_t src_ip, uint16_t src_port,
                                 uint32_t dst_ip, uint16_t dst_port,
                                 bool zero_cksum, bool valid_cksum)
{
    size_t ihl_bytes = (size_t)ihl * 4u;
    uint16_t ip_total = (uint16_t)(ihl_bytes + udp_len);
    size_t frame_len = 14u + ip_total;
    memset(frame, 0, frame_len);
    write_be16(frame + 12, 0x0800u);
    uint8_t *ip = frame + 14;
    init_ipv4_packet(ip, ihl, ip_total, 17, src_ip, dst_ip);
    uint8_t *udp = ip + ihl_bytes;
    write_be16(udp, src_port);
    write_be16(udp + 2, dst_port);
    write_be16(udp + 4, udp_len);
    if (!zero_cksum) {
        uint16_t cksum = compute_transport_checksum(src_ip, dst_ip, 17, udp_len,
                                                    udp, udp_len);
        if (!valid_cksum) {
            cksum ^= 0x0001u;
        }
        write_be16(udp + 6, cksum);
    }
    return frame_len;
}

void setUp(void) {
    printf(BOLD_RED);
}

void tearDown(void) {}

/* =========================================================================
 * Layer 1 tests: pcap_reader_init and pcap_reader_next
 * ========================================================================= */

static void testPcapLittleAndBigEndianRecords(void)
{
    uint8_t le_buf[24 + 16 + 4];
    set_little_pcap_header(le_buf);
    write_le32(le_buf + 16, 96u);
    write_le32(le_buf + 24, 1000u);
    write_le32(le_buf + 28, 500u);
    write_le32(le_buf + 32, 4u);
    write_le32(le_buf + 36, 4u);
    le_buf[40] = 0xde;
    le_buf[41] = 0xad;
    le_buf[42] = 0xbe;
    le_buf[43] = 0xef;

    PcapReader reader;
    PcapRecord rec;
    char error[128];
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, le_buf, sizeof(le_buf), error, sizeof(error)));
    TEST_ASSERT_EQUAL_UINT32(96u, reader.snaplen);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_EQUAL_UINT32(1000u, rec.ts_sec);
    TEST_ASSERT_EQUAL_UINT32(500u, rec.ts_usec);
    TEST_ASSERT_EQUAL_UINT32(4u, rec.captured_length);
    TEST_ASSERT_EQUAL_UINT32(4u, rec.original_length);
    TEST_ASSERT_EQUAL_UINT8(0xde, rec.data[0]);
    TEST_ASSERT_EQUAL(PCAP_END, pcap_reader_next(&reader, &rec, error, sizeof(error)));

    uint8_t be_buf[24 + 16 + 4];
    set_big_pcap_header(be_buf);
    write_be32(be_buf + 24, 2000u);
    write_be32(be_buf + 28, 250u);
    write_be32(be_buf + 32, 4u);
    write_be32(be_buf + 36, 8u);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, be_buf, sizeof(be_buf), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_EQUAL_UINT32(2000u, rec.ts_sec);
    TEST_ASSERT_EQUAL_UINT32(4u, rec.captured_length);
    TEST_ASSERT_EQUAL_UINT32(8u, rec.original_length);
    TEST_ASSERT_EQUAL(PCAP_END, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    printf(BOLD_GREEN);
}

static void testPcapHeaderAndRecordErrors(void)
{
    PcapReader reader;
    PcapRecord rec;
    char error[128];
    uint8_t hdr[24];

    /* NULL reader, NULL data, NULL/zero error buffer */
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(NULL, hdr, sizeof(hdr), NULL, 0));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, NULL, sizeof(hdr), error, 0));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, NULL, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "data"));

    /* Cut off inside file header (7 bytes) */
    uint8_t short_header[7] = {0};
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, short_header, sizeof(short_header), error, sizeof(error)));

    /* pcapng detection */
    uint8_t pcapng[24] = {0x0a, 0x0d, 0x0d, 0x0a};
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, pcapng, sizeof(pcapng), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "pcapng"));

    /* Invalid magic number */
    memset(hdr, 0x55, sizeof(hdr));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, hdr, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "magic"));

    /* Unsupported major version */
    set_little_pcap_header(hdr);
    hdr[4] = 3;
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, hdr, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "version"));

    /* Unsupported link type */
    set_little_pcap_header(hdr);
    hdr[20] = 105;
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_init(&reader, hdr, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "link type"));

    /* Uninitialized / NULL reader / NULL record in pcap_reader_next */
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(NULL, &rec, error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    set_little_pcap_header(hdr);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, hdr, sizeof(hdr), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, NULL, error, sizeof(error)));

    /* Cut off inside record header */
    uint8_t cut_rec_hdr[24 + 10];
    set_little_pcap_header(cut_rec_hdr);
    memset(cut_rec_hdr + 24, 0, 10);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, cut_rec_hdr, sizeof(cut_rec_hdr), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "record header"));

    /* Captured length exceeds original length */
    uint8_t bad_cap[40];
    set_little_pcap_header(bad_cap);
    memset(bad_cap + 24, 0, 16);
    write_le32(bad_cap + 32, 20u);
    write_le32(bad_cap + 36, 10u);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, bad_cap, sizeof(bad_cap), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "exceeds"));

    /* Cut off inside record data */
    uint8_t cut_data[40];
    set_little_pcap_header(cut_data);
    memset(cut_data + 24, 0, 16);
    write_le32(cut_data + 32, 8u);
    write_le32(cut_data + 36, 8u);
    TEST_ASSERT_EQUAL(PCAP_OK, pcap_reader_init(&reader, cut_data, sizeof(cut_data), error, sizeof(error)));
    TEST_ASSERT_EQUAL(PCAP_ERROR, pcap_reader_next(&reader, &rec, error, sizeof(error)));
    TEST_ASSERT_NOT_NULL(strstr(error, "record data"));
    printf(BOLD_GREEN);
}

/* =========================================================================
 * Layer 2 tests: parsers, checksums, and formatters
 * ========================================================================= */

static void testEthernetAndArpParsers(void)
{
    uint8_t eth_buf[14] = {0};
    write_be16(eth_buf + 12, 0x0806u);
    EthernetHeader eth;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ethernet(NULL, 14, &eth));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ethernet(eth_buf, 13, &eth));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_ethernet(eth_buf, sizeof(eth_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_ethernet(eth_buf, sizeof(eth_buf), &eth));
    TEST_ASSERT_EQUAL_UINT16(0x0806u, eth.ether_type);

    uint8_t arp_buf[28] = {0};
    write_be16(arp_buf, 1u);
    write_be16(arp_buf + 2, 0x0800u);
    arp_buf[4] = 6;
    arp_buf[5] = 4;
    write_be16(arp_buf + 6, 1u);
    ArpHeader arp;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_arp(NULL, 28, &arp));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_arp(arp_buf, 27, &arp));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_arp(arp_buf, sizeof(arp_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_arp(arp_buf, sizeof(arp_buf), &arp));
    TEST_ASSERT_EQUAL_UINT16(1u, arp.operation);

    uint8_t bad_arp[28];
    memcpy(bad_arp, arp_buf, sizeof(bad_arp));
    bad_arp[1] = 2; /* hw type != 1 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_arp(bad_arp, sizeof(bad_arp), &arp));

    memcpy(bad_arp, arp_buf, sizeof(bad_arp));
    bad_arp[2] = 0x86; /* proto != 0x0800 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_arp(bad_arp, sizeof(bad_arp), &arp));

    memcpy(bad_arp, arp_buf, sizeof(bad_arp));
    bad_arp[4] = 4; /* hlen != 6 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_arp(bad_arp, sizeof(bad_arp), &arp));

    memcpy(bad_arp, arp_buf, sizeof(bad_arp));
    bad_arp[5] = 16; /* plen != 4 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_arp(bad_arp, sizeof(bad_arp), &arp));
    printf(BOLD_GREEN);
}

static void testIpv4TcpUdpParsers(void)
{
    uint8_t ip_buf[28];
    init_ipv4_packet(ip_buf, 6, 28, 6, 0x0a000001u, 0x0a000002u);
    IPv4Header ipv4;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ipv4(NULL, 20, &ipv4));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ipv4(ip_buf, 19, &ipv4));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_ipv4(ip_buf, 20, &ipv4)); /* IHL=6 > 20 bytes */
    TEST_ASSERT_EQUAL(PARSE_OK, parse_ipv4(ip_buf, sizeof(ip_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_ipv4(ip_buf, sizeof(ip_buf), &ipv4));
    TEST_ASSERT_EQUAL_UINT8(6u, ipv4.header_length);
    TEST_ASSERT_EQUAL_UINT8(6u, ipv4.protocol);

    uint8_t bad_ip[24];
    memcpy(bad_ip, ip_buf, sizeof(bad_ip));
    bad_ip[0] = 0x65; /* version 6 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_ipv4(bad_ip, sizeof(bad_ip), &ipv4));

    memcpy(bad_ip, ip_buf, sizeof(bad_ip));
    bad_ip[0] = 0x44; /* IHL < 5 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_ipv4(bad_ip, sizeof(bad_ip), &ipv4));

    init_ipv4_packet(bad_ip, 5, 19, 6, 0x0a000001u, 0x0a000002u); /* total < header */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_ipv4(bad_ip, sizeof(bad_ip), &ipv4));

    init_ipv4_packet(bad_ip, 5, 60, 6, 0x0a000001u, 0x0a000002u); /* total > length */
    TEST_ASSERT_EQUAL(PARSE_TRUNCATED, parse_ipv4(bad_ip, sizeof(bad_ip), &ipv4));
    TEST_ASSERT_EQUAL_UINT16(60u, ipv4.total_length);

    /* TCP parser */
    uint8_t tcp_buf[24] = {0};
    write_be16(tcp_buf, 5000u);
    write_be16(tcp_buf + 2, 80u);
    tcp_buf[12] = 0x60; /* data_offset = 6 (24 bytes) */
    tcp_buf[13] = 0x12;
    write_be16(tcp_buf + 14, 1024u);
    TCPHeader tcp;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_tcp(NULL, 20, &tcp));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_tcp(tcp_buf, 19, &tcp));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_tcp(tcp_buf, 20, &tcp)); /* 24 > 20 */
    TEST_ASSERT_EQUAL(PARSE_OK, parse_tcp(tcp_buf, sizeof(tcp_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_tcp(tcp_buf, sizeof(tcp_buf), &tcp));
    TEST_ASSERT_EQUAL_UINT16(5000u, tcp.source_port);
    TEST_ASSERT_EQUAL_UINT16(80u, tcp.destination_port);
    TEST_ASSERT_EQUAL_UINT8(6u, tcp.header_length);

    uint8_t bad_tcp[20] = {0};
    bad_tcp[12] = 0x40; /* data_offset < 5 */
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_tcp(bad_tcp, sizeof(bad_tcp), &tcp));

    /* UDP parser */
    uint8_t udp_buf[8] = {0x13, 0x88, 0, 80, 0, 8, 0, 0};
    UDPHeader udp;
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_udp(NULL, 8, &udp));
    TEST_ASSERT_EQUAL(PARSE_TOO_SHORT, parse_udp(udp_buf, 7, &udp));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_udp(udp_buf, sizeof(udp_buf), NULL));
    TEST_ASSERT_EQUAL(PARSE_OK, parse_udp(udp_buf, sizeof(udp_buf), &udp));
    TEST_ASSERT_EQUAL_UINT16(8u, udp.length);

    uint8_t bad_udp[8] = {0, 0, 0, 0, 0, 7, 0, 0};
    TEST_ASSERT_EQUAL(PARSE_ILLEGAL, parse_udp(bad_udp, sizeof(bad_udp), &udp));
    printf(BOLD_GREEN);
}

static void testChecksumsAndFormatters(void)
{
    /* Empty / NULL */
    TEST_ASSERT_EQUAL_UINT16(0xffffu, internet_checksum(NULL, 0));
    TEST_ASSERT_FALSE(internet_checksum_valid(NULL, 0));

    /* Odd length */
    const uint8_t odd[] = {0x00, 0x01, 0x00, 0x02, 0x05};
    TEST_ASSERT_EQUAL_UINT16(0xfafcu, internet_checksum(odd, sizeof(odd)));

    /* Multi-carry: 0xffff + 0xffff + 0x0001 = 0x1ffff -> 0x10000 -> 0x0001 */
    const uint8_t multi_carry[] = {0xff, 0xff, 0xff, 0xff, 0x00, 0x01};
    TEST_ASSERT_EQUAL_UINT16(0xfffeu, internet_checksum(multi_carry, sizeof(multi_carry)));

    /* Valid and invalid checksum verification */
    uint8_t valid_odd[5] = {0x12, 0x34, 0x00, 0x00, 0x56};
    uint16_t cksum = internet_checksum(valid_odd, sizeof(valid_odd));
    write_be16(valid_odd + 2, cksum);
    TEST_ASSERT_TRUE(internet_checksum_valid(valid_odd, sizeof(valid_odd)));
    valid_odd[4] ^= 0x01u;
    TEST_ASSERT_FALSE(internet_checksum_valid(valid_odd, sizeof(valid_odd)));

    /* format_ipv4 */
    char ip[16];
    format_ipv4(0x08080808u, NULL, sizeof(ip));
    format_ipv4(0x08080808u, ip, 0);
    format_ipv4(0x08080808u, ip, sizeof(ip));
    TEST_ASSERT_EQUAL_STRING("8.8.8.8", ip);

    /* format_mac */
    const uint8_t mac[6] = {0x00, 0x22, 0x5f, 0x4d, 0x5e, 0x6f};
    char mac_str[18];
    format_mac(NULL, mac_str, sizeof(mac_str));
    format_mac(mac, NULL, sizeof(mac_str));
    format_mac(mac, mac_str, 0);
    format_mac(mac, mac_str, sizeof(mac_str));
    TEST_ASSERT_EQUAL_STRING("00:22:5f:4d:5e:6f", mac_str);

    /* format_tcp_flags */
    char flags[16];
    format_tcp_flags(0x12u, NULL, sizeof(flags));
    format_tcp_flags(0x12u, flags, 0);
    format_tcp_flags(0u, flags, sizeof(flags));
    TEST_ASSERT_EQUAL_STRING("none", flags);
    format_tcp_flags(0x12u, flags, sizeof(flags));
    TEST_ASSERT_EQUAL_STRING("S.", flags);
    format_tcp_flags(0xffu, flags, sizeof(flags));
    TEST_ASSERT_EQUAL_STRING("FSRPUEW.", flags);
    printf(BOLD_GREEN);
}

/* =========================================================================
 * Layer 3 tests: flow_table_*, decode_frame, and report_capture
 * ========================================================================= */

static void testFlowTableOperations(void)
{
    flow_table_init(NULL);
    flow_table_free(NULL);
    TEST_ASSERT_NULL(flow_table_record(NULL, 6, 1, 10, 2, 20, 50));

    FlowTable table;
    flow_table_init(&table);

    /* Bidirectional merge keeps side A as first packet's source */
    Flow *f1 = flow_table_record(&table, 6, 0x0a000001u, 5000, 0x0a000002u, 80, 60);
    TEST_ASSERT_NOT_NULL(f1);
    Flow *f2 = flow_table_record(&table, 6, 0x0a000002u, 80, 0x0a000001u, 5000, 74);
    TEST_ASSERT_EQUAL_PTR(f1, f2);
    TEST_ASSERT_EQUAL_UINT32(2u, f1->packets);
    TEST_ASSERT_EQUAL_UINT64(134u, f1->bytes);
    TEST_ASSERT_EQUAL_UINT32(0x0a000001u, f1->ip_a);

    /* Same endpoints over UDP creates a distinct flow */
    Flow *u1 = flow_table_record(&table, 17, 0x0a000001u, 5000, 0x0a000002u, 80, 50);
    TEST_ASSERT_NOT_EQUAL(f1, u1);

    /* Endpoint mismatches on forward and reverse directions create distinct flows */
    Flow *f3 = flow_table_record(&table, 6, 0x0a000002u, 81, 0x0a000001u, 5000, 54);
    TEST_ASSERT_NOT_EQUAL(f1, f3);
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000001u, 5001, 0x0a000002u, 80, 54));
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000001u, 5000, 0x0a000003u, 80, 54));
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000001u, 5000, 0x0a000002u, 81, 54));
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000002u, 80, 0x0a000003u, 5000, 54));
    TEST_ASSERT_NOT_EQUAL(f1, flow_table_record(&table, 6, 0x0a000002u, 80, 0x0a000001u, 5001, 54));

    /* Grow past initial capacity of 8 */
    for (uint16_t p = 1000; p < 1010; ++p) {
        TEST_ASSERT_NOT_NULL(flow_table_record(&table, 6, 0x0a000001u, p, 0x0a000002u, 443, 60));
    }
    TEST_ASSERT_TRUE(table.count > 8u);

    flow_table_free(&table);
    TEST_ASSERT_NULL(table.items);
    TEST_ASSERT_EQUAL_UINT(0u, table.count);
    printf(BOLD_GREEN);
}

static void testDecodeFrameAllMalformedAndProtocols(void)
{
    char line[256];
    uint8_t buf[128];
    PcapRecord rec = {0};

    /* Defensive guards */
    decode_frame(&rec, NULL, NULL, sizeof(line));
    decode_frame(&rec, NULL, line, 0);
    decode_frame(NULL, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed Ethernet", line);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed Ethernet", line);

    /* Short Ethernet */
    memset(buf, 0, sizeof(buf));
    rec.data = buf;
    rec.captured_length = 13;
    rec.original_length = 13;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed Ethernet", line);

    /* Unknown EtherType */
    write_be16(buf + 12, 0x86ddu);
    rec.captured_length = 14;
    rec.original_length = 14;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("Ethernet type=0x86dd", line);

    /* Malformed ARP (< 28 bytes) */
    write_be16(buf + 12, 0x0806u);
    rec.captured_length = 41;
    rec.original_length = 41;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed ARP", line);

    /* ARP request (op=1), reply (op=2), and other op (op=3) */
    uint8_t *arp = buf + 14;
    memset(arp, 0, 28);
    write_be16(arp, 1u);
    write_be16(arp + 2, 0x0800u);
    arp[4] = 6;
    arp[5] = 4;
    write_be16(arp + 6, 1u);
    arp[8] = 0xaa; arp[9] = 0xbb; arp[10] = 0xcc; arp[11] = 0xdd; arp[12] = 0xee; arp[13] = 0xff;
    write_be32(arp + 14, 0x0a000001u);
    write_be32(arp + 24, 0x0a000002u);
    rec.captured_length = 42;
    rec.original_length = 42;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("ARP request who-has 10.0.0.2 tell 10.0.0.1", line);

    write_be16(arp + 6, 2u);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("ARP reply 10.0.0.1 is-at aa:bb:cc:dd:ee:ff", line);

    write_be16(arp + 6, 3u);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("ARP op=3", line);

    /* Malformed IPv4 (< 20 bytes and total_length > captured without snaplen) */
    write_be16(buf + 12, 0x0800u);
    rec.captured_length = 33;
    rec.original_length = 33;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed IPv4", line);

    init_ipv4_packet(buf + 14, 5, 60, 17, 0x0a000001u, 0x0a000002u);
    rec.captured_length = 42;
    rec.original_length = 42;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed IPv4", line);

    /* IPv4 bad-header-cksum */
    init_ipv4_packet(buf + 14, 5, 28, 17, 0x0a000001u, 0x0a000002u);
    buf[14 + 10] ^= 0x01u;
    rec.captured_length = 42;
    rec.original_length = 42;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("IPv4 10.0.0.1 > 10.0.0.2 proto=17 bad-header-cksum", line);

    /* IPv4 fragment (MF and offset) */
    init_ipv4_packet(buf + 14, 5, 28, 17, 0x0a000001u, 0x0a000002u);
    write_be16(buf + 14 + 6, 0x2000u);
    write_be16(buf + 14 + 10, 0u);
    write_be16(buf + 14 + 10, internet_checksum(buf + 14, 20));
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("IPv4 10.0.0.1 > 10.0.0.2 proto=17 fragment", line);

    /* IPv4 unknown protocol */
    init_ipv4_packet(buf + 14, 5, 28, 47, 0x0a000001u, 0x0a000002u);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("IPv4 10.0.0.1 > 10.0.0.2 proto=47", line);

    /* Malformed TCP (< 20 bytes) */
    init_ipv4_packet(buf + 14, 5, 28, 6, 0x0a000001u, 0x0a000002u);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed TCP", line);

    /* TCP with IPv4 options (IHL=6), Ethernet padding (60B wire), cksum=ok */
    size_t tcp_len = build_eth_ipv4_tcp(buf, 6, 44, 0x0a000001u, 5000, 0x0a000002u, 80, 0x02, true);
    memset(buf + tcp_len, 0xaa, 60u - tcp_len);
    rec.captured_length = 60u;
    rec.original_length = 60u;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("TCP 10.0.0.1:5000 > 10.0.0.2:80 [S] seq=100 ack=200 win=1024 len=0 cksum=ok", line);

    /* TCP snaplen-truncated (partial) */
    tcp_len = build_eth_ipv4_tcp(buf, 5, 60, 0x0a000001u, 5000, 0x0a000002u, 80, 0x18, true);
    rec.captured_length = (uint32_t)(tcp_len - 5u);
    rec.original_length = (uint32_t)tcp_len;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("TCP 10.0.0.1:5000 > 10.0.0.2:80 [P.] seq=100 ack=200 win=1024 len=20 cksum=partial", line);

    /* Malformed UDP: length > ipv4 payload, length > captured without snaplen */
    size_t udp_len = build_eth_ipv4_udp(buf, 5, 13, 0x0a000001u, 5000, 0x0a000002u, 6000, true, true);
    write_be16(buf + 14 + 20 + 4, 20u); /* udp length 20 > ipv4 payload 13 */
    rec.captured_length = (uint32_t)udp_len;
    rec.original_length = (uint32_t)udp_len;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed UDP", line);

    /* UDP length > available without snaplen (truncated by IP total_length vs captured? e.g. parse_udp < 8) */
    init_ipv4_packet(buf + 14, 5, 24, 17, 0x0a000001u, 0x0a000002u);
    rec.captured_length = 38;
    rec.original_length = 38;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("malformed UDP", line);

    /* UDP length > udp_available when !snap_truncated via IPv4 header + shorter capture impossible unless parse_udp ok;
       test udp_length <= l4_ip_length with snap_truncated=false covered, now test snap_truncated UDP partial + bad + ok + none */
    udp_len = build_eth_ipv4_udp(buf, 5, 13, 0x0a000001u, 5000, 0x0a000002u, 6000, true, true);
    rec.captured_length = (uint32_t)udp_len;
    rec.original_length = (uint32_t)udp_len;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("UDP 10.0.0.1:5000 > 10.0.0.2:6000 len=5 cksum=none", line);

    udp_len = build_eth_ipv4_udp(buf, 5, 13, 0x0a000001u, 5000, 0x0a000002u, 6000, false, true);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("UDP 10.0.0.1:5000 > 10.0.0.2:6000 len=5 cksum=ok", line);

    udp_len = build_eth_ipv4_udp(buf, 5, 13, 0x0a000001u, 5000, 0x0a000002u, 6000, false, false);
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("UDP 10.0.0.1:5000 > 10.0.0.2:6000 len=5 cksum=bad", line);

    rec.captured_length = (uint32_t)(udp_len - 2u);
    rec.original_length = (uint32_t)udp_len;
    decode_frame(&rec, NULL, line, sizeof(line));
    TEST_ASSERT_EQUAL_STRING("UDP 10.0.0.1:5000 > 10.0.0.2:6000 len=5 cksum=partial", line);
    printf(BOLD_GREEN);
}

static void testReportCaptureModesAndErrors(void)
{
    FILE *out = tmpfile();
    FILE *err = tmpfile();
    TEST_ASSERT_NOT_NULL(out);
    TEST_ASSERT_NOT_NULL(err);

    /* NULL streams */
    uint8_t hdr[24];
    set_little_pcap_header(hdr);
    TEST_ASSERT_EQUAL(REPORT_PCAP_ERROR, report_capture(hdr, sizeof(hdr), NULL, err, false));
    TEST_ASSERT_EQUAL(REPORT_PCAP_ERROR, report_capture(hdr, sizeof(hdr), out, NULL, false));

    /* Frame 0 pcap error */
    uint8_t bad_hdr[7] = {0};
    TEST_ASSERT_EQUAL(REPORT_PCAP_ERROR, report_capture(bad_hdr, sizeof(bad_hdr), out, err, false));

    /* Empty capture (0 frames) */
    TEST_ASSERT_EQUAL(REPORT_OK, report_capture(hdr, sizeof(hdr), out, err, false));

    /* Capture with 0 flows (ARP only) */
    uint8_t arp_cap[24 + 16 + 42];
    memset(arp_cap, 0, sizeof(arp_cap));
    set_little_pcap_header(arp_cap);
    write_le32(arp_cap + 32, 42u);
    write_le32(arp_cap + 36, 42u);
    write_be16(arp_cap + 40 + 12, 0x0806u);
    TEST_ASSERT_EQUAL(REPORT_OK, report_capture(arp_cap, sizeof(arp_cap), out, err, false));

    /* Capture with TCP + UDP bidirectional flows and backward timestamp clamping */
    uint8_t tcp1[54], tcp2[54], udp1[42];
    size_t l_tcp1 = build_eth_ipv4_tcp(tcp1, 5, 40, 0x0a000001u, 5000, 0x0a000002u, 80, 0x02, true);
    size_t l_tcp2 = build_eth_ipv4_tcp(tcp2, 5, 40, 0x0a000002u, 80, 0x0a000001u, 5000, 0x12, false);
    size_t l_udp1 = build_eth_ipv4_udp(udp1, 5, 8, 0x0a000001u, 5353, 0x0a000002u, 53, false, true);

    uint8_t cap[24 + 16 + 54 + 16 + 54 + 16 + 42];
    set_little_pcap_header(cap);
    size_t off = 24;
    const uint8_t *frames[3] = {tcp1, tcp2, udp1};
    size_t lens[3] = {l_tcp1, l_tcp2, l_udp1};
    uint32_t secs[3] = {100u, 99u, 101u};
    for (size_t i = 0; i < 3; ++i) {
        write_le32(cap + off, secs[i]);
        write_le32(cap + off + 4, 0u);
        write_le32(cap + off + 8, (uint32_t)lens[i]);
        write_le32(cap + off + 12, (uint32_t)lens[i]);
        memcpy(cap + off + 16, frames[i], lens[i]);
        off += 16 + lens[i];
    }

    FILE *full_out = tmpfile();
    TEST_ASSERT_NOT_NULL(full_out);
    TEST_ASSERT_EQUAL(REPORT_OK, report_capture(cap, sizeof(cap), full_out, err, false));
    rewind(full_out);
    char text[1024];
    size_t n = fread(text, 1, sizeof(text) - 1, full_out);
    text[n] = '\0';
    fclose(full_out);
    TEST_ASSERT_NOT_NULL(strstr(text, "1 0.000000 TCP 10.0.0.1:5000 > 10.0.0.2:80 [S]"));
    TEST_ASSERT_NOT_NULL(strstr(text, "2 0.000000 TCP 10.0.0.2:80 > 10.0.0.1:5000 [S.]"));
    TEST_ASSERT_NOT_NULL(strstr(text, "cksum=bad"));
    TEST_ASSERT_NOT_NULL(strstr(text, "\n\nTCP 10.0.0.1:5000 <> 10.0.0.2:80 packets=2 bytes=108\n"));
    TEST_ASSERT_NOT_NULL(strstr(text, "UDP 10.0.0.1:5353 <> 10.0.0.2:53 packets=1 bytes=42\n"));

    /* Summary-only mode (-s): no frame lines and no blank line */
    FILE *sum_out = tmpfile();
    TEST_ASSERT_NOT_NULL(sum_out);
    TEST_ASSERT_EQUAL(REPORT_OK, report_capture(cap, sizeof(cap), sum_out, err, true));
    rewind(sum_out);
    n = fread(text, 1, sizeof(text) - 1, sum_out);
    text[n] = '\0';
    fclose(sum_out);
    TEST_ASSERT_EQUAL_STRING("TCP 10.0.0.1:5000 <> 10.0.0.2:80 packets=2 bytes=108\n"
                             "UDP 10.0.0.1:5353 <> 10.0.0.2:53 packets=1 bytes=42\n",
                             text);

    /* Truncated mid-capture after frame 1 -> error at frame 2, summary skipped */
    FILE *trunc_out = tmpfile();
    FILE *trunc_err = tmpfile();
    TEST_ASSERT_NOT_NULL(trunc_out);
    TEST_ASSERT_NOT_NULL(trunc_err);
    TEST_ASSERT_EQUAL(REPORT_PCAP_ERROR,
                      report_capture(cap, 24u + 16u + l_tcp1 + 8u, trunc_out, trunc_err, false));
    rewind(trunc_err);
    n = fread(text, 1, sizeof(text) - 1, trunc_err);
    text[n] = '\0';
    TEST_ASSERT_NOT_NULL(strstr(text, "at frame 2"));
    fclose(trunc_out);
    fclose(trunc_err);

    fclose(out);
    fclose(err);
    printf(BOLD_GREEN);
}

int main(void)
{
    UNITY_BEGIN();
    printf(BOLD_BLUE "------------------------------------------\n" RESET);
    printf(BOLD_BLUE "P4 Wireshark Pcap Packet Processing Tests:\n" RESET);
    printf(BOLD_BLUE "------------------------------------------\n" RESET);
    RUN_TEST(testPcapLittleAndBigEndianRecords);
    printf(RESET);
    RUN_TEST(testPcapHeaderAndRecordErrors);
    printf(RESET);
    RUN_TEST(testEthernetAndArpParsers);
    printf(RESET);
    RUN_TEST(testIpv4TcpUdpParsers);
    printf(RESET);
    RUN_TEST(testChecksumsAndFormatters);
    printf(RESET);
    RUN_TEST(testFlowTableOperations);
    printf(RESET);
    RUN_TEST(testDecodeFrameAllMalformedAndProtocols);
    printf(RESET);
    RUN_TEST(testReportCaptureModesAndErrors);
    printf(RESET);
    return UNITY_END();
}
