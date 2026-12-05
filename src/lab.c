#include "lab.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @author Zachary Johnston
 * @date 12-4-2026
 * @brief 
 *  This file contains all of the file parsing and processing relating to the wireshark mimicing functionality.
 * 
 * @details 
 *  The functions are organized by the layer as mentioned in task 2.
 *  The pcap reader saves the the headers into a struct after it finds them using shifts (it is done using the functions directly below)
 *  The header parsers fills in the a struct for each Ethernet, ARP, IPv4, TCP and UDP that takes a pointer and a length. It grabs
 *      the format specific data like "ack" for TCP or the "MAC" for ARP that is saved for later printout. 
 *  The decoding and reporting uses a flow struct which is a particular element on the table like a TCP packet which is filled through file parsing that 
 *      is organized through the flow table struct that is also built during the file parsing process after they are decoded.
 * 
 * Why the individul functions don't have comment: 
 *  one there are descriptors in lab.h, and I went through some of the control flow above. The comments I didn't do
 *  would've gone through the functions utility and what the params are. In most cases that I see it is pretty clear
 *  based on the naming and reading the code. Plus there are a lot of functions
 */

static uint16_t read_be16(const uint8_t *data)
{
    return (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
}

static uint32_t read_be32(const uint8_t *data)
{
    return ((uint32_t)data[0] << 24) | ((uint32_t)data[1] << 16) |
           ((uint32_t)data[2] << 8) | data[3];
}

static uint32_t read_le32(const uint8_t *data)
{
    return (uint32_t)data[0] | ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) | ((uint32_t)data[3] << 24);
}

static uint16_t read_order16(const uint8_t *data, int little_endian)
{
    if (little_endian) {
        return (uint16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));
    }
    return read_be16(data);
}

static uint32_t read_order32(const uint8_t *data, int little_endian)
{
    if (little_endian) {
        return read_le32(data);
    }
    return read_be32(data);
}

static void set_error(char *error, size_t error_size, const char *format, ...)
{
    va_list args;
    if (error == NULL || error_size == 0) {
        return;
    }
    va_start(args, format);
    (void)vsnprintf(error, error_size, format, args);
    va_end(args);
}

/* =========================================================================
 * Layer 1: In-memory pcap reader
 * ========================================================================= */

PcapStatus pcap_reader_init(PcapReader *reader, const uint8_t *data, size_t length,
                            char *error, size_t error_size)
{
    if (reader == NULL) {
        set_error(error, error_size, "invalid pcap reader");
        return PCAP_ERROR;
    }
    reader->initialized = false;
    reader->data = data;
    reader->length = length;
    reader->offset = 24;
    reader->snaplen = 0;
    reader->little_endian = 0;

    if (data == NULL) {
        set_error(error, error_size, "invalid pcap data buffer");
        return PCAP_ERROR;
    }
    if (length < 24) {
        set_error(error, error_size, "file is shorter than the 24 byte pcap header");
        return PCAP_ERROR;
    }
    if (data[0] == 0x0a && data[1] == 0x0d && data[2] == 0x0d && data[3] == 0x0a) {
        set_error(error, error_size, "file is pcapng, not pcap");
        return PCAP_ERROR;
    }

    if (data[0] == 0xd4 && data[1] == 0xc3 && data[2] == 0xb2 && data[3] == 0xa1) {
        reader->little_endian = 1;
    } else if (data[0] == 0xa1 && data[1] == 0xb2 && data[2] == 0xc3 && data[3] == 0xd4) {
        reader->little_endian = 0;
    } else {
        set_error(error, error_size, "invalid pcap magic number");
        return PCAP_ERROR;
    }

    uint16_t major = read_order16(data + 4, reader->little_endian);
    uint16_t minor = read_order16(data + 6, reader->little_endian);
    (void)minor;
    reader->snaplen = read_order32(data + 16, reader->little_endian);
    uint32_t link_type = read_order32(data + 20, reader->little_endian);

    if (major != 2) {
        set_error(error, error_size, "unsupported pcap major version %u", (unsigned)major);
        return PCAP_ERROR;
    }
    if (link_type != 1) {
        set_error(error, error_size, "pcap link type is %u, not Ethernet (1)", (unsigned)link_type);
        return PCAP_ERROR;
    }

    reader->initialized = true;
    return PCAP_OK;
}

PcapStatus pcap_reader_next(PcapReader *reader, PcapRecord *record,
                            char *error, size_t error_size)
{
    if (reader == NULL || !reader->initialized || record == NULL) {
        set_error(error, error_size, "pcap reader is not initialized");
        return PCAP_ERROR;
    }
    if (reader->offset == reader->length) {
        return PCAP_END;
    }
    if (reader->length - reader->offset < 16) {
        set_error(error, error_size, "record header runs past end of file");
        return PCAP_ERROR;
    }

    const uint8_t *header = reader->data + reader->offset;
    record->ts_sec = read_order32(header, reader->little_endian);
    record->ts_usec = read_order32(header + 4, reader->little_endian);
    record->captured_length = read_order32(header + 8, reader->little_endian);
    record->original_length = read_order32(header + 12, reader->little_endian);

    if (record->captured_length > record->original_length) {
        set_error(error, error_size, "captured length exceeds original length");
        return PCAP_ERROR;
    }
    if ((size_t)record->captured_length > reader->length - reader->offset - 16) {
        set_error(error, error_size, "record data runs past end of file");
        return PCAP_ERROR;
    }

    record->data = header + 16;
    reader->offset += 16 + record->captured_length;
    return PCAP_OK;
}

/* =========================================================================
 * Layer 2: Bounded header parsers, checksums, and formatters
 * ========================================================================= */

ParseStatus parse_ethernet(const uint8_t *data, size_t length, EthernetHeader *header)
{
    if (data == NULL || length < 14) {
        return PARSE_TOO_SHORT;
    }
    if (header != NULL) {
        header->ether_type = read_be16(data + 12);
    }
    return PARSE_OK;
}

ParseStatus parse_arp(const uint8_t *data, size_t length, ArpHeader *header)
{
    if (data == NULL || length < 28) {
        return PARSE_TOO_SHORT;
    }
    uint16_t hardware_type = read_be16(data);
    uint16_t protocol_type = read_be16(data + 2);
    uint8_t hardware_length = data[4];
    uint8_t protocol_length = data[5];
    if (hardware_type != 1 || protocol_type != 0x0800 ||
        hardware_length != 6 || protocol_length != 4) {
        return PARSE_ILLEGAL;
    }
    if (header != NULL) {
        header->hardware_type = hardware_type;
        header->protocol_type = protocol_type;
        header->hardware_length = hardware_length;
        header->protocol_length = protocol_length;
        header->operation = read_be16(data + 6);
        memcpy(header->sender_mac, data + 8, 6);
        header->sender_ip = read_be32(data + 14);
        memcpy(header->target_mac, data + 20, 6);
        header->target_ip = read_be32(data + 24);
    }
    return PARSE_OK;
}

ParseStatus parse_ipv4(const uint8_t *data, size_t length, IPv4Header *header)
{
    if (data == NULL || length < 20) {
        return PARSE_TOO_SHORT;
    }
    uint8_t version = data[0] >> 4;
    uint8_t ihl = data[0] & 0x0fu;
    if (version != 4 || ihl < 5) {
        return PARSE_ILLEGAL;
    }
    size_t header_bytes = (size_t)ihl * 4u;
    if (header_bytes > length) {
        return PARSE_TOO_SHORT;
    }
    uint16_t total_length = read_be16(data + 2);
    if (total_length < header_bytes) {
        return PARSE_ILLEGAL;
    }
    if (header != NULL) {
        header->header_length = ihl;
        header->protocol = data[9];
        header->total_length = total_length;
        header->identification = read_be16(data + 4);
        header->fragment_field = read_be16(data + 6);
        header->source_ip = read_be32(data + 12);
        header->destination_ip = read_be32(data + 16);
    }
    if (total_length > length) {
        return PARSE_TRUNCATED;
    }
    return PARSE_OK;
}

ParseStatus parse_tcp(const uint8_t *data, size_t length, TCPHeader *header)
{
    if (data == NULL || length < 20) {
        return PARSE_TOO_SHORT;
    }
    uint8_t data_offset = data[12] >> 4;
    if (data_offset < 5) {
        return PARSE_ILLEGAL;
    }
    size_t header_bytes = (size_t)data_offset * 4u;
    if (header_bytes > length) {
        return PARSE_TOO_SHORT;
    }
    if (header != NULL) {
        header->source_port = read_be16(data);
        header->destination_port = read_be16(data + 2);
        header->sequence = read_be32(data + 4);
        header->acknowledgment = read_be32(data + 8);
        header->header_length = data_offset;
        header->flags = data[13];
        header->window = read_be16(data + 14);
    }
    return PARSE_OK;
}

ParseStatus parse_udp(const uint8_t *data, size_t length, UDPHeader *header)
{
    if (data == NULL || length < 8) {
        return PARSE_TOO_SHORT;
    }
    uint16_t udp_length = read_be16(data + 4);
    if (udp_length < 8) {
        return PARSE_ILLEGAL;
    }
    if (header != NULL) {
        header->source_port = read_be16(data);
        header->destination_port = read_be16(data + 2);
        header->length = udp_length;
        header->checksum = read_be16(data + 6);
    }
    return PARSE_OK;
}

static uint32_t checksum_add_bytes(uint32_t sum, const uint8_t *data, size_t length)
{
    if (data == NULL) {
        return sum;
    }
    size_t i = 0;
    while (i + 1 < length) {
        sum += ((uint32_t)data[i] << 8) | data[i + 1];
        i += 2;
    }
    if (i < length) {
        sum += (uint32_t)data[i] << 8;
    }
    return sum;
}

static uint16_t checksum_fold(uint32_t sum)
{
    while ((sum >> 16) != 0) {
        sum = (sum & 0xffffu) + (sum >> 16);
    }
    return (uint16_t)sum;
}

uint16_t internet_checksum(const uint8_t *data, size_t length)
{
    uint16_t folded = checksum_fold(checksum_add_bytes(0, data, length));
    return (uint16_t)~folded;
}

bool internet_checksum_valid(const uint8_t *data, size_t length)
{
    return checksum_fold(checksum_add_bytes(0, data, length)) == 0xffffu;
}

void format_ipv4(uint32_t address, char *output, size_t output_size)
{
    if (output == NULL || output_size == 0) {
        return;
    }
    (void)snprintf(output, output_size, "%u.%u.%u.%u",
                   (unsigned)((address >> 24) & 0xffu),
                   (unsigned)((address >> 16) & 0xffu),
                   (unsigned)((address >> 8) & 0xffu),
                   (unsigned)(address & 0xffu));
}

void format_mac(const uint8_t *address, char *output, size_t output_size)
{
    if (address == NULL || output == NULL || output_size == 0) {
        return;
    }
    (void)snprintf(output, output_size, "%02x:%02x:%02x:%02x:%02x:%02x",
                   (unsigned)address[0], (unsigned)address[1], (unsigned)address[2],
                   (unsigned)address[3], (unsigned)address[4], (unsigned)address[5]);
}

void format_tcp_flags(uint16_t flags, char *output, size_t output_size)
{
    static const char letters[] = {'F', 'S', 'R', 'P', 'U', 'E', 'W'};
    static const uint16_t bits[] = {0x001u, 0x002u, 0x004u, 0x008u,
                                     0x020u, 0x040u, 0x080u};
    if (output == NULL || output_size == 0) {
        return;
    }
    char text[16];
    size_t used = 0;
    for (size_t i = 0; i < sizeof(bits) / sizeof(bits[0]); ++i) {
        if ((flags & bits[i]) != 0) {
            text[used++] = letters[i];
        }
    }
    if ((flags & 0x010u) != 0) {
        text[used++] = '.';
    }
    if (used == 0) {
        (void)snprintf(output, output_size, "none");
        return;
    }
    text[used] = '\0';
    (void)snprintf(output, output_size, "%s", text);
}

/* =========================================================================
 * Layer 3: Flow table, frame decoding, and capture reporting
 * ========================================================================= */

void flow_table_init(FlowTable *table)
{
    if (table == NULL) {
        return;
    }
    table->items = NULL;
    table->count = 0;
    table->capacity = 0;
}

void flow_table_free(FlowTable *table)
{
    if (table == NULL) {
        return;
    }
    free(table->items);
    table->items = NULL;
    table->count = 0;
    table->capacity = 0;
}

Flow *flow_table_record(FlowTable *table, uint8_t protocol,
                        uint32_t src_ip, uint16_t src_port,
                        uint32_t dst_ip, uint16_t dst_port,
                        uint32_t original_length)
{
    if (table == NULL) {
        return NULL;
    }
    Flow *flow = NULL;
    for (size_t i = 0; i < table->count; ++i) {
        Flow *candidate = &table->items[i];
        if (candidate->protocol != protocol) {
            continue;
        }
        bool forward = (candidate->ip_a == src_ip && candidate->port_a == src_port &&
                        candidate->ip_b == dst_ip && candidate->port_b == dst_port);
        bool reverse = (candidate->ip_a == dst_ip && candidate->port_a == dst_port &&
                        candidate->ip_b == src_ip && candidate->port_b == src_port);
        if (forward || reverse) {
            flow = candidate;
            break;
        }
    }
    if (flow == NULL) {
        if (table->count == table->capacity) {
            size_t next = table->capacity == 0 ? 8 : table->capacity * 2;
            Flow *next_items = (Flow *)realloc(table->items, next * sizeof(Flow));
            if (next_items == NULL) { // GCOVR_EXCL_START
                return NULL;
            } // GCOVR_EXCL_STOP
            table->items = next_items;
            table->capacity = next;
        }
        flow = &table->items[table->count++];
        memset(flow, 0, sizeof(*flow));
        flow->protocol = protocol;
        /* Keep side A as the source of the first packet of the flow. */
        flow->ip_a = src_ip;
        flow->port_a = src_port;
        flow->ip_b = dst_ip;
        flow->port_b = dst_port;
    }
    ++flow->packets;
    flow->bytes += original_length;
    return flow;
}

static bool transport_checksum_is_valid(uint32_t source_ip, uint32_t destination_ip,
                                        uint8_t protocol, uint16_t length,
                                        const uint8_t *segment, size_t segment_length)
{
    uint32_t sum = 0;
    sum += (source_ip >> 16) & 0xffffu;
    sum += source_ip & 0xffffu;
    sum += (destination_ip >> 16) & 0xffffu;
    sum += destination_ip & 0xffffu;
    sum += protocol;
    sum += length;
    sum = checksum_add_bytes(sum, segment, segment_length);
    return checksum_fold(sum) == 0xffffu;
}

static void decode_arp_frame(const uint8_t *data, size_t length,
                             char *line, size_t line_size)
{
    ArpHeader arp;
    if (parse_arp(data, length, &arp) != PARSE_OK) {
        (void)snprintf(line, line_size, "malformed ARP");
        return;
    }
    if (arp.operation == 1) {
        char target_ip[16];
        char sender_ip[16];
        format_ipv4(arp.target_ip, target_ip, sizeof(target_ip));
        format_ipv4(arp.sender_ip, sender_ip, sizeof(sender_ip));
        (void)snprintf(line, line_size, "ARP request who-has %s tell %s",
                       target_ip, sender_ip);
    } else if (arp.operation == 2) {
        char sender_ip[16];
        char sender_mac[18];
        format_ipv4(arp.sender_ip, sender_ip, sizeof(sender_ip));
        format_mac(arp.sender_mac, sender_mac, sizeof(sender_mac));
        (void)snprintf(line, line_size, "ARP reply %s is-at %s",
                       sender_ip, sender_mac);
    } else {
        (void)snprintf(line, line_size, "ARP op=%u", (unsigned)arp.operation);
    }
}

static void decode_tcp_segment(const IPv4Header *ipv4, const char *source_ip,
                               const char *destination_ip, const uint8_t *l4,
                               size_t l4_available, size_t l4_ip_length,
                               uint32_t original_length, FlowTable *flows,
                               char *line, size_t line_size)
{
    TCPHeader tcp;
    if (parse_tcp(l4, l4_available, &tcp) != PARSE_OK) {
        (void)snprintf(line, line_size, "malformed TCP");
        return;
    }
    size_t tcp_header_bytes = (size_t)tcp.header_length * 4u;
    size_t tcp_payload = l4_ip_length - tcp_header_bytes;
    bool partial = l4_available < l4_ip_length;
    const char *checksum_text;
    if (partial) {
        checksum_text = "partial";
    } else if (transport_checksum_is_valid(ipv4->source_ip, ipv4->destination_ip,
                                           6, (uint16_t)l4_ip_length,
                                           l4, l4_ip_length)) {
        checksum_text = "ok";
    } else {
        checksum_text = "bad";
    }

    char flags[16];
    format_tcp_flags(tcp.flags, flags, sizeof(flags));
    (void)snprintf(line, line_size,
                   "TCP %s:%u > %s:%u [%s] seq=%u ack=%u win=%u len=%u cksum=%s",
                   source_ip, (unsigned)tcp.source_port,
                   destination_ip, (unsigned)tcp.destination_port,
                   flags, (unsigned)tcp.sequence, (unsigned)tcp.acknowledgment,
                   (unsigned)tcp.window, (unsigned)tcp_payload, checksum_text);
    (void)flow_table_record(flows, 6, ipv4->source_ip, tcp.source_port,
                            ipv4->destination_ip, tcp.destination_port,
                            original_length);
}

static void decode_udp_datagram(const IPv4Header *ipv4, const char *source_ip,
                                const char *destination_ip, const uint8_t *l4,
                                size_t l4_available, size_t l4_ip_length,
                                uint32_t original_length, FlowTable *flows,
                                char *line, size_t line_size)
{
    UDPHeader udp;
    if (parse_udp(l4, l4_available, &udp) != PARSE_OK ||
        udp.length > l4_ip_length) {
        (void)snprintf(line, line_size, "malformed UDP");
        return;
    }

    size_t udp_payload = (size_t)udp.length - 8u;
    bool partial = l4_available < udp.length;
    const char *checksum_text;
    if (udp.checksum == 0) {
        checksum_text = "none";
    } else if (partial) {
        checksum_text = "partial";
    } else if (transport_checksum_is_valid(ipv4->source_ip, ipv4->destination_ip,
                                           17, udp.length, l4, udp.length)) {
        checksum_text = "ok";
    } else {
        checksum_text = "bad";
    }

    (void)snprintf(line, line_size,
                   "UDP %s:%u > %s:%u len=%u cksum=%s",
                   source_ip, (unsigned)udp.source_port,
                   destination_ip, (unsigned)udp.destination_port,
                   (unsigned)udp_payload, checksum_text);
    (void)flow_table_record(flows, 17, ipv4->source_ip, udp.source_port,
                            ipv4->destination_ip, udp.destination_port,
                            original_length);
}

static void decode_ipv4_frame(const PcapRecord *record, FlowTable *flows,
                              char *line, size_t line_size)
{
    const uint8_t *ip = record->data + 14;
    size_t ip_captured = record->captured_length - 14;
    bool snap_truncated = record->captured_length < record->original_length;
    IPv4Header ipv4;
    ParseStatus ip_status = parse_ipv4(ip, ip_captured, &ipv4);

    if (ip_status == PARSE_TOO_SHORT || ip_status == PARSE_ILLEGAL ||
        (ip_status == PARSE_TRUNCATED && !snap_truncated)) {
        (void)snprintf(line, line_size, "malformed IPv4");
        return;
    }

    char source_ip[16];
    char destination_ip[16];
    format_ipv4(ipv4.source_ip, source_ip, sizeof(source_ip));
    format_ipv4(ipv4.destination_ip, destination_ip, sizeof(destination_ip));

    size_t ihl_bytes = (size_t)ipv4.header_length * 4u;
    if (!internet_checksum_valid(ip, ihl_bytes)) {
        (void)snprintf(line, line_size,
                       "IPv4 %s > %s proto=%u bad-header-cksum",
                       source_ip, destination_ip, (unsigned)ipv4.protocol);
        return;
    }
    if ((ipv4.fragment_field & 0x3fffu) != 0) {
        (void)snprintf(line, line_size,
                       "IPv4 %s > %s proto=%u fragment",
                       source_ip, destination_ip, (unsigned)ipv4.protocol);
        return;
    }

    size_t ip_available = ip_captured < ipv4.total_length ? ip_captured : ipv4.total_length;
    const uint8_t *l4 = ip + ihl_bytes;
    size_t l4_available = ip_available - ihl_bytes;
    size_t l4_ip_length = (size_t)ipv4.total_length - ihl_bytes;

    if (ipv4.protocol == 6) {
        decode_tcp_segment(&ipv4, source_ip, destination_ip, l4, l4_available,
                           l4_ip_length, record->original_length, flows,
                           line, line_size);
    } else if (ipv4.protocol == 17) {
        decode_udp_datagram(&ipv4, source_ip, destination_ip, l4, l4_available,
                            l4_ip_length, record->original_length,
                            flows, line, line_size);
    } else {
        (void)snprintf(line, line_size, "IPv4 %s > %s proto=%u",
                       source_ip, destination_ip, (unsigned)ipv4.protocol);
    }
}

void decode_frame(const PcapRecord *record, FlowTable *flows,
                  char *line, size_t line_size)
{
    if (line == NULL || line_size == 0) {
        return;
    }
    line[0] = '\0';
    if (record == NULL || record->data == NULL) {
        (void)snprintf(line, line_size, "malformed Ethernet");
        return;
    }

    EthernetHeader ethernet;
    if (parse_ethernet(record->data, record->captured_length, &ethernet) != PARSE_OK) {
        (void)snprintf(line, line_size, "malformed Ethernet");
        return;
    }
    if (ethernet.ether_type == 0x0806) {
        decode_arp_frame(record->data + 14, record->captured_length - 14,
                         line, line_size);
    } else if (ethernet.ether_type == 0x0800) {
        decode_ipv4_frame(record, flows, line, line_size);
    } else {
        (void)snprintf(line, line_size, "Ethernet type=0x%04x",
                       (unsigned)ethernet.ether_type);
    }
}

static void print_timestamp(FILE *output, uint32_t first_sec, uint32_t first_usec,
                            uint32_t sec, uint32_t usec)
{
    int64_t first = (int64_t)first_sec * 1000000 + first_usec;
    int64_t now = (int64_t)sec * 1000000 + usec;
    int64_t elapsed = now - first;
    if (elapsed < 0) {
        elapsed = 0;
    }
    fprintf(output, "%lld.%06lld",
            (long long)(elapsed / 1000000),
            (long long)(elapsed % 1000000));
}

ReportStatus report_capture(const uint8_t *data, size_t length, FILE *output,
                            FILE *error, bool summary_only)
{
    if (output == NULL || error == NULL) {
        return REPORT_PCAP_ERROR;
    }

    PcapReader reader;
    char pcap_error[160];
    PcapStatus status = pcap_reader_init(&reader, data, length,
                                         pcap_error, sizeof(pcap_error));
    if (status != PCAP_OK) {
        fprintf(error, "%s at frame 0\n", pcap_error);
        return REPORT_PCAP_ERROR;
    }

    FlowTable flows;
    flow_table_init(&flows);

    PcapRecord record;
    uint32_t frame_number = 0;
    uint32_t first_sec = 0;
    uint32_t first_usec = 0;
    bool have_first = false;
    ReportStatus result = REPORT_OK;

    for (;;) {
        status = pcap_reader_next(&reader, &record, pcap_error, sizeof(pcap_error));
        if (status == PCAP_END) {
            break;
        }
        if (status == PCAP_ERROR) {
            fflush(output);
            fprintf(error, "%s at frame %u\n", pcap_error, frame_number + 1u);
            result = REPORT_PCAP_ERROR;
            break;
        }
        ++frame_number;
        if (!have_first) {
            first_sec = record.ts_sec;
            first_usec = record.ts_usec;
            have_first = true;
        }

        char frame_line[256];
        decode_frame(&record, &flows, frame_line, sizeof(frame_line));
        if (!summary_only) {
            fprintf(output, "%u ", frame_number);
            print_timestamp(output, first_sec, first_usec,
                            record.ts_sec, record.ts_usec);
            fprintf(output, " %s\n", frame_line);
        }
    }

    if (result == REPORT_OK && !summary_only && flows.count > 0) {
        fprintf(output, "\n");
    }
    if (result == REPORT_OK) {
        for (size_t i = 0; i < flows.count; ++i) {
            const Flow *flow = &flows.items[i];
            char ip_a[16];
            char ip_b[16];
            format_ipv4(flow->ip_a, ip_a, sizeof(ip_a));
            format_ipv4(flow->ip_b, ip_b, sizeof(ip_b));
            fprintf(output, "%s %s:%u <> %s:%u packets=%u bytes=%llu\n",
                    flow->protocol == 6 ? "TCP" : "UDP",
                    ip_a, (unsigned)flow->port_a,
                    ip_b, (unsigned)flow->port_b,
                    (unsigned)flow->packets,
                    (unsigned long long)flow->bytes);
        }
    }

    flow_table_free(&flows);
    return result;
}
